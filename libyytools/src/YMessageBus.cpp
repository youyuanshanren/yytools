/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   进程内消息总线实现
 * @file    message_bus.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 工作线程池复用 yy::YTaskThreadPool。注意 YTaskThreadPool::waitStop()
 * 不会排空队列中剩余任务，故 close() 先等待在途 drain 任务全部完成
 * （inflight 计数归零）再停池，以实现排空语义。
 *
 * 帧内存池按 type_index 存放在 State 中（每 Bus 一份、每类型一个）：池对象由
 * Frame/回收 deleter 持有强引用，因此总线先析构、帧后释放同样安全；close() 不清
 * 池，保证 poolStats() 在 close 后仍可读。
 ************************************************************************/

#include "yy/YMessageBus.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "yy/YDebugLog.h"
#include "yy/YTaskThreadPool.h"

namespace yy {
namespace detail {

// YMessageBus 的全部共享状态：路由表 + 统计 + 工作线程池。
// YMessageBus 与 YSubscription 通过 shared_ptr/weak_ptr 共享，
// 句柄可安全晚于 Bus 析构。
struct State
{
    DELETE_COPY_MOVE( State )

    // ---- 路由表 ----
    mutable std::shared_mutex route_mutex;

    struct Entry
    {
        std::uint64_t id;
        std::weak_ptr<SubBase> sub;
    };

    std::unordered_map<std::string, std::vector<Entry>> topics;
    std::unordered_map<std::uint64_t, std::string> id_to_topic;
    std::atomic<std::uint64_t> next_id { 1 };
    std::atomic<bool> routes_closed { false };

    // ---- 统计 ----
    std::atomic<std::uint64_t> seq { 0 };
    std::atomic<std::uint64_t> published { 0 };
    std::atomic<std::uint64_t> delivered { 0 };
    std::atomic<std::uint64_t> no_subscriber { 0 };
    std::atomic<std::uint64_t> type_mismatch { 0 };
    std::atomic<std::uint64_t> callback_errors { 0 };
    std::atomic<std::uint64_t> dropped { 0 };

    // ---- 工作线程池（复用 YTaskThreadPool）----
    // 共享队列里只放各订阅的 drain 任务，数量天然不超过订阅数，故无需设上限；
    // 背压与丢弃发生在每订阅的 pending 队列上（见 strandDeliver）。
    YTaskThreadPool pool;
    std::atomic<std::uint64_t> inflight { 0 };  // 在途 drain 任务数
    std::mutex submit_mutex;
    bool pool_stopped = false;  // guarded by submit_mutex

    // ---- 帧池注册表（按类型一个 YFramePool<T>）----
    // 读多写极少：每类型仅首次取帧时写入一次。写入采用「复制旧快照 + 追加项 +
    // 原子
    // 替换指针」，旧快照全部保留不释放，因此读者可在无锁下安全使用任一快照。
    using PoolMap =
        std::unordered_map<std::type_index, std::shared_ptr<PoolCore>>;
    mutable std::mutex pool_mutex;  // 仅保护写入
    std::vector<std::unique_ptr<PoolMap>> pool_snaps;
    std::atomic<PoolMap*> pool_read {
        nullptr
    };  // 当前生效快照（acquire/release）

    std::size_t capacity;
    YMessageBus::Overflow overflow;
    std::size_t frame_pool_capacity;
    bool frame_pool_enabled;

    std::atomic<std::uint64_t> pool_acquire { 0 };   // 池化取帧次数
    std::atomic<std::uint64_t> pool_fallback { 0 };  // 各类型池满回退次数合计

    State( std::size_t cap,
           YMessageBus::Overflow ov,
           std::size_t workers,
           std::size_t pool_cap,
           bool pool_on )
        : pool( static_cast<uint32_t>( workers ) )
        , capacity( cap )
        , overflow( ov )
        , frame_pool_capacity( pool_cap )
        , frame_pool_enabled( pool_on )
    {
    }
};

void onMismatch( SubBase& sub, const std::weak_ptr<State>& wst )
{
    sub.mismatch.fetch_add( 1, std::memory_order_relaxed );
    if ( auto st = wst.lock() )
    {
        st->type_mismatch.fetch_add( 1, std::memory_order_relaxed );
    }
}

void strandDeliver( SubBase& sub,
                    const std::weak_ptr<State>& wst,
                    const YSample& s )
{
    auto st = wst.lock();
    if ( !st )
    {
        return;
    }
    bool need_schedule = false;
    {
        std::lock_guard<std::mutex> lk( sub.strand_mutex );
        if ( sub.pending.size() >= st->capacity )
        {
            st->dropped.fetch_add( 1, std::memory_order_relaxed );
            if ( st->overflow == YMessageBus::Overflow::DropNewest )
            {
                return;
            }
            sub.pending.pop_front();  // DropOldest
        }
        sub.pending.push_back( s );
        need_schedule = !sub.scheduled;
        sub.scheduled = true;
    }
    if ( !need_schedule )
    {
        return;
    }

    auto self = sub.shared_from_this();
    std::lock_guard<std::mutex> lk( st->submit_mutex );
    if ( st->pool_stopped )
    {
        // 池已停止：复位调度标志，pending 中消息不再执行
        std::lock_guard<std::mutex> slk( sub.strand_mutex );
        sub.scheduled = false;
        return;
    }
    st->inflight.fetch_add( 1, std::memory_order_relaxed );
    const bool submitted = st->pool.pushBack(
        [ self, st ]()
        {
            try
            {
                self->drain( *st );
            }
            catch ( ... )
            {
                // drain 内部已截获回调异常，这里兜底防止计数泄漏
                yyError( "message bus drain task get exception" );
            }
            st->inflight.fetch_sub( 1, std::memory_order_relaxed );
        } );
    if ( !submitted )
    {
        st->inflight.fetch_sub( 1, std::memory_order_relaxed );
        std::lock_guard<std::mutex> slk( sub.strand_mutex );
        sub.scheduled = false;
    }
}

bool strandNext( SubBase& sub, YSample& s )
{
    std::lock_guard<std::mutex> lk( sub.strand_mutex );
    if ( !sub.active.load( std::memory_order_acquire ) || sub.pending.empty() )
    {
        sub.pending.clear();
        sub.scheduled = false;
        return false;
    }
    s = std::move( sub.pending.front() );
    sub.pending.pop_front();
    return true;
}

void onCallbackError( State& st )
{
    st.callback_errors.fetch_add( 1, std::memory_order_relaxed );
}

void publishSample( State& st, const std::string& topic, YSample s )
{
    if ( st.routes_closed.load( std::memory_order_acquire ) )
    {
        return;
    }
    s.seq   = st.seq.fetch_add( 1, std::memory_order_relaxed ) + 1;
    s.stamp = std::chrono::steady_clock::now();
    st.published.fetch_add( 1, std::memory_order_relaxed );

    // 扇出前复制目标并释放路由锁：回调内可自由再发布/再订阅/退订。
    std::vector<std::weak_ptr<SubBase>> targets;
    {
        std::shared_lock<std::shared_mutex> lk( st.route_mutex );
        auto it = st.topics.find( topic );
        if ( it == st.topics.end() || it->second.empty() )
        {
            st.no_subscriber.fetch_add( 1, std::memory_order_relaxed );
            return;
        }
        targets.reserve( it->second.size() );
        for ( const auto& e : it->second )
        {
            targets.push_back( e.sub );
        }
    }
    for ( auto& w : targets )
    {
        if ( auto sub = w.lock() )
        {
            if ( sub->active.load( std::memory_order_acquire ) )
            {
                sub->deliver( s );
                st.delivered.fetch_add( 1, std::memory_order_relaxed );
            }
        }
    }
}

std::uint64_t registerSub( State& st,
                           const std::string& topic,
                           std::shared_ptr<SubBase> impl )
{
    std::unique_lock<std::shared_mutex> lk( st.route_mutex );
    if ( st.routes_closed.load( std::memory_order_relaxed ) )
    {
        return 0;
    }
    std::uint64_t id = st.next_id.fetch_add( 1, std::memory_order_relaxed );
    st.topics[ topic ].push_back( { id, impl } );
    st.id_to_topic[ id ] = topic;
    return id;
}

void removeEntry( State& st, std::uint64_t id )
{
    std::unique_lock<std::shared_mutex> lk( st.route_mutex );
    auto it = st.id_to_topic.find( id );
    if ( it == st.id_to_topic.end() )
    {
        return;
    }
    auto tit = st.topics.find( it->second );
    if ( tit != st.topics.end() )
    {
        auto& v = tit->second;
        v.erase( std::remove_if( v.begin(),
                                 v.end(),
                                 [ id ]( const State::Entry& e )
                                 { return e.id == id; } ),
                 v.end() );
        if ( v.empty() )
        {
            st.topics.erase( tit );
        }
    }
    st.id_to_topic.erase( it );
}

PoolCore* getPool( State& st, std::type_index ti, PoolFactory factory )
{
    // 快路径：无锁查当前快照（绝大多数调用命中）
    using Snapshot = State::PoolMap;
    if ( Snapshot* map = st.pool_read.load( std::memory_order_acquire ) )
    {
        auto it = map->find( ti );
        if ( it != map->end() )
        {
            return it->second.get();
        }
    }
    // 慢路径：建池在锁外（可能分配槽位数组）；并发重复建则丢弃后建立的那个
    std::shared_ptr<PoolCore> core =
        factory( st.frame_pool_capacity, &st.pool_fallback );
    std::lock_guard<std::mutex> lk( st.pool_mutex );
    Snapshot* cur = st.pool_read.load( std::memory_order_relaxed );
    if ( cur )
    {
        auto it = cur->find( ti );
        if ( it != cur->end() )
        {
            return it->second.get();
        }
    }
    auto next = std::make_unique<Snapshot>();
    if ( cur )
    {
        *next = *cur;
    }
    PoolCore* raw = core.get();
    next->emplace( ti, std::move( core ) );
    st.pool_snaps.push_back( std::move( next ) );
    // 旧快照由 pool_snaps 继续持有，正在读它的线程不会失效
    st.pool_read.store( st.pool_snaps.back().get(), std::memory_order_release );
    return raw;
}

PoolCore* peekPool( const State& st, std::type_index ti )
{
    using Snapshot = State::PoolMap;
    Snapshot* map  = st.pool_read.load( std::memory_order_acquire );
    if ( !map )
    {
        return nullptr;
    }
    auto it = map->find( ti );
    return it == map->end() ? nullptr : it->second.get();
}

bool poolEnabledOf( const State& st )
{
    return st.frame_pool_enabled;
}

void onPoolAcquire( State& st )
{
    st.pool_acquire.fetch_add( 1, std::memory_order_relaxed );
}

}  // namespace detail

//==============================================================
// YSubscription
//==============================================================

YSubscription::YSubscription( std::weak_ptr<detail::State> st,
                              std::shared_ptr<detail::SubBase> impl,
                              std::uint64_t id )
    : state_( std::move( st ) )
    , impl_( std::move( impl ) )
    , id_( id )
{
}

YSubscription::YSubscription( YSubscription&& other ) noexcept
    : state_( std::move( other.state_ ) )
    , impl_( std::move( other.impl_ ) )
    , id_( other.id_ )
{
    other.id_ = 0;
}

YSubscription& YSubscription::operator=( YSubscription&& other ) noexcept
{
    if ( this != &other )
    {
        reset();
        state_    = std::move( other.state_ );
        impl_     = std::move( other.impl_ );
        id_       = other.id_;
        other.id_ = 0;
    }
    return *this;
}

YSubscription::~YSubscription()
{
    reset();
}

void YSubscription::reset()
{
    if ( impl_ )
    {
        impl_->active.store( false, std::memory_order_release );
        if ( auto st = state_.lock() )
        {
            detail::removeEntry( *st, id_ );
        }
        impl_.reset();
    }
    state_.reset();
    id_ = 0;
}

std::uint64_t YSubscription::mismatchCount() const
{
    return impl_ ? impl_->mismatch.load( std::memory_order_relaxed ) : 0;
}

//==============================================================
// YMessageBus
//==============================================================

YMessageBus::YMessageBus()
    : YMessageBus( Options {} )
{
}

YMessageBus::YMessageBus( Options opts )
{
    if ( opts.workers == 0 )
    {
        opts.workers = 1;
    }
    if ( opts.queue_capacity == 0 )
    {
        opts.queue_capacity = 1;
    }
    if ( opts.pool_capacity == 0 )
    {
        // 自动值：取每订阅队列上限的 1/4，限制在 [4, 64]。
        // 在途帧数上界≈各订阅 pending 之和，超出部分回退堆分配（见
        // pool_fallback）。
        std::size_t auto_cap = opts.queue_capacity / 4;
        opts.pool_capacity   = auto_cap < 4 ? 4
                                            : ( auto_cap > 64 ? 64 : auto_cap );
    }
    state_ = std::make_shared<detail::State>( opts.queue_capacity,
                                              opts.overflow,
                                              opts.workers,
                                              opts.pool_capacity,
                                              opts.enable_frame_pool );
}

YMessageBus::~YMessageBus()
{
    close();
}

std::size_t YMessageBus::unsubscribe( const std::string& topic )
{
    auto st = state_;
    std::unique_lock<std::shared_mutex> lk( st->route_mutex );
    auto it = st->topics.find( topic );
    if ( it == st->topics.end() )
    {
        return 0;
    }
    std::size_t n = 0;
    for ( const auto& e : it->second )
    {
        if ( auto sub = e.sub.lock() )
        {
            // 与句柄 reset 同语义：置非活跃，在途 drain 会跳过剩余消息
            sub->active.store( false, std::memory_order_release );
            ++n;
        }
        st->id_to_topic.erase( e.id );
    }
    st->topics.erase( it );
    return n;
}

std::size_t YMessageBus::subscriberCount( const std::string& topic ) const
{
    auto st = state_;
    std::shared_lock<std::shared_mutex> lk( st->route_mutex );
    auto it = st->topics.find( topic );
    if ( it == st->topics.end() )
    {
        return 0;
    }
    std::size_t n = 0;
    for ( const auto& e : it->second )
    {
        if ( !e.sub.expired() )
        {
            ++n;
        }
    }
    return n;
}

YMessageBus::Stats YMessageBus::stats() const
{
    auto st = state_;
    Stats s;
    s.published       = st->published.load( std::memory_order_relaxed );
    s.delivered       = st->delivered.load( std::memory_order_relaxed );
    s.no_subscriber   = st->no_subscriber.load( std::memory_order_relaxed );
    s.type_mismatch   = st->type_mismatch.load( std::memory_order_relaxed );
    s.callback_errors = st->callback_errors.load( std::memory_order_relaxed );
    s.dropped         = st->dropped.load( std::memory_order_relaxed );
    s.pool_acquire    = st->pool_acquire.load( std::memory_order_relaxed );
    s.pool_fallback   = st->pool_fallback.load( std::memory_order_relaxed );
    return s;
}

void YMessageBus::close()
{
    auto st = state_;
    st->routes_closed.store( true, std::memory_order_release );
    {
        std::lock_guard<std::mutex> lk( st->submit_mutex );
        if ( st->pool_stopped )
        {
            return;
        }
        st->pool_stopped = true;
    }
    // YTaskThreadPool::waitStop 不排空剩余任务：先等在途 drain 任务全部完成，
    // 保证 close 返回后所有已入队消息的回调均已执行。
    while ( st->inflight.load( std::memory_order_acquire ) != 0 )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }
    st->pool.waitStop();
    std::unique_lock<std::shared_mutex> lk( st->route_mutex );
    st->topics.clear();
    st->id_to_topic.clear();
}

}  // namespace yy