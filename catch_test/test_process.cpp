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
#include <string>

#include "yy/process.h"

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
