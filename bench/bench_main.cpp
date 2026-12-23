/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yytools 微基准主程序：并发积木（无锁队列 / 环形队列 / 对象池）
 *          与日志输出的相对性能基准。结果只用于同一机器、相邻提交间的
 *          相对比较，不得作为跨机器 / 跨编译器的绝对结论。
 * @file    bench_main.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - 用法：./yy_bench [--list] [--filter= substr]
 * - 每个基准输出中位数 / 均值 / min / max / p50 / p95 / p99 / 波动范围
 *   （ns/op）与吞吐量（ops/s），见 bench/yy_bench.h；
 * - 采样批首枚作预热不参与统计（见 bench/yy_bench.h）；
 * - 各基准的操作体均以 DoNotOptimize / volatile 消费结果防剔除。
 ************************************************************************/

#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "yy/YBlockingQueue.h"
#include "yy/YLockFreeQueue.h"
#include "yy/YObjectPool.h"
#include "yy/YRingBuffer.h"

#include "yy_bench.h"

using namespace yy::bench;

// ---- T-20：日志提交路径（异步缓冲，Out_File 不打控制台，只测格式化+入队）----
#define DEFINE_MOD_NAME "bench"
#include "yy/YDebugLog.h"

static void initLogBench()
{
    yy::YMessageLoggerCtrl::setLevel( yy::Level_All );
    yy::YMessageLoggerCtrl::setOutType( yy::Out_File );
    yy::YMessageLoggerCtrl::setSyncType();
}

YY_BENCH( "log.default.submit", 200000, {
    static bool init = []()
    {
        initLogBench();
        return true;
    }();
    (void) init;
    yyInfo( "bench log message 1234567890" );
} );

YY_BENCH( "log.pattern.submit", 200000, {
    static bool init = []()
    {
        initLogBench();
        yy::YMessageLoggerCtrl::setPattern(
            " [%Y-%m-%d %H:%M:%S.%e][%l][%t][%n][%s:%#] %v" );
        return true;
    }();
    (void) init;
    yyInfo( "bench log message 1234567890" );
} );

// ---- T-06：SPSC 无锁环形队列 vs 加锁 YBlockingQueue（try 语义）----
static yy::SpscRingBuffer<int64_t> g_spsc( 1024 );
static yy::YBlockingQueue<int64_t> g_locked( 1024 );

YY_BENCH( "spsc_ring_buffer.push+pop", 2000000, {
    g_spsc.push( 1 );
    int64_t v = 0;
    (void) g_spsc.pop( v );
} );

YY_BENCH( "blocking_queue.try_push+try_pop", 2000000, {
    (void) g_locked.try_push( 1 );
    int64_t v = 0;
    (void) g_locked.try_pop( v );
} );

// ---- T-21：Vyukov MPMC 队列（MPSC 用法）单线程往返 ----
static yy::YMpscQueue<int64_t> g_mpsc( 1024 );

YY_BENCH( "mpsc_queue.push+pop", 2000000, {
    (void) g_mpsc.push( 1 );
    int64_t v = 0;
    (void) g_mpsc.pop( v );
} );

// ---- 多线程 MPSC 吞吐：2 生产者 + 1 消费者（固定总消息数，测墙钟）----
static void mpscMultiThreadBody()
{
    constexpr int kMsgs = 200000;
    yy::YMpscQueue<int64_t> q( 1024 );
    std::atomic<bool> done { false };
    std::thread consumer(
        [ &q, &done ]
        {
            int64_t v = 0;
            int64_t n = 0;
            while ( n < 2 * kMsgs )
            {
                if ( q.pop( v ) )
                {
                    ++n;
                    DoNotOptimize( v );
                }
            }
            done.store( true );
        } );

    std::thread p1(
        [ &q ]
        {
            for ( int i = 0; i < kMsgs; ++i )
            {
                while ( !q.push( i ) )
                {
                }
            }
        } );
    std::thread p2(
        [ &q ]
        {
            for ( int i = 0; i < kMsgs; ++i )
            {
                while ( !q.push( i ) )
                {
                }
            }
        } );

    p1.join();
    p2.join();
    consumer.join();
}

// 多线程基准：iterations 语义为"重复整个场景的次数"，此处固定 1 次大场景
YY_BENCH( "mpsc_queue.2p1c.total", 1, { mpscMultiThreadBody(); } );

// ---- T-18 / T-21：加锁 YObjectPool vs 无锁 YLockFreePool ----
static auto g_objPool  = std::make_shared<yy::YObjectPool<int64_t>>( 16 );
static auto g_lfPool   = yy::YLockFreePool<int64_t>::create( 16 );

YY_BENCH( "object_pool.acquire+release", 2000000, {
    auto h = g_objPool->acquire();
    h.writable() = 1;
    h.release();
} );

YY_BENCH( "lockfree_pool.acquire+release", 2000000, {
    auto h = g_lfPool->acquire();
    h.writable() = 1;
    h.release();
} );

int main( int argc, char** argv )
{
    return yy::bench::main( argc, argv );
}
