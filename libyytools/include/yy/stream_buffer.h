/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   流式缓冲区：固定槽位 + 水位流控的生产者/消费者缓冲
 * @file    stream_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 目标场景（对应需求原文）：
 *   "一个进程读取文件信息，文件很大不可能一次读完，就读取一部分，
 *    另外一个是消费者，对读取到内容进行消费。当消费者消费的剩余不多
 *    的时候，但还没完全空余的时候，生产者被唤醒继续把资源给填好，
 *    然后继续休眠。类似于看网络视频这种场景。"
 *
 * 由此确定的三条设计约束：
 *  1. **固定槽位、稳态零分配**：槽位在构造时一次性分配完毕，运行期不再
 *     向堆申请（对比 yy::BlockingQueue 用 std::deque，运行期仍会分配节点）。
 *     大文件分块读取时，这一点直接决定 GC/分配抖动是否消失。
 *  2. **双水位流控**：
 *       - 低水位 lowWatermark：空闲槽数达到该值时，生产者被唤醒；
 *       - 高水位由「槽位总数」隐含：槽位占满时生产者阻塞等待（背压）。
 *     用法上，生产者典型循环是「先 waitWritable 等水位，再 tryWrite 尽量填满」。
 *  3. **生产者 / 消费者语义分离**：写侧接口（write/tryWrite/waitWritable）与
 *     读侧接口（read/tryRead/waitReadable）职责清晰，不会误用。
 *
 * 与既有模块的边界：
 * - yy::BlockingQueue（blocking_queue.h）：通用有界/无界队列，动态分配，
 *   无水位概念，适合「任务队列」；
 * - yy::StreamBuffer（本文件）：固定槽位、零分配、带水位流控、面向
 *   「字节流 / 分块数据」的场景，适合「大文件顺序处理 / 播放缓冲」；
 * - yy::DoubleBuffer（double_buffer.h）：只有 2 个槽位的单帧交接，
 *   面向「最新帧」；本文件是多槽位、可承载多条数据的环形缓冲；
 * - yy::MessageBus（message_bus.h）：带类型路由的消息总线，丢帧背压策略是
 *   DropOldest/DropNewest（会丢帧）；本文件**不丢帧**，满了就阻塞生产者。
 *
 * 线程模型：支持**多生产者 + 多消费者**（内部互斥量保护），
 * 单生产者单消费者时仍是正确但不是最优（见文件尾「性能提示」）。
 *
 * 关闭语义（与 yy::BlockingQueue 一致）：
 *   close() 之后：write 返回 false；已入队的元素仍可被 read 取完，
 *   取空后 read 返回 false。close 会唤醒所有等待中的线程。
 ************************************************************************/
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "yy/fs.h"
#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   流式缓冲区：固定槽位 + 水位流控的生产者/消费者缓冲
 * @tparam  T 元素类型（须可移动赋值）
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 不可拷贝、不可移动。
 * - 槽位在构造时一次性分配，运行期不再向堆申请。
 ************************************************************************/
template <typename T>
class StreamBuffer
{
public:
    /************************************************************************
     * @brief   构造流式缓冲区
     * @param   capacity     槽位总数（必须 > 0）
     * @param   lowWatermark  低水位：空闲槽数达到该值时生产者被唤醒（默认 1）
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - capacity == 0 视为 1。
     * - lowWatermark 默认 1（有一个空槽即可写）；设为 capacity/2 可让
     *   生产者「攒半缓冲」再一次性填满，流量更平滑。
     ************************************************************************/
    explicit StreamBuffer( size_t capacity, size_t lowWatermark = 1 )
        : _buf( capacity == 0 ? 1 : capacity )
        , _capacity( capacity == 0 ? 1 : capacity )
    {
        _lowWatermark = lowWatermark < 1 ? 1
                                         : ( lowWatermark > _capacity ? _capacity : lowWatermark );
    }

    /************************************************************************
     * @brief   析构流式缓冲区
     **********************************************************************/
    ~StreamBuffer() = default;

    DELETE_COPY_MOVE( StreamBuffer )

    // -----------------------------------------------------------------
    // 生产者侧
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   等待缓冲区可写（空闲槽数达到低水位）
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 水位已满足（可继续写入）；false 超时或已关闭
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * 这是「生产者被唤醒继续填充」的那一步：消费者消费到一定程度，
     * 空闲槽数越过低水位，本调用返回 true，生产者继续填充；
     * 填满后再次调用会阻塞，直到消费者又消费掉一部分。
     ************************************************************************/
    bool waitWritable( int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        auto ready = [ this ] {
            return _closed || freeSlotsLocked() >= _lowWatermark;
        };
        if ( timeoutMs < 0 )
        {
            _cvNotFull.wait( lock, ready );
        }
        else if ( !_cvNotFull.wait_for( lock,
                                       std::chrono::milliseconds( timeoutMs ),
                                       ready ) )
        {
            return false;
        }
        return !_closed;
    }

    /************************************************************************
     * @brief   写入一个元素（阻塞直到有空槽）
     * @param   item      待写入元素
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 写入成功；false 超时或缓冲区已关闭
     * @date    2026-12-11
     **********************************************************************
     * @remarks 缓冲区满时阻塞等待消费者腾出槽位（背压）
     ************************************************************************/
    bool write( T&& item, int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        auto ready = [ this ] { return _closed || _count < _capacity; };
        if ( timeoutMs < 0 )
        {
            _cvNotFull.wait( lock, ready );
        }
        else if ( !_cvNotFull.wait_for( lock,
                                       std::chrono::milliseconds( timeoutMs ),
                                       ready ) )
        {
            return false;
        }
        if ( _closed )
        {
            return false;
        }
        pushLocked( std::move( item ) );
        lock.unlock();
        _cvNotEmpty.notify_one();
        return true;
    }

    /************************************************************************
     * @brief   写入一个元素（左值重载，内部拷贝）
     * @param   item      待写入元素
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  bool 写入成功；false 超时或缓冲区已关闭
     ************************************************************************/
    bool write( const T& item, int64_t timeoutMs )
    {
        return write( T( item ), timeoutMs );
    }

    /************************************************************************
     * @brief   尝试写入一个元素，不阻塞
     * @param   item 待写入元素
     * @return  true 写入成功；false 缓冲区已满或已关闭
     ************************************************************************/
    bool tryWrite( T&& item )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        if ( _closed || _count >= _capacity )
        {
            return false;
        }
        pushLocked( std::move( item ) );
        lock.unlock();
        _cvNotEmpty.notify_one();
        return true;
    }

    // -----------------------------------------------------------------
    // 消费者侧
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   等待缓冲区可读（有元素可取）
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 有元素可取；false 超时或已关闭且已取空
     ************************************************************************/
    bool waitReadable( int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        auto ready = [ this ] { return _closed || _count > 0; };
        if ( timeoutMs < 0 )
        {
            _cvNotEmpty.wait( lock, ready );
        }
        else if ( !_cvNotEmpty.wait_for( lock,
                                        std::chrono::milliseconds( timeoutMs ),
                                        ready ) )
        {
            return false;
        }
        return !_closed || _count > 0;
    }

    /************************************************************************
     * @brief   读取一个元素（阻塞直到有元素可取）
     * @param   out      接收元素
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 读取成功；false 超时，或已关闭且元素已取空
     * @date    2026-12-11
     **********************************************************************
     * @remarks 关闭后仍可把剩余元素读完，取空后返回 false
     ************************************************************************/
    bool read( T& out, int64_t timeoutMs )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        auto ready = [ this ] { return _closed || _count > 0; };
        if ( timeoutMs < 0 )
        {
            _cvNotEmpty.wait( lock, ready );
        }
        else if ( !_cvNotEmpty.wait_for( lock,
                                        std::chrono::milliseconds( timeoutMs ),
                                        ready ) )
        {
            return false;
        }
        if ( _count == 0 )
        {
            // 已关闭且取空
            return false;
        }
        popLocked( out );
        lock.unlock();
        // 消费者腾出槽位 → 可能越过低水位 → 唤醒生产者
        _cvNotFull.notify_all();
        return true;
    }

    /************************************************************************
     * @brief   尝试写入一个元素，不阻塞（左值重载，内部拷贝）
     * @param   item 待写入元素
     * @return  bool 写入成功；false 缓冲区已满或已关闭
     ************************************************************************/
    bool tryWrite( const T& item )
    {
        return tryWrite( T( item ) );
    }

    /************************************************************************
     * @brief   尝试读取一个元素，不阻塞
     * @param   out 接收元素
     * @return  true 读取成功；false 当前无元素
     ************************************************************************/
    bool tryRead( T& out )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        if ( _count == 0 )
        {
            return false;
        }
        popLocked( out );
        lock.unlock();
        _cvNotFull.notify_all();
        return true;
    }

    // -----------------------------------------------------------------
    // 关闭与统计
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   关闭缓冲区
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - 幂等。
     * - 关闭后 write 返回 false；已入队的元素仍可读完，取空后 read 返回 false。
     * - 唤醒所有等待中的生产者与消费者。
     ************************************************************************/
    void close()
    {
        {
            std::lock_guard<std::mutex> lock( _mutex );
            _closed = true;
        }
        _cvNotEmpty.notify_all();
        _cvNotFull.notify_all();
    }

    /************************************************************************
     * @brief   查询缓冲区是否已关闭
     * @return  bool 已关闭返回 true
     ************************************************************************/
    bool isClosed() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _closed;
    }

    /************************************************************************
     * @brief   当前已占用槽位数
     * @return  size_t 元素个数
     ************************************************************************/
    size_t size() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _count;
    }

    /************************************************************************
     * @brief   槽位总数
     * @return  size_t 容量
     ************************************************************************/
    size_t capacity() const
    {
        return _capacity;
    }

    /************************************************************************
     * @brief   当前空闲槽位数
     * @return  size_t 空闲个数
     ************************************************************************/
    size_t freeSlots() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return freeSlotsLocked();
    }

    /************************************************************************
     * @brief   查询低水位
     * @return  size_t 低水位（空闲槽数阈值）
     ************************************************************************/
    size_t lowWatermark() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _lowWatermark;
    }

    /************************************************************************
     * @brief   设置低水位
     * @param   value 新的低水位（会被夹到 [1, capacity]）
     ************************************************************************/
    void setLowWatermark( size_t value )
    {
        std::unique_lock<std::mutex> lock( _mutex );
        _lowWatermark = value < 1 ? 1 : ( value > _capacity ? _capacity : value );
        lock.unlock();
        _cvNotFull.notify_all();
    }

    /************************************************************************
     * @brief   累计写入元素个数
     * @return  uint64_t 计数
     ************************************************************************/
    uint64_t produced() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _produced;
    }

    /************************************************************************
     * @brief   累计读取元素个数
     * @return  uint64_t 计数
     ************************************************************************/
    uint64_t consumed() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _consumed;
    }

private:
    /************************************************************************
     * @brief   空闲槽数（调用方需已持锁）
     ************************************************************************/
    size_t freeSlotsLocked() const
    {
        return _capacity - _count;
    }

    /************************************************************************
     * @brief   压入元素（调用方需已持锁）
     ************************************************************************/
    void pushLocked( T&& item )
    {
        _buf[ _tail ] = std::move( item );
        _tail          = ( _tail + 1 ) % _capacity;
        ++_count;
        ++_produced;
    }

    /************************************************************************
     * @brief   弹出元素（调用方需已持锁）
     ************************************************************************/
    void popLocked( T& out )
    {
        out = std::move( *_buf[ _head ] );
        _buf[ _head ].reset();
        _head = ( _head + 1 ) % _capacity;
        --_count;
        ++_consumed;
    }

    mutable std::mutex      _mutex;
    std::condition_variable _cvNotEmpty;
    std::condition_variable _cvNotFull;
    std::vector<std::optional<T>> _buf;
    size_t                  _capacity { 1 };
    size_t                  _head { 0 };
    size_t                  _tail { 0 };
    size_t                  _count { 0 };
    size_t                  _lowWatermark { 1 };
    uint64_t                _produced { 0 };
    uint64_t                _consumed { 0 };
    bool                    _closed { false };
};

/************************************************************************
 * @brief   文件分块生产者：把大文件按块读入 StreamBuffer
 * @tparam  T 元素类型（须可由 std::string 构造）
 * @param   buf       目标缓冲区
 * @param   path      文件路径
 * @param   chunkSize 每块字节数
 * @param   timeoutMs 单次写入超时毫秒；<0 表示无限等待
 * @return  bool 整个文件已全部写入返回 true；超时/关闭返回 false
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 这是需求场景的现成实现：生产者按块读文件并填入缓冲区，
 * 缓冲区满时自动阻塞（背压），消费者消费到低水位后生产者被唤醒继续填。
 *
 * 典型用法：
 *     yy::StreamBuffer<std::string> buf( 8, 2 );   // 8 槽位，低水位 2
 *     std::thread producer( [ & ] {
 *         yy::produceFileChunks( buf, "/data/big.iso", 64 * 1024, 5000 );
 *         buf.close();
 *     } );
 *     std::string chunk;
 *     while ( buf.read( chunk, -1 ) ) { consume( chunk ); }
 ************************************************************************/
template <typename T>
bool produceFileChunks( StreamBuffer<T>& buf,
                         const std::string& path,
                         size_t chunkSize,
                         int64_t timeoutMs )
{
    if ( chunkSize == 0 )
    {
        chunkSize = 64 * 1024;
    }
    fs::file f;
    if ( !f.open( path, 'r' ) )
    {
        return false;
    }
    std::string chunk;
    chunk.resize( chunkSize );
    while ( true )
    {
        size_t n = f.read( &chunk[ 0 ], chunkSize );
        if ( n == 0 )
        {
            break;
        }
        chunk.resize( n );
        if ( !buf.write( T( chunk ), timeoutMs ) )
        {
            return false;
        }
        chunk.resize( chunkSize );
    }
    return true;
}

}  // namespace yy
