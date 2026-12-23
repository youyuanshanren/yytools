/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   无锁并发积木：Vyukov 有界 MPMC 队列（可直接当 MPSC 用）
 *          与无锁对象池（Treiber 栈 freelist + 版本计数防 ABA）。
 * @file    lockfree_queue.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 定位（与既有队列 / 池的关系）：
 * - yy::YMpscQueue：多生产者场景（如 message_bus 的 publish() 可由任意线程
 *   调用）的无锁积木。T-06 的 yy::SpscRingBuffer 只适用单生产者单消费者；
 *   yy::YBlockingQueue 是加锁 MPMC。本实现采用 Dmitry Vyukov 的有界 MPMC
 *   算法（每槽位一个序号 + 两个原子游标），天然支持 MPSC 与 MPMC，
 *   MPSC 场景下消费者侧无 CAS 竞争。
 * - yy::YLockFreePool：无锁 freelist 对象池（Treiber 栈 + 版本计数防 ABA），
 *   是 object_pool.h 加锁版 yy::YObjectPool 的性能演进；acquire()/release
 *   句柄语义与 YObjectPool 对齐（RAII、池满回退堆分配）。
 *
 * ABA 处理（写死在头注释，见 T-21 验收）：
 * - YMpscQueue：游标单调递增（size_t 回绕周期极长），槽位序号同步单调
 *   推进，不存在"指针被释放又复用"的 ABA 形态；
 * - YLockFreePool：freelist 头为 64 位打包值（高 32 位版本号 + 低 32 位
 *   槽位索引）单字 CAS，任何 push/pop 都推进版本号后再比较交换，
 *   即使同一槽位被并发重复压栈，打包值也必然不同，ABA 被版本号阻断。
 *
 * 内存序约定：
 * - 队列游标推进用 relaxed CAS（竞态由 CAS 保证），元素的发布/观测由
 *   槽位序号 seq 的 acquire/release 承担：push 写完 data 后
 *   seq.store(pos+1, release)，pop 以 seq.load(acquire) 观测；
 * - freelist 的 head 用 acquire/acq_rel，槽位 next 用 acquire 观测。
 *
 * 边界语义：push 满返回 false（不覆盖旧数据）、pop 空返回 false，
 * 与 SpscRingBuffer / YBlockingQueue::try_push 保持一致。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   Vyukov 有界 MPMC 无锁队列（多生产者多消费者均安全，
 *          多生产者单消费者场景即为 MPSC 用法）
 * @tparam  T 元素类型（须可移动构造）
 * @date    2026-12-21
 ************************************************************************/
template <typename T>
class YMpscQueue
{
    static_assert(
        std::is_move_constructible_v<T> || std::is_copy_constructible_v<T>,
        "YMpscQueue: T must be move-constructible or copy-constructible" );

public:
    DELETE_COPY( YMpscQueue )
    DELETE_MOVE( YMpscQueue )

    /************************************************************************
     * @brief   构造队列
     * @param   capacity 容量（内部取整到 2 的幂）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit YMpscQueue( size_t capacity )
        : _mask( roundUpPow2( capacity == 0 ? 1 : capacity ) - 1 )
        , _cells( new Cell[ _mask + 1 ] )
    {
        for ( size_t i = 0; i <= _mask; ++i )
        {
            _cells[ i ].seq.store( i, std::memory_order_relaxed );
        }
    }

    ~YMpscQueue()
    {
        // 析构残留元素（未被消费的）
        const size_t head = _deq.load( std::memory_order_relaxed );
        const size_t tail = _enq.load( std::memory_order_relaxed );
        for ( size_t p = head; p != tail; ++p )
        {
            _cells[ p & _mask ].destroy();
        }
        delete[] _cells;
    }

    /************************************************************************
     * @brief   入队一个元素（任意线程可调用，多生产者安全）
     * @param   item 元素（内部移动）
     * @return  true 成功入队；false 队列已满（不覆盖旧数据）
     * **********************************************************************
     * @remarks
     * 永不阻塞。竞争失败时 compare_exchange_weak 已刷新 pos，重试即可。
     ************************************************************************/
    bool push( T item )
    {
        size_t pos = _enq.load( std::memory_order_relaxed );
        for ( ;; )
        {
            Cell& c                 = _cells[ pos & _mask ];
            const size_t seq        = c.seq.load( std::memory_order_acquire );
            const std::intptr_t dif = static_cast<std::intptr_t>( seq )
                                      - static_cast<std::intptr_t>( pos );
            if ( dif == 0 )
            {
                // 该槽位可入队：CAS 抢占 enq 游标的 pos 位置
                if ( _enq.compare_exchange_weak(
                         pos, pos + 1, std::memory_order_relaxed ) )
                {
                    c.construct( std::move( item ) );
                    // release：元素构造完成先于消费者观测 seq == pos+1
                    c.seq.store( pos + 1, std::memory_order_release );
                    return true;
                }
            }
            else if ( dif < 0 )
            {
                return false;  // 队列满
            }
            else
            {
                // 游标已越过本线程观测值：重读
                pos = _enq.load( std::memory_order_relaxed );
            }
        }
    }

    /************************************************************************
     * @brief   出队一个元素（任意线程可调用，多消费者安全）
     * @param   out 输出元素
     * @return  true 成功取出；false 队列为空
     * **********************************************************************
     * @remarks
     * 永不阻塞。MPSC 场景下仅一个消费者，无 deq 侧 CAS 竞争。
     ************************************************************************/
    bool pop( T& out )
    {
        size_t pos = _deq.load( std::memory_order_relaxed );
        for ( ;; )
        {
            Cell& c                 = _cells[ pos & _mask ];
            const size_t seq        = c.seq.load( std::memory_order_acquire );
            const std::intptr_t dif = static_cast<std::intptr_t>( seq )
                                      - static_cast<std::intptr_t>( pos + 1 );
            if ( dif == 0 )
            {
                if ( _deq.compare_exchange_weak(
                         pos, pos + 1, std::memory_order_relaxed ) )
                {
                    out = std::move( c.value() );
                    c.destroy();
                    // release：槽位清空完成先于生产者复用（seq == pos+容量
                    // 表示该槽位空闲且对齐到下一圈）
                    c.seq.store( pos + _mask + 1, std::memory_order_release );
                    return true;
                }
            }
            else if ( dif < 0 )
            {
                return false;  // 队列空
            }
            else
            {
                pos = _deq.load( std::memory_order_relaxed );
            }
        }
    }

    /************************************************************************
     * @brief   当前元素数量（并发下为近似值）
     * @return  元素数量
     * **********************************************************************
     * @remarks
     ************************************************************************/
    size_t size() const
    {
        return _enq.load( std::memory_order_relaxed )
               - _deq.load( std::memory_order_relaxed );
    }

    /************************************************************************
     * @brief   队列容量（取整到 2 的幂后的实际容量）
     * @return  实际容量
     * **********************************************************************
     * @remarks
     ************************************************************************/
    size_t capacity() const { return _mask + 1; }

    /************************************************************************
     * @brief   队列是否为空
     * @return  true 为空
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool empty() const { return size() == 0; }

private:
    static size_t roundUpPow2( size_t v )
    {
        size_t p = 1;
        while ( p < v )
        {
            p <<= 1;
        }
        return p;
    }

    /// 槽位：序号 + 原始存储（序号承担发布/观测内存序）
    struct Cell
    {
        std::atomic<size_t> seq { 0 };
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];

        T& value()
        {
            return *reinterpret_cast<T*>( static_cast<void*>( raw ) );
        }

        template <class U>
        void construct( U&& item )
        {
            ::new ( static_cast<void*>( raw ) ) T( std::forward<U>( item ) );
        }

        void destroy() { value().~T(); }
    };

    /// 入队游标：竞态由 CAS 保证，元素可见性由 Cell::seq 保证
    alignas( 64 ) std::atomic<size_t> _enq { 0 };  /// 出队游标
    alignas( 64 ) std::atomic<size_t> _deq { 0 };

    size_t _mask = 0;  // 容量 - 1（声明在 _cells 之前：构造列表依赖其值）
    Cell* _cells = nullptr;
};

/************************************************************************
 * @brief   无锁对象池：Treiber 栈 freelist + 版本计数防 ABA，
 *          yy::YObjectPool（object_pool.h，加锁版）的无锁演进版
 * @tparam  T 元素类型（须可默认构造）
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - acquire() 返回 RAII 句柄：拷贝递增槽位内引用计数，归零自动按池策略
 *   清空并归还 freelist；池满时回退堆分配（计 fallback），句柄始终有效；
 * - reset() 定制点优先级与 YObjectPool 一致：优先 T::reset()，
 *   其次 *p = T{}，否则析构重建（复用槽位内存）；
 * - 槽位构造时一次性预分配，稳态 acquire/release 零锁零分配；
 * - 池须以 shared_ptr 持有（create()），句柄内部保活，池可先于最后一个
 *   句柄析构而不悬挂；
 * - 对象生命周期约束：最后一个句柄归零才允许池复用槽位；句柄不阻塞池
 *   其他槽位的并发取用。
 ************************************************************************/
template <typename T>
class YLockFreePool final
    : public std::enable_shared_from_this<YLockFreePool<T>>
{
    static_assert( std::is_default_constructible_v<T>,
                   "YLockFreePool: T must be default-constructible" );

public:
    /************************************************************************
     * @brief   创建池（统一走 shared_ptr，句柄保活依赖它）
     * @param   capacity 预分配槽位数
     * @param   fallback_sink 总线级回退计数（可选）
     * @return  池的 shared_ptr
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static std::shared_ptr<YLockFreePool> create(
        std::size_t capacity,
        std::atomic<std::uint64_t>* fallback_sink = nullptr )
    {
        return std::shared_ptr<YLockFreePool>(
            new YLockFreePool( capacity, fallback_sink ) );
    }

private:
    // 槽位与回退堆块定义在后文；YHandle 仅以指针引用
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

public:
    /************************************************************************
     * @brief   RAII 句柄：拷贝递增引用计数，归零自动还池
     * @date    2026-12-21
     * **********************************************************************
     * @remarks 池满回退时句柄持有堆控制块 HeapBlock，释放即销毁
     ************************************************************************/
    class YHandle
    {
        friend class YLockFreePool;

    public:
        YHandle() = default;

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

        ~YHandle() { release(); }

        // 池句柄提供可变访问（填数据）；扇出后请勿改写，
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

        bool valid() const noexcept
        {
            return ( _slot != nullptr ) || ( _hb != nullptr );
        }

        explicit operator bool() const noexcept { return valid(); }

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
                        // 嵌套类可直接访问外围类私有成员
                        _pool->recycleSlot( _slot );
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

        std::shared_ptr<YLockFreePool> _pool;
        Slot* _slot    = nullptr;  // 槽位（回退时为 null）
        HeapBlock* _hb = nullptr;  // 回退堆块（正常时为 null）
    };

    /************************************************************************
     * @brief   取一个对象（任意线程可调用，无锁）
     * @return  RAII 句柄；池满时回退堆分配（计 fallback），句柄始终有效
     * **********************************************************************
     * @remarks
     * 对象按池策略构造/重建：新槽位默认构造，复用槽位走 reset() 定制点
     ************************************************************************/
    YHandle acquire()
    {
        std::uint32_t idx = 0;
        if ( popFree( idx ) )
        {
            Slot& s = _slots[ idx ];
            T* p    = reinterpret_cast<T*>( static_cast<void*>( s.raw ) );
            if ( !s.constructed )
            {
                ::new ( static_cast<void*>( p ) ) T();
                s.constructed = true;
            }
            else
            {
                Policy::clear( *p );
            }
            s.ref.store( 1, std::memory_order_relaxed );

            YHandle h;
            h._pool = this->shared_from_this();
            h._slot = &s;
            return h;
        }

        // 池满：回退堆分配（计 fallback），语义与 YObjectPool 一致
        noteFallback();
        YHandle h;
        h._pool = this->shared_from_this();
        h._hb   = new HeapBlock();
        ::new ( static_cast<void*>( h._hb->raw ) ) T();
        return h;
    }

    /************************************************************************
     * @brief   取一个对象并用给定参数重建（语义对齐 YObjectPool::acquire）
     * @tparam  Args 构造参数类型
     * @param   args 构造参数
     * @return  RAII 句柄
     * **********************************************************************
     * @remarks 复用槽位时构造临时对象再移动赋值（与 YObjectPool 一致）
     ************************************************************************/
    template <class... Args>
    YHandle acquire( Args&&... args )
    {
        std::uint32_t idx = 0;
        if ( popFree( idx ) )
        {
            Slot& s = _slots[ idx ];
            T* p    = reinterpret_cast<T*>( static_cast<void*>( s.raw ) );
            if ( !s.constructed )
            {
                ::new ( static_cast<void*>( p ) )
                    T( std::forward<Args>( args )... );
                s.constructed = true;
            }
            else
            {
                // 复用槽位：先按池策略清空，再析构重建以带上参数
                // （纯槽位操作，稳态仍零堆分配）
                Policy::clear( *p );
                p->~T();
                ::new ( static_cast<void*>( p ) )
                    T( std::forward<Args>( args )... );
            }
            s.ref.store( 1, std::memory_order_relaxed );

            YHandle h;
            h._pool = this->shared_from_this();
            h._slot = &s;
            return h;
        }

        // 池满：回退堆分配（计 fallback），语义与 YObjectPool 一致
        noteFallback();
        YHandle h;
        h._pool = this->shared_from_this();
        h._hb   = new HeapBlock();
        ::new ( static_cast<void*>( h._hb->raw ) )
            T( std::forward<Args>( args )... );
        return h;
    }

    /************************************************************************
     * @brief   池容量（预分配槽位数）
     * @return  槽位数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::size_t capacity() const { return _capacity; }

    /************************************************************************
     * @brief   当前在外部持有的对象数（近似值）
     * @return  在途对象数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::size_t inUse() const
    {
        return _inUse.load( std::memory_order_relaxed );
    }

    /************************************************************************
     * @brief   累计池满回退次数
     * @return  回退次数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::uint64_t fallback() const
    {
        return _fallback.load( std::memory_order_relaxed );
    }

private:
    static constexpr std::uint32_t kNil = 0xFFFFFFFFu;

    /************************************************************************
     * @brief   清空策略定制点：与 object_pool.h 的 PoolPolicy 优先级一致
     * **********************************************************************
     * @remarks 优先 T::reset()，其次 *p = T{}（避免与本文件外同名类冲突，
     *          独立定义为嵌套 trait）
     ************************************************************************/
    struct Policy
    {
        template <class U, class = void>
        struct HasReset : std::false_type
        {
        };

        template <class U>
        struct HasReset<U, std::void_t<decltype( std::declval<U&>().reset() )>>
            : std::true_type
        {
        };

        static constexpr bool kReset = HasReset<T>::value;
        static constexpr bool kAssign =
            std::is_default_constructible_v<T> && std::is_move_assignable_v<T>;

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

    YLockFreePool( std::size_t capacity, std::atomic<std::uint64_t>* sink )
        : _capacity( capacity == 0 ? 1 : capacity )
        , _sink( sink )
        , _slots( new Slot[ _capacity ] )
    {
        // 初始化 freelist：0 -> 1 -> ... -> kNil
        for ( std::size_t i = 0; i < _capacity; ++i )
        {
            _slots[ i ].next.store( ( i + 1 < _capacity )
                                        ? static_cast<std::uint32_t>( i + 1 )
                                        : kNil,
                                    std::memory_order_relaxed );
        }
        _head.store( pack( 0, 0 ), std::memory_order_relaxed );
    }

    struct Slot
    {
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];
        std::atomic<std::uint32_t> next { kNil };  // freelist 后继
        std::atomic<std::uint32_t> ref { 0 };      // 句柄计数
        bool constructed = false;
    };

    static std::uint64_t pack( std::uint32_t version, std::uint32_t index )
    {
        return ( static_cast<std::uint64_t>( version ) << 32 )
               | static_cast<std::uint64_t>( index );
    }

    /************************************************************************
     * @brief   无锁弹出 freelist 头（Treiber 栈 + 版本计数防 ABA）
     * @param   idx 输出槽位索引
     * @return  true 取到空闲槽位；false 池满
     * **********************************************************************
     * @remarks
     * CAS 的比较值包含版本号：即使索引被并发重复压栈，打包值必然不同
     ************************************************************************/
    bool popFree( std::uint32_t& idx )
    {
        std::uint64_t head = _head.load( std::memory_order_acquire );
        for ( ;; )
        {
            const std::uint32_t cur = static_cast<std::uint32_t>( head );
            if ( cur == kNil )
            {
                return false;
            }
            const std::uint32_t next =
                _slots[ cur ].next.load( std::memory_order_acquire );
            const std::uint64_t want =
                pack( static_cast<std::uint32_t>( head >> 32 ) + 1, next );
            if ( _head.compare_exchange_weak(
                     head, want, std::memory_order_acq_rel ) )
            {
                idx = cur;
                _inUse.fetch_add( 1, std::memory_order_relaxed );
                return true;
            }
            // CAS 失败时 head 已被刷新为新观测值，循环重试
        }
    }

    /************************************************************************
     * @brief   无锁压入 freelist 头（版本号推进防 ABA）
     * @param   slot 待归还的槽位
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void pushFree( Slot& slot )
    {
        std::uint64_t head = _head.load( std::memory_order_acquire );
        const std::uint32_t idx =
            static_cast<std::uint32_t>( &slot - _slots.get() );
        for ( ;; )
        {
            slot.next.store( static_cast<std::uint32_t>( head ),
                             std::memory_order_relaxed );
            const std::uint64_t want =
                pack( static_cast<std::uint32_t>( head >> 32 ) + 1, idx );
            if ( _head.compare_exchange_weak(
                     head, want, std::memory_order_acq_rel ) )
            {
                return;
            }
        }
    }

    /************************************************************************
     * @brief   归还槽位（最后一个句柄引用归零时调用）
     * @param   slot 待归还的槽位
     * **********************************************************************
     * @remarks 对象按池策略清空后压回 freelist
     ************************************************************************/
    void recycleSlot( Slot* slot )
    {
        T* p = reinterpret_cast<T*>( static_cast<void*>( slot->raw ) );
        if constexpr ( Policy::kReset || Policy::kAssign )
        {
            Policy::clear( *p );
        }
        else
        {
            p->~T();
            slot->constructed = false;
        }
        slot->ref.store( 0, std::memory_order_relaxed );
        _inUse.fetch_sub( 1, std::memory_order_relaxed );
        pushFree( *slot );
    }

    void noteFallback()
    {
        _fallback.fetch_add( 1, std::memory_order_relaxed );
        if ( _sink != nullptr )
        {
            _sink->fetch_add( 1, std::memory_order_relaxed );
        }
    }

    std::size_t _capacity;
    std::atomic<std::uint64_t>* _sink;
    std::unique_ptr<Slot[]> _slots;
    /// freelist 头：高 32 位版本号 + 低 32 位槽位索引
    alignas( 64 ) std::atomic<std::uint64_t> _head { 0 };
    std::atomic<std::uint64_t> _fallback { 0 };
    std::atomic<std::size_t> _inUse { 0 };
};

}  // namespace yy
