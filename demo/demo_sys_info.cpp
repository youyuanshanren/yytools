/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::os::memInfo / diskFree / stdPath 使用演示
 * @file    demo_sys_info.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "yy/YFs.h"
#include "yy/YOs.h"
#include "yy/YSysInfo.h"

namespace {

/************************************************************************
 * @brief   把字节数格式化为易读字符串
 * @param   bytes 字节数
 * @return  std::string 形如 "1.50 GiB"
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::string human( uint64_t bytes )
{
    static const char* units[] = { "B", "KiB", "MiB", "GiB", "TiB" };
    double value = static_cast<double>( bytes );
    size_t idx   = 0;
    while ( value >= 1024.0 && idx < 4 )
    {
        value /= 1024.0;
        ++idx;
    }
    char buf[ 64 ] = { 0 };
    std::snprintf( buf, sizeof( buf ), "%.2f %s", value, units[ idx ] );
    return buf;
}

}  // namespace

int main()
{
    std::printf( "==== 内存信息 ====\n" );
    const yy::YSysInfo::MemInfo mi = yy::YSysInfo::memInfo();
    std::printf( "物理内存总量 : %s (%llu 字节)\n",
                 human( mi.totalBytes ).c_str(),
                 static_cast<unsigned long long>( mi.totalBytes ) );
    std::printf( "可用内存     : %s\n", human( mi.availableBytes ).c_str() );
    std::printf( "空闲内存     : %s\n", human( mi.freeBytes ).c_str() );
    std::printf( "进程 RSS     : %s\n", human( mi.rssBytes ).c_str() );
    std::printf( "交换区总量   : %s\n", human( mi.swapTotalBytes ).c_str() );
    std::printf( "交换区可用   : %s\n", human( mi.swapFreeBytes ).c_str() );

    if ( mi.totalBytes == 0 )
    {
        std::printf( "[警告] 未取到物理内存总量（当前平台可能不支持）\n" );
    }

    std::printf( "\n==== 磁盘剩余空间 ====\n" );
    const yy::YSysInfo::DiskSpace cwdSpace = yy::YSysInfo::diskFree( "." );
    std::printf( "当前目录 '.'      总量 %s / 空闲 %s / 可用 %s\n",
                 human( cwdSpace.totalBytes ).c_str(),
                 human( cwdSpace.freeBytes ).c_str(),
                 human( cwdSpace.availableBytes ).c_str() );

    yy::YTempDir tmp( "", "yytools_sysinfo_" );
    if ( tmp.ok() )
    {
        const yy::YSysInfo::DiskSpace tmpSpace = yy::YSysInfo::diskFree( tmp.path() );
        std::printf( "临时目录 %s\n", tmp.path().c_str() );
        std::printf( "                  总量 %s / 空闲 %s / 可用 %s\n",
                     human( tmpSpace.totalBytes ).c_str(),
                     human( tmpSpace.freeBytes ).c_str(),
                     human( tmpSpace.availableBytes ).c_str() );
    }
    else
    {
        std::printf( "[警告] 临时目录创建失败\n" );
    }

    std::printf( "\n==== 标准路径 ====\n" );
    std::printf( "ConfigDir  : %s\n",
                 yy::YSysInfo::stdPath( yy::YSysInfo::YStdPath::ConfigDir ).c_str() );
    std::printf( "DataDir    : %s\n",
                 yy::YSysInfo::stdPath( yy::YSysInfo::YStdPath::DataDir ).c_str() );
    std::printf( "CacheDir   : %s\n",
                 yy::YSysInfo::stdPath( yy::YSysInfo::YStdPath::CacheDir ).c_str() );
    std::printf( "RuntimeDir : %s\n",
                 yy::YSysInfo::stdPath( yy::YSysInfo::YStdPath::RuntimeDir ).c_str() );
    std::printf( "HomeDir    : %s\n",
                 yy::YSysInfo::stdPath( yy::YSysInfo::YStdPath::HomeDir ).c_str() );

    std::printf( "\n==== 进程判活 / 进程列表 ====\n" );
    const int64_t self = yy::YOs::pid();
    std::printf( "本进程 pid=%lld，isProcessAlive=%d（期望 1）\n",
                 static_cast<long long>( self ),
                 yy::YOs::isProcessAlive( self ) ? 1 : 0 );
    std::printf( "pid=999999999 存活=%d（期望 0）\n",
                 yy::YOs::isProcessAlive( 999999999 ) ? 1 : 0 );

    const std::vector<yy::YProcEntry> procs = yy::YOs::listProcesses();
    std::printf( "共 %zu 个进程，列出前 10 项：\n", procs.size() );
    size_t shown = 0;
    for ( const auto& e : procs )
    {
        if ( shown++ >= 10 )
        {
            break;
        }
        std::string cmd = e.cmdline;
        if ( cmd.size() > 60 )
        {
            cmd = cmd.substr( 0, 57 ) + "...";
        }
        std::printf( "  pid=%-7lld ppid=%-7lld %-18s %s\n",
                     static_cast<long long>( e.pid ),
                     static_cast<long long>( e.ppid ), e.name.c_str(),
                     cmd.c_str() );
    }

    return 0;
}
