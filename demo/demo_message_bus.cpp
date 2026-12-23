/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   定长算法帧：每帧大小固定，带 reset() -> 回收时就地清空，内部容器
 * capacity
 * @file    demo_message_bus.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

/************************************************************************
 * @brief   yy::YMessageBus 进程内消息总线示例
 * **********************************************************************
 * @remarks
 * 演示：基本发布/订阅、零拷贝扇出、回调内重入发布（ping-pong）、
 *       便捷退订（按句柄 / 按 topic）、统计信息、close 排空、
 *       帧池算法流水线（camera -> detect -> track）、每帧分配次数与耗时对比。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "yy/YLibraryGuard.h"
#include "yy/YMessageBus.h"

// 定长算法帧：每帧大小固定，带 reset() -> 回收时就地清空，内部容器 capacity
// 保留
struct FrameData
{
    int frame_id = 0;
    std::vector<float> pixels;  // 模拟图像数据
    std::vector<int> boxes;     // 模拟检测结果

    void reset()
    {
        frame_id = 0;
        pixels.clear();
        boxes.clear();
    }
};

static void printPoolStats( yy::YMessageBus& bus, const char* tag )
{
    auto ps = bus.poolStats<FrameData>();
    std::cout << "  [" << tag << "] FrameData pool: capacity=" << ps.capacity
              << ", slots=" << ps.slots << ", inUse=" << ps.inUse
              << ", recycled=" << ps.recycled << ", fallback=" << ps.fallback
              << std::endl;
}

// ---- 分配计数（仅本示例程序替换全局 new/delete，用于统计每帧 malloc
// 次数）---- ASan/TSan 也会接管全局 new/delete，同时定义会
// alloc-dealloc-mismatch，故互斥。
#if defined( __SANITIZE_ADDRESS__ ) || defined( __SANITIZE_THREAD__ )
#define YY_DEMO_ALLOC_COUNTING 0
#else
#define YY_DEMO_ALLOC_COUNTING 1
#endif

namespace {
std::atomic<long> g_alloc_calls { 0 };  // 区间内 operator new 调用次数
std::atomic<bool> g_counting { false };

// RAII：进入即清零并开表，退出停表（计数区间外的分配不计入）
class AllocWindow
{
public:
    AllocWindow()
    {
        g_alloc_calls.store( 0, std::memory_order_relaxed );
        g_counting.store( true, std::memory_order_relaxed );
    }

    ~AllocWindow() { g_counting.store( false, std::memory_order_relaxed ); }

    AllocWindow( const AllocWindow& )            = delete;
    AllocWindow& operator=( const AllocWindow& ) = delete;

    // 区间内发生过的分配总次数
    long calls() const
    {
        return g_alloc_calls.load( std::memory_order_relaxed );
    }
};
}  // namespace

#if YY_DEMO_ALLOC_COUNTING
void* operator new( std::size_t n )
{
    if ( g_counting.load( std::memory_order_relaxed ) )
    {
        g_alloc_calls.fetch_add( 1, std::memory_order_relaxed );
    }
    void* p = std::malloc( n ? n : 1 );
    if ( !p )
    {
        throw std::bad_alloc();
    }
    return p;
}

void* operator new[]( std::size_t n )
{
    return ::operator new( n );
}

void operator delete( void* p ) noexcept
{
    std::free( p );
}

void operator delete[]( void* p ) noexcept
{
    ::operator delete( p );
}

void operator delete( void* p, std::size_t ) noexcept
{
    ::operator delete( p );
}

void operator delete[]( void* p, std::size_t ) noexcept
{
    ::operator delete( p );
}
#endif  // YY_DEMO_ALLOC_COUNTING

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== YMessageBus Demo ===\n" << std::endl;

    // 创建总线主对象：2 个工作线程，每订阅队列上限 1024
    yy::YMessageBus::Options opts;
    opts.workers = 2;
    yy::YMessageBus bus( opts );

    // 测试1: 基本发布/订阅 + 零拷贝扇出
    std::cout << "[Test 1] Publish / subscribe, zero-copy fanout" << std::endl;
    std::atomic<int> received { 0 };
    auto sub1 = bus.subscribe<int>(
        "sensor",
        [ & ]( std::shared_ptr<const int> v )
        {
            std::cout << "  subscriber 1 got: " << *v << std::endl;
            received.fetch_add( 1 );
        } );
    auto sub2 = bus.subscribe<int>( "sensor",
                                    [ & ]( std::shared_ptr<const int> v )
                                    {
                                        std::cout
                                            << "  subscriber 2 got: " << *v
                                            << " (same data pointer)"
                                            << std::endl;
                                        received.fetch_add( 1 );
                                    } );
    bus.emplace<int>( "sensor", 42 );
    while ( received.load() < 2 )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }
    std::cout << "  subscriberCount(sensor): "
              << bus.subscriberCount( "sensor" ) << std::endl;
    std::cout << std::endl;

    // 测试2: 回调内重入发布（ping-pong 链式）
    std::cout << "[Test 2] Reentrant publish (ping-pong)" << std::endl;
    std::atomic<int> pong { 0 };
    auto pong_sub = bus.subscribe<std::string>(
        "pong",
        [ & ]( std::shared_ptr<const std::string> msg )
        {
            std::cout << "  pong got: " << *msg << std::endl;
            pong.fetch_add( 1 );
        } );
    auto ping_sub = bus.subscribe<int>(
        "ping",
        [ & ]( std::shared_ptr<const int> v )
        {
            std::cout << "  ping got: " << *v << ", reply pong" << std::endl;
            bus.emplace<std::string>( "pong", "hello from ping callback" );
        } );
    bus.emplace<int>( "ping", 1 );
    while ( pong.load() < 1 )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }
    std::cout << std::endl;

    // 测试3: 便捷退订（按句柄 / 按 topic 批量）
    std::cout << "[Test 3] Unsubscribe by handle / by topic" << std::endl;
    bus.unsubscribe( sub1 );  // 等价于 sub1.reset()
    std::cout << "  after unsubscribe(sub1), subscriberCount(sensor): "
              << bus.subscriberCount( "sensor" ) << std::endl;
    auto tmp =
        bus.subscribe<int>( "temp", []( std::shared_ptr<const int> ) {} );
    std::cout << "  unsubscribe(\"temp\") removed: "
              << bus.unsubscribe( "temp" ) << std::endl;
    std::cout << std::endl;

    // 测试4: 统计信息 + close 排空
    std::cout << "[Test 4] Stats and close (drain)" << std::endl;
    for ( int i = 0; i < 10; ++i )
    {
        bus.emplace<int>( "sensor", i );
    }
    bus.close();  // 返回后所有已发布消息均已处理
    auto st = bus.stats();
    std::cout << "  published: " << st.published
              << ", delivered: " << st.delivered
              << ", no_subscriber: " << st.no_subscriber
              << ", dropped: " << st.dropped << std::endl;
    std::cout << std::endl;

    // 测试5: 帧池算法流水线 —— 每个模块只管自己的订阅与发布，帧内存自动复用
    std::cout << "[Test 5] Pooled frame pipeline (camera -> detect -> track)"
              << std::endl;
    yy::YMessageBus::Options po;
    po.workers = 3;
    po.queue_capacity =
        128;  // 演示用：保证 100 帧级联不丢帧（实时链路建议 1~2 配 DropOldest）
    po.pool_capacity =
        32;  // 三级流水线同时有帧在途，取大于自动值的容量以避免回退堆分配
    yy::YMessageBus pipe( po );

    std::atomic<int> tracked { 0 };
    std::atomic<int> exposed { 0 };
    std::vector<const FrameData*>
        raw_seen;  // 只比地址，不解引用（帧可能已归池复用）
    std::mutex seen_mutex;

    // 末端：汇聚
    auto track_sub = pipe.subscribe<FrameData>(
        "track",
        [ & ]( std::shared_ptr<const FrameData> f )
        {
            if ( f->frame_id % 40 == 0 )
            {
                std::cout << "  track got frame " << f->frame_id
                          << ", boxes=" << f->boxes.size() << std::endl;
            }
            tracked.fetch_add( 1 );
        } );
    // detect 模块：订阅 raw，发布 detect（取池帧就地复用）
    auto detect_sub = pipe.subscribe<FrameData>(
        "raw",
        [ & ]( std::shared_ptr<const FrameData> f )
        {
            {
                std::lock_guard<std::mutex> lk( seen_mutex );
                raw_seen.push_back( f.get() );
            }
            auto out      = pipe.acquire<FrameData>();  // 取池帧，可写
            out->frame_id = f->frame_id;
            out->pixels   = f->pixels;  // 复用槽位内部 buffer，不重新申请
            out->boxes    = { f->frame_id, f->frame_id + 1 };
            pipe.publish(
                "detect",
                std::shared_ptr<const FrameData>( std::move( out ) ) );
        } );
    // 第二个 raw 订阅者：曝光统计，与 detect 共享同一帧（零拷贝扇出）
    auto expo_sub = pipe.subscribe<FrameData>(
        "raw",
        [ & ]( std::shared_ptr<const FrameData> f )
        {
            if ( f->frame_id % 40 == 0 )
            {
                std::cout << "  expose got frame " << f->frame_id
                          << ", pixels=" << f->pixels.size() << std::endl;
            }
            {
                std::lock_guard<std::mutex> lk( seen_mutex );
                raw_seen.push_back(
                    f.get() );  // 与 detect 记录同一地址即证明扇出零拷贝
            }
            exposed.fetch_add( 1 );
        } );
    // track 模块：订阅 detect，发布 track
    auto mid_sub = pipe.subscribe<FrameData>(
        "detect",
        [ & ]( std::shared_ptr<const FrameData> f )
        {
            auto out      = pipe.acquire<FrameData>();
            out->frame_id = f->frame_id;
            out->boxes    = f->boxes;
            pipe.publish(
                "track", std::shared_ptr<const FrameData>( std::move( out ) ) );
        } );

    const FrameData* first_slot = nullptr;
    for ( int i = 0; i < 100; ++i )
    {
        auto frame = pipe.acquire<FrameData>();
        if ( i == 0 )
        {
            first_slot = frame.get();
        }
        frame->frame_id = i;
        frame->pixels.assign( 640, static_cast<float>( i ) );
        pipe.publish( "raw",
                      std::shared_ptr<const FrameData>( std::move( frame ) ) );
        // 模拟采集节拍：下游处理完一帧，其槽位才能归池复用（无节拍的突发会堆高在途帧）
        std::this_thread::sleep_for( std::chrono::microseconds( 200 ) );
    }
    // close() 之后总线不再接受新发布，故先等级联回调静止，否则下游链路会被截断
    std::uint64_t last_delivered = pipe.stats().delivered;
    int idle_rounds              = 0;
    while ( idle_rounds < 5 )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
        const std::uint64_t now = pipe.stats().delivered;
        idle_rounds    = ( now == last_delivered ) ? idle_rounds + 1 : 0;
        last_delivered = now;
    }
    pipe.close();
    std::cout << "  tracked=" << tracked.load()
              << ", exposed=" << exposed.load() << std::endl;
    {
        std::lock_guard<std::mutex> lk( seen_mutex );
        std::set<const void*> uniq;
        for ( const FrameData* f : raw_seen )
        {
            uniq.insert( f );
        }
        std::size_t first_hits = 0;
        for ( const FrameData* f : raw_seen )
        {
            first_hits += ( f == first_slot ) ? 1 : 0;
        }
        std::cout << "  raw 投递 " << raw_seen.size()
                  << " 次（2 个订阅者共享同一帧），不同缓冲区 " << uniq.size()
                  << " 个（不超过 pool_capacity，槽位被反复复用）" << std::endl;
        std::cout << "  首帧槽位被后续帧重复使用: "
                  << ( first_hits > 1 ? "yes" : "no" ) << "，命中 "
                  << first_hits << " 次" << std::endl;
    }
    printPoolStats( pipe, "pipeline" );
    std::cout << "  stats: published=" << pipe.stats().published
              << ", pool_acquire=" << pipe.stats().pool_acquire
              << ", pool_fallback=" << pipe.stats().pool_fallback
              << " (fallback>0 说明在途帧数超过 pool_capacity，可适当调大)"
              << std::endl;
    std::cout << std::endl;

    // 测试6: 帧生命周期成本对比——每帧分配次数（决定性指标）+ 耗时
    // 两组载荷：0 = 纯帧申请/释放（把填充成本剥离），640 = 贴近真实帧
    std::cout << "[Test 6] Frame lifecycle: allocations & time per frame"
              << std::endl;
    yy::YMessageBus::Options bo;
    bo.workers       = 1;
    bo.pool_capacity = 16;
    yy::YMessageBus bench( bo );
    constexpr int kFrames = 20000;
    long sink             = 0;

    // mode: 0=改造前 make_shared  1=形态 A pooled acquire  2=形态 B Frame 句柄
    auto one_frame = [ & ]( int mode, std::size_t pixels, int i )
    {
        if ( mode == 0 )
        {
            auto p =
                std::make_shared<FrameData>();  // 对象+控制块一次，载荷再一次
            p->frame_id = i;
            p->pixels.assign( pixels, 1.0f );
            sink += p->frame_id + static_cast<long>( p->pixels.size() );
        }
        else if ( mode == 1 )
        {
            auto p      = bench.acquire<FrameData>();  // 对象与载荷 buffer
                                                       // 均复用，仅控制块一次
            p->frame_id = i;
            p->pixels.assign( pixels, 1.0f );
            sink += p->frame_id + static_cast<long>( p->pixels.size() );
        }
        else
        {
            auto f = bench.acquireFrame<FrameData>();  // 侵入式计数，稳态零分配
            f.writable().frame_id = i;
            f.writable().pixels.assign( pixels, 1.0f );
            sink += f->frame_id + static_cast<long>( f->pixels.size() );
        }
    };
    const char* names[ 3 ] = { "  before: make_shared ",
                               "  A: pooled acquire   ",
                               "  B: Frame handle     " };

    std::cout << std::fixed << std::setprecision( 2 );
    for ( std::size_t pixels : { std::size_t( 0 ), std::size_t( 640 ) } )
    {
        std::cout << "  -- payload " << pixels
                  << " floats (帧间隔 0 的极限微基准)" << std::endl;
        for ( int mode = 0; mode < 3; ++mode )
        {
            // 预热一整轮：建池/首次槽位分配、分配器热身均不计入
            for ( int i = 0; i < kFrames; ++i )
            {
                one_frame( mode, pixels, i );
            }
            long allocs = 0;
            {
                AllocWindow window;
                for ( int i = 1; i < kFrames; ++i )
                {
                    one_frame( mode, pixels, i );
                }
                allocs = window.calls();
            }
            (void)allocs;
            std::cout << names[ mode ] << ": ";
#if YY_DEMO_ALLOC_COUNTING
            std::cout << static_cast<double>( allocs ) / ( kFrames - 1 )
                      << " allocs/frame";
#else
            std::cout << "allocs/frame n/a（sanitizer 已接管 new/delete）";
#endif
            // 耗时：重复 3 次取最小值，屏蔽调度抖动（仅 Release：Debug
            // 下池代码未优化，无参考意义）
#ifdef NDEBUG
            double best = 0.0;
            for ( int rep = 0; rep < 3; ++rep )
            {
                auto from = std::chrono::steady_clock::now();
                for ( int i = 0; i < kFrames; ++i )
                {
                    one_frame( mode, pixels, i );
                }
                auto to = std::chrono::steady_clock::now();
                double ns =
                    std::chrono::duration<double, std::nano>( to - from )
                        .count()
                    / kFrames;
                if ( rep == 0 || ns < best )
                {
                    best = ns;
                }
            }
            std::cout << ", " << best << " ns/frame";
#endif
            std::cout << std::endl;
        }
    }
    std::cout << std::defaultfloat << std::setprecision( 6 );
    printPoolStats( bench, "bench" );
    std::cout << "  收益（本场景稳定成立）：含载荷时每帧分配次数 2 -> 1 -> "
                 "0；内存高水位不超过"
              << std::endl;
    std::cout << "        pool_capacity；槽位内部 buffer 跨帧复用（pixels "
                 "不重新申请）；"
                 "无分配器抖动与碎片。"
              << std::endl;
    std::cout
        << "  注意：单线程 + 空载荷时，加锁空闲栈未必比 glibc tcache 更快；"
        << std::endl;
    std::cout
        << "        真实链路每帧预算 30fps≈33ms，此处百余纳秒的固定开销可忽略。"
        << std::endl;
    std::cout << "  (sink=" << sink << ")" << std::endl;
    std::cout << std::endl;

    std::cout << "\n=== Demo finished ===" << std::endl;
    return 0;
}