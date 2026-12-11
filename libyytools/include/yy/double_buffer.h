/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   双缓冲：单写者 / 单读者的无锁化交接缓冲
 * @file    double_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 与既有 yy::TripleBuffer（triple_buffer.h）的语义区别 —— 这是选型时最容易
 * 搞混的一点，两者都不是对方的替代品：
 *
 *   TripleBuffer（三个缓冲：写 / 空闲 / 读）：
 *     * 语义是「取最新」latest-wins。写线程连写两帧时，中间那帧会被直接
 *       覆盖丢弃，永远不会交给读线程；
 *     * 写线程**永不阻塞**，不管读线程跟不跟得上；
 *     * 适合「渲染/预览/状态快照」—— 丢中间帧无所谓，只要画面是新的。
 *
 *   DoubleBuffer（本文件，两个缓冲）：
 *     * 语义是「不丢帧」。写线程提交新帧前，必须等读线程把上一帧用完；
 *       帧不会丢，但写线程会被反压（阻塞）；
 *     * 适合「逐帧消费/录像/大文件顺序处理」—— 每帧都必须被处理到；
 *     * 写与读可以**流水线重叠**：写线程写第 N+1 帧时，读线程正在消费第 N 帧。
 *
 * 内部状态（2 个槽位 + 互斥量 + 2 个条件变量）：
 *   m_writeIdx    下一个要写的槽位
 *   m_pendingSlot 已提交但消费者尚未取走的槽位（-1 表示无）
 *   m_heldReadSlot消费者当前持有的槽位（-1 表示无）
 *   m_writing     写者已取到写槽但尚未 commit（防止两个写者抢同一槽）
 *
 * 不变量：
 *   1. m_pendingSlot 与 m_heldReadSlot 不会同时等于 m_writeIdx；
 *   2. 写者取写槽前，必须保证 m_heldReadSlot != m_writeIdx（读者没在用）；
 *   3. 写者 commit 前，必须保证 m_pendingSlot == -1（上一帧已被取走）。
 * 三条合起来保证「任何时刻都不会有写者覆盖读者正在读的那块内存」，
 * 且「已提交的帧不会被下一帧顶掉」。
 *
 * 线程模型：单写者 + 单读者（可各自在不同线程）。
 * 多写者 / 多读者需要 MPSC / MPMC 语义，请用 yy::MessageBus 或
 * yy::BlockingQueue，不要用本类。
 ************************************************************************/
#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <utility>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   双缓冲：单写者单读者的帧交接缓冲
 * @tparam  T 缓冲元素类型（须可默认构造、可赋值）
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 不可拷贝、不可移动。
 * - 典型用法：
 *     yy::DoubleBuffer<Frame> buf;
 *     // 写线程
 *     auto* w = buf.acquireForWrite();
 *     w->score = 0.9;
 *     buf.commit();
 *     // 读线程
 *     const auto* r = buf.acquireForRead();
 *     use( *r );
 *     buf.release();
 ************************************************************************/
template <typename T>
class DoubleBuffer
{
public:
    /************************************************************************
     * @brief   构造双缓冲
     **********************************************************************/
    DoubleBuffer() = default;

    /************************************************************************
     * @brief   析构双缓冲
     **********************************************************************/
    ~DoubleBuffer() = default;

    DELETE_COPY_MOVE( DoubleBuffer )

    /************************************************************************
     * @brief   获取可写缓冲区（阻塞直到写槽可安全使用）
     * @return  T* 可写缓冲区指针
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - 阻塞条件：读者仍持有目标槽位，或上一个写者尚未 commit。
     * - 返回的指针在 commit() 之前有效；调用方不得跨线程使用该指针。
     * - 必须与 commit() 配对使用，否则写者状态无法释放。
     ************************************************************************/
    T* acquireForWrite()
    {
        std::unique_lock<std::mutex> lock( _mutex );
        _cvWrite.wait( lock,
                       [ this ] {
                           return !_writing &&
                                  _heldReadSlot != static_cast<int>( _writeIdx );
                       } );
        _writing = true;
        return &_buf[ _writeIdx ];
    }

    /************************************************************************
     * @brief   尝试获取可写缓冲区，不阻塞
     * @param   out 成功时写入可写缓冲区指针；失败时置 nullptr
     * @return  true 获取成功；false 当前不可写
     ************************************************************************/
    bool tryAcquireForWrite( T** out )
    {
        std::lock_guard<std::mutex> lock( _mutex );
        if ( _writing || _heldReadSlot == static_cast<int>( _writeIdx ) )
        {
            if ( out != nullptr )
            {
                *out = nullptr;
            }
            return false;
        }
        _writing = true;
        if ( out != nullptr )
        {
            *out = &_buf[ _writeIdx ];
        }
        return true;
    }

    /************************************************************************
     * @brief   提交写缓冲区：把当前写槽发布给消费者
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - 阻塞直到上一帧被消费者取走（保证不丢帧）。
     * - 未调用 acquireForWrite() 就调用本函数是误用，行为未定义。
     ************************************************************************/
    void commit()
    {
        std::unique_lock<std::mutex> lock( _mutex );
        _cvWrite.wait( lock, [ this ] { return _pendingSlot < 0; } );
        _pendingSlot = static_cast<int>( _writeIdx );
        _writeIdx   ^= 1U;
        _writing    = false;
        lock.unlock();
        _cvRead.notify_all();
    }

    /************************************************************************
     * @brief   直接写入并提交（便捷接口）
     * @param   value 待写入的值
     * @return  bool 写入并提交成功返回 true
     * @date    2026-12-11
     **********************************************************************
     * @remarks 内部等价于 acquireForWrite() + 赋值 + commit()
     ************************************************************************/
    bool write( const T& value )
    {
        T* slot = acquireForWrite();
        *slot   = value;
        commit();
        return true;
    }

    /************************************************************************
     * @brief   获取可读缓冲区（阻塞直到有新帧提交）
     * @return  const T* 只读缓冲区指针
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - 返回的指针在 release() 或下一次 acquireForRead() 之前有效。
     * - 再次调用 acquireForRead() 会隐式释放上一个视图。
     ************************************************************************/
    const T* acquireForRead()
    {
        std::unique_lock<std::mutex> lock( _mutex );
        _cvRead.wait( lock, [ this ] { return _pendingSlot >= 0; } );
        _heldReadSlot = _pendingSlot;
        _pendingSlot  = -1;
        lock.unlock();
        // 读者的持有槽位变了，写者可能因此可以继续
        _cvWrite.notify_all();
        return &_buf[ static_cast<size_t>( _heldReadSlot ) ];
    }

    /************************************************************************
     * @brief   尝试获取可读缓冲区，不阻塞
     * @param   out 成功时写入只读缓冲区指针；失败时置 nullptr
     * @return  true 获取成功；false 当前没有待消费的新帧
     ************************************************************************/
    bool tryAcquireForRead( const T** out )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        if ( _pendingSlot < 0 )
        {
            if ( out != nullptr )
            {
                *out = nullptr;
            }
            return false;
        }
        _heldReadSlot = _pendingSlot;
        _pendingSlot  = -1;
        if ( out != nullptr )
        {
            *out = &_buf[ static_cast<size_t>( _heldReadSlot ) ];
        }
        lock.unlock();
        _cvWrite.notify_all();
        return true;
    }

    /************************************************************************
     * @brief   释放当前读视图，允许写者继续复用该槽位
     * @date    2026-12-11
     **********************************************************************
     * @remarks 不调用也可：下一次 acquireForRead() 会隐式释放
     ************************************************************************/
    void release()
    {
        {
            std::lock_guard<std::mutex> lock( _mutex );
            _heldReadSlot = -1;
        }
        _cvWrite.notify_all();
    }

    /************************************************************************
     * @brief   查询是否有已提交但未被取走的帧
     * @return  bool 有待消费的新帧返回 true
     ************************************************************************/
    bool hasPending() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _pendingSlot >= 0;
    }

    /************************************************************************
     * @brief   查询消费者当前是否持有视图
     * @return  bool 消费者持有视图返回 true
     ************************************************************************/
    bool hasReader() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _heldReadSlot >= 0;
    }

private:
    mutable std::mutex _mutex;
    std::condition_variable _cvWrite;
    std::condition_variable _cvRead;
    T                    _buf[ 2 ] {};
    size_t               _writeIdx { 0 };
    int                  _pendingSlot { -1 };
    int                  _heldReadSlot { -1 };
    bool                 _writing { false };
};

}  // namespace yy
