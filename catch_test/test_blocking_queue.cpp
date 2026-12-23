/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YBlockingQueue 单测：基本入队出队、有界阻塞、超时、close 唤醒与
 *          排空、无界模式、多生产者多消费者正确性
 * @file    test_blocking_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#include "yy/YBlockingQueue.h"

#include "catch.hpp"

TEST_CASE( "basic push pop" )
{
    yy::YBlockingQueue<int> q( 4 );
    CHECK( q.push( 1 ) );
    CHECK( q.push( 2 ) );
    CHECK( q.size() == 2 );
    int v = 0;
    CHECK( q.pop( v ) );
    CHECK( v == 1 );
    CHECK( q.pop( v ) );
    CHECK( v == 2 );
    CHECK( q.empty() );
}

TEST_CASE( "try_push full returns false" )
{
    yy::YBlockingQueue<int> q( 2 );
    CHECK( q.try_push( 1 ) );
    CHECK( q.try_push( 2 ) );
    CHECK_FALSE( q.try_push( 3 ) );  // 满
    int v = 0;
    CHECK( q.try_pop( v ) );
    CHECK( v == 1 );
    CHECK( q.try_push( 3 ) );  // 腾出空间后可入队
}

TEST_CASE( "pop timeout on empty queue" )
{
    yy::YBlockingQueue<int> q( 4 );
    int v = 0;
    auto t0 = std::chrono::steady_clock::now();
    CHECK_FALSE( q.pop( v, 50 ) );  // 空队列超时
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - t0 )
                       .count();
    CHECK( elapsed >= 40 );
    CHECK( elapsed < 1000 );  // 不应无限等待
}

TEST_CASE( "push timeout on full queue" )
{
    yy::YBlockingQueue<int> q( 1 );
    CHECK( q.push( 1 ) );
    auto t0 = std::chrono::steady_clock::now();
    CHECK_FALSE( q.push( 2, 50 ) );  // 满队列超时
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - t0 )
                       .count();
    CHECK( elapsed >= 40 );
}

TEST_CASE( "close wakes blocked consumer and drains remaining" )
{
    yy::YBlockingQueue<int> q( 8 );
    q.push( 10 );
    q.push( 20 );

    std::atomic<int> popped { 0 };
    std::thread consumer( [ & ]()
                          {
                              int v = 0;
                              while ( q.pop( v ) )
                              {
                                  ++popped;
                              }
                          } );

    std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    // consumer 已排空队列并阻塞等待
    CHECK( popped.load() == 2 );
    q.close();  // 唤醒并终止
    consumer.join();
    CHECK( popped.load() == 2 );
    // 关闭后 push 失败，pop 立即失败
    CHECK_FALSE( q.push( 30 ) );
    int v = 0;
    CHECK_FALSE( q.pop( v ) );
}

TEST_CASE( "bounded blocking handoff between threads" )
{
    yy::YBlockingQueue<int> q( 1 );  // 容量 1，强制交替
    std::atomic<bool> producer_done { false };
    std::thread producer( [ & ]()
                          {
                              for ( int i = 0; i < 100; ++i )
                              {
                                  q.push( i );  // 会阻塞等待消费
                              }
                              producer_done = true;
                              q.close();
                          } );

    int expected = 0;
    int v        = 0;
    while ( q.pop( v ) )
    {
        CHECK( v == expected );
        ++expected;
    }
    producer.join();
    CHECK( expected == 100 );
    CHECK( producer_done.load() );
}

TEST_CASE( "mpmc correctness" )
{
    constexpr int kProducers = 4;
    constexpr int kConsumers = 4;
    constexpr int kPerProd   = 1000;

    yy::YBlockingQueue<int> q( 64 );

    std::vector<std::thread> producers;
    for ( int p = 0; p < kProducers; ++p )
    {
        producers.emplace_back( [ &, p ]()
                                {
                                    for ( int i = 0; i < kPerProd; ++i )
                                    {
                                        q.push( p * kPerProd + i );
                                    }
                                } );
    }
    // 消费者必须与生产者并发运行：队列容量只有 64，
    // 若先 join 生产者再启动消费者，生产者填满队列后会永久阻塞。
    std::set<int> received;
    std::mutex set_mtx;
    std::vector<std::thread> consumers;
    for ( int c = 0; c < kConsumers; ++c )
    {
        consumers.emplace_back( [ & ]()
                                {
                                    int v = 0;
                                    while ( q.pop( v ) )
                                    {
                                        std::lock_guard<std::mutex> lk( set_mtx );
                                        received.insert( v );
                                    }
                                } );
    }
    for ( auto& t : producers )
    {
        t.join();
    }
    q.close();  // 生产完毕后关闭，消费者排空后退出
    for ( auto& t : consumers )
    {
        t.join();
    }

    CHECK( received.size() == static_cast<size_t>( kProducers * kPerProd ) );
    CHECK( *received.begin() == 0 );
    CHECK( *received.rbegin() == kProducers * kPerProd - 1 );
}

TEST_CASE( "unbounded mode never blocks on push" )
{
    yy::YBlockingQueue<int> q( 0 );  // 无界
    for ( int i = 0; i < 10000; ++i )
    {
        CHECK( q.try_push( i ) );  // 永不失败
    }
    CHECK( q.size() == 10000 );
    int v = 0;
    CHECK( q.pop( v ) );
    CHECK( v == 0 );
}
