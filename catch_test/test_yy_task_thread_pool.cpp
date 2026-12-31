/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_task_thread_pool.cpp
 * @file    test_yy_task_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <thread>
#include <vector>

#include "yy/YDebugLog.h"
#include "yy/YTaskThreadPool.h"

#ifdef DEFINE_MOD_NAME
#undef DEFINE_MOD_NAME  // 头文件已给过默认值 "M"，这里覆盖为本模块名
#endif
#define DEFINE_MOD_NAME "test_thread_pool"
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

void fun1( int slp )
{
    printf( "  hello, fun1 !  \n" );
    if ( slp > 0 )
    {
        printf( " ======= fun1 sleep %d  =========  \n", slp );
        std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    }
}

struct gfun
{
    int operator()( int n )
    {
        printf( "%d  hello, gfun !  \n", n );
        return 42;
    }
};

class A
{
public:
    static int afun( int n = 0 )
    {
        std::cout << n << "  hello, afun !  " << std::endl;
        return n;
    }

    static std::string bfun( int n, std::string str, char c )
    {
        std::cout << n << "  hello, bfun !  " << str.c_str() << "  " << (int)c
                  << "  " << std::endl;
        return str;
    }

    static int cfun()
    {
        std::random_device r;
        std::default_random_engine e1( r() );
        std::uniform_int_distribution<int> uniformDist( 1, 6666 );
        return uniformDist( e1 );
    }
};

TEST_CASE( "case 1" )
{
    string test = "abcdefdhighj";
    auto& pool  = YTaskThreadPool::getDefaultQueue();
    pool.startRun( 2 );

    auto f1 = []() { fun1( 100 ); };
    TaskWork task1;
    task1 = f1;

    pool.pushBack( task1 );
    pool.pushBack( []() { fun1( 200 ); } );
    pool.pushBack( f1 );

    for ( char i = 0; i < 10; i++ )
    {
        test[ i ] = i;
        pool.pushBack(
            [ = ]()
            {
                this_thread::sleep_for( chrono::microseconds( 1 ) );
                auto str = to_string( i );
                yyInfo( "%s %s", str.c_str(), test.c_str() );
            } );
    }
    this_thread::sleep_for( chrono::microseconds( 100 ) );

    auto ff = pool.commit( gfun {}, 0 );
    auto gg = pool.commit( &A::cfun );

    for ( int i = 0; i < 50; i++ )
    {
        pool.pushBack( [ = ]() { fun1( i * 100 ); } );
    }

    yyInfo( "gg.get: %d, ff.get : %d", gg.get(), ff.get() );
    future<std::string> gh = pool.commit( A::bfun, 9998, "mult args", 123 );
    yyInfo( "gh: %s", gh.get().c_str() );
    auto zz = pool.commit( []() -> int { return A::cfun(); } );
    yyInfo( "zz:%d", zz.get() );
    pool.waitStop();
    CHECK( 1 == 1 );
}

namespace {

using namespace std::chrono_literals;

// 占住全部 worker 的闸门任务：block == true 期间循环空转
struct Blocker
{
    std::atomic_bool block { true };
    TaskWork work()
    {
        return [ this ]
        {
            while ( block.load() )
            {
                std::this_thread::sleep_for( 2ms );
            }
        };
    }
};

}  // namespace

TEST_CASE( "case 2: 默认配置向后兼容（无界队列）" )
{
    ThreadPoolConfig cfg;
    CHECK( cfg.queue_capacity == 0 );
    CHECK( cfg.policy == YSaturationPolicy::kCallerRuns );

    YTaskThreadPool pool( cfg );
    pool.startRun( 2 );
    CHECK( pool.getQueueCapacity() == 0 );
    CHECK( pool.getSaturationPolicy() == YSaturationPolicy::kCallerRuns );

    // 无界队列下 pushBack 恒成功，永不触发饱和
    for ( int i = 0; i < 10000; ++i )
    {
        CHECK( pool.pushBack( [ i ] {} ) );
    }
    auto stats = pool.getStats();
    CHECK( stats.tasks_saturated == 0 );
    CHECK( stats.tasks_submitted == 10000 );
    pool.waitStop();
}

TEST_CASE( "case 3: 有界队列 kCallerRuns 背压" )
{
    ThreadPoolConfig cfg;
    cfg.thread_num     = 1;
    cfg.queue_capacity = 4;
    cfg.policy         = YSaturationPolicy::kCallerRuns;

    YTaskThreadPool pool( cfg );
    pool.startRun();

    Blocker blocker;
    pool.pushBack( blocker.work() );                 // 占住唯一 worker
    std::this_thread::sleep_for( 20ms );

    // 队列容量 4 已被占满后，pushBack 应在调用线程同步执行
    std::atomic<int> executed { 0 };
    for ( int i = 0; i < 4; ++i )
    {
        CHECK( pool.pushBack( [ i ] {} ) );          // 入队
    }
    // 第 5 个起队列满（4 个还在排队未被消费），调用者执行
    CHECK( pool.pushBack( [ &executed ] { executed.fetch_add( 1 ); } ) );
    CHECK( executed.load() == 1 );

    auto stats = pool.getStats();
    CHECK( stats.tasks_saturated >= 1 );

    blocker.block = false;
    pool.waitStop();
    // 排队的 4 个最终执行
    CHECK( pool.getStats().tasks_completed >= 4 );
}

TEST_CASE( "case 4: 有界队列 kDiscardNewest / kAbort / kDiscardOldest" )
{
    // kDiscardNewest：满则拒收本次任务
    {
        ThreadPoolConfig cfg;
        cfg.queue_capacity = 2;
        cfg.policy         = YSaturationPolicy::kDiscardNewest;
        YTaskThreadPool pool( cfg );
        pool.startRun( 1 );

        Blocker blocker;
        pool.pushBack( blocker.work() );
        std::this_thread::sleep_for( 20ms );

        CHECK( pool.pushBack( [ ] {} ) );
        CHECK( pool.pushBack( [ ] {} ) );
        CHECK_FALSE( pool.pushBack( [ ] {} ) );  // 满，拒收

        blocker.block = false;
        pool.waitStop();
        CHECK( pool.getStats().tasks_saturated == 1 );
    }

    // kAbort：满则抛异常
    {
        ThreadPoolConfig cfg;
        cfg.queue_capacity = 1;
        cfg.policy         = YSaturationPolicy::kAbort;
        YTaskThreadPool pool( cfg );
        pool.startRun( 1 );

        Blocker blocker;
        pool.pushBack( blocker.work() );
        std::this_thread::sleep_for( 20ms );

        CHECK( pool.pushBack( [ ] {} ) );
        CHECK_THROWS_AS( pool.pushBack( [ ] {} ), std::runtime_error );
        // commit 在 kAbort 满队列下同样抛异常
        CHECK_THROWS_AS( pool.commit( [ ] {} ), std::runtime_error );

        blocker.block = false;
        pool.waitStop();
    }

    // kDiscardOldest：满则丢最老，新任务入队
    {
        ThreadPoolConfig cfg;
        cfg.queue_capacity = 2;
        cfg.policy         = YSaturationPolicy::kDiscardOldest;
        YTaskThreadPool pool( cfg );
        pool.startRun( 1 );

        Blocker blocker;
        pool.pushBack( blocker.work() );
        std::this_thread::sleep_for( 20ms );

        std::atomic<int> oldest { 99 };
        std::atomic<int> newest { 99 };
        pool.pushBack( [ &oldest ] { oldest = 1; } );
        pool.pushBack( [ &newest ] { newest = 1; } );
        pool.pushBack( [ &newest ] { newest = 1; } );  // 挤掉 oldest

        blocker.block = false;
        pool.waitStop();
        CHECK( oldest.load() == 99 );
        CHECK( newest.load() == 1 );
        CHECK( pool.getStats().tasks_saturated == 1 );
    }
}

TEST_CASE( "case 5: kBlock 阻塞等待，worker 消费后放行" )
{
    ThreadPoolConfig cfg;
    cfg.queue_capacity = 2;
    cfg.policy         = YSaturationPolicy::kBlock;
    YTaskThreadPool pool( cfg );
    pool.startRun( 1 );  // 单 worker：任务确定性地堆积

    Blocker blocker;
    pool.pushBack( blocker.work() );  // 占住唯一 worker
    std::this_thread::sleep_for( 20ms );

    CHECK( pool.pushBack( [ ] {} ) );  // 入队 1/2
    CHECK( pool.pushBack( [ ] {} ) );  // 入队 2/2，队列满

    // 队列已满：第三次 pushBack 阻塞，直到 worker 放行腾出空位后入队
    std::atomic<int> third_done { 0 };
    std::thread blocked_push(
        [ &pool, &third_done ]
        {
            CHECK( pool.pushBack(
                [ &third_done ] { third_done = 1; } ) );
        } );
    // 此时释放 worker：blocker 完成 -> 队列消费 -> kBlock 等待者入队
    std::this_thread::sleep_for( 20ms );
    blocker.block = false;
    blocked_push.join();

    pool.waitStop();
    // blocker + 2 个排队的 + 第 3 个（kBlock 放行）= 4
    CHECK( pool.getStats().tasks_completed >= 4 );
    CHECK( third_done.load() == 1 );
    CHECK( pool.getStats().tasks_saturated >= 1 );
}

TEST_CASE( "case 6: pushFront 不受容量限制（插队语义优先）" )
{
    ThreadPoolConfig cfg;
    cfg.queue_capacity = 1;
    cfg.policy         = YSaturationPolicy::kAbort;  // pushBack 满会抛
    YTaskThreadPool pool( cfg );
    pool.startRun( 1 );

    Blocker blocker;
    pool.pushBack( blocker.work() );
    std::this_thread::sleep_for( 20ms );

    pool.pushBack( [ ] {} );
    // 队列满（容量 1），pushBack 抛异常，但 pushFront 必须能插入
    CHECK_NOTHROW( pool.pushFront( [ ] {} ) );
    CHECK_NOTHROW( pool.pushFront( [ ] {} ) );
    CHECK( pool.getTaskNum() >= 2 );

    blocker.block = false;
    pool.waitStop();
}

TEST_CASE( "case 7: getStats 计数正确性（并发提交）" )
{
    YTaskThreadPool pool( 4 );

    constexpr int kTasks = 100000;
    std::atomic<int> count { 0 };
    std::vector<std::future<void>> futs;
    futs.reserve( kTasks );
    for ( int i = 0; i < kTasks; ++i )
    {
        futs.push_back( pool.commit(
            [ &count ]
            {
                count.fetch_add( 1, std::memory_order_relaxed );
            } ) );
    }
    for ( auto& f : futs )
    {
        f.get();
    }

    auto stats = pool.getStats();
    CHECK( stats.tasks_submitted == kTasks );
    CHECK( stats.tasks_completed == kTasks );
    CHECK( stats.total_workers == 4 );
    CHECK( stats.active_workers == 0 );
    CHECK( stats.queue_depth == 0 );
    CHECK( count.load() == kTasks );
    pool.waitStop();
}

TEST_CASE( "case 8: worker 异常被捕获并计入 stats，池继续工作" )
{
    YTaskThreadPool pool( 1 );

    std::atomic<int> after { 0 };
    pool.pushBack(
        [ & ]
        {
            throw std::runtime_error( "boom in task" );
        } );
    pool.pushBack(
        [ &after ]
        {
            after = 1;
        } );

    // 等两个任务被消费
    for ( int i = 0; i < 200 && pool.getTaskNum() > 0; ++i )
    {
        std::this_thread::sleep_for( 5ms );
    }

    auto stats = pool.getStats();
    CHECK( stats.exceptions_caught >= 1 );
    CHECK( stats.last_exception.find( "task exception" )
           != std::string::npos );
    CHECK( after.load() == 1 );  // 异常任务不拖垮后续任务
    pool.waitStop();
}

TEST_CASE( "case 9: shutdown / shutdownNow / awaitTermination" )
{
    {
        // shutdown：等同 tryStop，已排队任务执行完
        YTaskThreadPool pool( 1 );
        std::atomic<int> done { 0 };
        for ( int i = 0; i < 50; ++i )
        {
            pool.pushBack(
                [ &done ]
                {
                    std::this_thread::sleep_for( 2ms );
                    done.fetch_add( 1 );
                } );
        }
        CHECK( pool.shutdown() == true );
        CHECK( pool.shutdown() == false );  // 二次 shutdown 返回 false
        CHECK( pool.isStop() );
        CHECK( done.load() == 0 );  // 异步场景：shutdown 返回时任务未执行完
        pool.waitStop();            // 跑完剩余队列并 join
        CHECK( done.load() == 50 );
    }

    {
        // shutdownNow：清空队列，返回丢弃数；在途任务不受影响
        YTaskThreadPool pool( 1 );
        Blocker blocker;
        pool.pushBack( blocker.work() );
        std::this_thread::sleep_for( 20ms );

        for ( int i = 0; i < 100; ++i )
        {
            pool.pushBack( [ i ] { FAIL( "不应执行" ); } );
        }

        size_t discarded = pool.shutdownNow();
        CHECK( discarded == 100 );
        CHECK( pool.isStop() );
        blocker.block = false;
        CHECK( pool.awaitTermination( 3s ) == true );
    }

    {
        // awaitTermination 超时返回 false
        YTaskThreadPool pool( 1 );
        Blocker blocker;
        pool.pushBack( blocker.work() );
        CHECK( pool.awaitTermination( 50ms ) == false );
        blocker.block = false;
        pool.waitStop();
    }
}

TEST_CASE( "case 10: shutdownNow 后被丢弃任务的 future 报错" )
{
    YTaskThreadPool pool( 1 );
    Blocker blocker;
    pool.pushBack( blocker.work() );
    std::this_thread::sleep_for( 20ms );

    auto f = pool.commit( []() { return 42; } );
    pool.shutdownNow();
    blocker.block = false;

    bool threw = false;
    try
    {
        (void) f.get();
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
    pool.waitStop();
}

TEST_CASE( "case 11: 停止后 commit 同步执行（旧行为回归）" )
{
    YTaskThreadPool pool( 2 );
    pool.tryStop();

    int executed = 0;
    auto f = pool.commit(
        [ &executed ]
        {
            executed = 1;
            return 21;
        } );
    CHECK( executed == 1 );
    CHECK( f.get() == 21 );
    auto stats = pool.getStats();
    CHECK( stats.tasks_completed == 1 );  // 同步执行也计数
    pool.waitStop();
}

TEST_CASE( "stopped pool rejects async push and can restart" )
{
    YTaskThreadPool pool( 1 );
    pool.waitStop();

    CHECK( !pool.pushBack( []() {} ) );
    pool.pushFront( []() {} );
    CHECK( pool.getTaskNum() == 0 );

    auto syncFuture = pool.commit( []() { return 42; } );
    CHECK( syncFuture.get() == 42 );

    pool.startRun( 1 );
    CHECK_FALSE( pool.isStop() );
    CHECK( pool.pushBack( []() {} ) );
    pool.waitStop();
}