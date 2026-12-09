/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   系统信息模块实现（内存 / 磁盘 / 标准路径）
 * @file    sys_info.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/sys_info.h"

#include "yy/debug_log.h"
#include "yy/os.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#if defined( _WIN32 )
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/statvfs.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#if !defined( _WIN32 ) && !defined( __QNX__ ) && !defined( __QNXNTO__ )
#include <sys/sysinfo.h>
#endif

namespace yy {
namespace os {

namespace {

#if !defined( _WIN32 )

/************************************************************************
 * @brief   拼接目录与子目录（统一使用 '/' 分隔符）
 * @param   base  基础目录
 * @param   child 子目录名
 * @return  std::string 拼接后的路径
 * **********************************************************************
 * @remarks base 为空时直接返回 child
 ************************************************************************/
std::string joinPath( const std::string& base, const std::string& child )
{
    if ( base.empty() )
    {
        return child;
    }
    if ( child.empty() )
    {
        return base;
    }
    std::string out = base;
    if ( out.back() != '/' && out.back() != '\\' )
    {
        out += '/';
    }
    out += child;
    return out;
}

#endif  // !_WIN32

/************************************************************************
 * @brief   解析 /proc/meminfo 文本，填充内存信息
 * @param   path /proc/meminfo 文件路径
 * @param   info 输出内存信息
 * @return  true 表示解析出有效数据；false 表示文件不可读
 * **********************************************************************
 * @remarks 仅解析需要的字段，单位 kB（Linux/QNX 通用格式）
 ************************************************************************/
#if !defined( _WIN32 )
bool parseMemInfoFile( const std::string& path, MemInfo& info )
{
    std::ifstream f( path.c_str() );
    if ( !f.good() )
    {
        return false;
    }

    uint64_t cached = 0;
    bool hasTotal = false;
    std::string line;
    while ( std::getline( f, line ) )
    {
        const size_t colon = line.find( ':' );
        if ( colon == std::string::npos )
        {
            continue;
        }
        const std::string key = line.substr( 0, colon );
        std::istringstream iss( line.substr( colon + 1 ) );
        uint64_t value = 0;
        iss >> value;

        if ( key == "MemTotal" )
        {
            info.totalBytes = value * 1024ULL;
            hasTotal       = true;
        }
        else if ( key == "MemFree" )
        {
            info.freeBytes = value * 1024ULL;
        }
        else if ( key == "MemAvailable" )
        {
            info.availableBytes = value * 1024ULL;
        }
        else if ( key == "Buffers" )
        {
            cached += value * 1024ULL;
        }
        else if ( key == "Cached" )
        {
            cached += value * 1024ULL;
        }
        else if ( key == "SwapTotal" )
        {
            info.swapTotalBytes = value * 1024ULL;
        }
        else if ( key == "SwapFree" )
        {
            info.swapFreeBytes = value * 1024ULL;
        }
    }

    if ( !hasTotal )
    {
        return false;
    }
    if ( info.availableBytes == 0 )
    {
        // 无 MemAvailable 时用 free + buffers + cached 近似
        info.availableBytes = info.freeBytes + cached;
    }
    return true;
}

#endif  // !_WIN32

/************************************************************************
 * @brief   读取进程 RSS（常驻集大小）
 * @param   info 输出内存信息（写入 rssBytes）
 * @return  true 表示读取成功；false 表示不可用
 * **********************************************************************
 * @remarks Linux/Android 读 /proc/self/statm 第二字段 × 页大小
 ************************************************************************/
#if !defined( _WIN32 )
bool readProcessRss( MemInfo& info )
{
#if !defined( __QNX__ ) && !defined( __QNXNTO__ )
    std::ifstream f( "/proc/self/statm" );
    if ( !f.good() )
    {
        return false;
    }
    uint64_t totalPages = 0;
    uint64_t rssPages  = 0;
    f >> totalPages >> rssPages;
    if ( !f.good() && totalPages == 0 )
    {
        return false;
    }
    int64_t ps = pagesize();
    if ( ps <= 0 )
    {
        ps = 4096;
    }
    info.rssBytes = rssPages * static_cast<uint64_t>( ps );
    return true;
#else
    (void) info;
    return false;
#endif
}

#endif  // !_WIN32

#if defined( _WIN32 )

/************************************************************************
 * @brief   精简版 PROCESS_MEMORY_COUNTERS（避免依赖 psapi.lib）
 * **********************************************************************
 * @remarks 字段顺序与 Win32 PROCESS_MEMORY_COUNTERS 保持一致
 ************************************************************************/
struct ProcessMemoryCountersLite
{
    DWORD     cb;
    DWORD     PageFaultCount;
    SIZE_T    PeakWorkingSetSize;
    SIZE_T    WorkingSetSize;
    SIZE_T    QuotaPeakPagedPoolUsage;
    SIZE_T    QuotaPagedPoolUsage;
    SIZE_T    QuotaPeakNonPagedPoolUsage;
    SIZE_T    QuotaNonPagedPoolUsage;
    SIZE_T    PagefileUsage;
    SIZE_T    PeakPagefileUsage;
};

using K32GetProcessMemoryInfoFn = BOOL ( WINAPI* )(
    HANDLE, ProcessMemoryCountersLite*, DWORD );

/************************************************************************
 * @brief   获取当前进程工作集（RSS）大小
 * @return  uint64_t 工作集字节数，失败返回 0
 * **********************************************************************
 * @remarks 运行时从 kernel32 解析 K32GetProcessMemoryInfo，
 *          避免链接 psapi.lib
 ************************************************************************/
uint64_t windowsWorkingSet()
{
    static K32GetProcessMemoryInfoFn fn = nullptr;
    static bool                       tried = false;
    if ( !tried )
    {
        tried = true;
        HMODULE mod = ::GetModuleHandleA( "kernel32.dll" );
        if ( mod != nullptr )
        {
            fn = reinterpret_cast<K32GetProcessMemoryInfoFn>(
                reinterpret_cast<void*>( ::GetProcAddress(
                    mod, "K32GetProcessMemoryInfo" ) ) );
        }
    }
    if ( fn == nullptr )
    {
        return 0;
    }
    ProcessMemoryCountersLite counters;
    std::memset( &counters, 0, sizeof( counters ) );
    counters.cb = sizeof( counters );
    if ( !fn( ::GetCurrentProcess(), &counters, sizeof( counters ) ) )
    {
        return 0;
    }
    return static_cast<uint64_t>( counters.WorkingSetSize );
}

/************************************************************************
 * @brief   ANSI 字符串转宽字符串
 * @param   ansi ANSI 字符串
 * @return  std::wstring 宽字符串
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

#if defined( __ANDROID__ )

/************************************************************************
 * @brief   获取 Android 应用私有目录基准路径
 * @return  std::string 基准路径
 * **********************************************************************
 * @remarks 优先环境变量 YY_ANDROID_APP_HOME，否则 /data/local/tmp/yytools_<exe>
 ************************************************************************/
std::string androidAppHome()
{
    const std::string injected = envGet( "YY_ANDROID_APP_HOME" );
    if ( !injected.empty() )
    {
        return injected;
    }
    std::string name = exename();
    if ( name.empty() )
    {
        name = "yytools";
    }
    return "/data/local/tmp/yytools_" + name;
}

#endif  // __ANDROID__

}  // namespace

MemInfo memInfo()
{
    MemInfo info;

#if defined( _WIN32 )
    MEMORYSTATUSEX ms;
    std::memset( &ms, 0, sizeof( ms ) );
    ms.dwLength = sizeof( ms );
    if ( ::GlobalMemoryStatusEx( &ms ) )
    {
        info.totalBytes     = static_cast<uint64_t>( ms.ullTotalPhys );
        info.availableBytes = static_cast<uint64_t>( ms.ullAvailPhys );
        info.freeBytes      = static_cast<uint64_t>( ms.ullAvailPhys );
        info.swapTotalBytes = static_cast<uint64_t>( ms.ullTotalPageFile );
        info.swapFreeBytes  = static_cast<uint64_t>( ms.ullFreePageFile );
    }
    info.rssBytes = windowsWorkingSet();
#elif defined( __QNX__ ) || defined( __QNXNTO__ )
    // QNX 的 struct sysinfo 字段名与 Linux 不同（且未必提供内存总量），
    // 为保证 QNX 可编译，这里只解析 /proc/meminfo，失败时保持 0。
    if ( !parseMemInfoFile( "/proc/meminfo", info ) )
    {
        yyWarning( "QNX: /proc/meminfo 不可用，内存信息为 0" );
    }
    readProcessRss( info );
#else
    struct sysinfo si;
    std::memset( &si, 0, sizeof( si ) );
    if ( ::sysinfo( &si ) == 0 )
    {
        // bionic 与 glibc 的 mem_unit 均为 1（字节），仍按单位换算保持通用
        const uint64_t unit = si.mem_unit > 0 ? si.mem_unit : 1;
        info.totalBytes     = static_cast<uint64_t>( si.totalram ) * unit;
        info.freeBytes      = static_cast<uint64_t>( si.freeram ) * unit;
        const uint64_t buffer = static_cast<uint64_t>( si.bufferram ) * unit;
        info.availableBytes  = info.freeBytes + buffer;
        info.swapTotalBytes  = static_cast<uint64_t>( si.totalswap ) * unit;
        info.swapFreeBytes   = static_cast<uint64_t>( si.freeswap ) * unit;
    }
    else
    {
        yyWarning( "sysinfo() 调用失败，回退解析 /proc/meminfo" );
        parseMemInfoFile( "/proc/meminfo", info );
    }
    readProcessRss( info );
#endif

    return info;
}

DiskSpace diskFree( const std::string& path )
{
    DiskSpace space;
    std::string target = path;
    if ( target.empty() )
    {
        target = cwd();
    }
    if ( target.empty() )
    {
        target = ".";
    }

#if defined( _WIN32 )
    const std::wstring wpath = toWide( target );
    if ( wpath.empty() )
    {
        yyError( "diskFree: 路径转换失败: %s", target.c_str() );
        return space;
    }
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    ULARGE_INTEGER freeBytes;
    if ( ::GetDiskFreeSpaceExW(
             wpath.c_str(), &available, &total, &freeBytes ) )
    {
        space.totalBytes     = static_cast<uint64_t>( total.QuadPart );
        space.freeBytes      = static_cast<uint64_t>( freeBytes.QuadPart );
        space.availableBytes = static_cast<uint64_t>( available.QuadPart );
    }
    else
    {
        yyError( "GetDiskFreeSpaceExW 失败: %s", target.c_str() );
    }
#else
    struct statvfs vfs;
    std::memset( &vfs, 0, sizeof( vfs ) );
    if ( ::statvfs( target.c_str(), &vfs ) == 0 )
    {
        const uint64_t blockSize = vfs.f_bsize > 0 ? vfs.f_bsize : 4096;
        space.totalBytes = static_cast<uint64_t>( vfs.f_blocks ) * blockSize;
        // f_bfree 含 root 保留块，f_bavail 为非特权用户可用
        space.freeBytes = static_cast<uint64_t>( vfs.f_bfree ) * blockSize;
        space.availableBytes =
            static_cast<uint64_t>( vfs.f_bavail ) * blockSize;
    }
    else
    {
        yyError( "statvfs 失败: %s", target.c_str() );
    }
#endif

    return space;
}

std::string stdPath( StdPath type )
{
#if defined( _WIN32 )
    const std::string appdata = envGet( "APPDATA" );
    const std::string local   = envGet( "LOCALAPPDATA" );
    const std::string temp    = envGet( "TEMP" );
    switch ( type )
    {
    case StdPath::ConfigDir:
        return appdata;
    case StdPath::DataDir:
        return appdata;
    case StdPath::CacheDir:
        return local.empty() ? appdata : local;
    case StdPath::RuntimeDir:
        return temp.empty() ? local : temp;
    case StdPath::HomeDir:
        return homedir();
    }
    return {};
#elif defined( __ANDROID__ )
    const std::string base = androidAppHome();
    switch ( type )
    {
    case StdPath::ConfigDir:
        return joinPath( base, "config" );
    case StdPath::DataDir:
        return joinPath( base, "data" );
    case StdPath::CacheDir:
        return joinPath( base, "cache" );
    case StdPath::RuntimeDir:
        return joinPath( base, "run" );
    case StdPath::HomeDir:
        return base;
    }
    return {};
#else
    // Linux / QNX：XDG 变量优先，回退到 ~/.config 等约定目录
    const std::string home = homedir();
    switch ( type )
    {
    case StdPath::ConfigDir:
    {
        const std::string v = envGet( "XDG_CONFIG_HOME" );
        return v.empty() ? joinPath( home, ".config" ) : v;
    }
    case StdPath::DataDir:
    {
        const std::string v = envGet( "XDG_DATA_HOME" );
        return v.empty() ? joinPath( home, ".local/share" ) : v;
    }
    case StdPath::CacheDir:
    {
        const std::string v = envGet( "XDG_CACHE_HOME" );
        return v.empty() ? joinPath( home, ".cache" ) : v;
    }
    case StdPath::RuntimeDir:
    {
        const std::string v = envGet( "XDG_RUNTIME_DIR" );
        // QNX 无 XDG 运行时目录约定，回退 /tmp
        return v.empty() ? std::string( "/tmp" ) : v;
    }
    case StdPath::HomeDir:
        return home;
    }
    return {};
#endif
}

}  // namespace os
}  // namespace yy
