/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::detail::FramePool / yy::Frame 核心语义测试
 * @file    test_yy_frame_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks
 * 覆盖：槽位复用 / 池满回退堆分配 / 对象内部 buffer 跨帧保留 / 就地清空 /
 *       Frame<T> 稳态零分配 / shared_ptr 形态只剩控制块分配 / 句柄晚于池析构 /
 *       不可赋值 T 的重建路径 / 多线程并发取放。
 ************************************************************************/

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <new>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "yy/frame_pool.h"

#define DEFINE_MOD_NAME "test_frame_pool"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;

// ---- 全局分配计数（仅在显式打开的临界区内统计，避免影响 Catch 自身）----
// ASan/TSan 会自行接管全局 new/delete，此时本文件的替换实现会与它冲突
// （alloc-dealloc-mismatch），故开启 sanitizer 时跳过计数用例。
#if defined( __SANITIZE_ADDRESS__ ) || defined( __SANITIZE_THREAD__ )
#define YY_ALLOC_COUNTING 0
#else
#define YY_ALLOC_COUNTING 1
#endif

#if YY_ALLOC_COUNTING
static std::atomic<bool> g_counting { false };
static std::atomic<long> g_new_total { 0 };  // 临界区内 operator new 调用次数
static std::atomic<long> g_new_net { 0 };    // 临界区结束时的净增（应回到 0）

void* operator new( std::size_t n )
{
    if ( g_counting.load( std::memory_order_relaxed ) )
    {
        g_new_total.fetch_add( 1, std::memory_order_relaxed );
        g_new_net.fetch_add( 1, std::memory_order_relaxed );
    }
    void* p = std::malloc( n == 0 ? 1 : n );
    if ( !p )
    {
        throw std::bad_alloc();
    }
    return p;
}

void operator delete( void* p ) noexcept
{
    if ( g_counting.load( std::memory_order_relaxed ) && p )
    {
        g_new_net.fetch_sub( 1, std::memory_order_relaxed );
    }
    std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept
{
    operator delete( p );
}
#endif  // YY_ALLOC_COUNTING

// 带 reset() 的帧：回收走 reset，容器 capacity 保留
struct Image
{
    std::vector<int> buf;
    int tag = 0;

    void reset()
    {
        buf.clear();
        tag = 0;
    }
};

// 无 reset 且不可赋值：只能析构重建（仍复用槽位内存）
struct Locked
{
    std::unique_ptr<int> p;
    int v = 0;

    Locked() = default;

    explicit Locked( int x )
        : p( std::make_unique<int>( x ) )
        , v( x )
    {
    }

    Locked( const Locked& )            = delete;
    Locked& operator=( const Locked& ) = delete;
    Locked( Locked&& )                 = delete;
    Locked& operator=( Locked&& )      = delete;
};

TEST_CASE( "frame pool slot reuse" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 4 );

    std::vector<std::shared_ptr<Image>> keep;
    std::vector<Image*> first;
    for ( int i = 0; i < 4; ++i )
    {
        keep.push_back( pool->acquire() );
        first.push_back( keep.back().get() );
    }
    REQUIRE( pool->inUse() == 4 );
    REQUIRE( pool->slots() == 4 );
    REQUIRE( std::set<Image*>( first.begin(), first.end() ).size() == 4 );

    keep.clear();
    REQUIRE( pool->inUse() == 0 );
    REQUIRE( pool->recycled() == 4 );
    REQUIRE( pool->slots() == 4 );  // 槽位不销毁，等待复用

    std::vector<Image*> again;
    std::vector<std::shared_ptr<Image>> keep2;
    for ( int i = 0; i < 4; ++i )
    {
        keep2.push_back( pool->acquire() );
        again.push_back( keep2.back().get() );
    }
    REQUIRE( std::set<Image*>( again.begin(), again.end() ).size() == 4 );
    for ( auto* p : again )
    {
        REQUIRE( std::find( first.begin(), first.end(), p ) != first.end() );
    }
}

TEST_CASE( "frame pool keeps inner buffer" )
{
    auto pool        = std::make_shared<detail::FramePool<Image>>( 2 );
    const int* data0 = nullptr;
    {
        auto f = pool->acquire();
        f->buf.resize( 1 << 12 );
        f->tag = 99;
        data0  = f->buf.data();
    }
    REQUIRE( pool->recycled() == 1 );
    {
        auto f = pool->acquire();
        // 就地清空：上一帧内容不可见，但容器 buffer 未释放
        REQUIRE( f->buf.empty() );
        REQUIRE( f->tag == 0 );
        f->buf.resize( 1 << 12 );
        REQUIRE( f->buf.data() == data0 );
    }
}

TEST_CASE( "frame pool falls back to heap when exhausted" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 2 );
    std::vector<std::shared_ptr<Image>> keep;
    for ( int i = 0; i < 5; ++i )
    {
        keep.push_back( pool->acquire() );
    }
    REQUIRE( pool->slots() == 2 );
    REQUIRE( pool->fallback() == 3 );
    REQUIRE( pool->inUse() == 2 );  // 回退的堆帧不占槽位
    for ( int i = 0; i < 5; ++i )
    {
        keep[ i ]->tag = i;
    }
    for ( int i = 0; i < 5; ++i )
    {
        REQUIRE( keep[ i ]->tag == i );
    }
    keep.clear();
    REQUIRE( pool->inUse() == 0 );
    REQUIRE( pool->recycled() == 2 );
}

TEST_CASE( "frame pool reconstructs non-assignable type" )
{
    auto pool = std::make_shared<detail::FramePool<Locked>>( 2 );
    // PoolPolicy 走「析构 + 重建」路径：kReuse=false
    REQUIRE_FALSE( detail::PoolPolicy<Locked>::kReuse );
    std::vector<std::shared_ptr<Locked>> keep;
    keep.push_back( pool->acquire() );
    Locked* raw = keep.back().get();
    keep.clear();
    auto f2 = pool->acquire( 7 );
    REQUIRE( f2->p != nullptr );
    REQUIRE( f2->v == 7 );
    REQUIRE( f2.get() == raw );  // 复用同一槽位
}

TEST_CASE( "frame pool threaded acquire release" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 16 );
    std::vector<std::thread> ts;
    for ( int t = 0; t < 8; ++t )
    {
        ts.emplace_back(
            [ pool, t ]()
            {
                std::vector<std::shared_ptr<Image>> keep;
                for ( int i = 0; i < 200; ++i )
                {
                    keep.push_back( pool->acquire() );
                    keep.back()->tag = t * 1000 + i;
                    if ( keep.size() > 4 )
                    {
                        keep.erase( keep.begin() );
                    }
                }
            } );
    }
    for ( auto& th : ts )
    {
        th.join();
    }
    REQUIRE( pool->inUse() == 0 );
    REQUIRE( pool->slots() <= 16 );
}

#if YY_ALLOC_COUNTING
// 以下两个用例依赖替换全局 operator new 来计数，sanitizer 构建下不参与编译
TEST_CASE( "frame handle is allocation free at steady state" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 8 );
    // 预热：把槽位建出来
    {
        std::vector<Frame<Image>> warm;
        for ( int i = 0; i < 8; ++i )
        {
            warm.push_back( pool->acquireFrame() );
        }
        warm.clear();
    }
    REQUIRE( pool->slots() == 8 );

    g_new_total.store( 0 );
    g_new_net.store( 0 );
    g_counting.store( true );
    for ( int i = 0; i < 1000; ++i )
    {
        Frame<Image> f   = pool->acquireFrame();
        f.writable().tag = i;
        Frame<Image> g   = f;  // 拷贝仅原子 +1
        if ( g->tag != i )
        {
            g_counting.store( false );
            FAIL( "frame content mismatch" );
        }
    }
    g_counting.store( false );

    REQUIRE( g_new_net.load() == 0 );
    REQUIRE( g_new_total.load() == 0 );  // 稳态零分配
    REQUIRE( pool->inUse() == 0 );
    REQUIRE( pool->fallback() == 0 );
}

TEST_CASE( "shared frame only allocates control block" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 8 );
    {
        auto warm = pool->acquire();
    }
    g_new_total.store( 0 );
    g_new_net.store( 0 );
    g_counting.store( true );
    for ( int i = 0; i < 100; ++i )
    {
        auto f     = pool->acquire();
        f->tag     = i;
        auto alias = std::static_pointer_cast<const Image>( f );
        if ( alias->tag != f->tag )
        {
            g_counting.store( false );
            FAIL( "alias mismatch" );
        }
    }
    g_counting.store( false );
    REQUIRE( g_new_net.load() == 0 );
    REQUIRE( g_new_total.load() == 100 );  // 只剩 shared_ptr 控制块
    REQUIRE( pool->inUse() == 0 );
}
#endif  // YY_ALLOC_COUNTING

TEST_CASE( "frame outlives pool owner" )
{
    Frame<Image> held;
    {
        auto pool           = std::make_shared<detail::FramePool<Image>>( 2 );
        held                = pool->acquireFrame();
        held.writable().tag = 7;
        held.writable().buf.resize( 16 );
    }
    // 池的最后一个外部引用已走，但句柄仍持有池 -> 安全可读
    REQUIRE( held.valid() );
    REQUIRE( held->tag == 7 );
    REQUIRE( held.useCount() == 1 );
    held.reset();
    REQUIRE_FALSE( held.valid() );
}

TEST_CASE( "frame toShared keeps slot alive" )
{
    auto pool         = std::make_shared<detail::FramePool<Image>>( 2 );
    const Image* seen = nullptr;
    {
        auto f           = pool->acquireFrame();
        f.writable().tag = 31;
        auto sp          = f.toShared();
        REQUIRE( f.useCount() == 2 );  // Frame + holder
        seen = sp.get();
        f.reset();
        REQUIRE( pool->inUse() == 1 );  // holder 仍在，槽位未归还
        REQUIRE( seen->tag == 31 );
    }
    REQUIRE( pool->inUse() == 0 );
}

TEST_CASE( "frame handle grows pool beyond capacity" )
{
    auto pool = std::make_shared<detail::FramePool<Image>>( 2 );
    std::vector<Frame<Image>> held;
    for ( int i = 0; i < 5; ++i )
    {
        held.push_back( pool->acquireFrame() );
        held.back().writable().tag = i;
    }
    REQUIRE( pool->slots() == 5 );     // 自动扩槽位，不阻塞不失败
    REQUIRE( pool->fallback() == 3 );  // 越过 capacity 的 3 次计入 fallback
    REQUIRE( pool->inUse() == 5 );
    for ( int i = 0; i < 5; ++i )
    {
        REQUIRE( held[ i ]->tag == i );
    }
    held.clear();
    REQUIRE( pool->inUse() == 0 );
    REQUIRE( pool->recycled() == 5 );
    // 扩出的槽位永久保留：再取 5 帧不再增长，也不产生 fallback
    std::vector<Frame<Image>> again;
    for ( int i = 0; i < 5; ++i )
    {
        again.push_back( pool->acquireFrame() );
    }
    REQUIRE( pool->slots() == 5 );
    REQUIRE( pool->fallback() == 3 );
}

TEST_CASE( "frame pool invalid handle is inert" )
{
    Frame<Image> f;
    REQUIRE_FALSE( f.valid() );
    REQUIRE( f.useCount() == 0 );
    f.reset();
    auto g = Frame<Image>::fromBox( detail::FrameBox() );
    REQUIRE_FALSE( g.valid() );
}
