/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统监听实现：Linux/Android 用 inotify；Windows 优先
 *          ReadDirectoryChangesW（OVERLAPPED 同步等待，失败回落轮询）；
 *          QNX 及其余平台用轮询实现（readdir + mtime/size 比对）
 * @file    fs_watcher.cpp
 * @author  yongliang.wang (yououanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - inotify 对每个被监听目录需要单独 add_watch，故目录会递归为其子目录
 *   逐个注册；
 * - 轮询实现（PollingCore）是 QNX 的主路径，也是 Windows 的降级路径：
 *   全量快照比对产生 create/modify/delete（rename 合并为 delete+create），
 *   不依赖 std::filesystem（本库自定原则）；
 * - Windows 主路径：每个被监听目录一个 ReadDirectoryChangesW +
 *   OVERLAPPED（bWatchSubtree=TRUE 覆盖递归子树），poll() 内用事件对象
 *   同步等待，不创建后台线程；CreateFile / 投递失败时整体回落轮询；
 * - 编辑器保存常见 modify+rename 连发，事件分发带 50ms 短时去抖；
 * - 事件在 poll() / run() 中同步解析并回调。
 ************************************************************************/
#include "yy/fs_watcher.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "yy/debug_log.h"

#if !defined( _WIN32 ) && !defined( __QNX__ ) && !defined( __QNXNTO__ )
#define YY_HAS_INOTIFY 1
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#if defined( _WIN32 )
#define YY_HAS_RDCW 1
#include <windows.h>
#endif

// QNX 与其他无 inotify 平台需要轮询实现；Windows 把它作为降级路径
#if defined( _WIN32 ) || ( !defined( YY_HAS_INOTIFY ) )
#define YY_NEEDS_POLLING 1
#if !defined( _WIN32 )
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#endif

namespace yy {

namespace {

/// 编辑器保存常见 modify+rename 连发：同一 (事件, 路径) 在此窗口内只发一次
constexpr long long kDebounceMs = 50;

/************************************************************************
 * @brief   事件去抖：同一 (事件, 路径) 在 kDebounceMs 内重复出现则丢弃
 ************************************************************************/
struct EventDedup
{
    std::map<std::pair<int, std::string>, long long> lastMs;

    bool shouldDrop( FsEvent e, const std::string& path, long long nowMs )
    {
        const auto key = std::make_pair( static_cast<int>( e ), path );
        const auto it  = lastMs.find( key );
        if ( it != lastMs.end() && nowMs - it->second < kDebounceMs )
        {
            return true;
        }
        lastMs[ key ] = nowMs;
        return false;
    }
};

long long nowSteadyMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch() )
        .count();
}

}  // namespace

//==========================================================================
// 轮询实现（QNX 主路径 / Windows 降级路径）：不依赖 std::filesystem
//==========================================================================
#if defined( YY_NEEDS_POLLING )

namespace {

/// 快照条目：mtime 毫秒 + 大小 + 目录标记
struct PollEntry
{
    long long mtimeMs = 0;
    long long size    = 0;
    bool isDir        = false;
};

/************************************************************************
 * @brief   轮询内核：全量快照比对产生事件，对齐 inotify 分支的事件枚举
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - create = 新快照有旧快照无；delete = 旧快照有新快照无；
 *   modify = 两侧都有且 mtime/size 变化（仅普通文件，目录 mtime 随子项
 *   变化会误报，故过滤）；
 * - rename 合并为 delete + create（与 Windows 降级路径一致）；
 * - 键为绝对路径（统一 '/' 分隔），removePath 可按前缀清理。
 ************************************************************************/
struct PollingCore
{
    FsWatcherCallback callback;
    std::vector<std::string> addedPaths;
    std::map<std::string, PollEntry> snapshot;  // 已知条目基线
    int pollIntervalMs = 500;
    bool running       = false;
    bool baselineReady = false;
    EventDedup dedup;

    static void normalizeSep( std::string& p )
    {
        for ( auto& c : p )
        {
            if ( c == '\\' )
            {
                c = '/';
            }
        }
        while ( p.size() > 1 && p.back() == '/' )
        {
            p.pop_back();
        }
    }

#ifdef _WIN32
    /************************************************************************
     * @brief   Windows 下取路径状态与枚举目录（FindFirstFileA）
     ************************************************************************/
    static bool statPath( const std::string& path, PollEntry& e )
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = ::FindFirstFileA( path.c_str(), &fd );
        if ( h == INVALID_HANDLE_VALUE )
        {
            return false;
        }
        ::FindClose( h );
        e.isDir = ( fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
        LARGE_INTEGER sz;
        sz.HighPart = fd.nFileSizeHigh;
        sz.LowPart  = fd.nFileSizeLow;
        e.size      = e.isDir ? 0 : sz.QuadPart;
        e.mtimeMs   = ( ( static_cast<long long>( fd.ftLastWriteTime.dwHighDateTime )
                          << 32 )
                        | fd.ftLastWriteTime.dwLowDateTime )
                    / 10000;  // 100ns -> ms
        return true;
    }

    static bool listDir( const std::string& dir,
                         std::vector<std::pair<std::string, PollEntry>>& out )
    {
        WIN32_FIND_DATAA fd;
        const std::string pattern = dir + "/*";
        HANDLE h                  = ::FindFirstFileA( pattern.c_str(), &fd );
        if ( h == INVALID_HANDLE_VALUE )
        {
            return false;
        }
        do
        {
            const std::string name = fd.cFileName;
            if ( name == "." || name == ".." )
            {
                continue;
            }
            PollEntry e;
            e.isDir = ( fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
            LARGE_INTEGER sz;
            sz.HighPart = fd.nFileSizeHigh;
            sz.LowPart  = fd.nFileSizeLow;
            e.size      = e.isDir ? 0 : sz.QuadPart;
            e.mtimeMs   = ( ( static_cast<long long>(
                                fd.ftLastWriteTime.dwHighDateTime )
                              << 32 )
                            | fd.ftLastWriteTime.dwLowDateTime )
                        / 10000;
            out.emplace_back( name, e );
        } while ( ::FindNextFileA( h, &fd ) );
        ::FindClose( h );
        return true;
    }
#else
    /************************************************************************
     * @brief   POSIX（QNX）下取路径状态与枚举目录（lstat / opendir）
     ************************************************************************/
    static bool statPath( const std::string& path, PollEntry& e )
    {
        struct stat st {};
        if ( ::stat( path.c_str(), &st ) != 0 )
        {
            return false;
        }
        e.isDir   = S_ISDIR( st.st_mode ) != 0;
        e.size    = e.isDir ? 0 : static_cast<long long>( st.st_size );
        e.mtimeMs = static_cast<long long>( st.st_mtime ) * 1000;
        return true;
    }

    static bool listDir( const std::string& dir,
                         std::vector<std::pair<std::string, PollEntry>>& out )
    {
        DIR* d = ::opendir( dir.c_str() );
        if ( d == nullptr )
        {
            return false;
        }
        struct dirent* ent = nullptr;
        while ( ( ent = ::readdir( d ) ) != nullptr )
        {
            const std::string name = ent->d_name;
            if ( name == "." || name == ".." )
            {
                continue;
            }
            const std::string child = dir + "/" + name;
            struct stat st {};
            if ( ::lstat( child.c_str(), &st ) != 0 )
            {
                continue;
            }
            PollEntry e;
            e.isDir   = S_ISDIR( st.st_mode ) != 0;
            e.size    = e.isDir ? 0 : static_cast<long long>( st.st_size );
            e.mtimeMs = static_cast<long long>( st.st_mtime ) * 1000;
            out.emplace_back( name, e );
        }
        ::closedir( d );
        return true;
    }
#endif

    /************************************************************************
     * @brief   递归扫描目录树并填入快照（深度防御上限 64，与 inotify 一致）
     ************************************************************************/
    void scanTree( const std::string& absDir,
                   int depth,
                   std::map<std::string, PollEntry>& out )
    {
        if ( depth > 64 )
        {
            return;
        }
        std::vector<std::pair<std::string, PollEntry>> entries;
        if ( !listDir( absDir, entries ) )
        {
            return;
        }
        for ( const auto& kv : entries )
        {
            const std::string childPath = absDir + "/" + kv.first;
            out[ childPath ] = kv.second;
            if ( kv.second.isDir )
            {
                scanTree( childPath, depth + 1, out );
            }
        }
    }

    /************************************************************************
     * @brief   建立基线快照（addPath / start 时调用，之后只报增量变化）
     ************************************************************************/
    void rebuildBaseline()
    {
        snapshot.clear();
        for ( const auto& p : addedPaths )
        {
            scanTree( p, 0, snapshot );
        }
        baselineReady = true;
    }

    /************************************************************************
     * @brief   重扫并按快照差异回调（返回本次回调的事件条数）
     ************************************************************************/
    int rescan()
    {
        if ( addedPaths.empty() )
        {
            return 0;
        }
        std::map<std::string, PollEntry> now;
        for ( const auto& p : addedPaths )
        {
            scanTree( p, 0, now );
        }

        const long long tick = nowSteadyMs();
        std::vector<std::pair<FsEvent, std::string>> events;

        // created：新快照有旧快照无
        for ( const auto& kv : now )
        {
            if ( snapshot.find( kv.first ) == snapshot.end() )
            {
                events.emplace_back( FsEvent::Created, kv.first );
            }
        }
        // deleted：旧快照有新快照无
        for ( const auto& kv : snapshot )
        {
            if ( now.find( kv.first ) == now.end() )
            {
                events.emplace_back( FsEvent::Deleted, kv.first );
            }
        }
        // modified：两侧都有且 mtime/size 变化（目录 mtime 随子项变化，过滤）
        for ( const auto& kv : now )
        {
            const auto it = snapshot.find( kv.first );
            if ( it == snapshot.end() || kv.second.isDir )
            {
                continue;
            }
            if ( kv.second.mtimeMs != it->second.mtimeMs
                 || kv.second.size != it->second.size )
            {
                events.emplace_back( FsEvent::Modified, kv.first );
            }
        }

        snapshot = std::move( now );

        int count = 0;
        if ( callback )
        {
            for ( const auto& ev : events )
            {
                if ( dedup.shouldDrop( ev.first, ev.second, tick ) )
                {
                    continue;
                }
                callback( ev.first, ev.second );
                ++count;
            }
        }
        return count;
    }
};

}  // namespace

#endif  // YY_NEEDS_POLLING

//==========================================================================
// 分支一：Linux / Android —— inotify（保持原实现不变）
//==========================================================================
#if defined( YY_HAS_INOTIFY )

namespace {

/// 监听掩码：覆盖工程关心的全部事件类型
constexpr uint32_t kWatchMask = IN_CREATE | IN_DELETE | IN_MODIFY
                                | IN_MOVED_FROM | IN_MOVED_TO | IN_ATTRIB;

/// 单个 inotify 事件缓冲区需能容纳一个完整事件（含文件名）
constexpr size_t kEventBufSize = 4096;

}  // namespace

struct FileSystemWatcher::Impl
{
    int         fd { -1 };
    bool        running { false };
    FsWatcherCallback callback;
    /// wd → 该 watch 对应的目录路径
    std::map<int, std::string> watchDirs;
    /// 已添加的顶层路径（用于 removePath 精确匹配）
    std::vector<std::string> addedPaths;
    int pollIntervalMs = 500;  // inotify 分支不使用（事件即时可见）

    ~Impl()
    {
        closeFd();
    }

    void closeFd()
    {
        if ( fd >= 0 )
        {
            ::close( fd );
            fd = -1;
        }
        watchDirs.clear();
        running = false;
    }

    /// 为目录及其全部子目录注册 watch
    int addWatchRecursive( const std::string& dir, int depth )
    {
        if ( depth > 64 )
        {
            return 0;  // 防御异常深的目录树
        }
        int count = 0;
        const int wd = ::inotify_add_watch( fd, dir.c_str(), kWatchMask );
        if ( wd >= 0 )
        {
            watchDirs[ wd ] = dir;
            ++count;
        }

        DIR* d = ::opendir( dir.c_str() );
        if ( d == nullptr )
        {
            return count;
        }
        struct dirent* ent = nullptr;
        while ( ( ent = ::readdir( d ) ) != nullptr )
        {
            const std::string name = ent->d_name;
            if ( name == "." || name == ".." )
            {
                continue;
            }
            const std::string child = dir + "/" + name;
            struct stat st {};
            if ( ::lstat( child.c_str(), &st ) != 0 )
            {
                continue;
            }
            if ( S_ISDIR( st.st_mode ) )
            {
                count += addWatchRecursive( child, depth + 1 );
            }
        }
        ::closedir( d );
        return count;
    }

    /// 解析一批 inotify 事件并回调
    int dispatch( const char* buf, size_t len )
    {
        int count = 0;
        const char* p = buf;
        while ( p < buf + len )
        {
            const struct inotify_event* ev =
                reinterpret_cast<const struct inotify_event*>( p );
            if ( ( ev->len == 0 ) || ( ev->len > len ) )
            {
                break;
            }

            std::string dir;
            auto it = watchDirs.find( ev->wd );
            if ( it != watchDirs.end() )
            {
                dir = it->second;
            }

            const std::string name = ev->name;
            const std::string path = dir.empty() ? name : ( dir + "/" + name );

            FsEvent type = FsEvent::Modified;
            if ( ( ev->mask & IN_CREATE ) != 0 )
            {
                type = FsEvent::Created;
            }
            else if ( ( ev->mask & IN_DELETE ) != 0 )
            {
                type = FsEvent::Deleted;
            }
            else if ( ( ev->mask & ( IN_MOVED_FROM | IN_MOVED_TO ) ) != 0 )
            {
                type = FsEvent::Renamed;
            }
            else if ( ( ev->mask & IN_ATTRIB ) != 0 )
            {
                type = FsEvent::AttributeChanged;
            }
            else if ( ( ev->mask & IN_MODIFY ) != 0 )
            {
                type = FsEvent::Modified;
            }

            if ( callback )
            {
                callback( type, path );
            }
            ++count;

            // 新建目录需要为其补注册 watch，否则其中的变化监听不到
            if ( ( ev->mask & IN_CREATE ) != 0 && ( ev->mask & IN_ISDIR ) != 0 )
            {
                addWatchRecursive( path, 0 );
            }

            p += sizeof( struct inotify_event ) + ev->len;
        }
        return count;
    }
};

FileSystemWatcher::FileSystemWatcher() = default;

FileSystemWatcher::~FileSystemWatcher() = default;

FileSystemWatcher::FileSystemWatcher( FileSystemWatcher&& other ) noexcept
    : _p( std::move( other._p ) )
{
}

FileSystemWatcher&
FileSystemWatcher::operator=( FileSystemWatcher&& other ) noexcept
{
    if ( this != &other )
    {
        _p = std::move( other._p );
    }
    return *this;
}

bool FileSystemWatcher::start()
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    if ( _p->running )
    {
        return true;
    }
    if ( _p->fd < 0 )
    {
        _p->fd = ::inotify_init1( IN_NONBLOCK | IN_CLOEXEC );
        if ( _p->fd < 0 )
        {
            yyError( "FileSystemWatcher: inotify_init1 失败: %s",
                     strerror( errno ) );
            return false;
        }
    }
    _p->running = true;
    return true;
}

void FileSystemWatcher::stop()
{
    if ( !_p )
    {
        return;
    }
    _p->closeFd();
    _p->addedPaths.clear();
}

bool FileSystemWatcher::addPath( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    if ( _p->fd < 0 )
    {
        // 允许先 addPath 再 start：此处先创建 fd
        _p->fd = ::inotify_init1( IN_NONBLOCK | IN_CLOEXEC );
        if ( _p->fd < 0 )
        {
            yyError( "FileSystemWatcher: inotify_init1 失败: %s",
                     strerror( errno ) );
            return false;
        }
    }

    struct stat st {};
    if ( ::stat( path.c_str(), &st ) != 0 )
    {
        yyError( "FileSystemWatcher: 路径不存在: %s", path.c_str() );
        return false;
    }

    int count = 0;
    if ( S_ISDIR( st.st_mode ) )
    {
        count = _p->addWatchRecursive( path, 0 );
    }
    else
    {
        // 普通文件：监听其所在目录（inotify 无法直接 watch 文件内容）
        const size_t pos = path.find_last_of( '/' );
        const std::string dir =
            ( pos == std::string::npos ) ? std::string( "." ) : path.substr( 0, pos );
        const int wd = ::inotify_add_watch( _p->fd, dir.c_str(), kWatchMask );
        if ( wd >= 0 )
        {
            _p->watchDirs[ wd ] = dir;
            count = 1;
        }
    }

    if ( count > 0 )
    {
        _p->addedPaths.push_back( path );
        return true;
    }
    yyError( "FileSystemWatcher: 注册监听失败: %s", path.c_str() );
    return false;
}

bool FileSystemWatcher::removePath( const std::string& path )
{
    if ( !_p )
    {
        return false;
    }
    auto it = std::find( _p->addedPaths.begin(), _p->addedPaths.end(), path );
    if ( it == _p->addedPaths.end() )
    {
        return false;
    }
    _p->addedPaths.erase( it );

    // 移除该路径对应的全部 watch（含其子目录）
    for ( auto w = _p->watchDirs.begin(); w != _p->watchDirs.end(); )
    {
        if ( w->second == path
             || ( w->second.size() > path.size()
                  && w->second.compare( 0, path.size(), path ) == 0
                  && w->second[ path.size() ] == '/' ) )
        {
            if ( _p->fd >= 0 )
            {
                ::inotify_rm_watch( _p->fd, w->first );
            }
            w = _p->watchDirs.erase( w );
        }
        else
        {
            ++w;
        }
    }
    return true;
}

int FileSystemWatcher::poll( int timeoutMs )
{
    if ( !_p || _p->fd < 0 )
    {
        return 0;
    }

    struct pollfd pfd;
    pfd.fd      = _p->fd;
    pfd.events  = POLLIN;
    pfd.revents = 0;

    const int r = ::poll( &pfd, 1, timeoutMs );
    if ( r <= 0 )
    {
        return 0;  // 超时或被信号打断
    }

    char          buf[ kEventBufSize ];
    int           total = 0;
    ssize_t       n     = 0;
    while ( ( n = ::read( _p->fd, buf, sizeof( buf ) ) ) > 0 )
    {
        total += _p->dispatch( buf, static_cast<size_t>( n ) );
        if ( static_cast<size_t>( n ) < sizeof( buf ) )
        {
            break;
        }
    }
    return total;
}

void FileSystemWatcher::run()
{
    while ( _p && _p->running )
    {
        poll( -1 );
    }
}

void FileSystemWatcher::setCallback( FsWatcherCallback cb )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->callback = std::move( cb );
}

void FileSystemWatcher::setPollIntervalMs( int ms )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    // inotify 分支事件即时可见，仅记录配置
    _p->pollIntervalMs = ms;
}

FileSystemWatcher::operator bool() const
{
    return _p && _p->running;
}

//==========================================================================
// 分支二：Windows —— ReadDirectoryChangesW 主路径 + 轮询降级
//==========================================================================
#elif defined( YY_HAS_RDCW )

namespace {

/// 监听的变更过滤器：名称 / 目录名 / 最后写入 / 大小 / 属性
constexpr DWORD kNotifyFilter = FILE_NOTIFY_CHANGE_FILE_NAME
                                | FILE_NOTIFY_CHANGE_DIR_NAME
                                | FILE_NOTIFY_CHANGE_LAST_WRITE
                                | FILE_NOTIFY_CHANGE_SIZE
                                | FILE_NOTIFY_CHANGE_ATTRIBUTES;

/// 事件缓冲区大小（64KB，同 MS 推荐值）
constexpr DWORD kRdcBufSize = 64 * 1024;

/************************************************************************
 * @brief   UTF-16 -> UTF-8
 ************************************************************************/
std::string wideToUtf8( const wchar_t* s, int len )
{
    if ( len <= 0 )
    {
        return std::string();
    }
    const int n = ::WideCharToMultiByte(
        CP_UTF8, 0, s, len, nullptr, 0, nullptr, nullptr );
    std::string out( static_cast<size_t>( n ), '\0' );
    if ( n > 0 )
    {
        ::WideCharToMultiByte(
            CP_UTF8, 0, s, len, &out[ 0 ], n, nullptr, nullptr );
    }
    return out;
}

/// 转为 FILETIME 表示的毫秒数
long long fileTimeToMs( const FILETIME& ft )
{
    return ( ( static_cast<long long>( ft.dwHighDateTime ) << 32 )
             | ft.dwLowDateTime )
           / 10000;
}

}  // namespace

struct FileSystemWatcher::Impl
{
    FsWatcherCallback callback;
    std::vector<std::string> addedPaths;
    int pollIntervalMs = 500;
    bool running       = false;

    /************************************************************************
     * @brief   一个被监听目录：句柄 + OVERLAPPED + 事件缓冲
     * **********************************************************************
     * @remarks poll() 内对 ov.hEvent 同步等待，不创建后台线程
     ************************************************************************/
    struct WatchedDir
    {
        HANDLE handle = INVALID_HANDLE_VALUE;
        OVERLAPPED ov {};
        std::vector<uint8_t> buf;
        std::string root;      ///< 监听根目录（'/' 分隔）
        bool pending = false;  ///< 是否有未收割的 ReadDirectoryChangesW 投递

        WatchedDir() : buf( kRdcBufSize )
        {
            ZeroMemory( &ov, sizeof( ov ) );
        }

        ~WatchedDir()
        {
            cancel();
            if ( ov.hEvent != nullptr )
            {
                ::CloseHandle( ov.hEvent );
                ov.hEvent = nullptr;
            }
            closeHandle();
        }

        void cancel()
        {
            if ( handle != INVALID_HANDLE_VALUE && pending )
            {
                ::CancelIo( handle );
                DWORD bytes = 0;
                ::GetOverlappedResult( handle, &ov, &bytes, TRUE );
                pending = false;
            }
        }

        void closeHandle()
        {
            if ( handle != INVALID_HANDLE_VALUE )
            {
                ::CloseHandle( handle );
                handle = INVALID_HANDLE_VALUE;
            }
        }
    };

    std::vector<std::unique_ptr<WatchedDir>> dirs;
    bool usePolling    = false;  ///< 主路径失败后的整体降级标志
    PollingCore polling;         ///< 降级轮询内核
    EventDedup dedup;

    ~Impl()
    {
        stopAll();
    }

    void stopAll()
    {
        dirs.clear();
        running = false;
        usePolling = false;
        polling.running = false;
    }

    /************************************************************************
     * @brief   打开目录句柄并投递首次 ReadDirectoryChangesW
     * @return  成功 true；失败由调用方回落轮询
     * **********************************************************************
     * @remarks bWatchSubtree=TRUE 覆盖递归子树，无需逐目录注册
     ************************************************************************/
    bool openAndPost( WatchedDir& w )
    {
        w.handle = ::CreateFileA( w.root.c_str(),
                                  FILE_LIST_DIRECTORY,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE
                                      | FILE_SHARE_DELETE,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS
                                      | FILE_FLAG_OVERLAPPED,
                                  nullptr );
        if ( w.handle == INVALID_HANDLE_VALUE )
        {
            return false;
        }
        w.ov.hEvent = ::CreateEvent( nullptr, TRUE, FALSE, nullptr );
        if ( w.ov.hEvent == nullptr )
        {
            w.closeHandle();
            return false;
        }
        return post( w );
    }

    /************************************************************************
     * @brief   （重新）投递一次异步读取；失败返回 false（触发降级）
     ************************************************************************/
    bool post( WatchedDir& w )
    {
        if ( w.handle == INVALID_HANDLE_VALUE )
        {
            return false;
        }
        DWORD bytes = 0;
        const BOOL ok = ::ReadDirectoryChangesW( w.handle,
                                                 w.buf.data(),
                                                 kRdcBufSize,
                                                 TRUE,  // 递归子树
                                                 kNotifyFilter,
                                                 &bytes,
                                                 &w.ov,
                                                 nullptr );
        if ( !ok )
        {
            return false;
        }
        w.pending = true;
        return true;
    }

    /************************************************************************
     * @brief   解析一批 FILE_NOTIFY_INFORMATION 并回调（缓冲区拼包 + 路径还原）
     ************************************************************************/
    int parseRecords( WatchedDir& w, DWORD bytes )
    {
        int count = 0;
        const long long tick = nowSteadyMs();
        BYTE* p              = w.buf.data();
        BYTE* end            = w.buf.data() + bytes;
        while ( p + sizeof( FILE_NOTIFY_INFORMATION ) <= end )
        {
            const FILE_NOTIFY_INFORMATION* info =
                reinterpret_cast<const FILE_NOTIFY_INFORMATION*>( p );
            const std::string name = wideToUtf8(
                info->FileName,
                static_cast<int>( info->FileNameLength / sizeof( wchar_t ) ) );
            const std::string path = w.root + "/" + name;

            FsEvent type = FsEvent::Modified;
            switch ( info->Action )
            {
                case FILE_ACTION_ADDED :
                    type = FsEvent::Created;
                    break;
                case FILE_ACTION_REMOVED :
                    type = FsEvent::Deleted;
                    break;
                case FILE_ACTION_MODIFIED :
                    type = FsEvent::Modified;
                    break;
                case FILE_ACTION_RENAMED_OLD_NAME :
                case FILE_ACTION_RENAMED_NEW_NAME :
                    type = FsEvent::Renamed;
                    break;
                default :
                    break;
            }

            if ( callback && !dedup.shouldDrop( type, path, tick ) )
            {
                callback( type, path );
                ++count;
            }

            if ( info->NextEntryOffset == 0
                 || p + info->NextEntryOffset > end )
            {
                break;
            }
            p += info->NextEntryOffset;
        }
        return count;
    }

    /************************************************************************
     * @brief   等待并收割全部就绪目录的变更，回调后重新投递
     ************************************************************************/
    int harvest( int timeoutMs )
    {
        // 收集等待句柄（上限 64：WaitForMultipleObjects 的对象数上限）
        HANDLE waits[ MAXIMUM_WAIT_OBJECTS ] = {};
        size_t n                             = 0;
        for ( const auto& d : dirs )
        {
            if ( d->pending && n < MAXIMUM_WAIT_OBJECTS )
            {
                waits[ n++ ] = d->ov.hEvent;
            }
        }
        if ( n == 0 )
        {
            return 0;
        }

        const DWORD t = ( timeoutMs < 0 ) ? INFINITE
                                          : static_cast<DWORD>( timeoutMs );
        const DWORD r = ::WaitForMultipleObjects(
            static_cast<DWORD>( n ), waits, FALSE, t );
        if ( r == WAIT_FAILED || r == WAIT_TIMEOUT )
        {
            return 0;
        }

        int total = 0;
        for ( const auto& d : dirs )
        {
            if ( !d->pending )
            {
                continue;
            }
            DWORD state = 0;
            ::GetOverlappedResult( d->handle, &d->ov, &state, FALSE );
            if ( ::WaitForSingleObject( d->ov.hEvent, 0 ) != WAIT_OBJECT_0 )
            {
                continue;  // 未就绪
            }

            DWORD bytes = 0;
            if ( !::GetOverlappedResult( d->handle, &d->ov, &bytes, FALSE ) )
            {
                d->pending = false;
                // 收割失败：重新投递，仍失败则整体降级轮询
                if ( !post( *d ) )
                {
                    fallbackToPolling();
                    return total;
                }
                continue;
            }

            d->pending = false;
            // 先解析完成本批（缓冲区拼包 + 路径还原）再重新投递
            const int parsed = parseRecords( *d, bytes );
            if ( !post( *d ) )
            {
                fallbackToPolling();
                return total + parsed;
            }
            total += parsed;
        }
        return total;
    }

    /************************************************************************
     * @brief   主路径失败：整体回落轮询（不返回 false）
     ************************************************************************/
    void fallbackToPolling()
    {
        yyError( "FileSystemWatcher: ReadDirectoryChangesW 失败，回落轮询" );
        dirs.clear();
        usePolling          = true;
        polling.callback    = callback;
        polling.addedPaths  = addedPaths;
        polling.pollIntervalMs = pollIntervalMs;
        polling.running     = true;
        polling.rebuildBaseline();
    }
};

FileSystemWatcher::FileSystemWatcher() = default;

FileSystemWatcher::~FileSystemWatcher() = default;

FileSystemWatcher::FileSystemWatcher( FileSystemWatcher&& other ) noexcept
    : _p( std::move( other._p ) )
{
}

FileSystemWatcher&
FileSystemWatcher::operator=( FileSystemWatcher&& other ) noexcept
{
    if ( this != &other )
    {
        _p = std::move( other._p );
    }
    return *this;
}

bool FileSystemWatcher::start()
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    if ( _p->running )
    {
        return true;
    }

    for ( const auto& path : _p->addedPaths )
    {
        auto w   = std::make_unique<Impl::WatchedDir>();
        w->root  = path;
        PollingCore::normalizeSep( w->root );
        if ( !_p->openAndPost( *w ) )
        {
            // 主路径失败：回落轮询而非返回 false
            _p->fallbackToPolling();
            _p->running = true;
            return true;
        }
        _p->dirs.push_back( std::move( w ) );
    }

    _p->running = true;
    return true;
}

void FileSystemWatcher::stop()
{
    if ( !_p )
    {
        return;
    }
    _p->stopAll();
    _p->addedPaths.clear();
    _p->polling.addedPaths.clear();
    _p->polling.snapshot.clear();
}

bool FileSystemWatcher::addPath( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    if ( !_p )
    {
        _p.reset( new Impl() );
    }

    std::string norm = path;
    PollingCore::normalizeSep( norm );

    // 路径必须存在（与 inotify 分支一致）
    WIN32_FIND_DATAA fd;
    HANDLE h = ::FindFirstFileA( norm.c_str(), &fd );
    if ( h == INVALID_HANDLE_VALUE )
    {
        yyError( "FileSystemWatcher: 路径不存在: %s", path.c_str() );
        return false;
    }
    ::FindClose( h );

    _p->addedPaths.push_back( norm );
    if ( _p->usePolling )
    {
        _p->polling.addedPaths.push_back( norm );
        if ( _p->polling.baselineReady )
        {
            // 运行中追加路径：把当前状态并入基线，只报后续变化
            std::map<std::string, PollEntry> sub;
            Impl::PollingCore probe;
            probe.addedPaths.push_back( norm );
            probe.scanTree( norm, 0, sub );
            for ( const auto& kv : sub )
            {
                _p->polling.snapshot[ kv.first ] = kv.second;
            }
        }
    }
    return true;
}

bool FileSystemWatcher::removePath( const std::string& path )
{
    if ( !_p )
    {
        return false;
    }
    std::string norm = path;
    PollingCore::normalizeSep( norm );

    auto it = std::find(
        _p->addedPaths.begin(), _p->addedPaths.end(), norm );
    if ( it == _p->addedPaths.end() )
    {
        return false;
    }
    _p->addedPaths.erase( it );

    if ( _p->usePolling )
    {
        auto pit = std::find( _p->polling.addedPaths.begin(),
                              _p->polling.addedPaths.end(),
                              norm );
        if ( pit != _p->polling.addedPaths.end() )
        {
            _p->polling.addedPaths.erase( pit );
        }
        // 清理该路径前缀下的全部快照条目
        const std::string prefix = norm + "/";
        for ( auto s = _p->polling.snapshot.begin();
              s != _p->polling.snapshot.end(); )
        {
            if ( s->first == norm || s->first.compare( 0, prefix.size(), prefix ) == 0 )
            {
                s = _p->polling.snapshot.erase( s );
            }
            else
            {
                ++s;
            }
        }
        return true;
    }

    // 主路径：关闭该目录对应的 watch（子树递归由单一句柄覆盖）
    for ( auto d = _p->dirs.begin(); d != _p->dirs.end(); ++d )
    {
        if ( ( *d )->root == norm )
        {
            _p->dirs.erase( d );
            break;
        }
    }
    return true;
}

int FileSystemWatcher::poll( int timeoutMs )
{
    if ( !_p || !_p->running )
    {
        return 0;
    }
    if ( _p->usePolling )
    {
        const int wait = _p->polling.pollIntervalMs > 0
                             ? _p->polling.pollIntervalMs
                             : ( timeoutMs > 0 ? timeoutMs : 500 );
        std::this_thread::sleep_for( std::chrono::milliseconds( wait ) );
        return _p->polling.rescan();
    }
    return _p->harvest( timeoutMs );
}

void FileSystemWatcher::run()
{
    while ( _p && _p->running )
    {
        poll( -1 );
    }
}

void FileSystemWatcher::setCallback( FsWatcherCallback cb )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->callback = std::move( cb );
    _p->polling.callback = _p->callback;
}

void FileSystemWatcher::setPollIntervalMs( int ms )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->pollIntervalMs = ms;
    _p->polling.pollIntervalMs = ms;
}

FileSystemWatcher::operator bool() const
{
    return _p && _p->running;
}

//==========================================================================
// 分支三：QNX / 其他平台 —— 轮询实现（readdir + mtime/size 比对）
//==========================================================================
#else

struct FileSystemWatcher::Impl
{
    FsWatcherCallback callback;
    std::vector<std::string> addedPaths;
    int pollIntervalMs = 500;
    bool running       = false;
    PollingCore polling;

    ~Impl() = default;
};

FileSystemWatcher::FileSystemWatcher() = default;

FileSystemWatcher::~FileSystemWatcher() = default;

FileSystemWatcher::FileSystemWatcher( FileSystemWatcher&& other ) noexcept
    : _p( std::move( other._p ) )
{
}

FileSystemWatcher&
FileSystemWatcher::operator=( FileSystemWatcher&& other ) noexcept
{
    if ( this != &other )
    {
        _p = std::move( other._p );
    }
    return *this;
}

bool FileSystemWatcher::start()
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    if ( _p->running )
    {
        return true;
    }
    _p->polling.callback         = _p->callback;
    _p->polling.addedPaths       = _p->addedPaths;
    _p->polling.pollIntervalMs   = _p->pollIntervalMs;
    _p->polling.running          = true;
    // 建立基线快照：之后只回调增量变化（不把已有文件误报为 Created）
    _p->polling.rebuildBaseline();
    _p->running = true;
    return true;
}

void FileSystemWatcher::stop()
{
    if ( !_p )
    {
        return;
    }
    _p->running             = false;
    _p->polling.running     = false;
    _p->polling.baselineReady = false;
    _p->addedPaths.clear();
    _p->polling.addedPaths.clear();
    _p->polling.snapshot.clear();
}

bool FileSystemWatcher::addPath( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    if ( !_p )
    {
        _p.reset( new Impl() );
    }

    std::string norm = path;
    PollingCore::normalizeSep( norm );

    PollEntry e;
    if ( !PollingCore::statPath( norm, e ) )
    {
        yyError( "FileSystemWatcher: 路径不存在: %s", path.c_str() );
        return false;
    }

    _p->addedPaths.push_back( norm );

    if ( _p->polling.baselineReady )
    {
        // 运行中追加路径：把当前状态并入基线，只报后续变化
        std::map<std::string, PollEntry> sub;
        PollingCore probe;
        probe.addedPaths.push_back( norm );
        probe.scanTree( norm, 0, sub );
        for ( const auto& kv : sub )
        {
            _p->polling.snapshot[ kv.first ] = kv.second;
        }
    }
    return true;
}

bool FileSystemWatcher::removePath( const std::string& path )
{
    if ( !_p )
    {
        return false;
    }
    std::string norm = path;
    PollingCore::normalizeSep( norm );

    auto it = std::find(
        _p->addedPaths.begin(), _p->addedPaths.end(), norm );
    if ( it == _p->addedPaths.end() )
    {
        return false;
    }
    _p->addedPaths.erase( it );

    auto pit = std::find( _p->polling.addedPaths.begin(),
                          _p->polling.addedPaths.end(),
                          norm );
    if ( pit != _p->polling.addedPaths.end() )
    {
        _p->polling.addedPaths.erase( pit );
    }
    // 清理该路径前缀下的全部快照条目
    const std::string prefix = norm + "/";
    for ( auto s = _p->polling.snapshot.begin();
          s != _p->polling.snapshot.end(); )
    {
        if ( s->first == norm
             || s->first.compare( 0, prefix.size(), prefix ) == 0 )
        {
            s = _p->polling.snapshot.erase( s );
        }
        else
        {
            ++s;
        }
    }
    return true;
}

int FileSystemWatcher::poll( int timeoutMs )
{
    if ( !_p || !_p->running )
    {
        return 0;
    }
    const int wait = _p->polling.pollIntervalMs > 0
                         ? _p->polling.pollIntervalMs
                         : ( timeoutMs > 0 ? timeoutMs : 500 );
    std::this_thread::sleep_for( std::chrono::milliseconds( wait ) );
    return _p->polling.rescan();
}

void FileSystemWatcher::run()
{
    while ( _p && _p->running )
    {
        poll( -1 );
    }
}

void FileSystemWatcher::setCallback( FsWatcherCallback cb )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->callback           = std::move( cb );
    _p->polling.callback   = _p->callback;
}

void FileSystemWatcher::setPollIntervalMs( int ms )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->pollIntervalMs         = ms;
    _p->polling.pollIntervalMs = ms;
}

FileSystemWatcher::operator bool() const
{
    return _p && _p->running;
}

#endif  // YY_HAS_INOTIFY

}  // namespace yy
