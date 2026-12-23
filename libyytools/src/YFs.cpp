/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统模块实现（POSIX/Windows 原生 API，不用 std::filesystem）
 * @file    fs.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks QNX libc++8 缺 std::filesystem 相关 typeinfo（QNX libc++8
 * 兼容限制）， 因此本实现完全基于 fopen/opendir/stat/rename/symlink 与
 *          CreateFile/FindFirstFile/MoveFileEx 等原生接口
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

// 大文件支持：32 位平台 stat/fseeko 需要 64 位 off_t（Windows 用 _stat64）
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif

#include "yy/YFs.h"

#include "yy/YDateTime.h"
#include "yy/YDebugLog.h"

#ifdef _WIN32
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <atomic>
#include <cerrno>
#include <cstring>
#include <ctime>

#ifdef _WIN32
// UCRT 的 _stat64 是全局命名空间的 struct tag（无同名 typedef）。在
// yy::fs 内部直接写 "struct _stat64" 会被当成新声明的不完整类型，
// 因此先在全局作用域取一个别名，命名空间内再引用它。
typedef struct _stat64 YyFsStat64;
#endif

namespace yy {

namespace {

constexpr size_t kCopyBufSize = 64 * 1024;  // copyFile 缓冲区大小

#ifdef _WIN32

using StatStruct = YyFsStat64;

// stat：跟随符号链接/junction
bool doStat( const std::string& path, StatStruct& st )
{
    return ::_stat64( path.c_str(), &st ) == 0;
}

// Windows 上模拟 lstat：识别 reparse point（符号链接/junction）
bool isReparsePoint( const std::string& path )
{
    DWORD attr = ::GetFileAttributesA( path.c_str() );
    if ( attr == INVALID_FILE_ATTRIBUTES )
    {
        return false;
    }
    return ( attr & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
}

// 清除只读属性，否则 DeleteFile/RemoveDirectory 会失败
void clearReadonly( const std::string& path )
{
    DWORD attr = ::GetFileAttributesA( path.c_str() );
    if ( attr != INVALID_FILE_ATTRIBUTES && ( attr & FILE_ATTRIBUTE_READONLY ) )
    {
        ::SetFileAttributesA( path.c_str(), attr & ~FILE_ATTRIBUTE_READONLY );
    }
}

#else

using StatStruct = struct stat;

// stat：跟随符号链接
bool doStat( const std::string& path, StatStruct& st )
{
    return ::stat( path.c_str(), &st ) == 0;
}

#endif  // _WIN32

bool isSep( char c )
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

#ifdef _WIN32

bool isAlphaDrive( char c )
{
    return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' );
}

// Windows 盘符前缀，如 "C:"
bool getDrive( const std::string& path, std::string& drive )
{
    if ( path.size() >= 2 && path[ 1 ] == ':' && isAlphaDrive( path[ 0 ] ) )
    {
        drive = path.substr( 0, 2 );
        return true;
    }
    return false;
}

// 进程内唯一后缀（pid + 时间 + 序列号），供 Windows 临时名循环重试使用
std::string uniqueSuffix()
{
    static std::atomic<uint32_t> seq { 0 };
    const uint32_t pid   = static_cast<uint32_t>( ::GetCurrentProcessId() );
    const uint32_t value = seq.fetch_add( 1, std::memory_order_relaxed )
                           ^ static_cast<uint32_t>( ::time( nullptr ) ) ^ pid;
    char buf[ 16 ]       = { 0 };
    snprintf( buf, sizeof( buf ), "%08x", value );
    return buf;
}

#endif  // _WIN32

// 目录拷贝（mv 跨设备回退用）：目标目录不存在则创建，符号链接按链接本身复制
bool copyDir( const std::string& src, const std::string& dst )
{
    if ( !mkdir( dst ) )
    {
        return false;
    }
    std::vector<YDir::DirEntry> entries;
    {
        YDir d;
        if ( !d.open( src ) )
        {
            return false;
        }
        for ( auto it = d.begin(); it != d.end(); ++it )
        {
            entries.push_back( *it );
        }
    }
    for ( const auto& e : entries )
    {
        const std::string s = pathJoin( src, e.name );
        const std::string t = pathJoin( dst, e.name );
#ifndef _WIN32
        // 符号链接按链接本身复制（重建链接）
        struct stat st {};
        if ( ::lstat( s.c_str(), &st ) == 0 && S_ISLNK( st.st_mode ) )
        {
            char target[ 4096 ] = { 0 };
            const ssize_t len =
                ::readlink( s.c_str(), target, sizeof( target ) - 1 );
            if ( len <= 0
                 || !symlink( std::string( target, TO_SIZE( len ) ), t ) )
            {
                return false;
            }
            continue;
        }
#endif
        if ( e.isDir )
        {
            if ( !copyDir( s, t ) )
            {
                return false;
            }
        }
        else if ( !copyFile( s, t ) )
        {
            return false;
        }
    }
    return true;
}

bool removeTreeImpl( const std::string& path )
{
#ifdef _WIN32
    DWORD attr = ::GetFileAttributesA( path.c_str() );
    if ( attr == INVALID_FILE_ATTRIBUTES )
    {
        return false;
    }
    if ( ( attr & FILE_ATTRIBUTE_DIRECTORY )
         && !( attr & FILE_ATTRIBUTE_REPARSE_POINT ) )
    {
        // 先收集子项再删除，避免边遍历边删除导致漏项
        std::vector<std::string> children;
        {
            YDir d;
            if ( !d.open( path ) )
            {
                return false;
            }
            for ( auto it = d.begin(); it != d.end(); ++it )
            {
                children.push_back( pathJoin( path, it->name ) );
            }
        }
        bool ok = true;
        for ( const auto& child : children )
        {
            ok = removeTreeImpl( child ) && ok;
        }
        clearReadonly( path );
        return ok && ::RemoveDirectoryA( path.c_str() ) != 0;
    }
    clearReadonly( path );
    return ::DeleteFileA( path.c_str() ) != 0;
#else
    struct stat st {};
    if ( ::lstat( path.c_str(), &st ) != 0 )
    {
        return false;
    }
    if ( S_ISDIR( st.st_mode ) )
    {
        // 先收集子项再删除，避免边遍历边删除导致漏项
        std::vector<std::string> children;
        {
            YDir d;
            if ( !d.open( path ) )
            {
                return false;
            }
            for ( auto it = d.begin(); it != d.end(); ++it )
            {
                children.push_back( pathJoin( path, it->name ) );
            }
        }
        bool ok = true;
        for ( const auto& child : children )
        {
            ok = removeTreeImpl( child ) && ok;
        }
        return ok && ::rmdir( path.c_str() ) == 0;
    }
    // 普通文件/符号链接/设备文件：unlink 均按链接本身处理
    return ::unlink( path.c_str() ) == 0;
#endif
}

}  // namespace

/************************************************************************
 * @brief   file 类实现
 * **********************************************************************
 * @remarks
 ************************************************************************/

/************************************************************************
 * @brief   YFile 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks FILE* / 路径 / 模式下沉至此，头文件只见 unique_ptr<_pdata>。
 *          析构在此关闭已打开的文件。
 ************************************************************************/
struct YFileData
{
    DELETE_COPY_MOVE( YFileData )

    YFileData() = default;

    ~YFileData() { close(); }

    void close()
    {
        if ( _f != nullptr )
        {
            std::fclose( _f );
            _f = nullptr;
        }
        _path.clear();
        _mode = 0;
    }

    FILE* _f { nullptr };
    std::string _path;
    char _mode { 0 };
};

/************************************************************************
 * @brief   YDir 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 目录路径下沉至此，头文件只见 unique_ptr<_pdata>。
 ************************************************************************/
struct YDirData
{
    DELETE_COPY_MOVE( YDirData )

    YDirData() = default;

    explicit YDirData( const std::string& path )
        : _path( path )
    {
    }

    std::string _path;
};

/************************************************************************
 * @brief   YTempDir 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 临时目录路径下沉至此，析构在此递归删除目录。
 ************************************************************************/
struct YTempDirData
{
    DELETE_COPY_MOVE( YTempDirData )

    YTempDirData() = default;

    explicit YTempDirData( const std::string& path )
        : _path( path )
    {
    }

    ~YTempDirData()
    {
        if ( !_path.empty() )
        {
            removeTree( _path );
        }
    }

    std::string _path;
};

/************************************************************************
 * @brief   YTempFile 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 临时文件路径下沉至此，析构在此删除文件。
 ************************************************************************/
struct YTempFileData
{
    DELETE_COPY_MOVE( YTempFileData )

    YTempFileData() = default;

    explicit YTempFileData( const std::string& path )
        : _path( path )
    {
    }

    ~YTempFileData()
    {
        if ( !_path.empty() )
        {
            removeFile( _path );
        }
    }

    std::string _path;
};

YFile::YFile()
    : DATA_NEW_UNIQUE( YFile )
{
}

YFile::YFile( const std::string& path, char mode )
    : DATA_NEW_UNIQUE( YFile )
{
    open( path, mode );
}

YFile::~YFile() = default;

YFile::YFile( YFile&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YFileData>();
}

YFile& YFile::operator=( YFile&& other ) noexcept
{
    if ( this != &other )
    {
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YFileData>();
    }
    return *this;
}

bool YFile::open( const std::string& path, char mode )
{
    _pdata->close();

    const char* fmode = nullptr;
    switch ( mode )
    {
        case 'r' :
            fmode = "rb";
            break;
        case 'w' :
            fmode = "wb";
            break;
        case 'a' :
            fmode = "ab";
            break;
        case 'm' :
            fmode = "rb+";
            break;
        case '+' :
            fmode = "wb+";
            break;
        default :
            return false;
    }

    _pdata->_f = std::fopen( path.c_str(), fmode );
    if ( _pdata->_f == nullptr )
    {
        return false;
    }
    _pdata->_path = path;
    _pdata->_mode = mode;
    return true;
}

size_t YFile::read( void* buf, size_t n )
{
    if ( _pdata->_f == nullptr || buf == nullptr || n == 0 )
    {
        return 0;
    }
    return std::fread( buf, 1, n, _pdata->_f );
}

std::string YFile::readAll()
{
    if ( _pdata->_f == nullptr )
    {
        return {};
    }
    std::string out;
    char buf[ kCopyBufSize ];
    size_t n = 0;
    while ( ( n = std::fread( buf, 1, sizeof( buf ), _pdata->_f ) ) > 0 )
    {
        out.append( buf, n );
    }
    if ( std::ferror( _pdata->_f ) != 0 )
    {
        return {};
    }
    return out;
}

size_t YFile::write( const void* buf, size_t n )
{
    if ( _pdata->_f == nullptr || ( buf == nullptr && n > 0 ) )
    {
        return 0;
    }
    if ( n == 0 )
    {
        return 0;
    }
    return std::fwrite( buf, 1, n, _pdata->_f );
}

size_t YFile::write( const std::string& s )
{
    return write( s.data(), s.size() );
}

bool YFile::seek( int64_t off, char whence )
{
    if ( _pdata->_f == nullptr )
    {
        return false;
    }
    int seek_whence = SEEK_SET;
    switch ( whence )
    {
        case 'b' :
            seek_whence = SEEK_SET;
            break;
        case 'c' :
            seek_whence = SEEK_CUR;
            break;
        case 'e' :
            seek_whence = SEEK_END;
            break;
        default :
            return false;
    }
#ifdef _WIN32
    return ::_fseeki64( _pdata->_f, off, seek_whence ) == 0;
#else
    return ::fseeko( _pdata->_f, static_cast<off_t>( off ), seek_whence ) == 0;
#endif
}

int64_t YFile::size()
{
    if ( _pdata->_f == nullptr )
    {
        return -1;
    }
#ifdef _WIN32
    const int64_t cur = ::_ftelli64( _pdata->_f );
    if ( cur < 0 || ::_fseeki64( _pdata->_f, 0, SEEK_END ) != 0 )
    {
        return -1;
    }
    const int64_t sz = ::_ftelli64( _pdata->_f );
    ::_fseeki64( _pdata->_f, cur, SEEK_SET );
#else
    const int64_t cur = static_cast<int64_t>( ::ftello( _pdata->_f ) );
    if ( cur < 0 || ::fseeko( _pdata->_f, 0, SEEK_END ) != 0 )
    {
        return -1;
    }
    const int64_t sz = static_cast<int64_t>( ::ftello( _pdata->_f ) );
    ::fseeko( _pdata->_f, static_cast<off_t>( cur ), SEEK_SET );
#endif
    return sz;
}

void YFile::close()
{
    _pdata->close();
}

int64_t YFile::position()
{
    if ( _pdata->_f == nullptr )
    {
        return -1;
    }
#ifdef _WIN32
    return static_cast<int64_t>( ::_ftelli64( _pdata->_f ) );
#else
    return static_cast<int64_t>( ::ftello( _pdata->_f ) );
#endif
}

bool YFile::flush()
{
    if ( _pdata->_f == nullptr )
    {
        return false;
    }
    return std::fflush( _pdata->_f ) == 0;
}

YFile::operator bool() const
{
    return _pdata->_f != nullptr;
}

const std::string& YFile::path() const
{
    return _pdata->_path;
}

/************************************************************************
 * @brief   dir 迭代器内部状态
 * **********************************************************************
 * @remarks
 ************************************************************************/

struct DirIterState
{
    std::string base;  // 目录路径
    YDir::DirEntry cur;
    bool valid { false };

#ifdef _WIN32
    HANDLE handle { INVALID_HANDLE_VALUE };
    WIN32_FIND_DATAA data {};

    ~DirIterState()
    {
        if ( handle != INVALID_HANDLE_VALUE )
        {
            ::FindClose( handle );
        }
    }

    // 过滤当前项：跳过 "." 与 ".."，成功则填充 cur
    bool filter_current()
    {
        while ( std::strcmp( data.cFileName, "." ) == 0
                || std::strcmp( data.cFileName, ".." ) == 0 )
        {
            if ( !::FindNextFileA( handle, &data ) )
            {
                return false;
            }
        }
        cur.name = data.cFileName;
        // reparse point（符号链接/junction）不计为目录，与 removeTree 语义一致
        cur.isDir =
            ( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0
            && ( data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ) == 0;
        return true;
    }

    bool start()
    {
        const std::string pattern = pathJoin( base, "*" );
        handle                    = ::FindFirstFileA( pattern.c_str(), &data );
        if ( handle == INVALID_HANDLE_VALUE )
        {
            return false;
        }
        return filter_current();
    }

    bool next()
    {
        if ( !::FindNextFileA( handle, &data ) )
        {
            return false;
        }
        return filter_current();
    }
#else
    DIR* d { nullptr };

    ~DirIterState()
    {
        if ( d != nullptr )
        {
            ::closedir( d );
        }
    }

    bool fillEntry( const std::string& name )
    {
        struct stat st {};
        // lstat：符号链接不按目录计
        if ( ::lstat( pathJoin( base, name ).c_str(), &st ) != 0 )
        {
            return false;
        }
        cur.name  = name;
        cur.isDir = S_ISDIR( st.st_mode );
        return true;
    }

    bool start()
    {
        d = ::opendir( base.c_str() );
        if ( d == nullptr )
        {
            return false;
        }
        return next();
    }

    bool next()
    {
        while ( true )
        {
            struct dirent* ent = ::readdir( d );
            if ( ent == nullptr )
            {
                return false;
            }
            if ( std::strcmp( ent->d_name, "." ) == 0
                 || std::strcmp( ent->d_name, ".." ) == 0 )
            {
                continue;
            }
            if ( !fillEntry( ent->d_name ) )
            {
                continue;  // lstat 失败的项（如竞态删除）直接跳过
            }
            return true;
        }
    }
#endif  // _WIN32
};

YDir::iterator::iterator( std::shared_ptr<DirIterState> st )
    : _st( std::move( st ) )
{
}

const YDir::DirEntry& YDir::iterator::operator*() const
{
    return _st->cur;
}

const YDir::DirEntry* YDir::iterator::operator->() const
{
    return &_st->cur;
}

YDir::iterator& YDir::iterator::operator++()
{
    if ( _st && !_st->next() )
    {
        _st = nullptr;  // 遍历结束，变成 end
    }
    return *this;
}

YDir::YDir()
    : DATA_NEW_UNIQUE( YDir )
{
}

YDir::YDir( const YDir& other )
    : DATA_INIT_UNIQUE( YDir, other._pdata->_path )
{
}

YDir& YDir::operator=( const YDir& other )
{
    if ( this != &other )
    {
        _pdata = std::make_unique<YDirData>( other._pdata->_path );
    }
    return *this;
}

YDir::YDir( YDir&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YDirData>();
}

YDir& YDir::operator=( YDir&& other ) noexcept
{
    if ( this != &other )
    {
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YDirData>();
    }
    return *this;
}

YDir::~YDir() = default;

bool YDir::open( const std::string& path )
{
    close();
    if ( !isDir( path ) )
    {
        return false;
    }
    _pdata->_path = path;
    return true;
}

void YDir::close()
{
    _pdata->_path.clear();
}

YDir::iterator YDir::begin() const
{
    if ( _pdata->_path.empty() )
    {
        return iterator();
    }
    auto st  = std::make_shared<DirIterState>();
    st->base = _pdata->_path;
    if ( !st->start() )
    {
        return iterator();
    }
    return iterator( st );
}

YDir::iterator YDir::end() const
{
    return iterator();
}

YDir::operator bool() const
{
    return !_pdata->_path.empty();
}

const std::string& YDir::path() const
{
    return _pdata->_path;
}

/************************************************************************
 * @brief   临时目录/临时文件类实现
 * **********************************************************************
 * @remarks RAII 生命周期逻辑在 YTempDirData / YTempFileData 析构中
 ************************************************************************/

YTempDir::YTempDir()
    : DATA_NEW_UNIQUE( YTempDir )
{
}

YTempDir::YTempDir( const std::string& parent, const std::string& prefix )
    : DATA_INIT_UNIQUE( YTempDir, tempDir( parent, prefix ) )
{
}

YTempDir::~YTempDir() = default;

bool YTempDir::ok() const
{
    return !_pdata->_path.empty();
}

const std::string& YTempDir::path() const
{
    return _pdata->_path;
}

YTempFile::YTempFile()
    : DATA_NEW_UNIQUE( YTempFile )
{
}

YTempFile::YTempFile( const std::string& dir, const std::string& prefix )
    : DATA_INIT_UNIQUE( YTempFile, tempFile( dir, prefix ) )
{
}

YTempFile::~YTempFile() = default;

bool YTempFile::ok() const
{
    return !_pdata->_path.empty();
}

const std::string& YTempFile::path() const
{
    return _pdata->_path;
}

/************************************************************************
 * @brief   文件信息函数
 * **********************************************************************
 * @remarks
 ************************************************************************/

bool exists( const std::string& path )
{
    StatStruct st {};
    return doStat( path, st );
}

bool isDir( const std::string& path )
{
    StatStruct st {};
    if ( !doStat( path, st ) )
    {
        return false;
    }
#ifdef _WIN32
    return ( st.st_mode & _S_IFMT ) == _S_IFDIR;
#else
    return S_ISDIR( st.st_mode );
#endif
}

bool isFile( const std::string& path )
{
    StatStruct st {};
    if ( !doStat( path, st ) )
    {
        return false;
    }
#ifdef _WIN32
    return ( st.st_mode & _S_IFMT ) == _S_IFREG;
#else
    return S_ISREG( st.st_mode );
#endif
}

int64_t fsize( const std::string& path )
{
    StatStruct st {};
    if ( !doStat( path, st ) )
    {
        return -1;
    }
    return static_cast<int64_t>( st.st_size );
}

int64_t mtime( const std::string& path )
{
    // 复用 datatime 模块既有实现，避免重复 stat 代码
    return YDateTime::getWriteReadTimeSecondCount( path.c_str() );
}

StatInfo getInfo( const std::string& path )
{
    StatInfo info;
    StatStruct st {};
    if ( !doStat( path, st ) )
    {
        return info;
    }
#ifdef _WIN32
    info.isDir  = ( st.st_mode & _S_IFMT ) == _S_IFDIR;
    info.isFile = ( st.st_mode & _S_IFMT ) == _S_IFREG;
#else
    info.isDir  = S_ISDIR( st.st_mode ) != 0;
    info.isFile = S_ISREG( st.st_mode ) != 0;
#endif
    info.exist     = true;
    info.size      = static_cast<uint64_t>( st.st_size );
    info.mtime_sec = static_cast<int64_t>( st.st_mtime );
#ifdef _WIN32
    // Windows 无 Unix 式执行位：只读属性 → 读位，可写属性 → 写位
    info.mode = 0;
    if ( ( st.st_mode & _S_IREAD ) != 0 )
    {
        info.mode |= 0400;
    }
    if ( ( st.st_mode & _S_IWRITE ) != 0 )
    {
        info.mode |= 0200;
    }
#else
    info.mode = static_cast<unsigned int>( st.st_mode & 0777 );
#endif
    return info;
}

/************************************************************************
 * @brief   权限位转可读字符串
 * @param   mode 权限位（POSIX 风格，取值 0777 范围内的位）
 * @return  形如 "rwxr-xr-x" 的 9 字符串
 * **********************************************************************
 * @remarks exist 为 false 时其余字段均保持默认值；数据来自 stat（跟随符号链接）
 ************************************************************************/
std::string modeToString( unsigned int mode )
{
    static const char* kRwx = "rwx";
    std::string out;
    out.reserve( 9 );
    for ( int shift = 6; shift >= 0; shift -= 3 )
    {
        const unsigned int bits = ( mode >> shift ) & 07u;
        out.push_back( ( bits & 04u ) ? kRwx[ 0 ] : '-' );
        out.push_back( ( bits & 02u ) ? kRwx[ 1 ] : '-' );
        out.push_back( ( bits & 01u ) ? kRwx[ 2 ] : '-' );
    }
    return out;
}

/************************************************************************
 * @brief   目录/文件操作
 * **********************************************************************
 * @remarks
 ************************************************************************/

bool mkdir( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    if ( isDir( path ) )
    {
        return true;
    }
#ifdef _WIN32
    if ( ::CreateDirectoryA( path.c_str(), nullptr ) != 0 )
    {
        return true;
    }
    return ::GetLastError() == ERROR_ALREADY_EXISTS && isDir( path );
#else
    if ( ::mkdir( path.c_str(), 0755 ) == 0 )
    {
        return true;
    }
    return errno == EEXIST && isDir( path );
#endif
}

bool makeDirs( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    if ( isDir( path ) )
    {
        return true;
    }
    // 逐级尝试创建前缀目录，已存在的级别忽略错误，最终以目标状态为准
    std::string cur;
    const size_t n = path.size();
    for ( size_t i = 0; i < n; ++i )
    {
        if ( isSep( path[ i ] ) )
        {
            if ( i > 0 )
            {
                cur = path.substr( 0, i );
#ifdef _WIN32
                // 跳过盘符前缀 "C:"
                if ( !( cur.size() == 2 && cur[ 1 ] == ':' ) )
                {
                    mkdir( cur );
                }
#else
                mkdir( cur );
#endif
            }
        }
    }
    mkdir( path );
    return isDir( path );
}

bool rmdir( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
#ifdef _WIN32
    return ::RemoveDirectoryA( path.c_str() ) != 0;
#else
    return ::rmdir( path.c_str() ) == 0;
#endif
}

bool removeFile( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
#ifdef _WIN32
    clearReadonly( path );
    return ::DeleteFileA( path.c_str() ) != 0;
#else
    // unlink 不跟随符号链接，删除链接本身
    return ::unlink( path.c_str() ) == 0;
#endif
}

bool removeTree( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    return removeTreeImpl( path );
}

bool copyFile( const std::string& src, const std::string& dst )
{
    if ( src.empty() || dst.empty() )
    {
        return false;
    }
    FILE* in = std::fopen( src.c_str(), "rb" );
    if ( in == nullptr )
    {
        return false;
    }
    FILE* out = std::fopen( dst.c_str(), "wb" );
    if ( out == nullptr )
    {
        std::fclose( in );
        return false;
    }

    char buf[ kCopyBufSize ];
    bool ok  = true;
    size_t n = 0;
    while ( ( n = std::fread( buf, 1, sizeof( buf ), in ) ) > 0 )
    {
        if ( std::fwrite( buf, 1, n, out ) != n )
        {
            ok = false;
            break;
        }
    }
    if ( ok && std::ferror( in ) != 0 )
    {
        ok = false;
    }

    std::fclose( in );
    if ( std::fclose( out ) != 0 )
    {
        ok = false;
    }
    if ( !ok )
    {
        removeFile( dst );  // 失败时清掉半成品
    }
    return ok;
}

bool mv( const std::string& from, const std::string& to )
{
    if ( from.empty() || to.empty() )
    {
        return false;
    }
#ifdef _WIN32
    if ( ::MoveFileExA( from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING )
         != 0 )
    {
        return true;
    }
#else
    if ( ::rename( from.c_str(), to.c_str() ) == 0 )
    {
        return true;
    }
    if ( errno != EXDEV )
    {
        // 仅跨设备（EXDEV）时回退复制+删除，其他错误直接失败
        return false;
    }
#endif
    // 跨设备回退：复制 + 删除
    StatStruct st {};
    if ( !doStat( from, st ) )
    {
        return false;
    }
#ifdef _WIN32
    if ( ( st.st_mode & _S_IFMT ) == _S_IFDIR )
#else
    if ( S_ISDIR( st.st_mode ) )
#endif
    {
        if ( copyDir( from, to ) )
        {
            return removeTree( from );
        }
        return false;
    }
    if ( copyFile( from, to ) )
    {
        return removeFile( from );
    }
    return false;
}

bool symlink( const std::string& target, const std::string& linkpath )
{
    if ( target.empty() || linkpath.empty() )
    {
        return false;
    }
#ifdef _WIN32
#ifndef SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
#define SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE 0x2
#endif
    const DWORD dir_flag = isDir( target ) ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0;
    DWORD flags = dir_flag | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
    if ( ::CreateSymbolicLinkA( linkpath.c_str(), target.c_str(), flags ) != 0 )
    {
        return true;
    }
    // 老 Windows 不识别 unprivileged 标志会报 ERROR_INVALID_PARAMETER，去掉重试
    if ( ::GetLastError() == ERROR_INVALID_PARAMETER )
    {
        return ::CreateSymbolicLinkA(
                   linkpath.c_str(), target.c_str(), dir_flag )
               != 0;
    }
    return false;
#else
    return ::symlink( target.c_str(), linkpath.c_str() ) == 0;
#endif
}

/************************************************************************
 * @brief   路径工具
 * **********************************************************************
 * @remarks
 ************************************************************************/

std::string norm( const std::string& path )
{
    if ( path.empty() )
    {
        return ".";
    }

    std::string p;
    std::string drive;  // Windows 盘符，如 "C:"
    bool absolute = false;
    bool unc      = false;  // Windows UNC 前缀 "//server/share"

#ifdef _WIN32
    p.reserve( path.size() );
    for ( char c : path )
    {
        p.push_back( c == '\\' ? '/' : c );
    }
    if ( p.size() >= 2 && p[ 0 ] == '/' && p[ 1 ] == '/' )
    {
        unc      = true;
        absolute = true;
        p        = p.substr( 2 );
    }
    else
    {
        if ( getDrive( p, drive ) )
        {
            p = p.substr( 2 );
        }
        if ( !p.empty() && p[ 0 ] == '/' )
        {
            absolute = true;
        }
    }
#else
    p        = path;
    absolute = ( !p.empty() && p[ 0 ] == '/' );
#endif

    // 切分组件（忽略空组件与 "."）
    std::vector<std::string> comps;
    size_t i = 0;
    while ( i < p.size() )
    {
        while ( i < p.size() && p[ i ] == '/' )
        {
            ++i;
        }
        size_t j = i;
        while ( j < p.size() && p[ j ] != '/' )
        {
            ++j;
        }
        if ( j > i )
        {
            comps.push_back( p.substr( i, j - i ) );
        }
        i = j;
    }

    // 折叠 ".."；UNC 前缀 //server/share 前两级不可被 ".." 越界弹出
    size_t fixed = 0;
    std::vector<std::string> out;
    if ( unc && comps.size() >= 2 )
    {
        out.push_back( comps[ 0 ] );
        out.push_back( comps[ 1 ] );
        fixed = 2;
        comps.erase( comps.begin(), comps.begin() + 2 );
    }
    for ( const auto& c : comps )
    {
        if ( c == "." )
        {
            continue;
        }
        if ( c == ".." )
        {
            if ( out.size() > fixed && out.back() != ".." )
            {
                out.pop_back();  // 普通组件被 ".." 抵消
            }
            else if ( out.size() > fixed || !absolute )
            {
                out.push_back( ".." );  // 相对路径无可抵消时保留 ".."
            }
            // absolute 且无可抵消（根目录之上）：忽略
            continue;
        }
        out.push_back( c );
    }

    std::string res;
    if ( unc )
    {
        res = "//";
    }
    else if ( !drive.empty() )
    {
        res = drive;
    }
    if ( absolute || unc )
    {
        res += "/";
    }
    for ( size_t k = 0; k < out.size(); ++k )
    {
        if ( k > 0 )
        {
            res += '/';
        }
        res += out[ k ];
    }
    if ( res.empty() )
    {
        res = ".";
    }
    return res;
}

std::string basename( const std::string& path )
{
#ifdef _WIN32
    std::string p;
    p.reserve( path.size() );
    for ( char c : path )
    {
        p.push_back( c == '\\' ? '/' : c );
    }
#else
    const std::string& p = path;
#endif
    const size_t end = p.find_last_not_of( '/' );
    if ( end == std::string::npos )
    {
        return p.empty() ? std::string() : std::string( "/" );
    }
    const std::string s = p.substr( 0, end + 1 );
    const size_t pos    = s.find_last_of( '/' );
    if ( pos == std::string::npos )
    {
#ifdef _WIN32
        std::string drive;
        if ( getDrive( s, drive ) )
        {
            return s.size() > 2 ? s.substr( 2 ) : s;
        }
#endif
        return s;
    }
    return s.substr( pos + 1 );
}

std::string dirname( const std::string& path )
{
#ifdef _WIN32
    std::string p;
    p.reserve( path.size() );
    for ( char c : path )
    {
        p.push_back( c == '\\' ? '/' : c );
    }
#else
    const std::string& p = path;
#endif
    const size_t end = p.find_last_not_of( '/' );
    if ( end == std::string::npos )
    {
        return p.empty() ? std::string( "." ) : std::string( "/" );
    }
    const std::string s = p.substr( 0, end + 1 );
    const size_t pos    = s.find_last_of( '/' );
    if ( pos == std::string::npos )
    {
#ifdef _WIN32
        std::string drive;
        if ( getDrive( s, drive ) && s.size() > 2 )
        {
            return drive;  // "C:foo" → "C:"
        }
#endif
        return ".";
    }
    if ( pos == 0 )
    {
        return "/";
    }
#ifdef _WIN32
    // "C:/x" → "C:/"（保留根目录的斜杠）
    if ( pos == 2 && s.size() > 2 && s[ 1 ] == ':' && isAlphaDrive( s[ 0 ] ) )
    {
        return s.substr( 0, 3 );
    }
#endif
    return s.substr( 0, pos );
}

std::string extname( const std::string& path )
{
    const std::string b = basename( path );
    const size_t pos    = b.find_last_of( '.' );
    if ( pos == std::string::npos || pos == 0 )
    {
        return std::string();
    }
    return b.substr( pos + 1 );
}

/************************************************************************
 * @brief   临时文件/临时目录
 * **********************************************************************
 * @remarks
 ************************************************************************/

#ifdef _WIN32

std::string tempFile( const std::string& dir, const std::string& prefix )
{
    for ( int i = 0; i < 100; ++i )
    {
        const std::string path = pathJoin( dir, prefix + uniqueSuffix() );
        HANDLE h               = ::CreateFileA( path.c_str(),
                                                GENERIC_WRITE,
                                                0,
                                                nullptr,
                                                CREATE_NEW,
                                                FILE_ATTRIBUTE_NORMAL,
                                                nullptr );
        if ( h != INVALID_HANDLE_VALUE )
        {
            ::CloseHandle( h );
            return path;
        }
        const DWORD err = ::GetLastError();
        if ( err != ERROR_FILE_EXISTS && err != ERROR_ACCESS_DENIED )
        {
            return std::string();
        }
    }
    return std::string();
}

std::string tempDir( const std::string& parent, const std::string& prefix )
{
    for ( int i = 0; i < 100; ++i )
    {
        const std::string path = pathJoin( parent, prefix + uniqueSuffix() );
        if ( ::CreateDirectoryA( path.c_str(), nullptr ) != 0 )
        {
            return path;
        }
        if ( ::GetLastError() != ERROR_ALREADY_EXISTS )
        {
            return std::string();
        }
    }
    return std::string();
}

#else

std::string tempFile( const std::string& dir, const std::string& prefix )
{
    // mkstemp 模板：最后 6 个字符必须为 "XXXXXX"，且就地修改模板
    const std::string tpl = pathJoin( dir, prefix + "XXXXXX" );
    std::vector<char> buf( tpl.begin(), tpl.end() );
    buf.push_back( '\0' );
    const int fd = ::mkstemp( buf.data() );
    if ( fd < 0 )
    {
        return std::string();
    }
    ::close( fd );  // 只需要唯一的文件名，句柄立即关闭
    return std::string( buf.data() );
}

std::string tempDir( const std::string& parent, const std::string& prefix )
{
    const std::string tpl = pathJoin( parent, prefix + "XXXXXX" );
    std::vector<char> buf( tpl.begin(), tpl.end() );
    buf.push_back( '\0' );
    if ( ::mkdtemp( buf.data() ) == nullptr )
    {
        return std::string();
    }
    return std::string( buf.data() );
}

#endif  // _WIN32

}  // namespace yy
