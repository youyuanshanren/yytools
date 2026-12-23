/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   线程安全有界阻塞队列：生产者-消费者模型的通用容器
 *          纯头文件模板实现，基于 std::mutex + std::condition_variable。
 *          支持有界（capacity>0）与无界（capacity==0）两种模式，
 *          支持 push/pop 的阻塞、超时、非阻塞三种语义，以及 close() 优雅关闭。
 * @file    blocking_queue.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 有界模式：队列满时 push 阻塞（或超时返回 false），队列空时 pop 阻塞。
 * - 无界模式（capacity==0）：push 永不阻塞，仅受内存限制。
 * - close() 后：新 push 返回 false；已在队列中的元素仍可被 pop 取出（排空），
 *   排空后 pop 返回 false。close 会唤醒所有等待线程。
 * - 析构自动 close()，不负责 join 外部线程（无内部线程）。
 * - 元素类型 T 须可移动（或可拷贝）。
 ************************************************************************/
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <utility>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   线程安全有界阻塞队列
 * @tparam  T 元素类型
 * @date    2026-12-09
 ************************************************************************/
template <typename T>
class YBlockingQueue
{
public:
    /************************************************************************
     * @brief   构造队列
     * @param   capacity 容量上限；0 表示无界（push 永不阻塞）
     **********************************************************************/
    explicit YBlockingQueue( size_t capacity = 0 )
        : _capacity( capacity )
    {
    }

    ~YBlockingQueue() { close(); }

    DELETE_COPY( YBlockingQueue )
    DELETE_MOVE( YBlockingQueue )

    /************************************************************************
     * @brief   推入元素（阻塞直到有空间或队列关闭）
     * @param   item 元素（右值引用，内部 move）
     * @return  true 成功入队；false 表示队列已关闭
     **********************************************************************
     * @remarks
     * 无界模式下永不阻塞、永不因满失败（仅 close 返回 false）
     ************************************************************************/
    bool push( T item ) { return push( std::move( item ), -1 ); }

    /************************************************************************
     * @brief   推入元素，带超时
     * @param   item 元素
     * @param   timeoutMs 超时毫秒；<0 无限等待，==0 立即尝试（等同 try_push）
     * @return  true 成功；false 表示超时或队列已关闭
     ************************************************************************/
    bool push( T item, int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        if ( timeoutMs < 0 )
        {
            _notFull.wait( lock,
                           [ this ]() { return _closed || !isFullLocked(); } );
        }
        else if ( timeoutMs == 0 )
        {
            if ( _closed || isFullLocked() )
            {
                return false;
            }
        }
        else
        {
            if ( !_notFull.wait_for( lock,
                                     std::chrono::milliseconds( timeoutMs ),
                                     [ this ]()
                                     { return _closed || !isFullLocked(); } ) )
            {
                return false;
            }
        }
        if ( _closed )
        {
            return false;
        }
        _queue.push_back( std::move( item ) );
        _notEmpty.notify_one();
        return true;
    }

    /************************************************************************
     * @brief   非阻塞推入（队列满或关闭时立即返回 false）
     ************************************************************************/
    bool try_push( T item ) { return push( std::move( item ), 0 ); }

    /************************************************************************
     * @brief   弹出元素（阻塞直到有元素或队列关闭并排空）
     * @param   out 输出元素
     * @return  true 成功取出；false 表示队列已关闭且已排空
     ************************************************************************/
    bool pop( T& out ) { return pop( out, -1 ); }

    /************************************************************************
     * @brief   弹出元素，带超时
     * @param   out 输出元素
     * @param   timeoutMs 超时毫秒；<0 无限，==0 立即尝试（等同 try_pop）
     * @return  true 成功；false 表示超时或队列关闭且排空
     ************************************************************************/
    bool pop( T& out, int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        if ( timeoutMs < 0 )
        {
            _notEmpty.wait( lock,
                            [ this ]() { return _closed || !_queue.empty(); } );
        }
        else if ( timeoutMs == 0 )
        {
            if ( _queue.empty() )
            {
                return false;
            }
        }
        else
        {
            if ( !_notEmpty.wait_for( lock,
                                      std::chrono::milliseconds( timeoutMs ),
                                      [ this ]()
                                      { return _closed || !_queue.empty(); } ) )
            {
                return false;
            }
        }
        if ( _queue.empty() )
        {
            // 仅当关闭并排空时才会 empty 到此分支
            return false;
        }
        out = std::move( _queue.front() );
        _queue.pop_front();
        _notFull.notify_one();
        return true;
    }

    /************************************************************************
     * @brief   非阻塞弹出（队列为空时立即返回 false）
     ************************************************************************/
    bool try_pop( T& out ) { return pop( out, 0 ); }

    /************************************************************************
     * @brief   关闭队列：唤醒所有等待线程，停止接收新元素
     * @remarks
     * 已入队元素仍可被 pop 排空；可重复调用，幂等。
     ************************************************************************/
    void close()
    {
        std::lock_guard<std::mutex> lock( _mutex );
        if ( _closed )
        {
            return;
        }
        _closed = true;
        _notFull.notify_all();
        _notEmpty.notify_all();
    }

    /// 队列是否已关闭
    bool closed() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _closed;
    }

    /// 当前元素数量
    size_t size() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _queue.size();
    }

    /// 容量上限（0 = 无界）
    size_t capacity() const { return _capacity; }

    /// 是否为空
    bool empty() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _queue.empty();
    }

private:
    bool isFullLocked() const
    {
        return _capacity > 0 && _queue.size() >= _capacity;
    }

    std::deque<T> _queue;
    size_t _capacity;
    mutable std::mutex _mutex;
    std::condition_variable _notFull;
    std::condition_variable _notEmpty;
    bool _closed { false };
};

}  // namespace yy
