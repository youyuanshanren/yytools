/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::LoopTaskQueue 循环任务队列测试
 * @file    test_yy_loop_task_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 15:00
 * **********************************************************************
 * @remarks
 * 覆盖：基本周期执行 / 每任务独立间隔 / 动态移除 / 异常隔离 /
 *       并发增删 / 回调内自删除 / stop 语义与重启 / 启动前注册与析构。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

#include "yy/loop_task_queue.h"

#define DEFINE_MOD_NAME "test_loop_task_queue"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std::chrono_literals;
using namespace yy;

// 带超时的轮询等待，避免异步执行未落定导致误判
template <class Pred>
static bool waitUntil( Pred pred, std::chrono::milliseconds timeout = 5000ms )
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while ( !pred() )
    {
        if ( std::chrono::steady_clock::now() > deadline )
        {
            return false;
        }
        std::this_thread::sleep_for( 1ms );
    }
    return true;
}

// 1. 基本周期执行：intervalms=0 每圈执行；stop 后计数不再增长
TEST_CASE( "loop_task_queue basic periodic" )
{
    LoopTaskQueue queue;
    std::atomic<int> count { 0 };
    auto id = queue.addTask( [ & ] { count.fetch_add( 1 ); } );
    REQUIRE( id != 0 );
    REQUIRE( queue.taskCount() == 1 );
    REQUIRE( !queue.isRunning() );

    queue.start();
    REQUIRE( waitUntil( [ & ] { return count.load() >= 5; } ) );
    REQUIRE( queue.isRunning() );
    queue.stop();
    REQUIRE( !queue.isRunning() );
    const auto snapshot = count.load();
    std::this_thread::sleep_for( 30ms );
    REQUIRE( count.load() == snapshot );
}

// 2. 每任务独立间隔：快任务执行次数显著多于慢任务
TEST_CASE( "loop_task_queue per task interval" )
{
    LoopTaskQueue queue;
    std::atomic<int> fast { 0 };
    std::atomic<int> slow { 0 };
    queue.addTask( [ & ] { fast.fetch_add( 1 ); }, 20 );
    // Windows 默认定时器精度约 15.6ms，20ms/60ms 会被量化成相近的节拍，
    // 慢任务间隔取 100ms（5:1）才能稳定区分快慢，不受该精度影响
    queue.addTask( [ & ] { slow.fetch_add( 1 ); }, 100 );
    queue.start();
    REQUIRE( waitUntil( [ & ] { return slow.load() >= 3; } ) );
    queue.stop();
    // 20ms 对 100ms，快任务次数应至少为慢任务的 2 倍（留裕量防抖动）
    REQUIRE( fast.load() >= slow.load() * 2 );
    REQUIRE( slow.load() >= 3 );
}

// 3. 动态移除：removeTask / taskCount / 不存在的 id
TEST_CASE( "loop_task_queue remove task" )
{
    LoopTaskQueue queue;
    std::atomic<int> c1 { 0 };
    std::atomic<int> c2 { 0 };
    auto id1 = queue.addTask( [ & ] { c1.fetch_add( 1 ); } );
    auto id2 = queue.addTask( [ & ] { c2.fetch_add( 1 ); } );
    REQUIRE( queue.taskCount() == 2 );

    queue.start();
    REQUIRE( waitUntil( [ & ] { return c1.load() >= 3 && c2.load() >= 3; } ) );
    REQUIRE( queue.removeTask( id1 ) );
    REQUIRE( queue.taskCount() == 1 );
    const auto snapshot = c1.load();
    REQUIRE( waitUntil( [ & ] { return c2.load() >= snapshot + 3; } ) );
    std::this_thread::sleep_for( 20ms );
    REQUIRE( c1.load() == snapshot );  // 已移除：不再执行

    REQUIRE( !queue.removeTask( id1 ) );    // 重复移除
    REQUIRE( !queue.removeTask( 99999 ) );  // 不存在的 id
    REQUIRE( queue.removeTask( id2 ) );
    REQUIRE( queue.taskCount() == 0 );
    queue.stop();
}

// 4. 异常隔离：抛异常任务不影响其他任务，errors 计数
TEST_CASE( "loop_task_queue exception isolation" )
{
    LoopTaskQueue queue;
    std::atomic<int> good { 0 };
    queue.addTask( [] { throw std::runtime_error( "boom" ); } );
    queue.addTask( [ & ] { good.fetch_add( 1 ); } );
    queue.start();
    REQUIRE( waitUntil( [ & ] { return good.load() >= 3; } ) );
    queue.stop();
    auto st = queue.stats();
    REQUIRE( st.errors >= 3 );
    REQUIRE( st.executed >= 3 );
}

// 5. 运行中多线程并发增删：无崩溃、最终状态一致
TEST_CASE( "loop_task_queue concurrent add remove" )
{
    LoopTaskQueue queue;
    std::atomic<int> executed { 0 };
    queue.start();

    constexpr int T = 4, M = 50;
    std::vector<std::thread> workers;
    // Catch2 的 REQUIRE 只能在测试主线程断言（其结果收集器非线程安全，
    // 在子线程断言会破坏内部状态，MSVC 上表现为堆损坏 0xC0000374），
    // 因此子线程里只记录失败次数，断言统一回到主线程做。
    std::atomic<int> remove_fail { 0 };
    for ( int t = 0; t < T; ++t )
    {
        workers.emplace_back(
            [ & ]
            {
                std::vector<std::uint64_t> ids;
                for ( int i = 0; i < M; ++i )
                {
                    ids.push_back(
                        queue.addTask( [ & ] { executed.fetch_add( 1 ); } ) );
                }
                for ( auto id : ids )
                {
                    if ( !queue.removeTask( id ) )
                    {
                        remove_fail.fetch_add( 1 );
                    }
                }
            } );
    }
    for ( auto& th : workers )
    {
        th.join();
    }
    REQUIRE( remove_fail.load() == 0 );
    REQUIRE( queue.taskCount() == 0 );
    queue.stop();  // 先停在途任务，再对比统计，避免竞态
    REQUIRE( queue.stats().executed
             == static_cast<std::uint64_t>( executed.load() ) );
}

// 6. 回调内自删除：恰好执行一次
TEST_CASE( "loop_task_queue self remove" )
{
    LoopTaskQueue queue;
    std::atomic<int> count { 0 };
    std::uint64_t id = 0;
    id               = queue.addTask(
        [ & ]
        {
            count.fetch_add( 1 );
            queue.removeTask( id );
        } );
    queue.start();  // 注册先于启动，回调执行时 id 必已赋值
    REQUIRE( waitUntil( [ & ] { return count.load() == 1; } ) );
    std::this_thread::sleep_for( 30ms );
    REQUIRE( count.load() == 1 );
    REQUIRE( queue.taskCount() == 0 );
    queue.stop();
}

// 7. stop 等待当前任务完成、幂等、stop 后可重启
TEST_CASE( "loop_task_queue stop and restart" )
{
    LoopTaskQueue queue;
    std::atomic<bool> started { false };
    std::atomic<bool> finished { false };
    std::atomic<int> count { 0 };
    queue.addTask(
        [ & ]
        {
            started.store( true );
            std::this_thread::sleep_for( 100ms );
            finished.store( true );
            count.fetch_add( 1 );
        } );
    queue.start();
    REQUIRE( waitUntil( [ & ] { return started.load(); } ) );
    queue.stop();  // 应等待当前任务跑完
    REQUIRE( finished.load() );
    REQUIRE( count.load() == 1 );
    queue.stop();  // 幂等
    REQUIRE( !queue.isRunning() );

    queue.start();  // 重启：到期任务立即再执行
    REQUIRE( waitUntil( [ & ] { return count.load() >= 2; } ) );
    queue.stop();
}

// 8. start 前注册的任务启动后正常执行；析构自动停止
TEST_CASE( "loop_task_queue pre register and auto stop" )
{
    std::atomic<int> count { 0 };
    {
        LoopTaskQueue queue;
        queue.addTask( [ & ] { count.fetch_add( 1 ); }, 5 );
        REQUIRE( !queue.isRunning() );
        std::this_thread::sleep_for( 20ms );
        REQUIRE( count.load() == 0 );  // 未 start：不执行
        queue.start();
        REQUIRE( waitUntil( [ & ] { return count.load() >= 3; } ) );
    }  // 析构自动 stop
    const auto snapshot = count.load();
    std::this_thread::sleep_for( 30ms );
    REQUIRE( count.load() == snapshot );
}