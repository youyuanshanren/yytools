/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YProcess 单测：运行真实命令验证 stdout/stderr/退出码/超时/工作目录
 * @file    test_process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - POSIX（sh -c）与 Windows（cmd /C）经 runShell 统一封装，
 *   用例主体保持平台无关；
 * - Windows 无 sleep，用 ping -n N 模拟（N-1 秒）；
 * - 环境变量覆盖 / startDetached 实写验证仅 POSIX（Windows 的
 *   cmd /C 引号语义与 $VAR 展开差异大，单独验证意义有限）。
 ************************************************************************/
#include <cstdio>
#include <string>
#include <vector>

#include "yy/YOs.h"
#include "yy/YProcess.h"
#include "yy/YString.h"
#include "yy/YFs.h"

#include "catch.hpp"

namespace {

/************************************************************************
 * @brief   跨平台 shell 执行（run 便捷封装）
 * @param   script 脚本内容（sh -c / cmd /C 的后半段）
 * @param   out stdout 输出
 * @param   err stderr 输出
 * @param   code 退出码
 * @param   timeoutMs 超时毫秒（-1 不限时）
 * @param   workDir 工作目录（空串不限）
 * @return  bool 与 YProcess::run 一致
 * @remarks POSIX 走 sh -c；Windows 走 cmd /C（CreateProcessA 拼接
 *          命令行，script 不含引号由 winQuoteArg 处理）。
 **********************************************************************/
bool runShell( const std::string& script,
               std::string*         out,
               std::string*         err,
               int*                 code,
               int                  timeoutMs   = -1,
               const std::string&   workDir     = {} )
{
#ifdef _WIN32
    return yy::YProcess::run( "cmd",
                              { "/C", script },
                              out,
                              err,
                              code,
                              timeoutMs,
                              workDir );
#else
    return yy::YProcess::run( "sh",
                              { "-c", script },
                              out,
                              err,
                              code,
                              timeoutMs,
                              workDir );
#endif
}

/************************************************************************
 * @brief   跨平台 sleep 命令（Windows 用 ping -n N 模拟 N-1 秒）
 * @param   seconds 秒数
 * @return  std::string 脚本内容
 **********************************************************************/
std::string sleepScript( int seconds )
{
#ifdef _WIN32
    // ping -n N 发 N 个包，包间隔约 1 秒 → 总时长约 N-1 秒
    return "ping -n " + std::to_string( seconds + 1 ) + " 127.0.0.1 > nul";
#else
    return "sleep " + std::to_string( seconds );
#endif
}

/************************************************************************
 * @brief   跨平台「打印当前目录」脚本（sh: pwd / cmd: cd）
 * @param   dir 期望的目录串（用于断言）
 * @return  std::string 脚本内容
 **********************************************************************/
std::string pwdScript()
{
#ifdef _WIN32
    return "cd";
#else
    return "pwd";
#endif
}

}  // namespace

TEST_CASE( "run captures stdout and exit code 0" )
{
    std::string out, err;
    int code = -1;
    REQUIRE( runShell( "echo hello", &out, &err, &code ) );
    CHECK( code == 0 );
    CHECK( out.find( "hello" ) != std::string::npos );
    CHECK( err.empty() );
}

TEST_CASE( "run captures non-zero exit code" )
{
    std::string out, err;
    int code = 0;
    REQUIRE( runShell( "exit 7", &out, &err, &code ) );
    CHECK( code == 7 );
}

TEST_CASE( "run captures stderr separately" )
{
    std::string out, err;
    int code = -1;
#ifdef _WIN32
    REQUIRE( runShell( "echo to-stdout & echo to-stderr 1>&2",
                       &out,
                       &err,
                       &code ) );
#else
    REQUIRE( runShell( "echo to-stdout; echo to-stderr 1>&2",
                       &out,
                       &err,
                       &code ) );
#endif
    CHECK( out.find( "to-stdout" ) != std::string::npos );
    CHECK( out.find( "to-stderr" ) == std::string::npos );
    CHECK( err.find( "to-stderr" ) != std::string::npos );
    CHECK( code == 0 );
}

TEST_CASE( "merge stderr into stdout" )
{
    yy::ProcessOptions opts;
    opts.mergeStderr = true;
    yy::YProcess p;
#ifdef _WIN32
    REQUIRE( p.start( "cmd", { "/C", "echo out & echo err 1>&2" }, opts ) );
#else
    REQUIRE( p.start( "sh", { "-c", "echo out; echo err 1>&2" }, opts ) );
#endif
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
    CHECK_FALSE( runShell( sleepScript( 5 ), &out, &err, &code, 200 ) );
    CHECK( code == -1 );  // 超时标记
}

TEST_CASE( "start nonexistent program returns false" )
{
    yy::YProcess p;
    CHECK_FALSE( p.start( "no_such_binary_xyz_12345", {} ) );
}

TEST_CASE( "run respects working directory" )
{
    std::string out, err;
    int code = -1;
#ifdef _WIN32
    // Windows 无 /tmp：借 YTempDir 造一个真实目录
    yy::YTempDir dir( "", "yy_proc_test_" );
    REQUIRE( dir.ok() );
    REQUIRE(
        runShell( pwdScript(), &out, &err, &code, -1, dir.path() ) );
    CHECK( code == 0 );
    CHECK( out.find( dir.path() ) != std::string::npos );
#else
    REQUIRE( runShell( "pwd", &out, &err, &code, -1, "/tmp" ) );
    CHECK( code == 0 );
    CHECK( out.find( "/tmp" ) != std::string::npos );
#endif
}

TEST_CASE( "terminate then wait" )
{
    yy::YProcess p;
#ifdef _WIN32
    REQUIRE( p.start( "cmd", { "/C", sleepScript( 10 ) } ) );
#else
    REQUIRE( p.start( "sh", { "-c", "sleep 10" } ) );
#endif
    CHECK( p.isRunning() );
    REQUIRE( p.terminate() );
    REQUIRE( p.waitForFinished( 3000 ) );
    CHECK_FALSE( p.isRunning() );
}

#ifndef _WIN32
TEST_CASE( "child process environment override via setEnvironment" )
{
    yy::YProcess p;
    p.setEnvironment( { { "YY_TEST_FOO", "bar baz" },
                        { "YY_TEST_NUM", "42" } } );
    REQUIRE( p.start( "sh", { "-c", "echo $YY_TEST_FOO; echo $YY_TEST_NUM" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.exitCode() == 0 );
    CHECK( p.readAllStdout() == "bar baz\n42\n" );
}

TEST_CASE( "child process environment cleared" )
{
    REQUIRE( yy::YOs::envSet( "YY_TEST_INHERIT", "should-vanish" ) );

    yy::YProcess p;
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
    yy::YProcess p;
    p.setEnvironment( { { "YY_TEST_A", "1" } } );

    yy::ProcessOptions opts;
    opts.environment[ "YY_TEST_B" ] = "2";
    REQUIRE( p.start( "sh", { "-c", "echo $YY_TEST_A$YY_TEST_B" }, opts ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.readAllStdout() == "12\n" );
}

TEST_CASE( "setWorkingDir applies to subsequent start" )
{
    yy::YProcess p;
    p.setWorkingDir( "/tmp" );
    REQUIRE( p.start( "sh", { "-c", "pwd" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    CHECK( p.readAllStdout().find( "/tmp" ) != std::string::npos );
}

TEST_CASE( "startDetached spawns a process that outlives the call" )
{
    const std::string marker =
        "/tmp/yy_detached_" + std::to_string( yy::YOs::pid() ) + ".txt";
    std::remove( marker.c_str() );

    yy::YProcess p;
    // 用 shellQuote 保证路径/命令拼接安全
    const std::string script =
        "sleep 0.2; echo done > " + yy::shellQuote( marker );
    REQUIRE( p.startDetached( "sh", { "-c", script } ) );

    bool written = false;
    for ( int i = 0; i < 100 && !written; ++i )
    {
        yy::YOs::sleepMs( 50 );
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
    yy::YProcess p;
    CHECK( p.startDetached( "no_such_binary_xyz_12345", {} ) );
}
#endif  // !defined( _WIN32 )
