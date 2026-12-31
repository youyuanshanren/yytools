/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    task_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.2
 * @date    2023-04-21 17:54
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YTaskThreadPool.h"

#include "library_runtime.h"

#ifdef _WIN32
#include <windows.h>
#elif defined( __GLIBC__ )
// malloc_trim 只在 glibc 下可用；Android bionic / QNX libc 都没有。
#include <malloc.h>
#endif

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

#include "yy/YDebugLog.h"
#include "yy/YException.h"
#include "yy/platform_compat.h"

using std::lock_guard;
using std::mutex;
using std::unique_lock;

namespace yy {

namespace {

// last_exception 描述的最大长度，超长截断，避免大对象拷贝
constexpr size_t kMaxExceptionDescLen = 512;

}  // namespace

struct YTaskThreadPoolData
{
    DELETE_COPY_MOVE( YTaskThreadPoolData )

    YTaskThreadPoolData() = default;

    explicit YTaskThreadPoolData( const ThreadPoolConfig& config )
        : queue_capacity( config.queue_capacity )
        , policy( config.policy )
    {
    }

    ~YTaskThreadPoolData() { waitStop(); }

    //==============================================================
    // 内部工具
    //==============================================================
    void bumpCompleted()
    {
        stat_tasks_completed.fetch_add( 1, std::memory_order_relaxed );
    }

    void noteException( const std::string& what )
    {
        stat_exceptions_caught.fetch_add( 1, std::memory_order_relaxed );
        std::string desc = what;
        if ( desc.size() > kMaxExceptionDescLen )
        {
            desc.resize( kMaxExceptionDescLen );
            desc += "...";
        }
        {
            lock_guard<mutex> lg( stats_mutex );
            stat_last_exception = std::move( desc );
        }
    }

    void threadRun()
    {
        flag_running = true;
        auto tid     = yy::compat::currentThreadId();

        // worker_alive 计数：入口 +1（startRun 已登记，此处兜底对齐），
        // 函数唯一出口 -1，供 awaitTermination 观测"全部 worker 已退出"
        struct AliveGuard
        {
            std::atomic<uint32_t>& counter;

            ~AliveGuard() { counter.fetch_sub( 1, std::memory_order_relaxed ); }
        } alive_guard { worker_alive };

    BEGIN:
        try
        {
            yyNotice( "workrun run! TID: %ld", tid );
            // 注意与旧实现的语义差异：旧循环条件是 while(!flag_stop)，
            // 置停止标志后已排队任务可能不被消费（部分排空竞态）。
            // 现改为确定性排空——flag_stop 后 worker 继续把队列里的
            // 任务执行完才退出，与规划文档 4.2 节"shutdown：等队列跑完"
            // 的语义一致。
            for ( ;; )
            {
                TaskWork task;
                {
                    std::unique_lock<std::mutex> ul( mutex_lock );
                    condition.wait( ul,
                                    [ this ]()
                                    {
                                        return !task_queue.empty() || flag_stop
                                               || flag_clear;
                                    } );

                    if ( flag_clear || ( flag_stop && task_queue.empty() ) )
                    {
                        break;
                    }

                    task = std::move( task_queue.front() );
                    task_queue.pop_front();
                }

                // 取走任务腾出了空位：唤醒可能阻塞在 kBlock 饱和策略
                // 上的提交方
                condition.notify_all();

                stat_active_workers.fetch_add( 1, std::memory_order_relaxed );
                try
                {
                    task();
                    bumpCompleted();
                }
                catch ( ... )
                {
                    noteException( "task exception in worker" );
                }
                stat_active_workers.fetch_sub( 1, std::memory_order_relaxed );
            }
            yyNotice( "workrun exit! TID %ld", tid );
        }
        catch ( ... )
        {
            stat_worker_restarts.fetch_add( 1, std::memory_order_relaxed );
            noteException( "workrun get exception" );
            yyCritica( "workrun TID %ld get exetion", tid );
            // QNX 移植补丁（两处最小移植补丁，详见移植记录）：
            // 不调用 YException::processCatchException()——其实现引用
            // std::filesystem::filesystem_error 的 typeinfo，QNX libc++ 8
            // 未提供， 会报 undefined reference。行为保留为"记录日志 +
            // 重启工作线程"。 同步上游 yytools 后此补丁曾丢失，导致 PC 链接报
            // processCatchException undefined；这里恢复该补丁，三端统一不依赖
            // exception.cpp。

            yyNotice( "restart workrun!" );

#ifndef _WIN32
            // 注意！若使用 glibc，调用 malloc_trim 释放内存；Android bionic
            // 无此函数
#if defined( __GLIBC__ )
            malloc_trim( 0 );
#endif
#endif

            // 警告！
            goto BEGIN;
        }
    }

    void startRun( uint32_t threadNum )
    {
        std::lock_guard<std::mutex> lifecycleLg( lifecycle_lock );
        std::lock_guard<std::mutex> lk( mutex_lock );
        if ( thread_pool.empty() )
        {
            flag_stop  = false;
            flag_clear = false;
        }
        for ( uint32_t i = static_cast<uint32_t>( thread_pool.size() );
              i < threadNum;
              i++ )
        {
            // 先登记 worker_alive 再创建线程，与 threadRun 的守卫配对
            worker_alive.fetch_add( 1, std::memory_order_relaxed );
            thread_pool.emplace_back( [ this ]() { threadRun(); } );
        }
    }

    void tryStop()
    {
        {
            // 在持锁状态下修改等待谓词，否则刚刚完成
            // 判断的工作线程可能错过通知（丢失唤醒），
            // 从而永久休眠
            std::lock_guard<std::mutex> ul( mutex_lock );
            flag_stop = true;
        }
        condition.notify_all();
    }

    void waitStop()
    {
        std::lock_guard<std::mutex> lifecycleLg( lifecycle_lock );
        tryStop();

        for ( auto& thread : thread_pool )
        {
            if ( thread.joinable() )
            {
                thread.join();
            }
        }
        thread_pool.clear();
        yyNotice( "All thread exit!" );
        flag_running = false;
    }

    bool awaitTermination( std::chrono::milliseconds timeout )
    {
        // 实现取舍：std::thread 无超时 join，这里轮询 worker_alive 计数
        // （threadRun 出口递减），归零即全部 worker 已退出。
        // 本接口不 join：线程对象的最终回收由析构 / waitStop 负责。
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while ( std::chrono::steady_clock::now() < deadline )
        {
            if ( worker_alive.load( std::memory_order_relaxed ) == 0 )
            {
                flag_running = false;
                return true;
            }
            std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
        }
        return false;
    }

    //==============================================================
    // 成员数据
    //==============================================================
    std::atomic_bool flag_stop    = false;
    std::atomic_bool flag_running = false;
    std::atomic_bool flag_clear   = false;     // shutdownNow 清队唤醒标志
    std::atomic<uint32_t> worker_alive { 0 };  // 存活 worker 计数

    uint32_t queue_capacity  = 0;  // 0 = 无界
    YSaturationPolicy policy = YSaturationPolicy::kCallerRuns;

    std::deque<TaskWork> task_queue;
    std::vector<std::thread> thread_pool;
    mutable std::mutex mutex_lock;
    mutable std::mutex stats_mutex;  // 保护 stat_last_exception
    std::condition_variable condition;
    std::mutex lifecycle_lock;  // 串行化 startRun 与 waitStop

    //==============================================================
    // 统计计数（无锁，relaxed 足够：仅用于观测）
    //==============================================================
    std::atomic<uint64_t> stat_tasks_submitted { 0 };
    std::atomic<uint64_t> stat_tasks_completed { 0 };
    std::atomic<uint64_t> stat_tasks_saturated { 0 };
    std::atomic<uint64_t> stat_worker_restarts { 0 };
    std::atomic<uint64_t> stat_exceptions_caught { 0 };
    std::atomic<uint32_t> stat_active_workers { 0 };
    std::string stat_last_exception;
};

YTaskThreadPool::YTaskThreadPool() noexcept
    : DATA_NEW_UNIQUE( YTaskThreadPool )
{
}

YTaskThreadPool::YTaskThreadPool( uint32_t threadNum ) noexcept
    : YTaskThreadPool()
{
    _pdata->startRun( threadNum );
}

YTaskThreadPool::YTaskThreadPool( const ThreadPoolConfig& config ) noexcept
    : DATA_INIT_UNIQUE( YTaskThreadPool, config )
{
}

YTaskThreadPool::~YTaskThreadPool() = default;

void YTaskThreadPool::startRun( uint32_t threadNum )
{
    _pdata->startRun( threadNum );
}

void YTaskThreadPool::waitStop()
{
    _pdata->waitStop();
}

void YTaskThreadPool::tryStop()
{
    _pdata->tryStop();
}

bool YTaskThreadPool::shutdown()
{
    bool running = !isStop();
    _pdata->tryStop();
    return running;
}

size_t YTaskThreadPool::shutdownNow()
{
    size_t discarded = 0;
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        _pdata->flag_clear = true;
        discarded          = _pdata->task_queue.size();
        _pdata->task_queue.clear();
    }
    _pdata->condition.notify_all();
    tryStop();
    return discarded;
}

bool YTaskThreadPool::awaitTermination( std::chrono::milliseconds timeout )
{
    return _pdata->awaitTermination( timeout );
}

bool YTaskThreadPool::isTaskEmpty() const
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    return _pdata->task_queue.empty();
}

bool YTaskThreadPool::isStop() const
{
    return _pdata->flag_stop;
}

bool YTaskThreadPool::isRunning() const
{
    return _pdata->flag_running;
}

void YTaskThreadPool::clearTask()
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    _pdata->task_queue.clear();
}

YSaturationPolicy YTaskThreadPool::getSaturationPolicy() const noexcept
{
    return _pdata->policy;
}

uint32_t YTaskThreadPool::getQueueCapacity() const noexcept
{
    return _pdata->queue_capacity;
}

void YTaskThreadPool::bumpCompleted() const noexcept
{
    _pdata->bumpCompleted();
}

bool YTaskThreadPool::pushBack( TaskWork&& task )
{
    for ( ;; )
    {
        bool saturated = false;
        {
            // kBlock 需要在锁上等待，必须用 unique_lock
            std::unique_lock<mutex> lg( _pdata->mutex_lock );
            if ( _pdata->flag_stop.load( std::memory_order_acquire ) )
            {
                return false;
            }

            const bool queue_full =
                _pdata->queue_capacity > 0
                && _pdata->task_queue.size() >= _pdata->queue_capacity;

            if ( queue_full )
            {
                saturated = true;
                // 检测到饱和即计数：kDiscardNewest/kAbort 会在下方
                // 分支内直接 return/throw，若放在 switch 之后会计不到
                _pdata->stat_tasks_saturated.fetch_add(
                    1, std::memory_order_relaxed );
                switch ( _pdata->policy )
                {
                    case YSaturationPolicy::kCallerRuns :
                        // 持锁执行任务（队列保持满态）：调用线程消化任务
                        // 提供背压；期间 worker 可消费队列产生空位
                        break;
                    case YSaturationPolicy::kBlock :
                        // 阻塞等待空位或停止；停止时退化为调用线程直接执行，
                        // 保证已提交任务不丢失
                        _pdata->condition.wait(
                            lg,
                            [ this ]()
                            {
                                return _pdata->task_queue.size()
                                           < _pdata->queue_capacity
                                       || _pdata->flag_stop;
                            } );
                        if ( _pdata->flag_stop )
                        {
                            task();
                            bumpCompleted();
                            return true;
                        }
                        continue;  // 有空位了，重新走入队路径
                    case YSaturationPolicy::kDiscardOldest :
                        _pdata->task_queue.pop_front();
                        break;  // 腾出一个位置，继续走下方正常入队
                    case YSaturationPolicy::kDiscardNewest :
                        return false;  // 丢弃本次任务
                    case YSaturationPolicy::kAbort :
                    default :
                        throw std::runtime_error(
                            "YTaskThreadPool: queue full, pushBack aborted" );
                }
            }

            if ( saturated )
            {
                // 已在上方 queue_full 处计数，这里只服务 kCallerRuns 分支
            }

            // 注意：kCallerRuns 分支刻意"持锁"执行任务。任务体若在同一
            // 调用线程里再次 pushBack 本池会死锁，属于调用方需避免的
            // 用法（与 Java CallerRunsPolicy 持锁语义一致的实现取舍，
            // 换取无需引入第二个任务队列的实现简单性）。
            if ( saturated && _pdata->policy == YSaturationPolicy::kCallerRuns )
            {
                task();
                bumpCompleted();
                return true;
            }

            _pdata->task_queue.emplace_back( std::move( task ) );
            _pdata->stat_tasks_submitted.fetch_add( 1,
                                                    std::memory_order_relaxed );
        }

        _pdata->condition.notify_all();
        return true;
    }
}

bool YTaskThreadPool::pushBack( const TaskWork& task )
{
    TaskWork work( task );
    return pushBack( std::move( work ) );
}

void YTaskThreadPool::pushFront( const TaskWork& task )
{
    TaskWork work( task );
    pushFront( std::move( work ) );
}

void YTaskThreadPool::pushFront( TaskWork&& task )
{
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        if ( _pdata->flag_stop.load( std::memory_order_acquire ) )
        {
            return;
        }
        // 插队语义优先：即使队列已满也插入，容量不受 pushFront 约束
        _pdata->task_queue.emplace_front( std::move( task ) );
        _pdata->stat_tasks_submitted.fetch_add( 1, std::memory_order_relaxed );
    }

    _pdata->condition.notify_all();
}

uint32_t YTaskThreadPool::getTaskNum() const
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    return static_cast<uint32_t>( _pdata->task_queue.size() );
}

ThreadPoolStats YTaskThreadPool::getStats() const
{
    ThreadPoolStats stats;
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        stats.queue_depth = static_cast<uint32_t>( _pdata->task_queue.size() );
    }
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        stats.total_workers = static_cast<uint32_t>( _pdata->thread_pool.size() );
    }
    stats.active_workers =
        _pdata->stat_active_workers.load( std::memory_order_relaxed );
    stats.tasks_submitted =
        _pdata->stat_tasks_submitted.load( std::memory_order_relaxed );
    stats.tasks_completed =
        _pdata->stat_tasks_completed.load( std::memory_order_relaxed );
    stats.tasks_saturated =
        _pdata->stat_tasks_saturated.load( std::memory_order_relaxed );
    stats.worker_restarts =
        _pdata->stat_worker_restarts.load( std::memory_order_relaxed );
    stats.exceptions_caught =
        _pdata->stat_exceptions_caught.load( std::memory_order_relaxed );
    {
        lock_guard<mutex> lg( _pdata->stats_mutex );
        stats.last_exception = _pdata->stat_last_exception;
    }
    return stats;
}

YTaskThreadPool& YTaskThreadPool::getDefaultQueue()
{
    return detail::defaultPoolObject();
}

}  // namespace yy