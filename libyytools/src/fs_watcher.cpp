/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统监听实现（Linux / Android 用 inotify）
 * @file    fs_watcher.cpp
 * @author  yongliang.wang (yououanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - inotify 对每个被监听目录需要单独 add_watch，故目录会递归为其子目录
 *   逐个注册；
 * - 事件在 poll() / run() 中同步解析并回调；
 * - QNX 无 inotify，本文件的相关代码被条件编译排除，start() 返回 false。
 ************************************************************************/
#include "yy/fs_watcher.h"

#include <algorithm>
#include <cstring>
#include <map>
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

namespace yy {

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

FileSystemWatcher::operator bool() const
{
    return _p && _p->running;
}

#else  // 无 inotify 的平台（QNX / Windows）

struct FileSystemWatcher::Impl
{
    FsWatcherCallback callback;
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
    yyError( "FileSystemWatcher: 当前平台不支持文件监听（无 inotify）" );
    return false;
}

void FileSystemWatcher::stop()
{
}

bool FileSystemWatcher::addPath( const std::string& path )
{
    yyError( "FileSystemWatcher: 当前平台不支持文件监听（无 inotify）" );
    return false;
}

bool FileSystemWatcher::removePath( const std::string& path )
{
    return false;
}

int FileSystemWatcher::poll( int timeoutMs )
{
    return 0;
}

void FileSystemWatcher::run()
{
}

void FileSystemWatcher::setCallback( FsWatcherCallback cb )
{
    if ( !_p )
    {
        _p.reset( new Impl() );
    }
    _p->callback = std::move( cb );
}

FileSystemWatcher::operator bool() const
{
    return false;
}

#endif  // YY_HAS_INOTIFY

}  // namespace yy
