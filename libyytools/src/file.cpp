/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   面向对象的文件访问实现：类 QFile / QFileInfo 风格
 * @file    file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 底层复用 yy::fs（fs.h）：文件句柄用 fs::file，路径信息用 fs::getInfo
 * 与 fs 的路径工具函数，本文件不重复实现 fopen/stat。
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/file.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

#include "yy/os.h"

#if defined( _WIN32 )
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace yy {

namespace {

/************************************************************************
 * @brief   判断路径是否为绝对路径
 * @param   path 路径
 * @return  bool 是绝对路径返回 true
 ************************************************************************/
bool isAbsolutePath( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
#if defined( _WIN32 )
    // "C:/xxx" 或 "\\server\share"
    if ( path[ 0 ] == '/' || path[ 0 ] == '\\' )
    {
        return true;
    }
    if ( path.size() >= 3 && path[ 1 ] == ':'
         && ( path[ 2 ] == '/' || path[ 2 ] == '\\' ) )
    {
        return true;
    }
    return false;
#else
    return path[ 0 ] == '/';
#endif
}

/************************************************************************
 * @brief   取扩展名之前的部分（去掉最后一个后缀）
 * @param   name 文件名
 * @return  std::string 去掉最后一个后缀后的名字
 ************************************************************************/
std::string stripLastSuffix( const std::string& name )
{
    const size_t dot = name.find_last_of( '.' );
    // 点在开头（".gitignore"）或没有点 → 原样返回
    if ( dot == std::string::npos || dot == 0 )
    {
        return name;
    }
    return name.substr( 0, dot );
}

/************************************************************************
 * @brief   取完整后缀（第一个点之后的全部内容）
 * @param   name 文件名
 * @return  std::string 后缀（不含点）；无后缀返回空串
 * @remarks
 * "archive.tar.gz" → "tar.gz"（Qt 的 completeSuffix 语义）
 ************************************************************************/
std::string fullSuffix( const std::string& name )
{
    const size_t dot = name.find( '.' );
    if ( dot == std::string::npos || dot == 0 )
    {
        return {};
    }
    return name.substr( dot + 1 );
}

}  // namespace

// ===========================================================================
// File
// ===========================================================================

File::File( const std::string& path, FileMode mode )
    : _path( path )
{
    open( mode );
}

File::~File()
{
    close();
}

File::File( File&& other ) noexcept
    : _file( std::move( other._file ) )
    , _path( std::move( other._path ) )
    , _errorString( std::move( other._errorString ) )
{
}

File& File::operator=( File&& other ) noexcept
{
    if ( this != &other )
    {
        close();
        _file        = std::move( other._file );
        _path        = std::move( other._path );
        _errorString = std::move( other._errorString );
    }
    return *this;
}

char File::toFsMode( FileMode mode )
{
    const bool append   = hasFlag( mode, FileMode::Append );
    const bool truncate = hasFlag( mode, FileMode::Truncate );
    const bool write    = hasFlag( mode, FileMode::WriteOnly )
                          || hasFlag( mode, FileMode::ReadWrite );

    if ( !write )
    {
        // 只读
        return 'r';
    }
    if ( append )
    {
        // 追加（底层 "ab"：只写追加）
        return 'a';
    }
    if ( truncate )
    {
        // 截断写（"wb" 或 "wb+"）
        return hasFlag( mode, FileMode::ReadWrite ) ? '+' : 'w';
    }
    // 读写保留内容（"rb+"）
    return 'm';
}

bool File::open( FileMode mode )
{
    if ( _path.empty() )
    {
        setError( "file: empty path" );
        return false;
    }
    const char fsMode = toFsMode( mode );
    if ( !_file.open( _path, fsMode ) )
    {
        setError( std::string( "file: cannot open '" ) + _path
                  + "': " + std::strerror( errno ) );
        return false;
    }
    _errorString.clear();
    return true;
}

bool File::open( const std::string& path, FileMode mode )
{
    close();
    _path = path;
    return open( mode );
}

void File::close()
{
    _file.close();
}

bool File::isOpen() const
{
    return static_cast<bool>( _file );
}

bool File::seek( int64_t offset )
{
    if ( !_file.seek( offset, 'b' ) )
    {
        setError( "file: seek failed" );
        return false;
    }
    return true;
}

int64_t File::pos() const
{
    if ( !isOpen() )
    {
        return -1;
    }
    return _file.position();
}

int64_t File::size() const
{
    if ( !isOpen() )
    {
        return -1;
    }
    return _file.size();
}

size_t File::read( void* data, size_t maxSize )
{
    if ( !isOpen() )
    {
        setError( "file: not opened" );
        return 0;
    }
    return _file.read( data, maxSize );
}

std::string File::readAll()
{
    if ( !isOpen() )
    {
        setError( "file: not opened" );
        return {};
    }
    return _file.readAll();
}

std::string File::readLine()
{
    if ( !isOpen() )
    {
        setError( "file: not opened" );
        return {};
    }
    std::string line;
    char ch = '\0';
    while ( _file.read( &ch, 1 ) == 1 )
    {
        if ( ch == '\n' )
        {
            // 去掉 Windows 的 "\r"
            if ( !line.empty() && line.back() == '\r' )
            {
                line.pop_back();
            }
            return line;
        }
        line.push_back( ch );
    }
    // 文件尾：最后一行没有换行符
    return line;
}

bool File::write( const void* data, size_t size )
{
    if ( !isOpen() )
    {
        setError( "file: not opened" );
        return false;
    }
    const size_t n = _file.write( data, size );
    if ( n != size )
    {
        setError( "file: write failed" );
        return false;
    }
    return true;
}

bool File::write( const std::string& text )
{
    return write( text.data(), text.size() );
}

bool File::writeLine( const std::string& text )
{
    if ( !write( text ) )
    {
        return false;
    }
    return write( "\n", 1 );
}

bool File::flush()
{
    if ( !isOpen() )
    {
        return false;
    }
    if ( !_file.flush() )
    {
        setError( "file: flush failed" );
        return false;
    }
    return true;
}

bool File::atEnd() const
{
    if ( !isOpen() )
    {
        return true;
    }
    const int64_t total = size();
    const int64_t cur   = pos();
    if ( total < 0 || cur < 0 )
    {
        return true;
    }
    return cur >= total;
}

const std::string& File::fileName() const
{
    return _path;
}

const std::string& File::errorString() const
{
    return _errorString;
}

bool File::exists( const std::string& path )
{
    return fs::exists( path );
}

void File::setError( const std::string& msg )
{
    _errorString = msg;
}

// ===========================================================================
// FileInfo
// ===========================================================================

FileInfo::FileInfo( const std::string& path )
    : _path( path )
{
}

void FileInfo::setFile( const std::string& path )
{
    _path = path;
}

const std::string& FileInfo::filePath() const
{
    return _path;
}

bool FileInfo::exists() const
{
    return fs::exists( _path );
}

bool FileInfo::isDir() const
{
    return fs::isDir( _path );
}

bool FileInfo::isFile() const
{
    return fs::isFile( _path );
}

bool FileInfo::isSymLink() const
{
    if ( _path.empty() )
    {
        return false;
    }
#if defined( _WIN32 )
    const DWORD attr = GetFileAttributesA( _path.c_str() );
    if ( attr == INVALID_FILE_ATTRIBUTES )
    {
        return false;
    }
    return ( attr & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
#else
    struct stat st;
    if ( ::lstat( _path.c_str(), &st ) != 0 )
    {
        return false;
    }
    return S_ISLNK( st.st_mode ) != 0;
#endif
}

int64_t FileInfo::size() const
{
    const fs::StatInfo info = fs::getInfo( _path );
    if ( !info.exist )
    {
        return -1;
    }
    return static_cast<int64_t>( info.size );
}

int64_t FileInfo::lastModified() const
{
    const fs::StatInfo info = fs::getInfo( _path );
    if ( !info.exist )
    {
        return -1;
    }
    return info.mtime_sec;
}

bool FileInfo::isReadable() const
{
    const fs::StatInfo info = fs::getInfo( _path );
    if ( !info.exist )
    {
        return false;
    }
    return ( info.mode & 0400 ) != 0;
}

bool FileInfo::isWritable() const
{
    const fs::StatInfo info = fs::getInfo( _path );
    if ( !info.exist )
    {
        return false;
    }
    return ( info.mode & 0200 ) != 0;
}

bool FileInfo::isExecutable() const
{
    const fs::StatInfo info = fs::getInfo( _path );
    if ( !info.exist )
    {
        return false;
    }
    return ( info.mode & 0100 ) != 0;
}

std::string FileInfo::absolutePath() const
{
    if ( _path.empty() )
    {
        return {};
    }
    const std::string dir = fs::dirname( _path );
    if ( isAbsolutePath( dir ) )
    {
        return fs::norm( dir );
    }
    const std::string cwd = os::cwd();
    if ( cwd.empty() )
    {
        return fs::norm( dir );
    }
    return fs::norm( fs::pathJoin( cwd, dir ) );
}

std::string FileInfo::canonicalPath() const
{
    if ( _path.empty() )
    {
        return {};
    }
#if defined( _WIN32 )
    // Windows 无 realpath 等价物：GetFullPathNameA 只做绝对化，
    // **不解析符号链接 / junction**，与 POSIX 分支语义略有差异。
    char buf[ 4096 ] = { 0 };
    const DWORD n =
        GetFullPathNameA( _path.c_str(), sizeof( buf ), buf, nullptr );
    if ( n == 0 || n >= sizeof( buf ) )
    {
        return {};
    }
    return fs::norm( std::string( buf, n ) );
#else
    char buf[ 4096 ] = { 0 };
    if ( ::realpath( _path.c_str(), buf ) == nullptr )
    {
        return {};
    }
    return fs::norm( std::string( buf ) );
#endif
}

std::string FileInfo::absoluteFilePath() const
{
    if ( _path.empty() )
    {
        return {};
    }
    const std::string name = fs::basename( _path );
    const std::string dir  = absolutePath();
    if ( dir.empty() )
    {
        return name;
    }
    return fs::pathJoin( dir, name );
}

std::string FileInfo::fileName() const
{
    return fs::basename( _path );
}

std::string FileInfo::baseName() const
{
    // Qt 语义：去掉全部后缀 —— "archive.tar.gz" → "archive"
    const std::string name = fileName();
    const size_t dot       = name.find( '.' );
    if ( dot == std::string::npos || dot == 0 )
    {
        return name;
    }
    return name.substr( 0, dot );
}

std::string FileInfo::completeBaseName() const
{
    // Qt 语义：只去掉最后一个后缀 —— "archive.tar.gz" → "archive.tar"
    return stripLastSuffix( fileName() );
}

std::string FileInfo::suffix() const
{
    return fs::extname( _path );
}

std::string FileInfo::completeSuffix() const
{
    return fullSuffix( fileName() );
}

}  // namespace yy
