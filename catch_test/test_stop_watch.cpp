/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YStopWatch / YScopeTimer 单测：单调性、restart 返回值、超时判断、
 *          作用域回调触发
 * @file    test_stop_watch.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

#include "yy/YStopWatch.h"

#include "catch.hpp"

TEST_CASE( "stopwatch elapsed is monotonic and positive" )
{
    yy::YStopWatch sw;
    int64_t t0 = sw.elapsed();
    std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    int64_t t1 = sw.elapsed();
    CHECK( t1 >= t0 );
    CHECK( t1 >= 15 );  // 留足调度余量，避免 CI 抖动误判
    CHECK( sw.elapsedUs() >= sw.elapsed() * 1000 - 1000 );
    CHECK( sw.elapsedNs() >= sw.elapsedUs() * 1000 - 1000 );
}

TEST_CASE( "stopwatch restart returns previous elapsed" )
{
    yy::YStopWatch sw;
    std::this_thread::sleep_for( std::chrono::milliseconds( 15 ) );
    int64_t before = sw.restart();
    CHECK( before >= 10 );
    // restart 后重新从零计时
    int64_t after = sw.elapsed();
    CHECK( after < before );
}

TEST_CASE( "stopwatch start resets" )
{
    yy::YStopWatch sw;
    std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
    sw.start();
    CHECK( sw.elapsed() < 5 );
}

TEST_CASE( "stopwatch hasExpired" )
{
    yy::YStopWatch sw;
    CHECK_FALSE( sw.hasExpired( 1000 ) );
    std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    CHECK( sw.hasExpired( 10 ) );
    CHECK_FALSE( sw.hasExpired( 100000 ) );
}

TEST_CASE( "scoped timer fires callback with name and positive elapsed" )
{
    std::string got_name;
    int64_t got_us = -1;
    {
        yy::YScopeTimer t( "my_scope",
                          [ & ]( const std::string& name, int64_t us )
                          {
                              got_name = name;
                              got_us   = us;
                          } );
        std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
    }
    CHECK( got_name == "my_scope" );
    CHECK( got_us >= 0 );
}

TEST_CASE( "scoped timer default ctor prints without crash" )
{
    // 默认回调向 stderr 打印，只验证不崩溃、析构正常
    {
        yy::YScopeTimer t( "default_print" );
        (void)t;
    }
    CHECK( true );
}
