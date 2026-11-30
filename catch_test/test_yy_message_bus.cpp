/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::MessageBus 核心语义测试
 * @file    test_yy_message_bus.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 覆盖：基本收发 / 零拷贝扇出 / 每订阅串行 FIFO / 多线程并发发布 /
 *       回调内重入发布 / 类型不匹配 / 回调异常 / 退订与 RAII /
 *       多实例隔离 / 多工作线程并行 / close 排空 / 句柄晚于 Bus 析构 / 队列溢出
 * / 便捷退订 API / 帧池（acquire、emplace 走池、Frame 句柄、形态不匹配、归还、
 *       注册表并发首用）。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "yy/message_bus.h"

#define DEFINE_MOD_NAME "test_message_bus"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std::chrono_literals;
using namespace yy;

// 带超时的轮询等待，避免异步回调未落定导致误判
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

static MessageBus::Options opts( std::size_t workers, std::size_t cap = 4096 )
{
    MessageBus::Options o;
    o.workers        = workers;
    o.queue_capacity = cap;
    return o;
}

// 定长算法帧：带 reset() -> 回收走就地清空，内部容器 capacity 保留
struct Img
{
    std::vector<int> buf;
    int id = 0;

    void reset()
    {
        buf.clear();
        id = 0;
    }
};

// 1. 基本收发：emplace 发布，lambda 回调在工作线程收到消息
TEST_CASE( "message_bus basic" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> value { 0 };
    auto sub = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> v ) { value.store( *v ); } );
    bus.emplace<int>( "t", 42 );
    REQUIRE( waitUntil( [ & ] { return value.load() == 42; } ) );
    REQUIRE( bus.subscriberCount( "t" ) == 1 );
}

// 2. 零拷贝扇出：同一 topic 的两个订阅者拿到同一指针
TEST_CASE( "message_bus fanout zero copy" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<const void*> p1 { nullptr };
    std::atomic<const void*> p2 { nullptr };
    auto s1 = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> v ) { p1.store( v.get() ); } );
    auto s2 = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> v ) { p2.store( v.get() ); } );
    auto data       = std::make_shared<const int>( 7 );
    const void* raw = data.get();
    bus.publish( "t", data );
    REQUIRE( waitUntil( [ & ] { return p1.load() && p2.load(); } ) );
    REQUIRE( p1.load() == raw );
    REQUIRE( p2.load() == raw );
}

// 3. 每订阅串行 FIFO：4 个工作线程下，单订阅回调仍按发布顺序串行执行
//    （回调内不加锁写 vector，依赖 strand 的串行保证）
TEST_CASE( "message_bus per subscription ordering" )
{
    MessageBus bus( opts( 4 ) );
    std::vector<int> seq;
    std::atomic<std::size_t> done { 0 };
    auto sub = bus.subscribe<int>(
        "t",
        [ & ]( std::shared_ptr<const int> v )
        {
            seq.push_back( *v );
            done.fetch_add( 1 );  // 原子计数同步，主线程据此安全读取 seq
        } );
    constexpr int N = 2000;
    for ( int i = 0; i < N; ++i )
    {
        bus.emplace<int>( "t", i );
    }
    REQUIRE( waitUntil( [ & ] { return done.load() == N; } ) );
    for ( int i = 0; i < N; ++i )
    {
        REQUIRE( seq[ i ] == i );
    }
}

// 4. 多线程并发发布：4 线程 × 250 条，全部送达且不丢不重
TEST_CASE( "message_bus multithread publish" )
{
    MessageBus bus( opts( 4 ) );
    constexpr int T = 4, M = 250;
    std::atomic<int> count { 0 };
    auto sub = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> ) { count.fetch_add( 1 ); } );
    std::vector<std::thread> pubs;
    for ( int t = 0; t < T; ++t )
    {
        pubs.emplace_back(
            [ &bus, M ]
            {
                for ( int i = 0; i < M; ++i )
                {
                    bus.emplace<int>( "t", i );
                }
            } );
    }
    for ( auto& th : pubs )
    {
        th.join();
    }
    REQUIRE( waitUntil( [ & ] { return count.load() == T * M; } ) );
    auto st = bus.stats();
    REQUIRE( st.published == T * M );
    REQUIRE( st.delivered == T * M );
    REQUIRE( st.dropped == 0 );
}

// 5. 可重入：回调内发布到其他 topic；以及回调内向自身 topic 再发布（链式）
TEST_CASE( "message_bus reentrant publish" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> pong { 0 };
    auto pong_sub = bus.subscribe<std::string>(
        "pong",
        [ & ]( std::shared_ptr<const std::string> ) { pong.fetch_add( 1 ); } );
    auto ping_sub =
        bus.subscribe<int>( "ping",
                            [ & ]( std::shared_ptr<const int> )
                            { bus.emplace<std::string>( "pong", "hi" ); } );
    bus.emplace<int>( "ping", 1 );
    REQUIRE( waitUntil( [ & ] { return pong.load() == 1; } ) );

    // 自循环：收到 v < 5 就发布 v+1，验证同订阅重入不死锁、顺序正确
    std::atomic<int> last { 0 };
    auto loop_sub =
        bus.subscribe<int>( "loop",
                            [ & ]( std::shared_ptr<const int> v )
                            {
                                last.store( *v );
                                if ( *v < 5 )
                                {
                                    bus.emplace<int>( "loop", *v + 1 );
                                }
                            } );
    bus.emplace<int>( "loop", 1 );
    REQUIRE( waitUntil( [ & ] { return last.load() == 5; } ) );
}

// 6. 类型不匹配：回调不触发，只计数，不影响同 topic 的正确订阅
TEST_CASE( "message_bus type mismatch" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> good { 0 };
    std::atomic<int> bad { 0 };
    auto s_good = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> ) { good.fetch_add( 1 ); } );
    auto s_bad = bus.subscribe<std::string>(
        "t",
        [ & ]( std::shared_ptr<const std::string> ) { bad.fetch_add( 1 ); } );
    bus.emplace<int>( "t", 1 );
    bus.emplace<int>( "t", 2 );
    REQUIRE( waitUntil( [ & ] { return good.load() == 2; } ) );
    REQUIRE( bad.load() == 0 );
    REQUIRE( s_bad.mismatchCount() == 2 );
    REQUIRE( bus.stats().type_mismatch == 2 );
}

// 7. 回调异常：被截获计数，后续消息照常投递
TEST_CASE( "message_bus callback exception" )
{
    MessageBus bus( opts( 1 ) );
    std::atomic<int> count { 0 };
    auto sub = bus.subscribe<int>( "t",
                                   [ & ]( std::shared_ptr<const int> v )
                                   {
                                       count.fetch_add( 1 );
                                       if ( *v == 0 )
                                       {
                                           throw std::runtime_error( "boom" );
                                       }
                                   } );
    bus.emplace<int>( "t", 0 );
    bus.emplace<int>( "t", 1 );
    REQUIRE( waitUntil( [ & ] { return count.load() == 2; } ) );
    REQUIRE( bus.stats().callback_errors == 1 );
}

// 8. 退订：reset() 与 RAII 作用域析构都立即注销；句柄可移动
TEST_CASE( "message_bus unsubscribe" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> count { 0 };
    {
        auto sub = bus.subscribe<int>( "t",
                                       [ & ]( std::shared_ptr<const int> )
                                       { count.fetch_add( 1 ); } );
        bus.emplace<int>( "t", 1 );
        REQUIRE( waitUntil( [ & ] { return count.load() == 1; } ) );
        sub.reset();
        REQUIRE( !sub );
        REQUIRE( bus.subscriberCount( "t" ) == 0 );
        bus.emplace<int>( "t", 2 );  // 已退订：不再投递
    }  // 句柄析构再次 reset 应安全（幂等）
    bus.emplace<int>( "t", 3 );  // 无订阅者
    std::this_thread::sleep_for( 20ms );
    REQUIRE( count.load() == 1 );
    REQUIRE( bus.stats().no_subscriber == 2 );

    // 移动句柄：原句柄置空，目标继续接收
    std::atomic<int> moved_count { 0 };
    auto a = bus.subscribe<int>( "m",
                                 [ & ]( std::shared_ptr<const int> )
                                 { moved_count.fetch_add( 1 ); } );
    auto b = std::move( a );
    REQUIRE( !a );
    REQUIRE( static_cast<bool>( b ) );
    bus.emplace<int>( "m", 1 );
    REQUIRE( waitUntil( [ & ] { return moved_count.load() == 1; } ) );
}

// 9. 多实例隔离：两个 Bus 的同名 topic 互不串扰
TEST_CASE( "message_bus multi instance" )
{
    MessageBus bus_a( opts( 1 ) );
    MessageBus bus_b( opts( 1 ) );
    std::atomic<int> a { 0 }, b { 0 };
    auto sa = bus_a.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> ) { a.fetch_add( 1 ); } );
    auto sb = bus_b.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> ) { b.fetch_add( 1 ); } );
    bus_a.emplace<int>( "t", 1 );
    REQUIRE( waitUntil( [ & ] { return a.load() == 1; } ) );
    std::this_thread::sleep_for( 20ms );
    REQUIRE( b.load() == 0 );
    bus_b.emplace<int>( "t", 1 );
    REQUIRE( waitUntil( [ & ] { return b.load() == 1; } ) );
}

// 10. 多工作线程并行：两个订阅的回调必须能同时运行
//     （A 的回调等待 B 开始；若线程池串行则会超时失败）
TEST_CASE( "message_bus parallel workers" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<bool> a_started { false }, b_started { false },
        a_saw_b { false };
    auto sa = bus.subscribe<int>(
        "a",
        [ & ]( std::shared_ptr<const int> )
        {
            a_started.store( true );
            const auto deadline = std::chrono::steady_clock::now() + 2s;
            while ( !b_started.load()
                    && std::chrono::steady_clock::now() < deadline )
            {
                std::this_thread::sleep_for( 1ms );
            }
            a_saw_b.store( b_started.load() );
        } );
    auto sb = bus.subscribe<int>(
        "b", [ & ]( std::shared_ptr<const int> ) { b_started.store( true ); } );
    bus.emplace<int>( "a", 1 );
    bus.emplace<int>( "b", 1 );
    REQUIRE( waitUntil(
        [ & ]
        { return a_started.load() && b_started.load() && a_saw_b.load(); } ) );
}

// 11. close 排空：close() 返回后所有已发布消息均已处理；之后发布/订阅被拒绝
TEST_CASE( "message_bus close drain" )
{
    std::atomic<int> count { 0 };
    MessageBus bus( opts( 2 ) );
    auto sub        = bus.subscribe<int>( "t",
                                          [ & ]( std::shared_ptr<const int> )
                                          {
                                       std::this_thread::sleep_for( 1ms );
                                       count.fetch_add( 1 );
                                          } );
    constexpr int N = 200;
    for ( int i = 0; i < N; ++i )
    {
        bus.emplace<int>( "t", i );
    }
    bus.close();  // 排空在途任务后才返回
    REQUIRE( count.load() == N );
    const auto published = bus.stats().published;
    bus.emplace<int>( "t", 0 );  // 已关闭：忽略
    REQUIRE( bus.stats().published == published );
    auto late = bus.subscribe<int>( "t", []( std::shared_ptr<const int> ) {} );
    REQUIRE( !late );
    bus.close();  // 幂等
}

// 12. 句柄晚于 Bus 析构：weak_ptr 兜底，reset/析构不崩溃
TEST_CASE( "message_bus handle outlives bus" )
{
    auto bus = std::make_unique<MessageBus>( opts( 1 ) );
    auto sub = bus->subscribe<int>( "t", []( std::shared_ptr<const int> ) {} );
    bus->emplace<int>( "t", 1 );
    bus.reset();  // 先销毁 Bus
    sub.reset();  // 句柄退订应安全
    REQUIRE( !sub );
}

// 13. 队列溢出：慢回调 + 小容量，DropOldest 丢旧保新，最新消息必达
TEST_CASE( "message_bus overflow" )
{
    MessageBus::Options o = opts( 1, 8 );
    o.overflow            = MessageBus::Overflow::DropOldest;
    MessageBus bus( o );
    std::atomic<int> last { 0 };
    auto sub = bus.subscribe<int>( "t",
                                   [ & ]( std::shared_ptr<const int> v )
                                   {
                                       std::this_thread::sleep_for( 2ms );
                                       last.store( *v );
                                   } );
    for ( int i = 0; i < 100; ++i )
    {
        bus.emplace<int>( "t", i );
    }
    REQUIRE( waitUntil( [ & ] { return last.load() == 99; } ) );
    REQUIRE( bus.stats().dropped > 0 );

    // DropNewest：只验证丢弃计数生效
    MessageBus::Options o2 = opts( 1, 8 );
    o2.overflow            = MessageBus::Overflow::DropNewest;
    MessageBus bus2( o2 );
    std::atomic<int> count { 0 };
    auto sub2 = bus2.subscribe<int>( "t",
                                     [ & ]( std::shared_ptr<const int> )
                                     {
                                         std::this_thread::sleep_for( 2ms );
                                         count.fetch_add( 1 );
                                     } );
    for ( int i = 0; i < 100; ++i )
    {
        bus2.emplace<int>( "t", i );
    }
    REQUIRE( waitUntil( [ & ] { return bus2.stats().dropped > 0; } ) );
    REQUIRE( count.load() <= 100 );
}

// 14. 便捷退订 API：bus.unsubscribe(句柄) 与 bus.unsubscribe(topic)
TEST_CASE( "message_bus unsubscribe api" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> count { 0 };
    auto sub = bus.subscribe<int>(
        "t", [ & ]( std::shared_ptr<const int> ) { count.fetch_add( 1 ); } );
    bus.emplace<int>( "t", 1 );
    REQUIRE( waitUntil( [ & ] { return count.load() == 1; } ) );

    // 按句柄退订：等价于 sub.reset()，幂等
    bus.unsubscribe( sub );
    REQUIRE( !sub );
    REQUIRE( bus.subscriberCount( "t" ) == 0 );
    bus.unsubscribe( sub );  // 空句柄再退订应安全
    bus.emplace<int>( "t", 2 );
    std::this_thread::sleep_for( 20ms );
    REQUIRE( count.load() == 1 );

    // 按 topic 批量退订：无需逐个跟踪句柄
    std::atomic<int> c1 { 0 }, c2 { 0 };
    auto s1 = bus.subscribe<int>(
        "m", [ & ]( std::shared_ptr<const int> ) { c1.fetch_add( 1 ); } );
    auto s2 = bus.subscribe<int>(
        "m", [ & ]( std::shared_ptr<const int> ) { c2.fetch_add( 1 ); } );
    REQUIRE( bus.unsubscribe( "m" ) == 2 );
    REQUIRE( bus.subscriberCount( "m" ) == 0 );
    REQUIRE( bus.unsubscribe( "m" ) == 0 );     // 幂等
    REQUIRE( bus.unsubscribe( "none" ) == 0 );  // 不存在的 topic
    bus.emplace<int>( "m", 1 );
    std::this_thread::sleep_for( 20ms );
    REQUIRE( c1.load() == 0 );
    REQUIRE( c2.load() == 0 );
    // 句柄仍非空但不再接收；reset/析构依然安全
    REQUIRE( static_cast<bool>( s1 ) );
    s1.reset();
    s2.reset();

    // 回调内退订自身 topic（重入不死锁，后续消息被跳过）
    std::atomic<int> self_count { 0 };
    auto self_sub = bus.subscribe<int>( "self",
                                        [ & ]( std::shared_ptr<const int> )
                                        {
                                            self_count.fetch_add( 1 );
                                            bus.unsubscribe( "self" );
                                        } );
    bus.emplace<int>( "self", 1 );
    bus.emplace<int>( "self", 2 );
    REQUIRE( waitUntil( [ & ] { return self_count.load() == 1; } ) );
    std::this_thread::sleep_for( 20ms );
    REQUIRE( self_count.load() == 1 );
    REQUIRE( bus.subscriberCount( "self" ) == 0 );
}

// 15. 池化 acquire + publish：零拷贝扇出未破坏，最后一份引用释放才归池
TEST_CASE( "message_bus pooled acquire" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> got { 0 };
    const Img* p1 = nullptr;
    const Img* p2 = nullptr;
    auto s1       = bus.subscribe<Img>( "img",
                                        [ & ]( std::shared_ptr<const Img> v )
                                        {
                                      p1 = v.get();
                                      got.fetch_add( 1 );
                                        } );
    auto s2       = bus.subscribe<Img>( "img",
                                        [ & ]( std::shared_ptr<const Img> v )
                                        {
                                      p2 = v.get();
                                      got.fetch_add( 1 );
                                        } );

    auto f = bus.acquire<Img>();
    f->id  = 5;
    f->buf.resize( 64 );
    const Img* raw = f.get();
    bus.publish<Img>( "img", std::shared_ptr<const Img>( std::move( f ) ) );

    REQUIRE( waitUntil( [ & ] { return got.load() == 2; } ) );
    REQUIRE( p1 != nullptr );
    REQUIRE( p1 == p2 );  // 两个订阅者共享同一份数据
    REQUIRE( p1 == raw );
    REQUIRE( bus.stats().pool_acquire == 1 );
    REQUIRE(
        waitUntil( [ & ] { return bus.poolStats<Img>().inUse == 0; } ) );

    auto ps = bus.poolStats<Img>();
    REQUIRE( ps.slots == 1 );  // 只开了一个槽位
    REQUIRE( ps.fallback == 0 );
    REQUIRE( ps.recycled == 1 );
    REQUIRE( bus.stats().type_mismatch == 0 );

    // 再取一帧：复用同一槽位
    auto f2 = bus.acquire<Img>();
    REQUIRE( f2.get() == raw );
    REQUIRE( f2->buf.capacity() >= 64 );  // reset 只清内容，不释放 buffer
    REQUIRE( f2->id == 0 );               // 上帧残留已清空
}

// 16. emplace 自动走池；槽位不够时回退堆分配，不阻塞不丢帧
TEST_CASE( "message_bus emplace uses pool and falls back" )
{
    MessageBus::Options o = opts( 1, 64 );
    o.pool_capacity       = 2;
    MessageBus bus( o );

    std::mutex m;
    std::vector<std::shared_ptr<const Img>> held;
    auto sub = bus.subscribe<Img>( "img",
                                   [ & ]( std::shared_ptr<const Img> v )
                                   {
                                       std::lock_guard<std::mutex> lk( m );
                                       held.push_back( std::move( v ) );
                                   } );

    for ( int i = 0; i < 5; ++i )
    {
        bus.emplace<Img>( "img" );
    }
    REQUIRE( waitUntil(
        [ & ]
        {
            std::lock_guard<std::mutex> lk( m );
            return held.size() == 5;
        } ) );

    auto ps = bus.poolStats<Img>();
    REQUIRE( ps.slots == 2 );     // 硬上限生效
    REQUIRE( ps.fallback == 3 );  // 超出部分走普通堆分配
    REQUIRE( bus.stats().pool_fallback == 3 );
    REQUIRE( bus.stats().dropped == 0 );

    {
        std::lock_guard<std::mutex> lk( m );
        held.clear();
    }
    REQUIRE(
        waitUntil( [ & ] { return bus.poolStats<Img>().inUse == 0; } ) );
}

// 17. 形态 B：acquireFrame + publish(Frame) + subscribeFrame 端到端
TEST_CASE( "message_bus frame handle path" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> got { 0 };
    std::atomic<int> last { -1 };
    auto sub = bus.subscribeFrame<Img>( "f",
                                         [ & ]( Frame<Img> f )
                                         {
                                             last.store( f->id );
                                             got.fetch_add( 1 );
                                         } );

    for ( int i = 0; i < 10; ++i )
    {
        auto f = bus.acquireFrame<Img>();
        REQUIRE( f.valid() );
        REQUIRE( f.useCount() == 1 );
        f.writable().id = i;
        bus.publish( "f", std::move( f ) );
        REQUIRE_FALSE( f.valid() );  // 发布即移交，本地句柄已空
    }

    REQUIRE( waitUntil( [ & ] { return got.load() == 10; } ) );
    REQUIRE( last.load() == 9 );  // 同一订阅串行 FIFO
    REQUIRE(
        waitUntil( [ & ] { return bus.poolStats<Img>().recycled == 10; } ) );
    auto ps = bus.poolStats<Img>();
    REQUIRE( ps.inUse == 0 );    // 全部归池
    REQUIRE( ps.fallback == 0 );  // 未超容量
    REQUIRE( bus.stats().type_mismatch == 0 );
}

// 18. 形态不匹配：shared_ptr 与 Frame 同 topic 互不投递，只计入 mismatch
TEST_CASE( "message_bus pool kind mismatch" )
{
    MessageBus bus( opts( 1 ) );
    std::atomic<int> shared_got { 0 };
    std::atomic<int> frame_got { 0 };
    auto s1 = bus.subscribe<Img>( "t",
                                  [ & ]( std::shared_ptr<const Img> )
                                  { shared_got.fetch_add( 1 ); } );
    auto s2 = bus.subscribeFrame<Img>(
        "t", [ & ]( Frame<Img> ) { frame_got.fetch_add( 1 ); } );

    bus.emplace<Img>( "t" );  // Shared 形态
    REQUIRE( waitUntil( [ & ] { return shared_got.load() == 1; } ) );

    auto f = bus.acquireFrame<Img>();
    bus.publish( "t", std::move( f ) );  // Pooled 形态
    REQUIRE( waitUntil( [ & ] { return frame_got.load() == 1; } ) );

    std::this_thread::sleep_for( 20ms );
    REQUIRE( shared_got.load() == 1 );
    REQUIRE( frame_got.load() == 1 );
    REQUIRE( bus.stats().type_mismatch == 2 );
    REQUIRE( s1.mismatchCount() == 1 );
    REQUIRE( s2.mismatchCount() == 1 );
}

// 19. 队列满被丢的池化帧同样归池
TEST_CASE( "message_bus dropped pooled frames are recycled" )
{
    MessageBus::Options o = opts( 1, 2 );
    o.pool_capacity       = 8;
    MessageBus bus( o );

    std::atomic<int> got { 0 };
    auto sub = bus.subscribe<Img>( "t",
                                   [ & ]( std::shared_ptr<const Img> )
                                   {
                                       std::this_thread::sleep_for( 5ms );
                                       got.fetch_add( 1 );
                                   } );
    for ( int i = 0; i < 20; ++i )
    {
        bus.emplace<Img>( "t" );
    }
    REQUIRE( waitUntil( [ & ] { return bus.stats().dropped > 0; } ) );

    bus.close();  // 排空在途
    auto ps = bus.poolStats<Img>();
    REQUIRE( ps.inUse == 0 );
    REQUIRE( ps.slots <= 8 );
    REQUIRE( got.load() > 0 );
}

// 20. 帧句柄可晚于 Bus 析构（池由句柄保活）
TEST_CASE( "message_bus frame outlives bus" )
{
    std::vector<Frame<Img>> held;
    std::mutex m;
    std::atomic<int> n { 0 };
    {
        MessageBus bus( opts( 1 ) );
        auto sub = bus.subscribeFrame<Img>(
            "f",
            [ & ]( Frame<Img> f )
            {
                std::lock_guard<std::mutex> lk( m );
                held.push_back( std::move( f ) );
                n.store( static_cast<int>( held.size() ) );
            } );
        for ( int i = 0; i < 3; ++i )
        {
            auto f          = bus.acquireFrame<Img>();
            f.writable().id = i;
            bus.publish( "f", std::move( f ) );
        }
        REQUIRE( waitUntil( [ & ] { return n.load() == 3; } ) );
    }  // bus 在此析构（含 close 排空）

    std::lock_guard<std::mutex> lk( m );
    REQUIRE( held.size() == 3 );
    for ( std::size_t i = 0; i < held.size(); ++i )
    {
        REQUIRE( held[ i ]->id == static_cast<int>( i ) );
    }
    held.clear();  // 此时池才真正销毁，不得崩溃
}

// 21. 回调内重入取帧 + 发布（算法链式）不死锁、不自覆盖
TEST_CASE( "message_bus reentrant frame publish" )
{
    MessageBus bus( opts( 2 ) );
    std::atomic<int> pong { 0 };
    auto p = bus.subscribeFrame<Img>( "pong",
                                       [ & ]( Frame<Img> f )
                                       {
                                           if ( f->id == 1 )
                                           {
                                               pong.fetch_add( 1 );
                                           }
                                       } );
    auto q =
        bus.subscribeFrame<Img>( "ping",
                                  [ & ]( Frame<Img> f )
                                  {
                                      auto next = bus.acquireFrame<Img>();
                                      next.writable().id = f->id + 1;
                                      bus.publish( "pong", std::move( next ) );
                                  } );

    auto f          = bus.acquireFrame<Img>();
    f.writable().id = 0;
    bus.publish( "ping", std::move( f ) );

    REQUIRE( waitUntil( [ & ] { return pong.load() == 1; } ) );
    REQUIRE( bus.stats().callback_errors == 0 );
    REQUIRE(
        waitUntil( [ & ] { return bus.poolStats<Img>().inUse == 0; } ) );
}

// 22. 注册表并发首用：多线程同时首次取帧，每类型只建一个池、帧不串槽
TEST_CASE( "message_bus pool registry concurrent first use" )
{
    struct PA
    {
        int v = 0;

        void reset() { v = 0; }
    };

    struct PB
    {
        int v = 0;

        void reset() { v = 0; }
    };

    struct PC
    {
        int v = 0;

        void reset() { v = 0; }
    };

    MessageBus bus( opts( 4 ) );
    constexpr int kThreads = 8;
    constexpr int kEach    = 200;
    std::atomic<int> na { 0 }, nb { 0 }, nc { 0 };
    auto sa = bus.subscribeFrame<PA>( "a",
                                       [ & ]( Frame<PA> f )
                                       {
                                           if ( f->v == 7 )
                                           {
                                               na.fetch_add( 1 );
                                           }
                                       } );
    auto sb = bus.subscribeFrame<PB>( "b",
                                       [ & ]( Frame<PB> f )
                                       {
                                           if ( f->v == 7 )
                                           {
                                               nb.fetch_add( 1 );
                                           }
                                       } );
    auto sc = bus.subscribeFrame<PC>( "c",
                                       [ & ]( Frame<PC> f )
                                       {
                                           if ( f->v == 7 )
                                           {
                                               nc.fetch_add( 1 );
                                           }
                                       } );

    std::vector<std::thread> ts;
    for ( int t = 0; t < kThreads; ++t )
    {
        ts.emplace_back(
            [ & ]
            {
                for ( int i = 0; i < kEach; ++i )
                {
                    auto fa         = bus.acquireFrame<PA>();
                    fa.writable().v = 7;
                    bus.publish( "a", std::move( fa ) );
                    auto fb         = bus.acquireFrame<PB>();
                    fb.writable().v = 7;
                    bus.publish( "b", std::move( fb ) );
                    auto fc         = bus.acquireFrame<PC>();
                    fc.writable().v = 7;
                    bus.publish( "c", std::move( fc ) );
                }
            } );
    }
    for ( auto& th : ts )
    {
        th.join();
    }

    const int want = kThreads * kEach;
    REQUIRE( waitUntil(
        [ & ]
        {
            return na.load() == want && nb.load() == want && nc.load() == want;
        } ) );
    bus.close();
    REQUIRE( bus.stats().pool_acquire
             == static_cast<std::uint64_t>( want ) * 3 );
    REQUIRE( bus.stats().type_mismatch == 0 );
    REQUIRE( bus.stats().dropped == 0 );
    // 每类型一个池，关 bus 后槽位全部归还
    REQUIRE( bus.poolStats<PA>().inUse == 0 );
    REQUIRE( bus.poolStats<PB>().inUse == 0 );
    REQUIRE( bus.poolStats<PC>().inUse == 0 );
}