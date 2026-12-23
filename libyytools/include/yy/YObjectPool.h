/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   通用对象池 YObjectPool<T>：槽位地址终身稳定 + RAII 句柄 +
 *          引用计数，稳态零分配；YFramePool（frame_pool.h）是其薄封装。
 * @file    object_pool.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 目标：把 frame_pool.h 已验证的池机制（槽位地址终身稳定、reset() 探测
 * 顺序、RAII 句柄、池满回退与统计、生命周期兜底）抽出去业务化的
 * yy::YObjectPool<T>，供任意类型复用；YFramePool<T> 改为基于本池的薄封装
 * （公开 API 与行为保持不变，test_yy_frame_pool 不修改即通过）。
 *
 * 机制要点：
 * - 槽位存储固定，稳态下不再申请释放内存；对象清空走 PoolPolicy 定制点：
 *   优先 T::reset()，其次 *p = T{}，否则析构重建（复用槽位内存本身）；
 * - acquire() 返回 RAII 句柄：拷贝递增槽位内引用计数，归零自动清空
 *   并归还空闲栈；池满时回退堆分配（计 fallback），句柄始终有效；
 * - 池的生命周期由句柄持有的 shared_ptr 兜底：池可先于最后一个句柄
 *   析构而不悬挂；
 * - 空闲栈用 mutex 保护（acquire 多在生产者线程、release 在工作线程，
 *   临界区仅一次 push/pop）。无锁演进版见 lockfree_queue.h 的
 *   yy::YLockFreePool（Treiber 栈 + 版本计数防 ABA）。
 *
 * 继承约束（写死）：YObjectPool<T> 是唯一带 enable_shared_from_this 的
 * 层级，YFramePool<T> 只能继承 YObjectPool<T>、不得再挂第二层
 * enable_shared_from_this（shared_ptr 只会给其中一个基类赋 weak_this，
 * 双层会导致其中一层 shared_from_this() 抛 bad_weak_ptr）。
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

// YFramePool（frame_pool.h）基于本池做薄封装，friend 授权其复用槽位机制
template <class T>
class YFramePool;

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

    /************************************************************************
     * @brief   归还槽位时就地清空对象，仅 kReuse 时有意义
     * @param   v 待清空的对象引用
     * **********************************************************************
     * @remarks
     * 优先调用 T::reset()，否则用 T{} 赋值清空
     * kReuse=false 时槽位通过析构加 placement new 重建，仍复用槽位内存本身
     ************************************************************************/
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
 * @remarks FrameBox / YObjectPool::YHandle 只依赖本类型即可保活并归还槽位
 *          （类型擦除）。
 ************************************************************************/
class YY_API PoolCore
{
    DELETE_COPY_MOVE( PoolCore )

public:
    explicit PoolCore( std::size_t capacity,
                       std::atomic<std::uint64_t>* fallback_sink = nullptr );

    /************************************************************************
     * @brief   析构池公共基类
     * **********************************************************************
     * @remarks
     ************************************************************************/
    virtual ~PoolCore();

    /************************************************************************
     * @brief   归还槽位（引用计数归零时调用）：清空内容 + 入空闲栈
     * **********************************************************************
     * @remarks
     * slot 为 acquire 时交出的槽位地址（槽位地址终身稳定），因此归还
     * 路径无需查表，也不与槽位并发扩容构成数据竞争。
     ************************************************************************/
    virtual void recycleSlot( void* slot ) = 0;

    /************************************************************************
     * @brief   返回池的槽位容量上限
     * @return  池的槽位容量上限
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::size_t capacity() const;

    /************************************************************************
     * @brief   返回已创建的槽位数（高水位）
     * @return  已创建的槽位数（高水位）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::size_t slots() const;  // 已创建槽位数（高水位）

    /************************************************************************
     * @brief   返回仍在外部存活的帧数
     * @return  当前被外部持有、尚未归还的帧数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::size_t inUse() const;  // 仍在外部存活的帧数

    /************************************************************************
     * @brief   返回累计回收的槽位次数
     * @return  累计回收的槽位次数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::uint64_t recycled() const;

    /************************************************************************
     * @brief   返回累计池满回退次数
     * @return  累计池满回退次数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::uint64_t fallback() const;

protected:
    /************************************************************************
     * @brief   记录一次池满回退，递增本池计数并通知总线级 sink
     * **********************************************************************
     * @remarks
     * 回退次数同时计入本池计数与总线级 sink
     ************************************************************************/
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
 * @remarks YMessageBus 的 YSample
 * 持有它，使侵入式计数帧能穿过总线而不额外分配。
 ************************************************************************/
struct YY_API FrameBox
{
    void* view = nullptr;  // 指向槽位内的 T
    std::atomic<std::uint32_t>* ref =
        nullptr;                     // 槽位内引用计数；nullptr = 空盒
    std::uint32_t gen = 0;           // 代数，防 ABA
    void* slot        = nullptr;     // 槽位地址（交还池时使用）
    std::shared_ptr<PoolCore> pool;  // 保活池（拷贝仅原子加减）

    /************************************************************************
     * @brief   构造一个空帧盒子
     * **********************************************************************
     * @remarks
     * 空盒的 ref 为 nullptr，valid() 返回 false
     ************************************************************************/
    FrameBox() = default;

    /************************************************************************
     * @brief   用槽位视图、引用计数、代数、槽位地址和池指针构造帧盒子
     * @param   v 指向槽位内对象的指针
     * @param   r 槽位内引用计数指针
     * @param   g 槽位代数，用于防 ABA
     * @param   s 槽位地址，归还池时使用
     * @param   p 用于保活池的 shared_ptr
     * **********************************************************************
     * @remarks
     ************************************************************************/
    FrameBox( void* v,
              std::atomic<std::uint32_t>* r,
              std::uint32_t g,
              void* s,
              std::shared_ptr<PoolCore> p );

    /************************************************************************
     * @brief   拷贝构造帧盒子并将槽位引用计数加一
     * @param   other 待拷贝的帧盒子
     * **********************************************************************
     * @remarks
     * 拷贝仅增加原子引用计数，不分配内存
     ************************************************************************/
    FrameBox( const FrameBox& other );
    FrameBox& operator=( const FrameBox& other );

    /************************************************************************
     * @brief   移动构造帧盒子，接管 other 的槽位引用而不增加计数
     * @param   other 被移动的帧盒子
     * **********************************************************************
     * @remarks
     ************************************************************************/
    FrameBox( FrameBox&& other ) noexcept;
    FrameBox& operator=( FrameBox&& other ) noexcept;

    /************************************************************************
     * @brief   析构帧盒子，递减槽位引用计数，归零时自动归还池
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~FrameBox();

    /************************************************************************
     * @brief   判断帧盒子是否有效
     * @return  ref 非空即有效返回 true，空盒返回 false
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool valid() const noexcept { return ref != nullptr; }

    /************************************************************************
     * @brief   增加槽位的引用计数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void retain() const noexcept;

    /************************************************************************
     * @brief   减少槽位引用计数，归零时归还槽位
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void release() noexcept;

    /************************************************************************
     * @brief   清空帧盒子，使其变为空盒
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void clear() noexcept;
};

}  // namespace detail

/************************************************************************
 * @brief   通用对象池：槽位地址终身稳定，对象内存复用，稳态零分配
 * @tparam  T 元素类型（无参 acquire 要求可默认构造）
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - 预分配块数由构造参数指定；池满（在途对象数达到容量）时 acquire()
 *   回退堆分配（计 fallback），绝不阻塞、不抛异常；
 * - reset() 定制点优先级：优先 T::reset()，其次 *p = T{}，否则析构重建；
 * - 稳态分配次数为 0（可在单测中用分配计数钩子断言）；
 * - 通过 create() 以 shared_ptr 创建，句柄保活。
 ************************************************************************/
template <class T>
class YObjectPool
    : public detail::PoolCore
    , public std::enable_shared_from_this<YObjectPool<T>>
{
public:
    // 槽位定义在本类后半部分；YHandle 仅以指针引用（完整类型在后文可见）
    struct Slot;

    /************************************************************************
     * @brief   池满回退时的堆控制块：引用计数 + 对象存储一体分配
     * **********************************************************************
     * @remarks 拷贝共享同一控制块，最后一个引用归零即销毁
     ************************************************************************/
    struct HeapBlock
    {
        std::atomic<std::uint32_t> ref { 1 };
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];

        T* ptr() { return reinterpret_cast<T*>( static_cast<void*>( raw ) ); }
    };

    /************************************************************************
     * @brief   RAII 句柄：拷贝递增引用计数，归零自动还池
     * @date    2026-12-21
     * **********************************************************************
     * @remarks 池满回退时句柄持有堆控制块 HeapBlock，释放即销毁
     ************************************************************************/
    class YHandle
    {
        friend class YObjectPool;

    public:
        YHandle() = default;

        /************************************************************************
         * @brief   拷贝构造句柄，递增槽位引用计数
         * @param   other 待拷贝的句柄
         * **********************************************************************
         * @remarks 拷贝仅增加原子引用计数，不分配内存
         ************************************************************************/
        YHandle( const YHandle& other ) { copyFrom( other ); }

        YHandle& operator=( const YHandle& other )
        {
            if ( this != &other )
            {
                release();
                copyFrom( other );
            }
            return *this;
        }

        /************************************************************************
         * @brief   移动构造句柄，接管 other 的引用而不增加计数
         * @param   other 被移动的句柄
         * **********************************************************************
         * @remarks
         ************************************************************************/
        YHandle( YHandle&& other ) noexcept { takeFrom( other ); }

        YHandle& operator=( YHandle&& other ) noexcept
        {
            if ( this != &other )
            {
                release();
                takeFrom( other );
            }
            return *this;
        }

        /************************************************************************
         * @brief   析构句柄，最后一个引用归零时对象自动还池
         * **********************************************************************
         * @remarks
         ************************************************************************/
        ~YHandle() { release(); }

        // 通用对象池句柄提供可变访问（填数据）；扇出后请勿改写，
        // 改写请走 writable()（带独占断言）
        T& operator*() const noexcept { return *ptr(); }

        T* operator->() const noexcept { return ptr(); }

        /************************************************************************
         * @brief   返回对象的可写引用（仅句柄独占时可用）
         * @return  T 的可写引用
         * **********************************************************************
         * @remarks 句柄计数 > 1 表示已扇出，改写会造成数据撕裂（断言校验）
         ************************************************************************/
        T& writable() const noexcept
        {
            assert( refPtr() != nullptr
                    && refPtr()->load( std::memory_order_relaxed ) == 1 );
            return *ptr();
        }

        /************************************************************************
         * @brief   判断句柄是否有效
         * @return  持有槽位或堆对象时返回 true
         * **********************************************************************
         * @remarks
         ************************************************************************/
        bool valid() const noexcept
        {
            return ( _slot != nullptr ) || ( _hb != nullptr );
        }

        explicit operator bool() const noexcept { return valid(); }

        /************************************************************************
         * @brief   返回句柄当前的引用计数
         * @return  槽位引用计数，无效句柄返回 0
         * **********************************************************************
         * @remarks
         ************************************************************************/
        long useCount() const noexcept
        {
            const std::atomic<std::uint32_t>* r = refPtr();
            return r ? static_cast<long>( r->load( std::memory_order_relaxed ) )
                     : 0;
        }

        /************************************************************************
         * @brief   释放引用并清空句柄
         * **********************************************************************
         * @remarks 最后一个引用归零时按归属（槽位 / 堆块）回收
         ************************************************************************/
        void release() noexcept
        {
            std::atomic<std::uint32_t>* r = refPtr();
            if ( r != nullptr )
            {
                if ( r->fetch_sub( 1, std::memory_order_acq_rel ) == 1 )
                {
                    if ( _slot != nullptr )
                    {
                        // 走 PoolCore 虚接口：YFramePool 可改写回收语义
                        _pool->recycleSlot( static_cast<void*>( _slot ) );
                    }
                    else
                    {
                        _hb->ptr()->~T();
                        delete _hb;
                    }
                }
                clear();
            }
        }

    private:
        std::atomic<std::uint32_t>* refPtr() const noexcept
        {
            if ( _slot != nullptr )
            {
                return &_slot->ref;
            }
            return ( _hb != nullptr ) ? &_hb->ref : nullptr;
        }

        T* ptr() const noexcept
        {
            if ( _slot != nullptr )
            {
                return reinterpret_cast<T*>( static_cast<void*>( _slot->raw ) );
            }
            return ( _hb != nullptr ) ? _hb->ptr() : nullptr;
        }

        void copyFrom( const YHandle& other )
        {
            if ( other.valid() )
            {
                _pool = other._pool;
                _slot = other._slot;
                _hb   = other._hb;
                refPtr()->fetch_add( 1, std::memory_order_relaxed );
            }
        }

        void takeFrom( YHandle& other ) noexcept
        {
            _pool       = std::move( other._pool );
            _slot       = other._slot;
            _hb         = other._hb;
            other._slot = nullptr;
            other._hb   = nullptr;
        }

        void clear() noexcept
        {
            _pool.reset();
            _slot = nullptr;
            _hb   = nullptr;
        }

        std::shared_ptr<YObjectPool> _pool;
        Slot* _slot    = nullptr;  // 槽位（回退时为 null）
        HeapBlock* _hb = nullptr;  // 回退堆块（正常时为 null）
    };

    /************************************************************************
     * @brief   构造对象池
     * @param   capacity 预分配块数（容量上限）
     * @param   fallback_sink 总线级回退计数（可选）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit YObjectPool( std::size_t capacity,
                          std::atomic<std::uint64_t>* fallback_sink = nullptr )
        : PoolCore( capacity, fallback_sink )
    {
    }

    /************************************************************************
     * @brief   析构池，显式析构所有已构造的槽位对象
     * **********************************************************************
     * @remarks
     * 逐个对 constructed 为真的槽位调用 T 的析构函数
     ************************************************************************/
    ~YObjectPool() override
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
     * @brief   取一个对象，返回 RAII 句柄
     * @return  RAII 句柄；池满时回退堆分配（计 fallback），句柄始终有效
     * **********************************************************************
     * @remarks
     * 新槽位默认构造，复用槽位走 reset() 定制点（PoolPolicy::clear）
     ************************************************************************/
    YHandle acquire()
    {
        Slot* slot = nullptr;
        {
            std::lock_guard<std::mutex> lk( mutex_ );
            slot = takeSlotLocked( false, nullptr );
        }
        if ( slot == nullptr )
        {
            noteFallback();
            YHandle h;
            h._pool = this->shared_from_this();
            h._hb   = new HeapBlock();
            ::new ( static_cast<void*>( h._hb->raw ) ) T();
            return h;
        }

        T* p = fillSlot( *slot );
        slot->ref.store( 1, std::memory_order_relaxed );

        YHandle h;
        h._pool = this->shared_from_this();
        h._slot = slot;
        return h;
    }

    /************************************************************************
     * @brief   取一个对象并用给定参数构造/重建
     * @tparam  Args 构造参数类型
     * @param   args 构造 T 所用的参数
     * @return  RAII 句柄
     * **********************************************************************
     * @remarks 复用槽位时构造临时对象再移动赋值（须可移动赋值）
     ************************************************************************/
    template <class... Args>
    YHandle acquire( Args&&... args )
    {
        Slot* slot = nullptr;
        {
            std::lock_guard<std::mutex> lk( mutex_ );
            slot = takeSlotLocked( false, nullptr );
        }
        if ( slot == nullptr )
        {
            noteFallback();
            YHandle h;
            h._pool = this->shared_from_this();
            h._hb   = new HeapBlock();
            ::new ( static_cast<void*>( h._hb->raw ) )
                T( std::forward<Args>( args )... );
            return h;
        }

        T* p = fillSlot( *slot, std::forward<Args>( args )... );

        YHandle h;
        h._pool = this->shared_from_this();
        h._slot = slot;
        return h;
    }

    /************************************************************************
     * @brief   归还槽位：按池策略就地清空对象后压入空闲栈
     * @param   addr 待归还的槽位地址
     * **********************************************************************
     * @remarks
     * 仅 kReuse 时调用 PoolPolicy::clear 清空对象；YHandle 归零回收路径
     ************************************************************************/
    void recycleSlot( void* addr ) override
    {
        Slot* slot = static_cast<Slot*>( addr );
        if constexpr ( detail::PoolPolicy<T>::kReuse )
        {
            detail::PoolPolicy<T>::clear( *slot->ptr() );
        }
        pushFree( *slot );
    }

    // ---- 以下机制供 YFramePool<T> 薄封装复用（friend 授权），不属于对外
    // 稳定 API：外部请一律走 acquire() / YHandle ----
    friend class YFramePool<T>;

    /************************************************************************
     * @brief   槽位：原始存储 + 句柄计数 + 代数 + 构造标记
     * **********************************************************************
     * @remarks 槽位地址终身稳定（unique_ptr 持有所有权）
     ************************************************************************/
    struct Slot
    {
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];
        std::atomic<std::uint32_t> ref {
            0
        };  // 占用标记（YHandle 恒为 1 起步）/ 句柄计数
        std::uint32_t gen = 0;
        bool constructed  = false;

        /************************************************************************
         * @brief   返回槽位原始内存中构造的对象指针
         * @return  指向槽位内 T 对象的指针
         * **********************************************************************
         * @remarks
         ************************************************************************/
        T* ptr() { return reinterpret_cast<T*>( static_cast<void*>( raw ) ); }

        /************************************************************************
         * @brief   返回槽位原始内存中构造的常量对象指针
         * @return  指向槽位内 const T 对象的指针
         * **********************************************************************
         * @remarks
         ************************************************************************/
        const T* ptr() const
        {
            return reinterpret_cast<const T*>(
                static_cast<const void*>( raw ) );
        }
    };

    /************************************************************************
     * @brief   持锁取一个空闲槽位并置占用标记与记账，无可用槽位返回 nullptr
     * @param   allow_grow 是否允许越过容量上限新建槽位
     * @param   grew 非空时回报本次是否越过容量新建
     * @return  取到的槽位指针，无可用槽位时返回 nullptr
     * **********************************************************************
     * @remarks
     * 需持锁调用
     * allow_grow 为 false 时仅在已创建槽位少于 capacity_ 的前提下新建
     * allow_grow 为 true 时可越过 capacity_ 新建（上限 kMaxSlots），新槽位
     * 永久保留；grew 非空时回报本次是否越过 capacity_ 新建
     ************************************************************************/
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

    /************************************************************************
     * @brief   将独占结束的槽位归还空闲栈并更新记账
     * @param   slot 待归还的槽位
     * **********************************************************************
     * @remarks
     * 置 ref 为 0、递增代数、压入空闲栈并递减 in_use_
     ************************************************************************/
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

    /************************************************************************
     * @brief   在已独占的槽位中构造或重建对象，无需持锁
     * @param   s 本次独占的槽位
     * @param   args 构造 T 所用的参数
     * @return  指向槽位内 T 对象的指针
     * **********************************************************************
     * @remarks
     * 槽位已被本次调用独占，构造无需持锁
     ************************************************************************/
    template <class... Args>
    T* fillSlot( Slot& s, Args&&... args )
    {
        static_assert(
            std::is_constructible_v<T, Args...>,
            "object pool: T must be constructible from acquire() arguments" );
        T* p = s.ptr();
        if ( !s.constructed )
        {
            ::new ( static_cast<void*>( p ) )
                T( std::forward<Args>( args )... );
            s.constructed = true;
            return p;
        }
        if constexpr ( detail::PoolPolicy<T>::kReuse )
        {
            if constexpr ( sizeof...( Args ) == 0 )
            {
                detail::PoolPolicy<T>::clear( *p );
            }
            else
            {
                static_assert( std::is_assignable_v<T&, T>,
                               "object pool: reusing a slot with args needs "
                               "assignable T" );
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

    /************************************************************************
     * @brief   Form A（shared_ptr）的回收回调：计数归零后清空对象并归还槽位
     * @param   slot 待归还的槽位
     * @param   p 槽位内的对象指针
     * **********************************************************************
     * @remarks
     * 仅 kReuse 时调用 PoolPolicy::clear 清空对象
     ************************************************************************/
    void recycleShared( Slot* slot, T* p )
    {
        (void)p;
        if constexpr ( detail::PoolPolicy<T>::kReuse )
        {
            detail::PoolPolicy<T>::clear( *slot->ptr() );
        }
        pushFree( *slot );
    }

    static constexpr std::size_t kMaxSlots = 4096;  // 自动扩容的硬上限

    std::vector<std::unique_ptr<Slot>>
        slots_;                // 持有槽位所有权，元素地址终身稳定
    std::vector<Slot*> free_;  // 空闲栈
};

}  // namespace yy
