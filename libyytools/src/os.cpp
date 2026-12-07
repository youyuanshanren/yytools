/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   操作系统模块实现（POSIX/Windows 原生 API）
 * @file    os.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/os.h"

#include "yy/fs.h"
#include "yy/string.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#include <pwd.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#endif

#include <cerrno>
#include <cstring>
#include <fstream>
#include <vector>

namespace yy {
namespace os {

namespace {

constexpr size_t kPathBufSize = 4096;  // 路径缓冲区初始大小

#if defined( __QNX__ ) || defined( __QNXNTO__ )
std::string trimCopy( const std::string& s )
{
    size_t b = s.find_first_not_of( " \t\r\n" );
    if ( b == std::string::npos )
    {
        return {};
    }
    size_t e = s.find_last_not_of( " \t\r\n" );
    return s.substr( b, e - b + 1 );
}
#endif

}  // namespace

std::string envGet( const std::string& name )
{
    if ( name.empty() )
    {
        return {};
    }
#ifdef _WIN32
    char buf[ 1024 ] = { 0 };
    const DWORD n =
        ::GetEnvironmentVariableA( name.c_str(), buf, sizeof( buf ) );
    if ( n == 0 || n >= sizeof( buf ) )
    {
        return {};
    }
    return buf;
#else
    const char* v = ::getenv( name.c_str() );
    return v != nullptr ? std::string( v ) : std::string();
#endif
}

bool envSet( const std::string& name, const std::string& value )
{
    if ( name.empty() )
    {
        return false;
    }
#ifdef _WIN32
    return ::SetEnvironmentVariableA( name.c_str(), value.c_str() ) != 0;
#else
    return ::setenv( name.c_str(), value.c_str(), 1 ) == 0;
#endif
}

bool envDel( const std::string& name )
{
    if ( name.empty() )
    {
        return false;
    }
#ifdef _WIN32
    return ::SetEnvironmentVariableA( name.c_str(), nullptr ) != 0;
#else
    return ::unsetenv( name.c_str() ) == 0;
#endif
}

std::string homedir()
{
#ifdef _WIN32
    return envGet( "USERPROFILE" );
#else
    const char* home = ::getenv( "HOME" );
    if ( home != nullptr && home[ 0 ] != '\0' )
    {
        return home;
    }
    // $HOME 缺失时回退 passwd 数据库
    struct passwd* pw = ::getpwuid( ::getuid() );
    if ( pw != nullptr && pw->pw_dir != nullptr )
    {
        return pw->pw_dir;
    }
    return {};
#endif
}

std::string cwd()
{
#ifdef _WIN32
    std::vector<char> buf( kPathBufSize, '\0' );
    while ( true )
    {
        const DWORD n = ::GetCurrentDirectoryA(
            static_cast<DWORD>( buf.size() ), buf.data() );
        if ( n == 0 )
        {
            return {};
        }
        if ( n < buf.size() )
        {
            return std::string( buf.data(), n );
        }
        buf.resize( buf.size() * 2, '\0' );
    }
#else
    std::vector<char> buf( kPathBufSize, '\0' );
    while ( ::getcwd( buf.data(), buf.size() ) == nullptr )
    {
        if ( errno != ERANGE )
        {
            return {};
        }
        buf.resize( buf.size() * 2, '\0' );
    }
    return buf.data();
#endif
}

std::string exepath()
{
#ifdef _WIN32
    std::vector<char> buf( kPathBufSize, '\0' );
    while ( true )
    {
        const DWORD n = ::GetModuleFileNameA(
            nullptr, buf.data(), static_cast<DWORD>( buf.size() ) );
        if ( n == 0 )
        {
            return {};
        }
        if ( n < buf.size() )
        {
            return std::string( buf.data(), n );
        }
        buf.resize( buf.size() * 2, '\0' );
    }
#elif defined( __QNX__ ) || defined( __QNXNTO__ )
    // QNX 无 /proc/self/exe 链接，改读 /proc/self/exefile 文本内容
    std::ifstream f( "/proc/self/exefile" );
    if ( !f.good() )
    {
        return {};
    }
    std::string line;
    std::getline( f, line );
    return trimCopy( line );
#else
    // Linux / Android：/proc/self/exe 是指向可执行文件的符号链接
    std::vector<char> buf( kPathBufSize, '\0' );
    const ssize_t n =
        ::readlink( "/proc/self/exe", buf.data(), buf.size() - 1 );
    if ( n <= 0 )
    {
        return {};
    }
    return std::string( buf.data(), static_cast<size_t>( n ) );
#endif
}

std::string exedir()
{
    const std::string path = exepath();
    if ( path.empty() )
    {
        return {};
    }
    return fs::dirname( path );
}

std::string exename()
{
    // 复用 string 模块既有实现，避免重复实现
    return yy::getSelfProcessName();
}

int64_t pid()
{
#ifdef _WIN32
    return static_cast<int64_t>( ::GetCurrentProcessId() );
#else
    return static_cast<int64_t>( ::getpid() );
#endif
}

int cpunum()
{
#ifdef _WIN32
    SYSTEM_INFO si;
    ::GetNativeSystemInfo( &si );
    return static_cast<int>( si.dwNumberOfProcessors );
#else
#if defined( _SC_NPROCESSORS_ONLN )
    const long n = ::sysconf( _SC_NPROCESSORS_ONLN );
    return n > 0 ? static_cast<int>( n ) : -1;
#else
    return -1;
#endif
#endif
}

int64_t pagesize()
{
#ifdef _WIN32
    SYSTEM_INFO si;
    ::GetNativeSystemInfo( &si );
    return static_cast<int64_t>( si.dwPageSize );
#else
#if defined( _SC_PAGESIZE )
    const long n = ::sysconf( _SC_PAGESIZE );
#elif defined( _SC_PAGE_SIZE )
    const long n = ::sysconf( _SC_PAGE_SIZE );
#else
    const long n = 4096;  // 极少见平台的兜底值
#endif
    return n > 0 ? static_cast<int64_t>( n ) : -1;
#endif
}

void sleepMs( int64_t ms )
{
    if ( ms <= 0 )
    {
        return;
    }
#ifdef _WIN32
    ::Sleep( static_cast<DWORD>( ms ) );
#else
    struct timespec req;
    req.tv_sec  = static_cast<time_t>( ms / 1000 );
    req.tv_nsec = static_cast<long>( ( ms % 1000 ) * 1000000L );
    while ( ::nanosleep( &req, &req ) == -1 && errno == EINTR )
    {
        // 被信号打断：继续休眠剩余时间（req 由内核更新）
    }
#endif
}

}  // namespace os
}  // namespace yy
