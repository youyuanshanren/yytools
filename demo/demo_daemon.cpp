/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::daemonize / writePidFile 使用演示
 * @file    demo_daemon.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - daemonize 会真正 fork 并脱离终端，因此 demo 必须在子进程中调用它，
 *   父进程只负责等待与校验结果
 ************************************************************************/
#include <cstdio>
#include <cstdlib>
#include <string>

#include "yy/daemon.h"
#include "yy/fs.h"
#include "yy/os.h"

#if !defined( _WIN32 )
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

/************************************************************************
 * @brief   读取文件全部内容
 * @param   path 文件路径
 * @return  std::string 文件内容，失败返回空串
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::string readAll( const std::string& path )
{
    yy::fs::file f( path, 'r' );
    if ( !f )
    {
        return {};
    }
    return f.readAll();
}

}  // namespace

int main()
{
    yy::fs::TempDir tmp( "", "yytools_daemon_" );
    if ( !tmp.ok() )
    {
        std::printf( "临时目录创建失败\n" );
        return 1;
    }
    const std::string pidFile = tmp.path() + "/yytools.pid";

    std::printf( "==== writePidFile ====\n" );
    {
        const int64_t self = yy::os::pid();
        const bool ok = yy::writePidFile( pidFile, self );
        const std::string content = readAll( pidFile );
        std::printf( "写入 pid=%lld : %s\n", static_cast<long long>( self ),
                     ok ? "成功" : "失败" );
        std::printf( "pid 文件内容 : [%s]\n", content.c_str() );
        if ( !ok || content.empty() )
        {
            return 1;
        }
        // 内容应为 "pid\n"
        const std::string expect = std::to_string( self ) + "\n";
        if ( content != expect )
        {
            std::printf( "pid 文件内容不符合预期\n" );
            return 1;
        }
        std::printf( "pid 文件内容与预期一致\n" );
    }

    std::printf( "\n==== daemonize ====\n" );
#if defined( _WIN32 )
    yy::DaemonOptions opts;
    opts.pidFile = pidFile;
    const bool ok = yy::daemonize( opts );
    std::printf( "Windows 下 daemonize 返回 %d（预期 0，Windows 不支持）\n",
                 ok ? 1 : 0 );
    return ok ? 1 : 0;
#else
    // 删除旧 pid 文件，便于观察新文件是否被写入
    yy::fs::removeFile( pidFile );

    // fork 前刷新 stdout，避免父子进程重复输出缓冲区内容
    std::fflush( stdout );

    const pid_t child = ::fork();
    if ( child < 0 )
    {
        std::printf( "fork 失败\n" );
        return 1;
    }

    if ( child == 0 )
    {
        // 子进程：调用 daemonize（double-fork 后由孙进程继续执行）
        yy::DaemonOptions opts;
        opts.workingDir = tmp.path();
        opts.umaskValue = 022;
        opts.pidFile    = pidFile;
        opts.keepStdio  = true;  // 保留 stdio，便于本 demo 观察输出
        if ( !yy::daemonize( opts ) )
        {
            std::printf( "daemonize 失败\n" );
            ::_exit( 1 );
        }
        // 到这里说明已经是脱离终端的守护进程（孙进程）
        std::printf( "守护进程运行中, pid=%lld, cwd=%s\n",
                     static_cast<long long>( yy::os::pid() ),
                     yy::os::cwd().c_str() );
        std::fflush( stdout );
        yy::os::sleepMs( 1500 );
        ::_exit( 0 );
    }

    // 父进程：等待子进程退出（子进程会因 double-fork 很快结束）
    int status = 0;
    ::waitpid( child, &status, 0 );
    std::printf( "子进程已退出, status=%d\n", WEXITSTATUS( status ) );

    // 守护进程（孙进程）可能还在运行，轮询等待 pid 文件出现
    std::string content;
    for ( int i = 0; i < 50; ++i )
    {
        content = readAll( pidFile );
        if ( !content.empty() )
        {
            break;
        }
        yy::os::sleepMs( 100 );
    }
    if ( content.empty() )
    {
        std::printf( "pid 文件未生成\n" );
        return 1;
    }
    std::printf( "pid 文件内容 : [%s]", content.c_str() );

    const int64_t daemonPid = std::atoll( content.c_str() );
    std::printf( "解析出的 pid : %lld\n", static_cast<long long>( daemonPid ) );
    if ( daemonPid <= 0 )
    {
        std::printf( "pid 文件内容非法\n" );
        return 1;
    }

    // 校验守护进程确实存活
    if ( ::kill( static_cast<pid_t>( daemonPid ), 0 ) == 0 )
    {
        std::printf( "守护进程存活校验 : 通过\n" );
    }
    else
    {
        std::printf( "守护进程存活校验 : 失败（可能已退出）\n" );
    }

    // 等待守护进程自行退出并清理
    for ( int i = 0; i < 30; ++i )
    {
        if ( ::kill( static_cast<pid_t>( daemonPid ), 0 ) != 0 )
        {
            break;
        }
        yy::os::sleepMs( 100 );
    }
    std::printf( "守护进程已结束, 清理临时目录\n" );
    return 0;
#endif
}
