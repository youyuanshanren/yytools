/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   Process 单测：运行真实命令验证 stdout/stderr/退出码/超时/工作目录
 *          （通过 sh -c 执行，Linux/Android/QNX 均可用）
 * @file    test_process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/os.h"
#include "yy/process.h"
#include "yy/string.h"

#include "catch.hpp"

TEST_CASE( "run captures stdout and exit code 0" )
{
    std::string out, err;
    int code = -1;
    bool ok = yy::Process::run( "sh", { "-c", "echo hello" }, &out, &err, &code );
    REQUIRE( ok );
    CHECK( code == 0 );
    CHECK( out.find( "hello" ) != std::string::npos );
    CHECK( err.empty() );
}

TEST_CASE( "run captures non-zero exit code" )
{
    std::string out, err;
    int code = 0;
    bool ok = yy::Process::run( "sh", { "-c", "exit 7" }, &out, &err, &code );
    // 进程正常结束（只是退出码非 0），run 返回 true
    CHECK( ok );
    CHECK( code == 7 );
}

TEST_CASE( "run captures stderr separately" )
{
    std::string out, err;
    int code = -1;
    yy::Process::run( "sh", { "-c", "echo to-stdout; echo to-stderr 1>&2" }, &out,
                      &err, &code );
    CHECK( out.find( "to-stdout" ) != std::string::npos );
    CHECK( out.find( "to-stderr" ) == std::string::npos );
    CHECK( err.find( "to-stderr" ) != std::string::npos );
    CHECK( code == 0 );
}

TEST_CASE( "merge stderr into stdout" )
{
    yy::ProcessOptions opts;
    opts.mergeStderr = true;
    yy::Process p;
    REQUIRE( p.start( "sh", { "-c", "echo out; echo err 1>&2" }, opts ) );
    REQUIRE( p.waitForFinished( 3000 ) );
    std::string out = p.readAllStdout();
    CHECK( out.find( "out" ) != std::string::npos );
    CHECK( out.find( "err" ) != std::string::npos );
    CHECK( p.readAllStderr().empty() );  // 合并后无独立 stderr
    CHECK( p.exitCode() == 0 );
    CHECK_FALSE( p.isRunning() );
}

TEST_CASE( "run with timeout kills long process" )
{
    std::string out, err;
    int code = 0;
    bool ok =
        yy::Process::run( "sh", { "-c", "sleep 5" }, &out, &err, &code, 200 );
    CHECK_FALSE( ok );     // 超时
    CHECK( code == -1 );  // 超时标记
}

TEST_CASE( "start nonexistent program returns false" )
{
    yy::Process p;
    CHECK_FALSE( p.start( "no_such_binary_xyz_12345", {} ) );
}

TEST_CASE( "run respects working directory" )
{
    std::string out, err;
    int code = -1;
    yy::Process::run( "sh", { "-c", "pwd" }, &out, &err, &code, -1, "/tmp" );
    CHECK( code == 0 );
    // pwd 输出 /tmp（可能带换行）
    CHECK( out.find( "/tmp" ) != std::string::npos );
}

TEST_CASE( "terminate then wait" )
{
    yy::Process p;
    REQUIRE( p.start( "sh", { "-c", "sleep 10" } ) );
    CHECK( p.isRunning() );
    REQUIRE( p.terminate() );
    // 收到 SIGTERM 后 sleep 会退出
    REQUIRE( p.waitForFinished( 3000 ) );
    CHECK_FALSE( p.isRunning() );
}

#ifndef _WIN32
TEST_CASE( "child process environment override via setEnvironment" )
{
    yy::Process p;
    p.setEnvironment( { { "YY_TEST_FOO", "bar baz" },
                        { "YY_TEST_NUM", "42" } } );
    REQUIRE( p.start( "sh", { "-c", "echo $YY_TEST_FOO; echo $YY_TEST_NUM" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.exitCode() == 0 );
    CHECK( p.readAllStdout() == "bar baz\n42\n" );
}

TEST_CASE( "child process environment cleared" )
{
    REQUIRE( yy::os::envSet( "YY_TEST_INHERIT", "should-vanish" ) );

    yy::Process p;
    p.clearEnvironment();
    p.setEnvironment( { { "YY_TEST_ONLY", "kept" } } );
    REQUIRE( p.start( "sh", { "-c", "echo [$YY_TEST_INHERIT][$YY_TEST_ONLY]" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    const std::string out = p.readAllStdout();
    CHECK( out.find( "should-vanish" ) == std::string::npos );
    CHECK( out.find( "[][kept]" ) != std::string::npos );
}

TEST_CASE( "ProcessOptions::environment merges with pending environment" )
{
    yy::Process p;
    p.setEnvironment( { { "YY_TEST_A", "1" } } );

    yy::ProcessOptions opts;
    opts.environment[ "YY_TEST_B" ] = "2";
    REQUIRE( p.start( "sh", { "-c", "echo $YY_TEST_A$YY_TEST_B" }, opts ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.readAllStdout() == "12\n" );
}

TEST_CASE( "setWorkingDir applies to subsequent start" )
{
    yy::Process p;
    p.setWorkingDir( "/tmp" );
    REQUIRE( p.start( "sh", { "-c", "pwd" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.readAllStdout().find( "/tmp" ) != std::string::npos );
}

TEST_CASE( "startDetached spawns a process that outlives the call" )
{
    const std::string marker =
        "/tmp/yy_detached_" + std::to_string( yy::os::pid() ) + ".txt";
    std::remove( marker.c_str() );

    yy::Process p;
    // 用 shellQuote 保证路径/命令拼接安全
    const std::string script =
        "sleep 0.2; echo done > " + yy::shellQuote( marker );
    REQUIRE( p.startDetached( "sh", { "-c", script } ) );

    bool written = false;
    for ( int i = 0; i < 100 && !written; ++i )
    {
        yy::os::sleepMs( 50 );
        FILE* fp = std::fopen( marker.c_str(), "rb" );
        if ( fp != nullptr )
        {
            std::fclose( fp );
            written = true;
        }
    }
    CHECK( written );
    std::remove( marker.c_str() );
}

TEST_CASE( "startDetached with nonexistent program still returns true" )
{
    // 脱离会话后无法回报 exec 失败，接口约定"派生成功即 true"
    yy::Process p;
    CHECK( p.startDetached( "no_such_binary_xyz_12345", {} ) );
}
#endif
