/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   动态线程池实现：core/max 线程数模型 + 有界队列 + 空闲回收
 * @file    dynamic_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 设计要点（见 docs/YTaskThreadPool升级规划.md 第四.1节）：
 * - 单全局队列 + 单条件变量 + 单互斥锁；扩容在 pushBack 内联完成
 *   （入队后占用 >= expand_threshold% 且 total < max 时创建 worker）；
 * - 缩容由 worker 自判：wait_for(keep_alive) 超时且 total > core 时
 *   自行标记退出并递减 worker 计数；
 * - keep_alive 语义下 worker 等待谓词带截止时间，扩缩容竞争全部在
 *   同一把锁内裁决，不丢任务、不重复执行。
 ************************************************************************/

#include "yy/YDynamicThreadPool.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <stdexcept>

#include "yy/YDebugLog.h"
#include "yy/platform_compat.h"

namespace yy {

struct YDynamicThreadPool::Impl
{
    DELETE_COPY_MOVE( Impl )

    Impl( uint32_t core_threads,
          uint32_t max_threads,
          uint32_t queue_capacity,
          YSaturationPolicy policy,
          std::chrono::milliseconds keep_alive,
          uint32_t expand_threshold )
        : core_threads( core_threads > 0 ? core_threads : 1 )
        , max_threads( max_threads > core_threads ? max_threads : core_threads )
        , queue_capacity( queue_capacity )
        , policy( policy )
        , keep_alive( keep_alive )
        , expand_threshold( expand_threshold > 100 ? 100 : expand_threshold )
    {
    }

    ~Impl()
    {
        shutdownNow();
        // 等待全部 worker 自然退出（任务体已在 shutdownNow 中停接新任务，
        // 在途任务执行完即返回），不设超时：析构必须保证线程回收。
        while ( !awaitTerminationImpl( std::chrono::seconds( 60 ) ) )
        {
            yyNotice( "YDynamicThreadPool: waiting workers exit..." );
        }
    }

    //==============================================================
    // worker 生命周期
    //==============================================================
    void spawnWorker()
    {
        // 调用方必须持锁；先登记计数再创建线程，保证 worker 内部的
        // "total > core" 缩容判定看到的是稳定值
        worker_alive.fetch_add( 1, std::memory_order_relaxed );
        workers.emplace_back( [ this ] { workerRun(); } );
    }

    void workerRun()
    {
        auto tid = yy::compat::currentThreadId();
        yyNotice( "dynwork run! TID: %ld", tid );

        // worker_alive 在入口已 +1（spawnWorker 中），仅在本函数唯一
        // 出口处 -1；用 RAII 守卫保证所有退出路径只减一次。
        // counted 标记：缩容路径改为在持锁分支内递减（判定与递减必须
        // 原子），守卫据此跳过，避免重复递减。
        bool counted { false };

        struct AliveGuard
        {
            std::atomic<uint32_t>& counter;
            bool& counted;

            ~AliveGuard()
            {
                if ( !counted )
                {
                    counter.fetch_sub( 1, std::memory_order_relaxed );
                }
            }
        } alive_guard { worker_alive, counted };

        while ( true )
        {
            TaskWork task;
            bool drop_me = false;
            {
                std::unique_lock<std::mutex> ul( mutex_lock );

                if ( task_queue.empty() )
                {
                    if ( flag_stop )
                    {
                        break;  // 停止且队列已空：正常退出
                    }

                    // keep_alive > 0 且当前是超线程（total > core）：
                    // 带超时等待，空闲到期后自行缩容退出
                    bool can_shrink =
                        keep_alive.count() > 0
                        && worker_alive.load( std::memory_order_relaxed )
                               > core_threads;

                    if ( can_shrink )
                    {
                        auto deadline =
                            std::chrono::steady_clock::now() + keep_alive;
                        bool waked = condition.wait_until(
                            ul,
                            deadline,
                            [ this ]
                            { return !task_queue.empty() || flag_stop; } );

                        if ( !waked && task_queue.empty() && !flag_stop
                             && worker_alive.load( std::memory_order_relaxed )
                                    > core_threads )
                        {
                            // 缩容退出：判定与递减都留在持锁分支内完成。
                            // 若把递减留给出口守卫（锁外），两个 worker 可
                            // 都在对方递减前通过「> core」判定而双双退出，
                            // worker_alive 归零、池空转（core worker 也没了）。
                            worker_alive.fetch_sub( 1,
                                                    std::memory_order_relaxed );
                            counted = true;
                            drop_me = true;
                        }
                    }
                    else
                    {
                        condition.wait(
                            ul,
                            [ this ]
                            { return !task_queue.empty() || flag_stop; } );
                    }
                }

                if ( flag_stop && task_queue.empty() )
                {
                    break;
                }

                if ( !task_queue.empty() )
                {
                    task = std::move( task_queue.front() );
                    task_queue.pop_front();
                }
            }

            // 取走任务腾出了空位：唤醒可能阻塞在 kBlock 饱和策略上的
            // 提交方（须在解锁后 notify，否则会徒增一次无效唤醒）
            condition.notify_all();

            if ( drop_me )
            {
                break;
            }

            if ( task )
            {
                stat_active_workers.fetch_add( 1, std::memory_order_relaxed );
                try
                {
                    task();
                    stat_tasks_completed.fetch_add( 1,
                                                    std::memory_order_relaxed );
                }
                catch ( ... )
                {
                    noteException( "task exception in dyn worker" );
                }
                stat_active_workers.fetch_sub( 1, std::memory_order_relaxed );
            }
        }

        yyNotice( "dynwork exit! TID: %ld", tid );
    }

    //==============================================================
    // 入队
    //==============================================================
    bool pushBack( TaskWork&& task )
    {
        bool notify = false;

        for ( ;; )
        {
            {
                // kBlock 需要在锁上等待，必须用 unique_lock
                std::unique_lock<std::mutex> lg( mutex_lock );

                if ( flag_stop )
                {
                    // 停止后不再接新任务；调用方（commit）通常已同步执行，
                    // 此处兜底丢弃，避免任务被永久遗忘
                    return false;
                }

                const bool queue_full =
                    queue_capacity > 0 && task_queue.size() >= queue_capacity;

                if ( queue_full )
                {
                    switch ( policy )
                    {
                        case YSaturationPolicy::kCallerRuns :
                            stat_tasks_saturated.fetch_add(
                                1, std::memory_order_relaxed );
                            // 注意：持锁执行任务，任务体内不得再向本池
                            // pushBack（同 YTaskThreadPool 的取舍）
                            task();
                            stat_tasks_completed.fetch_add(
                                1, std::memory_order_relaxed );
                            return true;
                        case YSaturationPolicy::kBlock :
                            stat_tasks_saturated.fetch_add(
                                1, std::memory_order_relaxed );
                            condition.wait( lg,
                                            [ this ]
                                            {
                                                return task_queue.size()
                                                           < queue_capacity
                                                       || flag_stop;
                                            } );
                            if ( flag_stop )
                            {
                                return false;
                            }
                            continue;  // 有空位，重新走入队路径
                        case YSaturationPolicy::kDiscardOldest :
                            stat_tasks_saturated.fetch_add(
                                1, std::memory_order_relaxed );
                            task_queue.pop_front();
                            break;
                        case YSaturationPolicy::kDiscardNewest :
                            stat_tasks_saturated.fetch_add(
                                1, std::memory_order_relaxed );
                            return false;
                        case YSaturationPolicy::kAbort :
                        default :
                            stat_tasks_saturated.fetch_add(
                                1, std::memory_order_relaxed );
                            throw std::runtime_error(
                                "YDynamicThreadPool: queue full, pushBack "
                                "aborted" );
                    }
                }

                task_queue.emplace_back( std::move( task ) );
                stat_tasks_submitted.fetch_add( 1, std::memory_order_relaxed );

                // 扩容判定：占用 >= expand_threshold% 且未达 max
                if ( queue_capacity > 0 && expand_threshold < 100 )
                {
                    const uint64_t total =
                        worker_alive.load( std::memory_order_relaxed );
                    const uint64_t need =
                        ( task_queue.size() * 100 + expand_threshold - 1 )
                        / expand_threshold;  // 向上取整：需要的 worker 数
                    if ( total < need && total < max_threads )
                    {
                        spawnWorker();
                    }
                }
            }

            notify = true;
            break;
        }

        if ( notify )
        {
            condition.notify_all();
        }
        return true;
    }

    //==============================================================
    // 关闭
    //==============================================================
    bool shutdown()
    {
        bool running = !flag_stop;
        {
            std::lock_guard<std::mutex> lg( mutex_lock );
            flag_stop = true;
        }
        condition.notify_all();
        return running;
    }

    size_t shutdownNow()
    {
        size_t discarded = 0;
        {
            std::lock_guard<std::mutex> lg( mutex_lock );
            flag_stop = true;
            discarded = task_queue.size();
            // 直接析构队列中的 packaged_task：对应 commit 的 future
            // 将以 broken_promise / future_error 呈现，不会永久阻塞
            task_queue.clear();
        }
        condition.notify_all();
        return discarded;
    }

    bool awaitTermination( std::chrono::milliseconds timeout )
    {
        return awaitTerminationImpl( timeout );
    }

    bool awaitTerminationImpl( std::chrono::milliseconds timeout )
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        for ( ;; )
        {
            {
                // 注意锁序：worker_alive == 0 意味着所有 workerRun 已退出，
                // 不再有线程会竞争 mutex_lock，此时持锁 join 无死锁风险
                // （若先取锁再判零、join 一个仍在运行的 worker，会与
                // 该 worker 退出路径上的操作形成死锁）。
                std::lock_guard<std::mutex> lg( mutex_lock );
                if ( worker_alive.load( std::memory_order_relaxed ) == 0 )
                {
                    for ( auto& w : workers )
                    {
                        if ( w.joinable() )
                        {
                            w.join();
                        }
                    }
                    workers.clear();
                    return true;
                }
            }
            // 未归零：不持锁睡眠，避免阻塞 pushBack/shutdown
            if ( std::chrono::steady_clock::now() >= deadline )
            {
                return false;
            }
            std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
        }
    }

    void noteException( const std::string& what )
    {
        stat_exceptions_caught.fetch_add( 1, std::memory_order_relaxed );
        std::string desc = what;
        if ( desc.size() > 512 )
        {
            desc.resize( 512 );
            desc += "...";
        }
        std::lock_guard<std::mutex> lg( stats_mutex );
        stat_last_exception = std::move( desc );
    }

    //==============================================================
    // 成员数据
    //==============================================================
    const uint32_t core_threads;
    const uint32_t max_threads;
    const uint32_t queue_capacity;
    const YSaturationPolicy policy;
    const std::chrono::milliseconds keep_alive;
    const uint32_t expand_threshold;

    std::deque<TaskWork> task_queue;
    std::vector<std::thread> workers;
    std::mutex mutex_lock;
    std::mutex stats_mutex;
    std::condition_variable condition;

    std::atomic_bool flag_stop { false };
    std::atomic<uint32_t> worker_alive { 0 };  // 存活（含在途退出）worker 数

    std::atomic<uint64_t> stat_tasks_submitted { 0 };
    std::atomic<uint64_t> stat_tasks_completed { 0 };
    std::atomic<uint64_t> stat_tasks_saturated { 0 };
    std::atomic<uint64_t> stat_exceptions_caught { 0 };
    std::atomic<uint32_t> stat_active_workers { 0 };
    std::string stat_last_exception;
};

YDynamicThreadPool::YDynamicThreadPool( uint32_t core_threads,
                                        uint32_t max_threads,
                                        uint32_t queue_capacity,
                                        YSaturationPolicy policy,
                                        std::chrono::milliseconds keep_alive,
                                        uint32_t expand_threshold )
    : _impl( std::make_unique<Impl>( core_threads,
                                     max_threads,
                                     queue_capacity,
                                     policy,
                                     keep_alive,
                                     expand_threshold ) )
{
    // 构造即创建 core 个 worker（不持锁：此时尚无并发）
    for ( uint32_t i = 0; i < _impl->core_threads; ++i )
    {
        std::lock_guard<std::mutex> lg( _impl->mutex_lock );
        _impl->spawnWorker();
    }
}

YDynamicThreadPool::~YDynamicThreadPool() = default;

bool YDynamicThreadPool::shutdown()
{
    return _impl->shutdown();
}

size_t YDynamicThreadPool::shutdownNow()
{
    return _impl->shutdownNow();
}

bool YDynamicThreadPool::awaitTermination( std::chrono::milliseconds timeout )
{
    return _impl->awaitTermination( timeout );
}

bool YDynamicThreadPool::pushBack( TaskWork&& task )
{
    return _impl->pushBack( std::move( task ) );
}

bool YDynamicThreadPool::pushBack( const TaskWork& task )
{
    TaskWork work( task );
    return _impl->pushBack( std::move( work ) );
}

bool YDynamicThreadPool::isStop() const
{
    return _impl->flag_stop;
}

ThreadPoolStats YDynamicThreadPool::getStats() const
{
    ThreadPoolStats stats;
    {
        std::lock_guard<std::mutex> lg( _impl->mutex_lock );
        stats.queue_depth = static_cast<uint32_t>( _impl->task_queue.size() );
        stats.total_workers =
            _impl->worker_alive.load( std::memory_order_relaxed );
    }
    stats.active_workers =
        _impl->stat_active_workers.load( std::memory_order_relaxed );
    stats.tasks_submitted =
        _impl->stat_tasks_submitted.load( std::memory_order_relaxed );
    stats.tasks_completed =
        _impl->stat_tasks_completed.load( std::memory_order_relaxed );
    stats.tasks_saturated =
        _impl->stat_tasks_saturated.load( std::memory_order_relaxed );
    stats.exceptions_caught =
        _impl->stat_exceptions_caught.load( std::memory_order_relaxed );
    {
        std::lock_guard<std::mutex> lg( _impl->stats_mutex );
        stats.last_exception = _impl->stat_last_exception;
    }
    return stats;
}

uint32_t YDynamicThreadPool::getTaskNum() const
{
    std::lock_guard<std::mutex> lg( _impl->mutex_lock );
    return static_cast<uint32_t>( _impl->task_queue.size() );
}

std::tuple<uint32_t, uint32_t, std::chrono::milliseconds>
YDynamicThreadPool::getConfig() const
{
    return { _impl->core_threads, _impl->max_threads, _impl->keep_alive };
}

}  // namespace yy