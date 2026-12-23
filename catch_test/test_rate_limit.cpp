/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_rate_limit.cpp
 * @file    test_rate_limit.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：初始满桶 / 突发耗尽 / 拒绝路径 / 容量校验 / 重置 / 按速率补充。
 ************************************************************************/

#include <chrono>
#include <thread>

#include "yy/YRateLimit.h"

#include "catch.hpp"

TEST_CASE( "token bucket burst and reject" )
{
    yy::YTokenBucket bucket( 1000.0, 2.0 );
    CHECK( bucket.rate() == Approx( 1000.0 ) );
    CHECK( bucket.capacity() == Approx( 2.0 ) );

    // 初始满桶：连续 2 次成功，第 3 次立即失败
    CHECK( bucket.tryAcquire() );
    CHECK( bucket.tryAcquire() );
    CHECK_FALSE( bucket.tryAcquire() );
    CHECK_FALSE( bucket.allow() );

    // n == 0 视为成功且不消耗令牌
    CHECK( bucket.tryAcquire( 0 ) );
    CHECK( bucket.available() >= 0.0 );
    CHECK( bucket.available() <= bucket.capacity() );
}

TEST_CASE( "token bucket rate disabled" )
{
    yy::YTokenBucket bucket( 0.0, 1.0 );
    CHECK_FALSE( bucket.tryAcquire() );
    CHECK_FALSE( bucket.allow() );
    CHECK_FALSE( bucket.acquire( 1 ) );
    CHECK( bucket.available() == 0.0 );
}

TEST_CASE( "token bucket capacity guard" )
{
    yy::YTokenBucket bucket( 10.0, 2.0 );

    // 单次需求超过桶容量：acquire 立即失败，不会死等
    const auto begin = std::chrono::steady_clock::now();
    CHECK_FALSE( bucket.acquire( 3 ) );
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    CHECK( elapsed < std::chrono::seconds( 1 ) );
}

TEST_CASE( "token bucket reset" )
{
    yy::YTokenBucket bucket( 1.0, 1.0 );
    CHECK( bucket.tryAcquire() );
    CHECK_FALSE( bucket.tryAcquire() );

    bucket.reset();
    CHECK( bucket.tryAcquire() );
}

TEST_CASE( "token bucket refill by elapsed time" )
{
    // 1000 个/秒，容量 1：消耗后 10ms 至少补回 1 个（有上限）
    yy::YTokenBucket bucket( 1000.0, 1.0 );
    CHECK( bucket.tryAcquire() );
    std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
    CHECK( bucket.tryAcquire() );
}
