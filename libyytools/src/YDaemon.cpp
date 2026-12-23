/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   守护进程模块实现（POSIX double-fork / Windows 不支持）
 * @file    daemon.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/YDaemon.h"

#include <string>

#include "yy/YDebugLog.h"
#include "yy/YFs.h"
#include "yy/YOs.h"

#if defined( _WIN32 )
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace yy {

namespace {

#if !defined( _WIN32 )

/************************************************************************
 * @brief   把相对路径转换为基于当前工作目录的绝对路径
 * @param   path 原始路径
 * @return  std::string 绝对路径
 * **********************************************************************
 * @remarks 已是绝对路径时原样返回；获取工作目录失败时原样返回
 ************************************************************************/
std::string absolutePath( const std::string& path )
{
    if ( path.empty() )
    {
        return path;
    }
    if ( path[ 0 ] == '/' )
    {
        return path;
    }
    const std::string cwd = YOs::cwd();
    if ( cwd.empty() )
    {
        return path;
    }
    std::string base = cwd;
    if ( base.back() != '/' && base.back() != '\\' )
    {
        base += '/';
    }
    return base + path;
}

#endif  // !_WIN32

/************************************************************************
 * @brief   把 pid 文本原子写入目标路径
 * @param   path   目标路径
 * @param   pid    要写入的 pid
 * @return  true 表示写入成功；false 表示失败
 * **********************************************************************
 * @remarks 先写同目录临时文件，再 rename 覆盖目标
 ************************************************************************/
bool writePidFileAtomic( const std::string& path, int64_t pid )
{
    if ( path.empty() )
    {
        yyError( "writePidFile: 路径为空" );
        return false;
    }

    const std::string tmp = path + ".tmp." + std::to_string( pid );
    {
        YFile f( tmp, 'w' );
        if ( !f )
        {
            yyError( "writePidFile: 无法创建临时文件 %s", tmp.c_str() );
            return false;
        }
        const std::string content = std::to_string( pid ) + "\n";
        if ( f.write( content ) != content.size() )
        {
            yyError( "writePidFile: 写入临时文件失败 %s", tmp.c_str() );
            return false;
        }
    }
    if ( !yy::mv( tmp, path ) )
    {
        yyError(
            "writePidFile: rename 失败 %s -> %s", tmp.c_str(), path.c_str() );
        yy::removeFile( tmp );
        return false;
    }
    return true;
}

}  // namespace

bool YDaemon::daemonize( const YDaemonOptions& opts )
{
#if defined( _WIN32 )
    yyError( "daemonize: Windows 不支持，请使用服务控制管理器(SCM)" );
    (void)opts;
    return false;
#else
    // 第一次 fork：父进程立即退出，避免调用方与守护进程共享控制终端
    const pid_t pid1 = ::fork();
    if ( pid1 < 0 )
    {
        yyError( "daemonize: fork 失败" );
        return false;
    }
    if ( pid1 > 0 )
    {
        ::_exit( 0 );
    }

    // 创建新会话，脱离原控制终端
    if ( ::setsid() < 0 )
    {
        yyError( "daemonize: setsid 失败" );
        return false;
    }

    // 第二次 fork：孙进程不再是会话首进程，无法重新获得控制终端
    const pid_t pid2 = ::fork();
    if ( pid2 < 0 )
    {
        yyError( "daemonize: 第二次 fork 失败" );
        return false;
    }
    if ( pid2 > 0 )
    {
        ::_exit( 0 );
    }

    // 以下在孙进程（真正的守护进程）中执行
    // 路径在 chdir 之前绝对化，避免切换工作目录后相对路径失效
    const std::string pidFilePath = absolutePath( opts.pidFile );
    if ( !opts.workingDir.empty() )
    {
        const std::string workDir = absolutePath( opts.workingDir );
        if ( ::chdir( workDir.c_str() ) != 0 )
        {
            yyError( "daemonize: chdir 失败 %s", workDir.c_str() );
            return false;
        }
    }

    ::umask( static_cast<mode_t>( opts.umaskValue ) );

    if ( !opts.keepStdio )
    {
        const int fd = ::open( "/dev/null", O_RDWR );
        if ( fd < 0 )
        {
            yyError( "daemonize: 打开 /dev/null 失败" );
            return false;
        }
        if ( ::dup2( fd, STDIN_FILENO ) < 0 || ::dup2( fd, STDOUT_FILENO ) < 0
             || ::dup2( fd, STDERR_FILENO ) < 0 )
        {
            yyError( "daemonize: dup2 失败" );
            ::close( fd );
            return false;
        }
        if ( fd > STDERR_FILENO )
        {
            ::close( fd );
        }
    }

    if ( !pidFilePath.empty() )
    {
        if ( !writePidFileAtomic( pidFilePath, ::getpid() ) )
        {
            return false;
        }
    }

    return true;
#endif
}

bool YDaemon::writePidFile( const std::string& path, int64_t pid )
{
    if ( pid == 0 )
    {
        pid = YOs::pid();
    }
    return writePidFileAtomic( path, pid );
}

}  // namespace yy
