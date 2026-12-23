/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   内存映射文件模块实现（POSIX mmap / Windows MapViewOfFile）
 * @file    mapped_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/YMappedFile.h"

#include "yy/YDebugLog.h"

#if defined( _WIN32 )
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace yy {

namespace {

#if defined( _WIN32 )

/************************************************************************
 * @brief   ANSI 字符串转宽字符串
 * @param   ansi ANSI 字符串
 * @return  std::wstring 宽字符串，转换失败返回空串
 * **********************************************************************
 * @remarks 与工程内 ANSI 接口风格一致（CP_ACP）
 ************************************************************************/
std::wstring toWide( const std::string& ansi )
{
    if ( ansi.empty() )
    {
        return {};
    }
    const int n = ::MultiByteToWideChar(
        CP_ACP, 0, ansi.c_str(), static_cast<int>( ansi.size() ), nullptr, 0 );
    if ( n <= 0 )
    {
        return {};
    }
    std::wstring w( static_cast<size_t>( n ), L'\0' );
    ::MultiByteToWideChar(
        CP_ACP, 0, ansi.c_str(), static_cast<int>( ansi.size() ), &w[ 0 ], n );
    return w;
}

#endif  // _WIN32

}  // namespace

/************************************************************************
 * @brief   YMappedFile 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 映射首地址 / 长度 / 可写标志 / 文件句柄下沉至此，头文件只见
 *          unique_ptr<_pdata>。析构在此解除映射并关闭句柄。
 ************************************************************************/
struct YMappedFileData
{
    DELETE_COPY_MOVE( YMappedFileData )

    YMappedFileData() = default;

    ~YMappedFileData() { close(); }

    /************************************************************************
     * @brief   解除映射并关闭句柄
     * **********************************************************************
     * @remarks 可重复调用
     ************************************************************************/
    void close()
    {
#if defined( _WIN32 )
        if ( _data != nullptr )
        {
            ::FlushViewOfFile( _data, 0 );
            ::UnmapViewOfFile( _data );
            _data = nullptr;
        }
        if ( _mapping != nullptr )
        {
            ::CloseHandle( static_cast<HANDLE>( _mapping ) );
            _mapping = nullptr;
        }
        if ( _file != nullptr )
        {
            ::CloseHandle( static_cast<HANDLE>( _file ) );
            _file = nullptr;
        }
#else
        if ( _data != nullptr )
        {
            ::munmap( _data, _size );
            _data = nullptr;
        }
        if ( _fd >= 0 )
        {
            ::close( _fd );
            _fd = -1;
        }
#endif
        _size     = 0;
        _writable = false;
    }

    void* _data { nullptr };   // 映射首地址
    size_t _size { 0 };        // 映射长度
    bool _writable { false };  // 是否可写映射
#if defined( _WIN32 )
    void* _file { nullptr };     // CreateFileW 句柄
    void* _mapping { nullptr };  // CreateFileMappingW 句柄
#else
    int _fd { -1 };  // 文件描述符
#endif
};

YMappedFile::YMappedFile()
    : DATA_NEW_UNIQUE( YMappedFile )
{
}

YMappedFile::~YMappedFile() = default;

YMappedFile::YMappedFile( YMappedFile&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YMappedFileData>();
}

YMappedFile& YMappedFile::operator=( YMappedFile&& other ) noexcept
{
    if ( this == &other )
    {
        return *this;
    }
    _pdata       = std::move( other._pdata );
    other._pdata = std::make_unique<YMappedFileData>();
    return *this;
}

bool YMappedFile::open( const std::string& path )
{
    _pdata->close();
    if ( path.empty() )
    {
        yyError( "YMappedFile::open: 路径为空" );
        return false;
    }

#if defined( _WIN32 )
    const std::wstring wpath = toWide( path );
    if ( wpath.empty() )
    {
        yyError( "YMappedFile::open: 路径转换失败: %s", path.c_str() );
        return false;
    }
    HANDLE hFile = ::CreateFileW( wpath.c_str(),
                                  GENERIC_READ,
                                  FILE_SHARE_READ,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr );
    if ( hFile == INVALID_HANDLE_VALUE )
    {
        yyError( "YMappedFile::open: CreateFileW 失败: %s", path.c_str() );
        return false;
    }
    LARGE_INTEGER li;
    li.QuadPart = 0;
    if ( !::GetFileSizeEx( hFile, &li ) || li.QuadPart <= 0 )
    {
        yyError( "YMappedFile::open: 文件为空或取大小失败: %s", path.c_str() );
        ::CloseHandle( hFile );
        return false;
    }
    HANDLE hMap =
        ::CreateFileMappingW( hFile, nullptr, PAGE_READONLY, 0, 0, nullptr );
    if ( hMap == nullptr )
    {
        yyError( "YMappedFile::open: CreateFileMappingW 失败: %s",
                 path.c_str() );
        ::CloseHandle( hFile );
        return false;
    }
    void* view = ::MapViewOfFile( hMap, FILE_MAP_READ, 0, 0, 0 );
    if ( view == nullptr )
    {
        yyError( "YMappedFile::open: MapViewOfFile 失败: %s", path.c_str() );
        ::CloseHandle( hMap );
        ::CloseHandle( hFile );
        return false;
    }
    _pdata->_file     = hFile;
    _pdata->_mapping  = hMap;
    _pdata->_data     = view;
    _pdata->_size     = static_cast<size_t>( li.QuadPart );
    _pdata->_writable = false;
    return true;
#else
    const int fd = ::open( path.c_str(), O_RDONLY );
    if ( fd < 0 )
    {
        yyError( "YMappedFile::open: open 失败: %s", path.c_str() );
        return false;
    }
    struct stat st;
    if ( ::fstat( fd, &st ) != 0 || st.st_size <= 0 )
    {
        yyError( "YMappedFile::open: fstat 失败或文件为空: %s", path.c_str() );
        ::close( fd );
        return false;
    }
    void* view = ::mmap( nullptr,
                         static_cast<size_t>( st.st_size ),
                         PROT_READ,
                         MAP_SHARED,
                         fd,
                         0 );
    if ( view == MAP_FAILED )
    {
        yyError( "YMappedFile::open: mmap 失败: %s", path.c_str() );
        ::close( fd );
        return false;
    }
    _pdata->_fd       = fd;
    _pdata->_data     = view;
    _pdata->_size     = static_cast<size_t>( st.st_size );
    _pdata->_writable = false;
    return true;
#endif
}

bool YMappedFile::open( const std::string& path, size_t size, bool writable )
{
    _pdata->close();
    if ( path.empty() )
    {
        yyError( "YMappedFile::open: 路径为空" );
        return false;
    }
    if ( size == 0 )
    {
        yyError( "YMappedFile::open: 映射长度为 0" );
        return false;
    }

#if defined( _WIN32 )
    const std::wstring wpath = toWide( path );
    if ( wpath.empty() )
    {
        yyError( "YMappedFile::open: 路径转换失败: %s", path.c_str() );
        return false;
    }
    DWORD access = writable ? ( GENERIC_READ | GENERIC_WRITE ) : GENERIC_READ;
    DWORD create = writable ? OPEN_ALWAYS : OPEN_EXISTING;
    HANDLE hFile = ::CreateFileW( wpath.c_str(),
                                  access,
                                  FILE_SHARE_READ,
                                  nullptr,
                                  create,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr );
    if ( hFile == INVALID_HANDLE_VALUE )
    {
        yyError( "YMappedFile::open: CreateFileW 失败: %s", path.c_str() );
        return false;
    }
    if ( writable )
    {
        // 把文件扩展到 size 长度
        LARGE_INTEGER li;
        li.QuadPart = static_cast<LONGLONG>( size );
        if ( !::SetFilePointerEx( hFile, li, nullptr, FILE_BEGIN )
             || !::SetEndOfFile( hFile ) )
        {
            yyError( "YMappedFile::open: 扩展文件失败: %s", path.c_str() );
            ::CloseHandle( hFile );
            return false;
        }
    }
    else
    {
        // 只读映射要求文件长度不小于 size
        LARGE_INTEGER li;
        li.QuadPart = 0;
        if ( !::GetFileSizeEx( hFile, &li )
             || static_cast<uint64_t>( li.QuadPart ) < size )
        {
            yyError( "YMappedFile::open: 文件长度不足: %s", path.c_str() );
            ::CloseHandle( hFile );
            return false;
        }
    }
    HANDLE hMap =
        ::CreateFileMappingW( hFile,
                              nullptr,
                              writable ? PAGE_READWRITE : PAGE_READONLY,
                              0,
                              0,
                              nullptr );
    if ( hMap == nullptr )
    {
        yyError( "YMappedFile::open: CreateFileMappingW 失败: %s",
                 path.c_str() );
        ::CloseHandle( hFile );
        return false;
    }
    void* view = ::MapViewOfFile(
        hMap,
        writable ? ( FILE_MAP_WRITE | FILE_MAP_READ ) : FILE_MAP_READ,
        0,
        0,
        size );
    if ( view == nullptr )
    {
        yyError( "YMappedFile::open: MapViewOfFile 失败: %s", path.c_str() );
        ::CloseHandle( hMap );
        ::CloseHandle( hFile );
        return false;
    }
    _pdata->_file     = hFile;
    _pdata->_mapping  = hMap;
    _pdata->_data     = view;
    _pdata->_size     = size;
    _pdata->_writable = writable;
    return true;
#else
    const int flags = writable ? ( O_RDWR | O_CREAT ) : O_RDONLY;
    const int fd    = ::open( path.c_str(), flags, 0644 );
    if ( fd < 0 )
    {
        yyError( "YMappedFile::open: open 失败: %s", path.c_str() );
        return false;
    }
    if ( writable )
    {
        // 写映射必须先扩展文件到 size 长度
        if ( ::ftruncate( fd, static_cast<off_t>( size ) ) != 0 )
        {
            yyError( "YMappedFile::open: ftruncate 失败: %s", path.c_str() );
            ::close( fd );
            return false;
        }
    }
    else
    {
        struct stat st;
        if ( ::fstat( fd, &st ) != 0
             || static_cast<size_t>( st.st_size ) < size )
        {
            yyError( "YMappedFile::open: 文件长度不足: %s", path.c_str() );
            ::close( fd );
            return false;
        }
    }
    const int prot = writable ? ( PROT_READ | PROT_WRITE ) : PROT_READ;
    void* view     = ::mmap( nullptr, size, prot, MAP_SHARED, fd, 0 );
    if ( view == MAP_FAILED )
    {
        yyError( "YMappedFile::open: mmap 失败: %s", path.c_str() );
        ::close( fd );
        return false;
    }
    _pdata->_fd       = fd;
    _pdata->_data     = view;
    _pdata->_size     = size;
    _pdata->_writable = writable;
    return true;
#endif
}

void* YMappedFile::data() const
{
    return _pdata->_data;
}

size_t YMappedFile::size() const
{
    return _pdata->_size;
}

YMappedFile::operator bool() const
{
    return _pdata->_data != nullptr;
}

void YMappedFile::close()
{
    _pdata->close();
}

bool YMappedFile::flush()
{
    if ( _pdata->_data == nullptr )
    {
        yyError( "YMappedFile::flush: 未映射" );
        return false;
    }
    if ( !_pdata->_writable )
    {
        yyError( "YMappedFile::flush: 只读映射无需刷回" );
        return false;
    }
#if defined( _WIN32 )
    if ( !::FlushViewOfFile( _pdata->_data, _pdata->_size ) )
    {
        yyError( "YMappedFile::flush: FlushViewOfFile 失败" );
        return false;
    }
    return true;
#else
    if ( ::msync( _pdata->_data, _pdata->_size, MS_SYNC ) != 0 )
    {
        yyError( "YMappedFile::flush: msync 失败" );
        return false;
    }
    return true;
#endif
}

}  // namespace yy
