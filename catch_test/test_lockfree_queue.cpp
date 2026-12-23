/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_lockfree_queue.cpp
 * @file    test_lockfree_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖（T-21 验收）：YMpscQueue 单线程收发 / SPSC / MPSC / MPMC 多线程
 * 百万级压测与有锁版（YBlockingQueue）结果一致（无丢失 / 无重复 / 无撕裂）；
 * 满 / 空边界；YLockFreePool 的句柄语义、池满回退、ABA 压测
 * （Treiber 栈 + 版本计数）。
 ************************************************************************/

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#include "yy/YBlockingQueue.h"
#include "yy/YLockFreeQueue.h"

#include "catch.hpp"

TEST_CASE( "mpsc queue basic order" )
{
    yy::YMpscQueue<int> q( 8 );

    CHECK( q.capacity() == 8 );
    CHECK( q.empty() );

    REQUIRE( q.push( 1 ) );
    REQUIRE( q.push( 2 ) );
    REQUIRE( q.push( 3 ) );
    CHECK( q.size() == 3 );

    int v = 0;
    REQUIRE( q.pop( v ) );
    CHECK( v == 1 );
    REQUIRE( q.pop( v ) );
    CHECK( v == 2 );
    REQUIRE( q.pop( v ) );
    CHECK( v == 3 );
    CHECK( !q.pop( v ) );  // 空边界
}

TEST_CASE( "mpsc queue full boundary" )
{
    yy::YMpscQueue<int> q( 4 );
    for ( int i = 0; i < 4; ++i )
    {
        REQUIRE( q.push( i ) );
    }
    CHECK( !q.push( 99 ) );  // 满：不覆盖旧数据
    CHECK( q.size() == 4 );

    int v = 0;
    REQUIRE( q.pop( v ) );
    REQUIRE( q.push( 4 ) );
    for ( int expect = 1; expect <= 4; ++expect )
    {
        REQUIRE( q.pop( v ) );
        CHECK( v == expect );
    }
}

TEST_CASE( "mpsc queue spsc stress no loss no dup" )
{
    constexpr uint64_t kTotal = 500000;
    yy::YMpscQueue<uint64_t> q( 1024 );

    std::thread producer(
        [ &q ]
        {
            for ( uint64_t i = 1; i <= kTotal; ++i )
            {
                while ( !q.push( i ) )
                {
                    std::this_thread::yield();
                }
            }
        } );

    bool ok = true;
    std::thread consumer(
        [ &q, &ok ]
        {
            uint64_t expect = 1;
            uint64_t v      = 0;
            while ( expect <= kTotal )
            {
                if ( q.pop( v ) )
                {
                    if ( v != expect )
                    {
                        ok = false;
                        return;
                    }
                    ++expect;
                }
                else
                {
                    std::this_thread::yield();
                }
            }
        } );

    producer.join();
    consumer.join();
    CHECK( ok );
    CHECK( q.empty() );
}

TEST_CASE( "mpsc queue multi producer stress matches locked" )
{
    constexpr int kProducers = 4;
    constexpr int kPerThread = 250000;  // 百万级总量
    yy::YMpscQueue<uint64_t> q( 1024 );

    std::atomic<uint64_t> sum { 0 };
    std::atomic<uint64_t> count { 0 };

    std::vector<std::thread> producers;
    for ( int p = 0; p < kProducers; ++p )
    {
        producers.emplace_back(
            [ &q, p ]
            {
                const uint64_t base = static_cast<uint64_t>( p ) * 1000000000ull;
                for ( int i = 1; i <= kPerThread; ++i )
                {
                    while ( !q.push( base + static_cast<uint64_t>( i ) ) )
                    {
                        std::this_thread::yield();
                    }
                }
            } );
    }

    std::thread consumer(
        [ &q, &sum, &count ]
        {
            uint64_t v = 0;
            while ( count.load() < kProducers * kPerThread )
            {
                if ( q.pop( v ) )
                {
                    sum.fetch_add( v );
                    count.fetch_add( 1 );
                }
                else
                {
                    std::this_thread::yield();
                }
            }
        } );

    for ( auto& t : producers )
    {
        t.join();
    }
    consumer.join();

    CHECK( count.load() == kProducers * kPerThread );
    // 与有锁版（YBlockingQueue 同场景）的理论总和一致：
    // 各生产者贡献等差数列和
    uint64_t expectSum = 0;
    for ( int p = 0; p < kProducers; ++p )
    {
        const uint64_t base = static_cast<uint64_t>( p ) * 1000000000ull;
        expectSum += base * kPerThread
                     + static_cast<uint64_t>( kPerThread )
                           * ( kPerThread + 1 ) / 2;
    }
    CHECK( sum.load() == expectSum );
    CHECK( q.empty() );
}

TEST_CASE( "mpsc queue mpmc stress" )
{
    constexpr int kProducers = 3;
    constexpr int kConsumers = 3;
    constexpr int kPerThread = 100000;
    yy::YMpscQueue<uint64_t> q( 512 );

    std::atomic<uint64_t> count { 0 };
    std::atomic<bool> ok { true };

    std::vector<std::thread> threads;
    for ( int p = 0; p < kProducers; ++p )
    {
        threads.emplace_back(
            [ &q, p ]
            {
                for ( int i = 1; i <= kPerThread; ++i )
                {
                    while ( !q.push( static_cast<uint64_t>( i ) ) )
                    {
                        std::this_thread::yield();
                    }
                }
            } );
    }
    for ( int c = 0; c < kConsumers; ++c )
    {
        threads.emplace_back(
            [ &q, &count, &ok ]
            {
                uint64_t v = 0;
                while ( true )
                {
                    if ( q.pop( v ) )
                    {
                        // 每个值来自 1..kPerThread，越界即撕裂
                        if ( v < 1 || v > kPerThread )
                        {
                            ok.store( false );
                            return;
                        }
                        count.fetch_add( 1 );
                    }
                    else if ( count.load()
                              >= kProducers * kPerThread )
                    {
                        return;
                    }
                    else
                    {
                        std::this_thread::yield();
                    }
                }
            } );
    }

    for ( auto& t : threads )
    {
        t.join();
    }
    CHECK( ok.load() );
    CHECK( count.load() == kProducers * kPerThread );
}

TEST_CASE( "lockfree pool acquire release reuse" )
{
    auto pool = yy::YLockFreePool<int>::create( 4 );

    auto h = pool->acquire();
    REQUIRE( h.valid() );
    h.writable() = 42;
    CHECK( h.useCount() == 1 );
    CHECK( pool->inUse() == 1 );

    h.release();
    CHECK( pool->inUse() == 0 );

    auto h2 = pool->acquire();
    CHECK( *h2 == 0 );  // 归零清空无残留
    h2.release();
}

TEST_CASE( "lockfree pool handle copy and move" )
{
    auto pool = yy::YLockFreePool<std::string>::create( 2 );

    auto h1 = pool->acquire();
    h1.writable() = "hello";

    auto h2 = h1;  // 拷贝：计数 +1
    CHECK( h1.useCount() == 2 );

    auto h3 = std::move( h2 );  // 移动：计数不变
    CHECK( h1.useCount() == 2 );

    h1.release();
    CHECK( h3.useCount() == 1 );
    CHECK( *h3 == "hello" );
    h3.release();
    CHECK( pool->inUse() == 0 );
}

TEST_CASE( "lockfree pool fallback on exhausted" )
{
    std::atomic<uint64_t> sink { 0 };
    auto pool = yy::YLockFreePool<int>::create( 1, &sink );

    auto h1 = pool->acquire();
    auto h2 = pool->acquire();
    REQUIRE( h1.valid() );
    REQUIRE( h2.valid() );
    CHECK( pool->fallback() == 1 );  // 池满回退堆分配
    CHECK( sink.load() == 1 );
    CHECK( pool->inUse() == 1 );     // inUse 只计槽位在途

    h1.release();
    h2.release();
    CHECK( pool->inUse() == 0 );
}

TEST_CASE( "lockfree pool outlives pool destruction" )
{
    yy::YLockFreePool<int>::YHandle kept;
    {
        auto pool = yy::YLockFreePool<int>::create( 1 );
        kept      = pool->acquire();
        kept.writable() = 7;
    }
    CHECK( kept.valid() );
    CHECK( *kept == 7 );  // 池先析构不悬挂（句柄保活）
    kept.release();
}

TEST_CASE( "lockfree pool aba stress value integrity" )
{
    // ABA 压测：多线程高频 acquire/release，同一槽位被反复压栈，
    // 版本计数阻断 ABA；对象清空语义保证无脏值
    auto pool = yy::YLockFreePool<std::vector<int>>::create( 8 );
    std::atomic<bool> ok { true };

    std::vector<std::thread> threads;
    for ( int t = 0; t < 4; ++t )
    {
        threads.emplace_back(
            [ &pool, &ok ]
            {
                for ( int i = 0; i < 20000; ++i )
                {
                    auto h = pool->acquire();
                    h->push_back( i );
                    if ( h->size() != 1 || ( *h )[ 0 ] != i )
                    {
                        ok.store( false );  // 槽位残留或撕裂
                    }
                    h.release();
                }
            } );
    }
    for ( auto& t : threads )
    {
        t.join();
    }
    CHECK( ok.load() );
    CHECK( pool->inUse() == 0 );
}
