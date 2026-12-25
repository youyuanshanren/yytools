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

#include "yy/YOs.h"

#include "yy/YFs.h"
#include "yy/YString.h"

#ifdef _WIN32
// MinGW 的 tlhelp32.h 依赖 windows.h 先行定义 HANDLE/DWORD 等基础类型，
// 必须先包含 windows.h（MSVC 的 SDK 头自带依赖链无此要求）。
#include <tlhelp32.h>
#include <windows.h>
#else
#include <cstdlib>
#include <dirent.h>
#include <pwd.h>
#include <signal.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#endif

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace yy {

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

std::string YOs::envGet( const std::string& name )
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

bool YOs::envFind( const std::string& name, std::string* value )
{
    if ( name.empty() )
    {
        return false;
    }
#ifdef _WIN32
    DWORD size = 1024;
    for ( int retry = 0; retry < 8; ++retry )
    {
        std::vector<char> buf( size, '\0' );
        ::SetLastError( ERROR_SUCCESS );
        const DWORD n =
            ::GetEnvironmentVariableA( name.c_str(), buf.data(), size );
        if ( n == 0 )
        {
            if ( ::GetLastError() == ERROR_ENVVAR_NOT_FOUND )
            {
                return false;
            }
            if ( value != nullptr )
            {
                value->clear();
            }
            return true;
        }
        if ( n < size )
        {
            if ( value != nullptr )
            {
                *value = std::string( buf.data(), n );
            }
            return true;
        }
        size = n + 1;
    }
    return false;
#else
    const char* v = ::getenv( name.c_str() );
    if ( v == nullptr )
    {
        return false;
    }
    if ( value != nullptr )
    {
        *value = v;
    }
    return true;
#endif
}

bool YOs::envSet( const std::string& name, const std::string& value )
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

bool YOs::envDel( const std::string& name )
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

std::string YOs::homedir()
{
#ifdef _WIN32
    return YOs::envGet( "USERPROFILE" );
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

std::string YOs::cwd()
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

std::string YOs::exepath()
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

std::string YOs::exedir()
{
    const std::string path = exepath();
    if ( path.empty() )
    {
        return {};
    }
    return yy::dirname( path );
}

std::string YOs::exename()
{
    // 复用 string 模块既有实现，避免重复实现
    return YString::getSelfProcessName();
}

int64_t YOs::pid()
{
#ifdef _WIN32
    return static_cast<int64_t>( ::GetCurrentProcessId() );
#else
    return static_cast<int64_t>( ::getpid() );
#endif
}

int YOs::cpunum()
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

int64_t YOs::pagesize()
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

void YOs::sleepMs( int64_t ms )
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

namespace {

/************************************************************************
 * @brief   读取整个文本文件（面向 /proc 下的小文件）
 * @param   path 文件路径
 * @param   out 输出内容
 * @return  true 读取成功；false 打开失败
 ************************************************************************/
bool readWholeFile( const std::string& path, std::string& out )
{
    out.clear();
    std::ifstream f( path.c_str(), std::ios::in | std::ios::binary );
    if ( !f.good() )
    {
        return false;
    }
    char buf[ 4096 ];
    while ( f.read( buf, sizeof( buf ) ) || f.gcount() > 0 )
    {
        out.append( buf, static_cast<size_t>( f.gcount() ) );
        if ( !f )
        {
            break;
        }
    }
    return true;
}

}  // namespace

bool YOs::isProcessAlive( int64_t pid )
{
    if ( pid <= 0 )
    {
        return false;
    }
#ifdef _WIN32
    const HANDLE h =
        ::OpenProcess( SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
                       FALSE,
                       static_cast<DWORD>( pid ) );
    if ( h == nullptr )
    {
        // 拒绝访问说明进程存在，只是没有查询权限
        return ::GetLastError() == ERROR_ACCESS_DENIED;
    }
    DWORD code = 0;
    const bool alive =
        ::GetExitCodeProcess( h, &code ) != 0 && code == STILL_ACTIVE;
    ::CloseHandle( h );
    return alive;
#else
    if ( pid > static_cast<int64_t>( 0x7FFFFFFF ) )
    {
        return false;  // 超出 pid_t 可表示范围
    }
    if ( ::kill( static_cast<pid_t>( pid ), 0 ) != 0 && errno != EPERM )
    {
        return false;  // ESRCH：不存在
    }
#if defined( __linux__ )
    // 僵尸进程内核仍可接收信号，但对调用方已无意义，按"已退出"处理
    std::string stat;
    if ( readWholeFile( "/proc/" + std::to_string( pid ) + "/stat", stat ) )
    {
        const size_t rp = stat.rfind( ')' );
        if ( rp != std::string::npos && rp + 2 < stat.size() )
        {
            const char state = stat[ rp + 2 ];
            if ( state == 'Z' || state == 'X' || state == 'x' )
            {
                return false;
            }
        }
    }
#endif
    return true;
#endif
}

#ifdef _WIN32
namespace {

/************************************************************************
 * @brief   宽字符转 UTF-8
 * @param   w 以 L'\0' 结尾的宽字符串，可为 nullptr
 * @return  UTF-8 字符串，失败或空串返回空
 * @remarks PROCESSENTRY32 只有 W 版本（无 A 结构体），进程名需转换
 ************************************************************************/
std::string wideToUtf8( const wchar_t* w )
{
    if ( w == nullptr || w[ 0 ] == L'\0' )
    {
        return {};
    }
    const int len = ::WideCharToMultiByte(
        CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr );
    if ( len <= 1 )
    {
        return {};
    }
    std::string s( static_cast<size_t>( len ), '\0' );
    ::WideCharToMultiByte( CP_UTF8, 0, w, -1, &s[ 0 ], len, nullptr, nullptr );
    s.resize( static_cast<size_t>( len - 1 ) );  // 去掉结尾的 L'\0'
    return s;
}

}  // namespace
#endif

std::vector<YProcEntry> YOs::listProcesses()
{
    std::vector<YProcEntry> out;
#ifdef _WIN32
    const HANDLE snap = ::CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
    if ( snap == INVALID_HANDLE_VALUE )
    {
        return out;
    }
    PROCESSENTRY32W pe;
    std::memset( &pe, 0, sizeof( pe ) );
    pe.dwSize = sizeof( pe );
    if ( ::Process32FirstW( snap, &pe ) )
    {
        do
        {
            YProcEntry e;
            e.pid          = static_cast<int64_t>( pe.th32ProcessID );
            e.ppid         = static_cast<int64_t>( pe.th32ParentProcessID );
            e.name         = wideToUtf8( pe.szExeFile );
            const HANDLE h = ::OpenProcess(
                PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID );
            if ( h != nullptr )
            {
                char path[ 2048 ] = { 0 };
                DWORD size        = static_cast<DWORD>( sizeof( path ) );
                if ( ::QueryFullProcessImageNameA( h, 0, path, &size ) != 0 )
                {
                    e.cmdline.assign( path, size );
                }
                ::CloseHandle( h );
            }
            if ( e.cmdline.empty() )
            {
                e.cmdline = e.name.empty() ? std::string() : "[" + e.name + "]";
            }
            out.push_back( std::move( e ) );
        }
        while ( ::Process32NextW( snap, &pe ) );
    }
    ::CloseHandle( snap );
#else
    DIR* dir = ::opendir( "/proc" );
    if ( dir == nullptr )
    {
        return out;
    }
    while ( const struct dirent* ent = ::readdir( dir ) )
    {
        const char* n = ent->d_name;
        if ( n == nullptr || n[ 0 ] < '0' || n[ 0 ] > '9' )
        {
            continue;  // 只处理纯数字目录
        }
        char* endp           = nullptr;
        const long long pidv = std::strtoll( n, &endp, 10 );
        if ( endp == n || *endp != '\0' || pidv <= 0 )
        {
            continue;
        }
        YProcEntry e;
        e.pid                  = static_cast<int64_t>( pidv );
        const std::string base = std::string( "/proc/" ) + n;

        std::string stat;
        if ( readWholeFile( base + "/stat", stat ) )
        {
            const size_t lp = stat.find( '(' );
            const size_t rp = stat.rfind( ')' );
            if ( lp != std::string::npos && rp != std::string::npos && rp > lp )
            {
                e.name = stat.substr( lp + 1, rp - lp - 1 );
                // 格式：pid (comm) state ppid ...，comm 之后为单字符状态
                const char* p = stat.c_str() + rp + 1;
                while ( *p == ' ' )
                {
                    ++p;
                }
                if ( *p != '\0' )
                {
                    ++p;
                }
                while ( *p == ' ' )
                {
                    ++p;
                }
                if ( *p >= '0' && *p <= '9' )
                {
                    e.ppid = std::strtoll( p, nullptr, 10 );
                }
            }
        }

        std::string cmd;
        if ( readWholeFile( base + "/cmdline", cmd ) )
        {
            // cmdline 以 NUL 分隔参数，转为空格便于展示
            for ( auto& c : cmd )
            {
                if ( c == '\0' )
                {
                    c = ' ';
                }
            }
            while ( !cmd.empty() && cmd.back() == ' ' )
            {
                cmd.pop_back();
            }
        }
        if ( cmd.empty() )
        {
            cmd = e.name.empty() ? std::string() : "[" + e.name + "]";
        }
        e.cmdline = std::move( cmd );
        out.push_back( std::move( e ) );
    }
    ::closedir( dir );
#endif
    return out;
}

}  // namespace yy
