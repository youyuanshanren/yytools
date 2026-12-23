/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   os 进程相关单测：isProcessAlive / listProcesses
 * @file    test_os_proc.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 依赖 /proc 的用例在 Windows 上不适用（与 test_process.cpp 使用 sh 的
 * 约定一致），因此均以 #ifndef _WIN32 隔离。
 ************************************************************************/
#include <cstdlib>
#include <string>

#include "yy/YOs.h"
#include "yy/YProcess.h"

#include "catch.hpp"

TEST_CASE( "isProcessAlive: self and invalid pids" )
{
    CHECK( yy::YOs::isProcessAlive( yy::YOs::pid() ) );

    // pid <= 0 一律非法
    CHECK_FALSE( yy::YOs::isProcessAlive( 0 ) );
    CHECK_FALSE( yy::YOs::isProcessAlive( -1 ) );
    CHECK_FALSE( yy::YOs::isProcessAlive( -12345 ) );

    // 不存在的高位 pid（kill 返回 ESRCH / OpenProcess 失败）
    CHECK_FALSE( yy::YOs::isProcessAlive( 999999999 ) );
}

#ifndef _WIN32
TEST_CASE( "isProcessAlive: running child then killed" )
{
    // 让子进程打印自身 pid 后长睡，父进程在睡眠期间判活
    yy::YProcess p;
    REQUIRE( p.start( "sh", { "-c", "echo $$; sleep 10" } ) );

    int64_t childPid = 0;
    for ( int i = 0; i < 200 && childPid == 0; ++i )
    {
        yy::YOs::sleepMs( 20 );
        const std::string out = p.readAllStdout();
        const size_t nl       = out.find( '\n' );
        if ( nl != std::string::npos )
        {
            childPid = std::strtoll( out.c_str(), nullptr, 10 );
        }
    }
    REQUIRE( childPid > 0 );
    CHECK( yy::YOs::isProcessAlive( childPid ) );

    REQUIRE( p.kill() );
    REQUIRE( p.waitForFinished( 5000 ) );
    // 已回收，进程表里不再存在（pid 复用概率可忽略）
    CHECK_FALSE( yy::YOs::isProcessAlive( childPid ) );
}

TEST_CASE( "isProcessAlive: exited process" )
{
    yy::YProcess p;
    REQUIRE( p.start( "sh", { "-c", "echo $$" } ) );
    REQUIRE( p.waitForFinished( 5000 ) );
    const int64_t childPid =
        std::strtoll( p.readAllStdout().c_str(), nullptr, 10 );
    REQUIRE( childPid > 0 );
    CHECK_FALSE( yy::YOs::isProcessAlive( childPid ) );
}
#endif

TEST_CASE( "listProcesses contains self with non-empty cmdline" )
{
    const std::vector<yy::YProcEntry> procs = yy::YOs::listProcesses();
    REQUIRE_FALSE( procs.empty() );

    const int64_t self = yy::YOs::pid();
    bool found         = false;
    bool hasPpid       = false;
    for ( const auto& e : procs )
    {
        if ( e.pid == self )
        {
            found = true;
            CHECK_FALSE( e.name.empty() );
            CHECK_FALSE( e.cmdline.empty() );
        }
        if ( e.ppid > 0 )
        {
            hasPpid = true;
        }
    }
    CHECK( found );
    CHECK( hasPpid );
}
