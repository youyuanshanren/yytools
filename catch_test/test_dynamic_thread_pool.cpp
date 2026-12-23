/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YDynamicThreadPool 单元测试
 * @file    test_dynamic_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <random>
#include <thread>
#include <vector>

#include "yy/YDebugLog.h"
#include "yy/YDynamicThreadPool.h"

#ifdef DEFINE_MOD_NAME
#undef DEFINE_MOD_NAME
#endif
#define DEFINE_MOD_NAME "test_dyn_pool"
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

using namespace std::chrono_literals;

TEST_CASE( "动态池：构造即创建 core 个 worker" )
{
    YDynamicThreadPool pool( 2, 4, 100 );
    auto stats = pool.getStats();
    CHECK( stats.total_workers == 2 );
    CHECK( stats.tasks_submitted == 0 );
}

TEST_CASE( "动态池：基本 commit 正确性" )
{
    YDynamicThreadPool pool( 2, 4, 64 );

    std::atomic<int> sum { 0 };
    std::vector<std::future<void>> futs;
    for ( int i = 1; i <= 100; ++i )
    {
        futs.push_back( pool.commit(
            [ &sum, i ] { sum.fetch_add( i ); } ) );
    }
    for ( auto& f : futs )
    {
        f.get();
    }
    CHECK( sum.load() == 5050 );

    auto stats = pool.getStats();
    // kCallerRuns 饱和任务由调用线程直接消化（计入 saturated，不入队）
    CHECK( stats.tasks_submitted + stats.tasks_saturated == 100 );
    // completed 计数在 worker 的 task() 返回后才递增，与 future 就绪
    // 存在指令级滞后；短暂轮询等计数稳定（仅用于观测的统计，
    // 不引入锁/屏障成本）
    for ( int i = 0; i < 200 && stats.tasks_completed < 100; ++i )
    {
        std::this_thread::sleep_for( 1ms );
        stats = pool.getStats();
    }
    CHECK( stats.tasks_completed == 100 );
}

TEST_CASE( "动态池：有界队列扩容到 max_threads" )
{
    // 容量大 + 阈值高，先压满队列再观察 worker 数是否上升
    YDynamicThreadPool pool( 1, 8, 1000, YSaturationPolicy::kBlock, 5s, 50 );

    std::atomic<int> running { 0 };
    std::atomic<bool> release { false };
    std::mutex gate_mtx;
    std::condition_variable gate_cv;

    // 占住唯一 core worker：一个长任务
    pool.pushBack(
        [ & ]
        {
            running.fetch_add( 1 );
            std::unique_lock<std::mutex> ul( gate_mtx );
            gate_cv.wait( ul, [ & ] { return release.load(); } );
            running.fetch_sub( 1 );
        } );

    // 塞满队列（不消费）：占用超过 50% 阈值，应扩容出更多 worker
    for ( int i = 0; i < 800; ++i )
    {
        pool.pushBack( [ & ] {} );
    }

    // 等待扩容发生
    for ( int i = 0; i < 100 && pool.getStats().total_workers < 2; ++i )
    {
        std::this_thread::sleep_for( 10ms );
    }
    CHECK( pool.getStats().total_workers > 1 );
    CHECK( pool.getStats().total_workers <= 8 );

    release = true;
    gate_cv.notify_all();
    pool.shutdownNow();
    CHECK( pool.awaitTermination( 3s ) == true );
}

TEST_CASE( "动态池：空闲超过 keep_alive 后缩容回 core" )
{
    YDynamicThreadPool pool( 1, 4, 1000, YSaturationPolicy::kBlock, 100ms, 10 );

    // 压入一批短任务触发扩容
    for ( int i = 0; i < 200; ++i )
    {
        pool.pushBack( [ i ] { std::atomic_thread_fence(
                                 std::memory_order_acq_rel ); } );
    }
    // 等任务消费完
    for ( int i = 0; i < 200 && pool.getTaskNum() > 0; ++i )
    {
        std::this_thread::sleep_for( 5ms );
    }
    uint32_t peak = pool.getStats().total_workers;

    // 空闲 100ms * 3，超线程应已退出
    std::this_thread::sleep_for( 400ms );
    uint32_t after = pool.getStats().total_workers;

    CHECK( after <= peak );
    CHECK( after >= 1 );
    // 空闲后回落到 core（=1）；括号包裹避免 Catch2 链式比较限制
    CHECK( ( after <= 1 || peak == 1 ) );

    pool.shutdown();
    CHECK( pool.awaitTermination( 3s ) == true );
}

TEST_CASE( "动态池：扩缩容并发下任务不丢不重" )
{
    YDynamicThreadPool pool( 2, 6, 500, YSaturationPolicy::kBlock, 50ms, 60 );

    constexpr int kTasks = 5000;
    std::atomic<int> count { 0 };
    std::vector<std::future<void>> futs;
    futs.reserve( kTasks );

    std::atomic<bool> stop_submitter { false };
    // 提交线程与 worker 并发跑，制造扩缩容竞争
    std::thread submitter(
        [ & ]
        {
            for ( int i = 0; i < kTasks; ++i )
            {
                futs.push_back( pool.commit(
                    [ &count ]
                    {
                        count.fetch_add( 1 );
                        std::this_thread::sleep_for( 20us );
                    } ) );
                if ( ( i & 63 ) == 0 )
                {
                    std::this_thread::sleep_for( 100us );
                }
            }
            stop_submitter = true;
        } );

    submitter.join();
    for ( auto& f : futs )
    {
        f.get();
    }
    CHECK( count.load() == kTasks );
    CHECK( pool.getStats().tasks_completed == kTasks );

    pool.shutdownNow();
    CHECK( pool.awaitTermination( 3s ) == true );
}

TEST_CASE( "动态池：shutdownNow 丢弃任务且 future 报错" )
{
    // core=max=1：唯一 worker 被占住，扩容不会发生（total==max），
    // 积压任务确定性地留在队列里等待被 shutdownNow 丢弃
    YDynamicThreadPool pool( 1, 1, 1000 );

    std::atomic<bool> block { true };
    pool.pushBack(
        [ & ]
        {
            while ( block.load() )
            {
                std::this_thread::sleep_for( 5ms );
            }
        } );

    // 占住唯一 worker 后积压任务（FAIL 捕获器本身不会被执行）
    std::atomic<int> leaked { 0 };
    for ( int i = 0; i < 100; ++i )
    {
        pool.pushBack( [ &leaked ] { leaked.fetch_add( 1 ); } );
    }
    std::this_thread::sleep_for( 20ms );

    auto lost = pool.commit( []() { return 42; } );  // 停止前提交
    size_t discarded = pool.shutdownNow();
    block = false;

    CHECK( discarded >= 100 );
    CHECK( leaked.load() == 0 );  // 丢弃的任务一个都没执行
    bool threw = false;
    try
    {
        lost.get();
    }
    catch ( const std::future_error& )
    {
        threw = true;
    }
    catch ( ... )
    {
        threw = true;
    }
    CHECK( threw );

    CHECK( pool.awaitTermination( 3s ) == true );
}

TEST_CASE( "动态池：停止后 commit 同步执行" )
{
    YDynamicThreadPool pool( 1, 1, 8 );
    pool.shutdown();
    CHECK( pool.isStop() );

    int executed = 0;
    auto f = pool.commit(
        [ &executed ]
        {
            executed = 1;
            return 7;
        } );
    CHECK( executed == 1 );
    CHECK( f.get() == 7 );
}

TEST_CASE( "动态池：饱和策略 kDiscardNewest / kAbort / kDiscardOldest" )
{
    // kDiscardNewest：满则拒收
    {
        YDynamicThreadPool pool( 1, 1, 4, YSaturationPolicy::kDiscardNewest );
        std::atomic<bool> block { true };
        pool.pushBack(
            [ & ]
            {
                while ( block.load() )
                    std::this_thread::sleep_for( 5ms );
            } );
        std::this_thread::sleep_for( 10ms );  // worker 被占住

        bool ok_all = true;
        int accepted = 0;
        for ( int i = 0; i < 10; ++i )
        {
            if ( pool.pushBack( [ i ] {} ) )
            {
                ++accepted;
            }
        }
        // 容量 4：1 个执行中 + 最多 4 个入队
        CHECK( accepted <= 5 );
        CHECK( pool.getStats().tasks_saturated >= 10 - accepted );
        block = false;
        pool.shutdownNow();
        (void) ok_all;
    }

    // kAbort：满则抛异常
    {
        YDynamicThreadPool pool( 1, 1, 2, YSaturationPolicy::kAbort );
        std::atomic<bool> block { true };
        pool.pushBack(
            [ & ]
            {
                while ( block.load() )
                    std::this_thread::sleep_for( 5ms );
            } );
        std::this_thread::sleep_for( 10ms );

        pool.pushBack( [ ] {} );
        pool.pushBack( [ ] {} );
        CHECK_THROWS_AS( pool.pushBack( [ ] {} ), std::runtime_error );
        block = false;
        pool.shutdownNow();
    }

    // kDiscardOldest：满则丢最老
    {
        YDynamicThreadPool pool( 1, 1, 2, YSaturationPolicy::kDiscardOldest );
        std::atomic<bool> block { true };
        pool.pushBack(
            [ & ]
            {
                while ( block.load() )
                    std::this_thread::sleep_for( 5ms );
            } );
        std::this_thread::sleep_for( 10ms );

        std::atomic<int> first { 0 };
        std::atomic<int> last { 0 };
        pool.pushBack(
            [ &first ] { first = 1; } );  // 会被挤掉
        pool.pushBack( [ &last ] { last = 1; } );
        pool.pushBack( [ &last ] { last = 1; } );  // 挤掉 first

        block = false;
        pool.shutdown();
        CHECK( pool.awaitTermination( 3s ) == true );
        CHECK( first.load() == 0 );
        CHECK( last.load() == 1 );
    }
}