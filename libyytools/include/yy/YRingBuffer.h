/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   SPSC 无锁环形队列：单生产者单消费者、定长、无锁、永不阻塞。
 *          与 YBlockingQueue（加锁 MPMC + 阻塞/超时/关闭）、TripleBuffer
 *          （取最新、丢中间帧）定位不同、互不替代。
 * @file    ring_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 定位边界（与既有队列的区别，勿混用）：
 * - yy::SpscRingBuffer：SPSC 定长无锁，push 满返回 false（不覆盖旧数据）、
 *   pop 空返回 false，绝不阻塞；适合"一个采集线程 → 一个处理线程"的
 *   固定管道。多生产者场景（如 message_bus 的 publish()）请用
 *   YBlockingQueue 或 lockfree_queue.h 的 yy::YMpscQueue，本类不适用。
 * - yy::YBlockingQueue：加锁 MPMC，阻塞 / 超时 / close() 优雅关闭。
 * - yy::TripleBuffer：三缓冲取最新，允许丢中间帧。
 *
 * 实现要点：
 * - 容量必须为 2 的幂，索引自增回绕用位与替代取模（power-of-two masking）；
 * - 写侧游标与读侧游标各自独占 cache line（alignas(64) + static_assert
 *   偏移断言），防止伪共享把两条 CPU cache line 互相打脏；
 * - 内存序：push 对 size 的发布用 release，pop 观测用 acquire，
 *   保证元素构造完成先于对端可见；
 * - T 须可移动构造；队列析构前排空在途元素由使用者保证
 *   （队列不持有除存储外的任何生命周期资源）。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   SPSC 无锁环形队列
 * @tparam  T 元素类型（须可移动构造）
 * @date    2026-12-21
 ************************************************************************/
template <typename T>
class SpscRingBuffer
{
    static_assert(
        std::is_move_constructible_v<T> || std::is_copy_constructible_v<T>,
        "SpscRingBuffer: T must be move-constructible or copy-constructible" );

public:
    DELETE_COPY( SpscRingBuffer )
    DELETE_MOVE( SpscRingBuffer )

    /************************************************************************
     * @brief   构造队列
     * @param   capacity 容量，必须是 2 的幂且 >= 1
     * **********************************************************************
     * @remarks
     * 非 2 的幂容量会被向上取整到最近的 2 的幂（floor 到 1 位序）
     ************************************************************************/
    explicit SpscRingBuffer( size_t capacity )
        : _indexMask( roundUpPow2( capacity ) - 1 )
    {
        // power-of-two masking 的前提：slots_ 按容量取整后分配
        _slots = new Slot[ _indexMask + 1 ];
    }

    ~SpscRingBuffer()
    {
        // 只析构尚未被消费的元素（构造过的槽位）
        const size_t n = size();
        for ( size_t i = 0; i < n; ++i )
        {
            _slots[ ( _cur.head.load( std::memory_order_relaxed ) + i )
                    & _indexMask ]
                .destroy();
        }
        delete[] _slots;
    }

    /************************************************************************
     * @brief   入队一个元素（仅在单生产者线程调用）
     * @param   item 元素（内部移动）
     * @return  true 成功入队；false 队列已满（元素保持不变，不覆盖旧数据）
     * **********************************************************************
     * @remarks
     * 永不阻塞；满即失败是本类的契约（丢弃决策交给调用者）
     ************************************************************************/
    bool push( T item )
    {
        const size_t tail = _cur.tail.load( std::memory_order_relaxed );
        // 观测消费者的 head：acquire 保证消费完的槽位才可复用
        const size_t head = _cur.head.load( std::memory_order_acquire );
        if ( tail - head > _indexMask )
        {
            return false;  // 满
        }
        _slots[ tail & _indexMask ].construct( std::move( item ) );
        // release：元素构造完成先于消费者观测到 tail 前移
        _cur.tail.store( tail + 1, std::memory_order_release );
        return true;
    }

    /************************************************************************
     * @brief   出队一个元素（仅在单消费者线程调用）
     * @param   out 输出元素
     * @return  true 成功取出；false 队列为空
     * **********************************************************************
     * @remarks
     * 永不阻塞
     ************************************************************************/
    bool pop( T& out )
    {
        const size_t head = _cur.head.load( std::memory_order_relaxed );
        // 观测生产者的 tail：acquire 保证元素构造完成先于本线程读取
        const size_t tail = _cur.tail.load( std::memory_order_acquire );
        if ( head == tail )
        {
            return false;  // 空
        }
        Slot& s = _slots[ head & _indexMask ];
        out     = std::move( s.value() );
        s.destroy();
        // release：槽位析构完成先于生产者观测到 head 前移（可复用该槽位）
        _cur.head.store( head + 1, std::memory_order_release );
        return true;
    }

    /************************************************************************
     * @brief   当前元素数量
     * @return  元素数量（单线程视角下的瞬时值）
     * **********************************************************************
     * @remarks
     * 并发下返回近似值；仅在单侧线程调用时精确
     ************************************************************************/
    size_t size() const
    {
        const size_t tail = _cur.tail.load( std::memory_order_relaxed );
        const size_t head = _cur.head.load( std::memory_order_relaxed );
        return tail - head;
    }

    /************************************************************************
     * @brief   队列容量（取整到 2 的幂后的实际容量）
     * @return  实际容量
     * **********************************************************************
     * @remarks
     ************************************************************************/
    size_t capacity() const { return _indexMask + 1; }

    /************************************************************************
     * @brief   队列是否为空
     * @return  true 为空
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool empty() const { return size() == 0; }

private:
    static constexpr size_t kCacheLine = 64;

    /************************************************************************
     * @brief   读写游标对：两条游标各占独立 cache line（伪共享防护）
     * **********************************************************************
     * @remarks
     * 生产者只写 tail，消费者只写 head；同 line 会互相打脏对方缓存。
     * 用独立结构体 + static_assert 验证偏移，使该防护可静态检查：
     * 本结构体是 SpscRingBuffer 的首个数据成员，因此 tail 偏移 0、
     * head 偏移 64。
     ************************************************************************/
    struct Cursors
    {
        /// 写侧游标：仅生产者线程写（release），消费者读（acquire）
        alignas( kCacheLine ) std::atomic<size_t> tail { 0 };
        /// 读侧游标：仅消费者线程写（release），生产者读（acquire）
        alignas( kCacheLine ) std::atomic<size_t> head { 0 };
    };

    static_assert( offsetof( Cursors, tail ) == 0,
                   "SPSC ring buffer: tail cursor must be at offset 0" );
    static_assert( offsetof( Cursors, head ) >= kCacheLine,
                   "SPSC ring buffer: head must start on the next cache line "
                   "(false-sharing guard)" );
    static_assert( sizeof( Cursors ) == 2 * kCacheLine,
                   "SPSC ring buffer: cursors must occupy two cache lines" );

    /************************************************************************
     * @brief   将 v 向上取整到最近的 2 的幂
     * @param   v 输入值（>=1）
     * @return  最近的 2 的幂（>= v）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static size_t roundUpPow2( size_t v )
    {
        if ( v == 0 )
        {
            return 1;
        }
        size_t p = 1;
        while ( p < v )
        {
            p <<= 1;
        }
        return p;
    }

    /// 槽位：原始存储 + 构造标记
    struct Slot
    {
        alignas( alignof( T ) ) unsigned char raw[ sizeof( T ) ];
        bool constructed = false;

        T& value()
        {
            return *reinterpret_cast<T*>( static_cast<void*>( raw ) );
        }

        template <class U>
        void construct( U&& item )
        {
            ::new ( static_cast<void*>( raw ) ) T( std::forward<U>( item ) );
            constructed = true;
        }

        void destroy()
        {
            if ( constructed )
            {
                value().~T();
                constructed = false;
            }
        }
    };

    static_assert( sizeof( Slot ) >= sizeof( T ), "slot storage too small" );

    // ---- 数据成员（_cur 必须是首个数据成员，保证游标偏移可验证）----

    /// 读写游标（tail 偏移 0，head 偏移 64，static_assert 已验证）
    Cursors _cur;

    Slot* _slots      = nullptr;
    size_t _indexMask = 0;  // 容量 - 1（容量为 2 的幂）
};

// ---- 伪共享防护的静态验证：游标对齐与整体布局独立复核 ----
static_assert( alignof( SpscRingBuffer<unsigned> ) >= 64,
               "SpscRingBuffer: cursor alignment must be >= 64 bytes" );

}  // namespace yy
