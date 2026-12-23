/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_daemon.cpp
 * @file    test_daemon.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YDaemon.h：writePidFile 正常/失败路径（YTempDir 隔离）；
 * daemonize 通过 fork 出子进程间接调用（不能在测试进程直接调，
 * double-fork 会脱离终端），父进程校验 pid 文件内容与守护进程存活，
 * 测试末尾 kill 掉守护进程。POSIX-only，Windows 下跳过。
 ************************************************************************/

#include <cstdio>
#include <string>

#include "yy/YDaemon.h"
#include "yy/YFs.h"

#include "catch.hpp"

#if !defined( _WIN32 )

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <thread>

using namespace std;
using namespace yy;

namespace {

/************************************************************************
 * @brief   轮询等待文件出现（最长 timeoutMs 毫秒）
 ************************************************************************/
bool waitFileExists( const string& path, int timeoutMs )
{
    const auto deadline = chrono::steady_clock::now()
                          + chrono::milliseconds( timeoutMs );
    while ( chrono::steady_clock::now() < deadline )
    {
        FILE* f = fopen( path.c_str(), "r" );
        if ( f != nullptr )
        {
            fclose( f );
            return true;
        }
        this_thread::sleep_for( chrono::milliseconds( 20 ) );
    }
    return false;
}

}  // namespace

TEST_CASE( "daemon writePidFile writes valid pid" )
{
    yy::YTempDir dir( "/tmp", "yy_daemon_test_" );
    REQUIRE( dir.ok() );

    SECTION( "explicit pid" )
    {
        const string path = dir.path() + "/explicit.pid";
        REQUIRE( YDaemon::writePidFile( path, 12345 ) );

        ifstream in( path );
        REQUIRE( in.is_open() );
        long value = -1;
        in >> value;
        CHECK( value == 12345 );
    }

    SECTION( "pid zero means current process" )
    {
        const string path = dir.path() + "/self.pid";
        REQUIRE( YDaemon::writePidFile( path, 0 ) );

        ifstream in( path );
        REQUIRE( in.is_open() );
        long value = -1;
        in >> value;
        CHECK( value == static_cast< long >( getpid() ) );
    }

    SECTION( "overwrite keeps file consistent" )
    {
        const string path = dir.path() + "/over.pid";
        REQUIRE( YDaemon::writePidFile( path, 111 ) );
        REQUIRE( YDaemon::writePidFile( path, 222 ) );

        ifstream in( path );
        REQUIRE( in.is_open() );
        long value = -1;
        in >> value;
        CHECK( value == 222 );
    }
}

TEST_CASE( "daemon writePidFile failure paths" )
{
    yy::YTempDir dir( "/tmp", "yy_daemon_test_" );
    REQUIRE( dir.ok() );

    SECTION( "empty path" )
    {
        CHECK_FALSE( YDaemon::writePidFile( "" ) );
    }

    SECTION( "directory does not exist" )
    {
        const string path = dir.path() + "/no_such_dir/a.pid";
        CHECK_FALSE( YDaemon::writePidFile( path, 42 ) );
    }
}

TEST_CASE( "daemonize forks a daemon and writes pid file" )
{
    yy::YTempDir dir( "/tmp", "yy_daemon_test_" );
    REQUIRE( dir.ok() );

    const string pidPath = dir.path() + "/daemon.pid";

    const pid_t child = fork();
    REQUIRE( child >= 0 );

    if ( child == 0 )
    {
        // 子进程：调用 daemonize（内部 double-fork 后由孙进程继续）。
        // 孙进程从 daemonize 返回后常驻（pause 循环），父进程随后校验
        // pid 文件并 kill 掉它；alarm 兜底防止用例失败时进程泄漏。
        ::alarm( 60 );
        YDaemonOptions opts;
        opts.workingDir = dir.path();
        opts.pidFile    = pidPath;
        if ( !YDaemon::daemonize( opts ) )
        {
            _exit( 1 );
        }
        for ( ;; )
        {
            ::pause();
        }
    }

    // 父进程：等待直接子进程退出
    int         status = -1;
    const pid_t w      = waitpid( child, &status, 0 );
    REQUIRE( w == child );
    CHECK( WIFEXITED( status ) );
    CHECK( WEXITSTATUS( status ) == 0 );

    // 守护进程（孙进程）异步写 pid 文件，轮询等待
    REQUIRE( waitFileExists( pidPath, 5000 ) );

    ifstream in( pidPath );
    REQUIRE( in.is_open() );
    long daemonPid = -1;
    in >> daemonPid;
    CHECK( daemonPid > 0 );
    CHECK( daemonPid != static_cast< long >( getpid() ) );
    CHECK( daemonPid != static_cast< long >( child ) );

    // 守护进程（孙进程）与测试进程同属一个用户且未被回收，
    // kill(pid,0) 仅做权限检查，返回 0 表示进程仍存活
    CHECK( kill( static_cast< pid_t >( daemonPid ), 0 ) == 0 );

    // 测试末尾清理守护进程：SIGTERM 结束 pause 循环，再补 SIGKILL 兜底
    kill( static_cast< pid_t >( daemonPid ), SIGTERM );
    // 给守护进程留一点退出时间
    this_thread::sleep_for( chrono::milliseconds( 50 ) );
    kill( static_cast< pid_t >( daemonPid ), SIGKILL );
}

#else  // _WIN32

using namespace std;
using namespace yy;

TEST_CASE( "daemonize not supported on windows" )
{
    // Windows 平台 daemonize 约定返回 false（见头文件 remarks）
    CHECK_FALSE( YDaemon::daemonize( YDaemonOptions{} ) );
}

#endif  // !_WIN32
