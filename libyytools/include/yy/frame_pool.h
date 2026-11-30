/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   帧内存池：对象复用 + 引用计数，供 yy::MessageBus 的算法流传输使用
 * @file    frame_pool.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks
 * 目标：算法链路每帧都要造一个大对象，若每帧 make_shared 就是「一次申请 + 一次
 * 释放」的循环。本池把对象存储固定在槽位里，用引用计数决定何时归还，稳态下不再
 * 申请释放内存。两种形态共用同一套槽位：
 *
 *   A. std::shared_ptr<T> + 回收 deleter（FramePool::acquire，总线默认）
 *      auto f = pool.acquire<Frame>(); f->score = 0.9; bus.publish("d", f);
 *      * 槽位与对象内部容器（vector / cv::Mat）终身复用，回收不跑析构；
 *      * 完全保持 std::shared_ptr API（weak_ptr / static_pointer_cast 照旧）；
 *      * 残余成本：每条消息 1 次控制块 alloc/free（约 48B）。shared_ptr
 * 的控制块 无法从 weak_ptr 复活（strong count 归 0 后 lock() 必返
 * nullptr），也无法
 *        在池常驻强引用的同时收到「最后一个使用者释放」的通知，故这一笔省不掉。
 *
 *   B. yy::Frame<T> 侵入式计数句柄（FramePool::acquireFrame，热点链路可选）
 *      bus.publish_frame("d", bus.acquireFrame<Pipeline>());
 *      bus.subscribeFrame<Pipeline>("d", [](yy::Frame<Pipeline> f) { use(*f);
 * });
 *      * 计数内嵌槽位，稳态 0 次 alloc/free；
 *      * 代价：回调签名变为 Frame<T>，只暴露 const 视图（发布前用 writable()
 * 填充）。
 *
 * 池满（在途帧数达到 Options::pool_capacity）时：
 *   * 形态 A 回退普通堆分配，归还即 delete，计入 fallback；
 *   * 形态 B 扩一个新槽位并永久保留（内存停在高水位，换稳态零分配），计入
 * fallback；
 *   * 两者都不阻塞、不丢帧，最坏退化为今天的行为。
 *
 * 关键保证：
 *   * 槽位地址终身稳定，对象可跨线程安全共享；
 *   * 池的生命周期由引用兜底：deleter / Frame 都持有池的
 * shared_ptr，池可先于最后 一个引用销毁（总线先析构也安全），不会悬挂；
 *   * 归零即清空（PoolPolicy：优先 T::reset()，其次 *p = T{}，否则析构重建），
 *     下一帧不会看到上一帧的残留；
 *   * 空闲栈用 mutex 保护：acquire 多在生产者线程、release 在工作线程，临界区仅
 *     一次 push/pop。无锁 Treiber 栈是后续可选优化，本期不做（需处理 ABA）。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

// 零分配帧句柄（形态 B），定义见本文件后半部分
template <class T>
class Frame;

namespace detail {

// ---- 回收策略定制点（C++17 探测）----
template <class T, class = void>
struct HasResetMember : std::false_type
{
};

template <class T>
struct HasResetMember<T, std::void_t<decltype( std::declval<T&>().reset() )>>
    : std::true_type
{
};

// kReuse=true 表示「不跑析构就能把对象清空」，此时对象内部容器 capacity
// 跨帧保留； kReuse=false 时取用槽位做「析构 + placement
// new」重建，仍复用槽位内存本身。
template <class T>
struct PoolPolicy
{
    static constexpr bool kReset = HasResetMember<T>::value;
    static constexpr bool kAssign =
        std::is_default_constructible_v<T> && std::is_move_assignable_v<T>;
    static constexpr bool kReuse = kReset || kAssign;

    // 归还槽位时就地清空（仅 kReuse 时有意义）
    static void clear( T& v )
    {
        if constexpr ( kReset )
        {
            v.reset();
        }
        else if constexpr ( kAssign )
        {
            v = T {};
        }
    }
};

/************************************************************************
 * @brief   池公共非模板部分：容量、统计、槽位序号 -> 空闲栈
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks Frame / FrameBox 只依赖本类型即可保活并归还槽位（类型擦除）。
 ************************************************************************/
class YY_API PoolCore
{
    DELETE_COPY_MOVE( PoolCore )

public:
    explicit PoolCore( std::size_t capacity,
                       std::atomic<std::uint64_t>* fallback_sink = nullptr );
    virtual ~PoolCore();

    /************************************************************************
     * @brief   归还槽位（引用计数归零时调用）：清空内容 + 入空闲栈
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks slot 为 acquire 时交出的槽位地址（槽位地址终身稳定），因此归还
     *          路径无需查表，也不与 slots_ 的并发扩容构成数据竞争。
     ************************************************************************/
    virtual void recycleSlot( void* slot ) = 0;

    std::size_t capacity() const;
    std::size_t slots() const;  // 已创建槽位数（高水位）
    std::size_t inUse() const;  // 仍在外部存活的帧数
    std::uint64_t recycled() const;
    std::uint64_t fallback() const;

protected:
    // 池满回退：本池计数 + 总线级 sink
    void noteFallback();

    std::size_t capacity_;
    std::atomic<std::uint64_t>* sink_;
    mutable std::mutex mutex_;
    std::size_t created_ = 0;  // 已创建槽位数
    std::size_t in_use_  = 0;  // 外部持有中的槽位数
    std::atomic<std::uint64_t> recycled_ { 0 };
    std::atomic<std::uint64_t> fallback_ { 0 };
};

/************************************************************************
 * @brief   类型擦除的帧引用盒子：拷贝 ++ref，归零自动还池
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks MessageBus 的 Sample 持有它，使侵入式计数帧能穿过总线而不额外分配。
 ************************************************************************/
struct YY_API FrameBox
{
    void* view = nullptr;  // 指向槽位内的 T
    std::atomic<std::uint32_t>* ref =
        nullptr;                     // 槽位内引用计数；nullptr = 空盒
    std::uint32_t gen = 0;           // 代数，防 ABA
    void* slot        = nullptr;     // 槽位地址（交还池时使用）
    std::shared_ptr<PoolCore> pool;  // 保活池（拷贝仅原子加减）

    FrameBox() = default;
    FrameBox( void* v,
              std::atomic<std::uint32_t>* r,
              std::uint32_t g,
              void* s,
              std::shared_ptr<PoolCore> p );
    FrameBox( const FrameBox& other );
    FrameBox& operator=( const FrameBox& other );
    FrameBox( FrameBox&& other ) noexcept;
    FrameBox& operator=( FrameBox&& other ) noexcept;
    ~FrameBox();

    bool valid() const noexcept { return ref != nullptr; }

    void retain() const noexcept;
    void release() noexcept;
    void clear() noexcept;
};

/************************************************************************
 * @brief   帧槽位池：槽位地址终身稳定，对象内存 + 内部 buffer 双重复用
 * @date    2026-11-25 10:00
 ************************************************************************/
template <class T>
class FramePool final
    : public PoolCore
    , public std::enable_shared_from_this<FramePool<T>>
{
    DELETE_COPY_MOVE( FramePool )

public:
    explicit FramePool( std::size_t capacity,
                        std::atomic<std::uint64_t>* fallback_sink = nullptr )
        : PoolCore( capacity, fallback_sink )
    {
    }

    ~FramePool() override
    {
        for ( auto& slot : slots_ )
        {
            if ( slot && slot->constructed )
            {
                slot->ptr()->~T();
                slot->constructed = false;
            }
        }
    }

    /************************************************************************
     * @brief   形态 A：取一帧，返回可写的 shared_ptr，最后一次释放自动还池
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 槽位不足时回退普通堆分配（计入 fallback），绝不阻塞。
     ************************************************************************/
    template <class... Args>
    std::shared_ptr<T> acquire( Args&&... args )
    {
        Slot* slot = nullptr;
        {
            std::lock_guard<std::mutex> lk( mutex_ );
            slot = takeSlotLocked( false, nullptr );
        }
        if ( !slot )
        {
            noteFallback();
            return std::shared_ptr<T>( new T( std::forward<Args>( args )... ) );
        }
        T* p      = fillSlot( *slot, std::forward<Args>( args )... );
        auto self = this->shared_from_this();
        return std::shared_ptr<T>(
            p, [ self, slot ]( T* obj ) { self->recycleShared( slot, obj ); } );
    }

    /************************************************************************
     * @brief   形态 B：取一帧，返回零分配句柄 Frame<T>
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 池满时扩一个新槽位并永久保留（高水位换稳态零分配）；仅当触及
     *          kMaxSlots 硬上限才失败，返回 valid()==false 的空句柄。
     ************************************************************************/
    template <class... Args>
    Frame<T> acquireFrame( Args&&... args );

    void recycleSlot( void* addr ) override
    {
        Slot* slot = static_cast<Slot*>( addr );
        if constexpr ( PoolPolicy<T>::kReuse )
        {
            PoolPolicy<T>::clear( *slot->ptr() );
        }
        pushFree( *slot );
    }

private:
    static constexpr std::size_t kMaxSlots = 4096;  // 形态 B 自动扩容的硬上限

    struct Slot
    {
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];
        std::atomic<std::uint32_t> ref {
            0
        };  // 占用标记（形态 A 恒为 1）/ 形态 B 句柄计数
        std::uint32_t gen = 0;
        bool constructed  = false;

        T* ptr() { return reinterpret_cast<T*>( static_cast<void*>( raw ) ); }

        const T* ptr() const
        {
            return reinterpret_cast<const T*>(
                static_cast<const void*>( raw ) );
        }
    };

    // 需持锁调用：取一个空闲槽位（ref 置 1、inUse 记账），无槽位返回 nullptr。
    // allow_grow=false：仅在 created_ < capacity_ 时新建；
    // allow_grow=true ：可越过 capacity_ 新建（上限
    // kMaxSlots），新建槽位永久保留。 grew 非空时回报「本次是否越过 capacity_
    // 新建」（供 fallback/调容量统计）。
    Slot* takeSlotLocked( bool allow_grow, bool* grew )
    {
        if ( grew )
        {
            *grew = false;
        }
        Slot* slot = nullptr;
        if ( !free_.empty() )
        {
            slot = free_.back();
            free_.pop_back();
        }
        else if ( created_ < capacity_
                  || ( allow_grow && created_ < kMaxSlots ) )
        {
            slot = new Slot();
            slots_.emplace_back(
                slot );  // 仅持锁时改写，交出的元素地址终身稳定
            ++created_;
            if ( grew && created_ > capacity_ )
            {
                *grew = true;
            }
        }
        else
        {
            return nullptr;
        }
        ++in_use_;
        slot->ref.store( 1, std::memory_order_relaxed );
        return slot;
    }

    // 归还槽位（独占结束后）：入空闲栈并记账
    void pushFree( Slot& slot )
    {
        std::lock_guard<std::mutex> lk( mutex_ );
        slot.ref.store( 0, std::memory_order_relaxed );
        ++slot.gen;
        free_.push_back( &slot );
        --in_use_;
        recycled_.fetch_add( 1, std::memory_order_relaxed );
    }

    // 槽位已被本次调用独占，构造无需持锁
    template <class... Args>
    T* fillSlot( Slot& s, Args&&... args )
    {
        static_assert(
            std::is_constructible_v<T, Args...>,
            "frame pool: T must be constructible from acquire() arguments" );
        T* p = s.ptr();
        if ( !s.constructed )
        {
            ::new ( static_cast<void*>( p ) )
                T( std::forward<Args>( args )... );
            s.constructed = true;
            return p;
        }
        if constexpr ( PoolPolicy<T>::kReuse )
        {
            if constexpr ( sizeof...( Args ) == 0 )
            {
                PoolPolicy<T>::clear( *p );
            }
            else
            {
                static_assert(
                    std::is_assignable_v<T&, T>,
                    "frame pool: reusing a slot with args needs assignable T" );
                T tmp( std::forward<Args>( args )... );
                *p = std::move( tmp );
            }
        }
        else
        {
            p->~T();
            ::new ( static_cast<void*>( p ) )
                T( std::forward<Args>( args )... );
        }
        return p;
    }

    // 形态 A 的 deleter：shared_ptr 计数已归零，槽位占用标记随之释放
    void recycleShared( Slot* slot, T* p )
    {
        if constexpr ( PoolPolicy<T>::kReuse )
        {
            PoolPolicy<T>::clear( *p );
        }
        pushFree( *slot );
    }

    std::vector<std::unique_ptr<Slot>>
        slots_;                // 持有槽位所有权，元素地址终身稳定
    std::vector<Slot*> free_;  // 空闲栈
};

}  // namespace detail

/************************************************************************
 * @brief   零分配帧句柄（形态 B）：侵入式引用计数，归零自动还池
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks 由 FramePool<T> 创建；MessageBus 的 subscribeFrame 回调按值收到它。
 *          只暴露 const 视图；发布前用 writable() 填充。
 ************************************************************************/
template <class T>
class Frame
{
public:
    Frame()                     = default;
    Frame( const Frame& other ) = default;

    Frame( Frame&& other ) noexcept
        : p_( other.p_ )
        , box_( std::move( other.box_ ) )
    {
        other.p_ = nullptr;
    }

    Frame& operator=( const Frame& other )
    {
        if ( this != &other )
        {
            p_   = other.p_;
            box_ = other.box_;
        }
        return *this;
    }

    Frame& operator=( Frame&& other ) noexcept
    {
        if ( this != &other )
        {
            p_       = other.p_;
            box_     = std::move( other.box_ );
            other.p_ = nullptr;
        }
        return *this;
    }

    ~Frame() = default;

    const T& operator*() const noexcept { return *p_; }

    const T* operator->() const noexcept { return p_; }

    bool valid() const noexcept { return box_.valid() && p_ != nullptr; }

    explicit operator bool() const noexcept { return valid(); }

    // 独占时才可写：句柄计数 >1 说明已扇出给订阅者，改写会造成数据撕裂
    T& writable() const noexcept
    {
        assert( box_.ref && box_.ref->load( std::memory_order_relaxed ) == 1 );
        return *p_;
    }

    long useCount() const noexcept
    {
        return box_.ref ? static_cast<long>(
                              box_.ref->load( std::memory_order_relaxed ) )
                        : 0;
    }

    void reset() noexcept
    {
        box_.release();
        box_.clear();
        p_ = nullptr;
    }

    // 逃生舱：转成 shared_ptr<const T>（此时会分配控制块，热点链路慎用）
    std::shared_ptr<const T> toShared() const;

    // ---- MessageBus 内部用途：跨 Sample 传递与重建句柄 ----
    detail::FrameBox takeBox() noexcept
    {
        p_ = nullptr;
        return std::move( box_ );
    }

    static Frame fromBox( const detail::FrameBox& b )
    {
        if ( !b.valid() )
        {
            return Frame();
        }
        // FrameBox 拷贝构造即 retain(+1)，不可再手动 retain，否则计数泄漏
        return Frame( static_cast<T*>( b.view ), detail::FrameBox( b ) );
    }

private:
    friend class detail::FramePool<T>;

    Frame( T* p, detail::FrameBox&& b )
        : p_( p )
        , box_( std::move( b ) )
    {
    }

    T* p_ = nullptr;
    detail::FrameBox box_;
};

// ---- FramePool<T> 的成员依赖 Frame<T> 的完整类型，故放到最后定义 ----
namespace detail {

template <class T>
template <class... Args>
Frame<T> FramePool<T>::acquireFrame( Args&&... args )
{
    bool grew  = false;
    Slot* slot = nullptr;
    {
        std::lock_guard<std::mutex> lk( mutex_ );
        slot = takeSlotLocked( true, &grew );
    }
    if ( !slot )
    {
        // 触及 kMaxSlots 硬上限：不阻塞、不抛异常，返回空句柄由调用者自行降级
        noteFallback();
        return Frame<T>();
    }
    if ( grew )
    {
        // 越过 pool_capacity 扩槽位：功能不受影响，但提示调用者该把容量调大了
        noteFallback();
    }
    T* p      = fillSlot( *slot, std::forward<Args>( args )... );
    auto core = std::static_pointer_cast<PoolCore>( this->shared_from_this() );
    return Frame<T>( p,
                     FrameBox( static_cast<void*>( p ),
                               &slot->ref,
                               slot->gen,
                               static_cast<void*>( slot ),
                               std::move( core ) ) );
}

}  // namespace detail

template <class T>
std::shared_ptr<const T> Frame<T>::toShared() const
{
    if ( !valid() )
    {
        return {};
    }
    // 别名 shared_ptr：控制块持有 Frame 副本，存活期间槽位不会被复用
    auto holder = std::make_shared<Frame<T>>( *this );
    return std::shared_ptr<const T>( holder, p_ );
}

}  // namespace yy
