/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_ring_buffer.cpp
 * @file    test_ring_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖（T-06 验收）：基本收发顺序、容量取整到 2 的幂、满/空边界
 * （push 满返回 false 不覆盖旧数据）、伪共享防护静态断言、
 * 多线程百万条压测无丢失 / 无重复 / 无撕裂。
 ************************************************************************/

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "yy/YRingBuffer.h"

#include "catch.hpp"

// ---- 伪共享防护的静态验证（验收要求可静态断言）----
static_assert( alignof( yy::SpscRingBuffer<int> ) >= 64,
               "SpscRingBuffer cursors must be cache-line aligned" );

TEST_CASE( "ring buffer basic order" )
{
    yy::SpscRingBuffer<int> q( 8 );

    CHECK( q.capacity() == 8 );
    CHECK( q.empty() );
    CHECK( q.size() == 0 );

    CHECK( q.push( 1 ) );
    CHECK( q.push( 2 ) );
    CHECK( q.push( 3 ) );
    CHECK( q.size() == 3 );

    int v = 0;
    REQUIRE( q.pop( v ) );
    CHECK( v == 1 );
    REQUIRE( q.pop( v ) );
    CHECK( v == 2 );
    CHECK( q.size() == 1 );
    REQUIRE( q.pop( v ) );
    CHECK( v == 3 );

    CHECK( !q.pop( v ) );  // 空边界
    CHECK( q.empty() );
}

TEST_CASE( "ring buffer capacity rounds up to power of two" )
{
    yy::SpscRingBuffer<int> q1( 1 );
    CHECK( q1.capacity() == 1 );

    yy::SpscRingBuffer<int> q2( 5 );
    CHECK( q2.capacity() == 8 );

    yy::SpscRingBuffer<int> q3( 1000 );
    CHECK( q3.capacity() == 1024 );
}

TEST_CASE( "ring buffer full boundary keeps old data" )
{
    yy::SpscRingBuffer<int> q( 4 );

    for ( int i = 0; i < 4; ++i )
    {
        REQUIRE( q.push( i ) );
    }
    // 满：push 失败且不覆盖旧数据
    CHECK( !q.push( 99 ) );
    CHECK( q.size() == 4 );

    int v = 0;
    REQUIRE( q.pop( v ) );
    CHECK( v == 0 );
    // 腾出一个位置后可再入
    REQUIRE( q.push( 4 ) );

    // 顺序保持 1 2 3 4
    for ( int expect = 1; expect <= 4; ++expect )
    {
        REQUIRE( q.pop( v ) );
        CHECK( v == expect );
    }
    CHECK( q.empty() );
}

TEST_CASE( "ring buffer slot reuse wraps" )
{
    yy::SpscRingBuffer<int> q( 2 );
    int v = 0;
    for ( int round = 0; round < 1000; ++round )
    {
        REQUIRE( q.push( round ) );
        REQUIRE( q.push( round ) );
        CHECK( !q.push( round ) );
        REQUIRE( q.pop( v ) );
        REQUIRE( q.pop( v ) );
        CHECK( v == round );
    }
}

TEST_CASE( "ring buffer spsc stress 1M no loss no dup no tear" )
{
    constexpr uint64_t kTotal = 1000000;
    yy::SpscRingBuffer<uint64_t> q( 1024 );

    std::atomic<bool> done { false };
    std::atomic<bool> ok { true };
    uint64_t consumed = 0;

    std::thread producer(
        [ &q ]
        {
            for ( uint64_t i = 1; i <= kTotal; ++i )
            {
                // 序号单调：消费者据此校验无丢失 / 无重复 / 无撕裂
                while ( !q.push( i ) )
                {
                    std::this_thread::yield();
                }
            }
        } );

    std::thread consumer(
        [ &q, &done, &ok, &consumed ]
        {
            uint64_t expect = 1;
            uint64_t v      = 0;
            while ( expect <= kTotal )
            {
                if ( q.pop( v ) )
                {
                    if ( v != expect )
                    {
                        ok.store( false );
                        return;
                    }
                    ++expect;
                }
                else
                {
                    std::this_thread::yield();
                }
            }
            consumed = expect - 1;
            done.store( true );
        } );

    producer.join();
    consumer.join();

    CHECK( ok.load() );
    CHECK( consumed == kTotal );
    CHECK( q.empty() );
}

TEST_CASE( "ring buffer moves non trivial type" )
{
    yy::SpscRingBuffer<std::string> q( 4 );
    std::string big( 512, 'x' );

    REQUIRE( q.push( big ) );
    std::string out;
    REQUIRE( q.pop( out ) );
    CHECK( out.size() == 512 );
    CHECK( out == big );

    // 槽位复用后再次搬运长字符串，验证无残留/无撕裂
    std::string big2( 512, 'y' );
    REQUIRE( q.push( big2 ) );
    REQUIRE( q.pop( out ) );
    CHECK( out == big2 );
}

TEST_CASE( "ring buffer destroy with pending items is safe" )
{
    {
        yy::SpscRingBuffer<std::string> q( 8 );
        REQUIRE( q.push( "a" ) );
        REQUIRE( q.push( "b" ) );
        // 析构会析构未消费元素，不泄漏、不崩溃
    }
    CHECK( true );
}
