/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_object_pool.cpp
 * @file    test_object_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖（T-18 验收）：稳态分配次数为 0（分配计数钩子断言）、
 * 槽位地址终身稳定、池满回退与统计、reset() 定制点优先级
 * （T::reset() > *p = T{} > 析构重建）、跨线程归还、
 * 池先于句柄析构的安全性（shared_ptr 生命周期兜底）。
 ************************************************************************/

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "yy/YObjectPool.h"

#include "catch.hpp"

namespace {

/// 分配计数钩子：统计真实堆分配（placement new 不经过 operator new）
struct AllocCounted
{
    static std::atomic<int> heapAllocs;
    static std::atomic<int> live;

    int v = 0;

    AllocCounted() { ++live; }
    explicit AllocCounted( int x ) : v( x ) { ++live; }
    ~AllocCounted() { --live; }

    AllocCounted( const AllocCounted& o ) : v( o.v ) { ++live; }

    AllocCounted& operator=( const AllocCounted& ) = default;

    static void* operator new( std::size_t )
    {
        ++heapAllocs;
        return ::operator new( sizeof( AllocCounted ) );
    }

    static void operator delete( void* p ) { ::operator delete( p ); }
};

std::atomic<int> AllocCounted::heapAllocs { 0 };
std::atomic<int> AllocCounted::live { 0 };

/// 带 reset() 成员的类型：验证定制点优先级第一档
struct WithReset
{
    int resetCalls = 0;
    int v          = 0;

    void reset()
    {
        ++resetCalls;
        v = 0;
    }
};

/// 无 reset() 但可移动赋值：验证定制点优先级第二档（*p = T{}）
struct AssignableOnly
{
    int v = 0;
};

/// 无 reset() 且不可赋值：验证定制点优先级第三档（析构重建）
struct RebuildOnly
{
    const int tag;
    explicit RebuildOnly( int t = 0 ) : tag( t ) {}
};

}  // namespace

TEST_CASE( "object pool basic acquire release" )
{
    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 4 );

    auto h = pool->acquire();
    REQUIRE( h.valid() );
    CHECK( h.useCount() == 1 );
    CHECK( pool->inUse() == 1 );

    h->v = 42;
    const void* addr1 = &( *h );

    h.release();
    CHECK( pool->inUse() == 0 );
    CHECK( pool->recycled() == 1 );

    auto h2 = pool->acquire();
    CHECK( &( *h2 ) == addr1 );  // 槽位地址终身稳定
    CHECK( h2->v == 0 );         // 归零即清空，无残留

    h2.release();
    // 槽位对象随池存活（稳态设计：复用不析构），池析构才回收
    CHECK( AllocCounted::live == 1 );
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool steady state zero allocations" )
{
    const int before = AllocCounted::heapAllocs.load();

    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 2 );
    const int afterCreate = AllocCounted::heapAllocs.load();

    // 稳态循环：acquire / release 反复，不再触发堆分配
    for ( int i = 0; i < 10000; ++i )
    {
        auto h = pool->acquire();
        h->v   = i;
        h.release();
    }

    CHECK( AllocCounted::heapAllocs.load() == afterCreate );
    CHECK( AllocCounted::heapAllocs.load() >= before );
    CHECK( pool->recycled() == 10000 );
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool fallback on pool full" )
{
    std::atomic<uint64_t> sink { 0 };
    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>(
        1, &sink );

    auto h1 = pool->acquire();
    REQUIRE( h1.valid() );
    CHECK( pool->fallback() == 0 );

    // 池满：回退堆分配，计 fallback（本池 + 总线级 sink）
    auto h2 = pool->acquire( 7 );
    REQUIRE( h2.valid() );
    CHECK( h2->v == 7 );
    CHECK( pool->fallback() == 1 );
    CHECK( sink.load() == 1 );
    // inUse 只计槽位在途；回退堆对象不计（与 YFramePool 形态 A 一致）
    CHECK( pool->inUse() == 1 );

    h1.release();
    h2.release();
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool reset customization priority" )
{
    // 第一档：T::reset()
    {
        auto pool = std::make_shared<yy::YObjectPool<WithReset>>( 1 );
        auto h    = pool->acquire();
        h->resetCalls = 1;
        h->v          = 5;
        h.release();

        auto h2 = pool->acquire();
        // 归还时 + 复用取用时各走一次 T::reset()（与 YFramePool 语义一致）
        CHECK( h2->resetCalls >= 2 );
        CHECK( h2->v == 0 );
        h2.release();
    }

    // 第二档：*p = T{}
    {
        auto pool = std::make_shared<yy::YObjectPool<AssignableOnly>>( 1 );
        auto h    = pool->acquire();
        h->v      = 9;
        h.release();

        auto h2 = pool->acquire();
        CHECK( h2->v == 0 );  // T{} 赋值清空
        h2.release();
    }

    // 第三档：析构重建（无 reset / 无赋值）
    {
        auto pool = std::make_shared<yy::YObjectPool<RebuildOnly>>( 1 );
        auto h    = pool->acquire( 3 );
        CHECK( h->tag == 3 );
        h.release();

        auto h2 = pool->acquire();
        CHECK( h2->tag == 0 );  // 全新构造
        h2.release();
    }
}

TEST_CASE( "object pool handle copy shares refcount" )
{
    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 1 );

    auto h1 = pool->acquire();
    yy::YObjectPool<AllocCounted>::YHandle h2 = h1;
    CHECK( h1.useCount() == 2 );
    CHECK( h2.useCount() == 2 );
    CHECK( pool->inUse() == 1 );  // 同一槽位只计一次

    h1.release();
    CHECK( h2.useCount() == 1 );
    h2.release();
    CHECK( pool->inUse() == 0 );
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool cross thread acquire release" )
{
    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 4 );
    constexpr int kIters = 5000;

    std::thread producer(
        [ &pool ]
        {
            for ( int i = 0; i < kIters; ++i )
            {
                auto h = pool->acquire( i );
                h->v   = i;
                h.release();
            }
        } );

    std::thread consumer(
        [ &pool ]
        {
            for ( int i = 0; i < kIters; ++i )
            {
                auto h = pool->acquire();
                h.release();
            }
        } );

    producer.join();
    consumer.join();

    CHECK( pool->inUse() == 0 );
    CHECK( pool->recycled() == 2 * kIters );
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool outlives pool destruction" )
{
    yy::YObjectPool<AllocCounted>::YHandle kept;
    {
        auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 1 );
        kept      = pool->acquire();
        kept->v   = 11;
        // pool 指针在此作用域销毁：句柄持有 shared_ptr 兜底
    }

    CHECK( kept.valid() );
    CHECK( kept->v == 11 );  // 池销毁后对象仍可用，不悬挂
    kept.release();          // 最后一个引用归零：正常回收
    CHECK( AllocCounted::live == 0 );
}

TEST_CASE( "object pool acquire with args rebuilds" )
{
    auto pool = std::make_shared<yy::YObjectPool<AllocCounted>>( 1 );

    auto h1 = pool->acquire( 5 );
    CHECK( h1->v == 5 );
    const void* addr = &( *h1 );
    h1.release();

    auto h2 = pool->acquire( 8 );
    CHECK( h2->v == 8 );
    CHECK( &( *h2 ) == addr );  // 同槽位复用
    h2.release();
    pool.reset();
    CHECK( AllocCounted::live == 0 );
}
