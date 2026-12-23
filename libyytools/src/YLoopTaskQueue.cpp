/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   循环任务队列实现
 * @file    loop_task_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 15:00
 * **********************************************************************
 * @remarks
 * 单专用线程轮询：持锁收集到期任务快照（只复制 shared_ptr），解锁后
 * 逐个执行，回调期间不持锁，addTask/removeTask 不被慢任务阻塞。
 ************************************************************************/

#include "yy/YLoopTaskQueue.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "yy/YDebugLog.h"

namespace yy {

struct YLoopTaskQueueData
{
    DELETE_COPY_MOVE( YLoopTaskQueueData )

    // 常驻任务表项：回调 + 最小间隔 + 下次到期时间 + 活跃标志
    struct Entry
    {
        std::uint64_t id = 0;
        LoopTask task;
        std::uint32_t intervalms = 0;
        std::chrono::steady_clock::time_point next_due {};
        bool active = true;
    };

    explicit YLoopTaskQueueData( uint32_t idle_ms )
        : idle_ms( idle_ms )
    {
    }

    ~YLoopTaskQueueData() { stop(); }

    void threadRun()
    {
        flag_running = true;
        std::unique_lock<std::mutex> lk( mutex_lock );
        while ( !flag_stop )
        {
            // 持锁收集本圈到期任务，并就地顺延下次到期时间：
            // 执行耗时超过间隔时下一圈立即执行，不补发积压
            auto now = std::chrono::steady_clock::now();
            std::vector<std::shared_ptr<Entry>> due;
            for ( auto& e : entries )
            {
                if ( e->active && now >= e->next_due )
                {
                    e->next_due =
                        now + std::chrono::milliseconds( e->intervalms );
                    due.push_back( e );
                }
            }
            if ( !due.empty() )
            {
                lk.unlock();
                for ( auto& e : due )
                {
                    if ( flag_stop )
                    {
                        break;
                    }
                    if ( !e->active )
                    {
                        continue;  // 快照后被 removeTask 移除
                    }
                    try
                    {
                        e->task();
                        executed.fetch_add( 1, std::memory_order_relaxed );
                    }
                    catch ( ... )
                    {
                        errors.fetch_add( 1, std::memory_order_relaxed );
                        yyError( "loop task %llu get exception",
                                 TO_ULLONG( e->id ) );
                    }
                }
                lk.lock();
            }
            if ( flag_stop )
            {
                break;
            }
            // 圈间最小休眠，防空转；stop/addTask 时被唤醒
            condition.wait_for( lk,
                                std::chrono::milliseconds( idle_ms ),
                                [ this ] { return flag_stop.load(); } );
        }
        flag_running = false;
    }

    void start()
    {
        std::lock_guard<std::mutex> life_lk( life_mutex );
        if ( worker.joinable() )
        {
            return;
        }
        {
            std::lock_guard<std::mutex> lk( mutex_lock );
            flag_stop = false;
        }
        worker = std::thread( [ this ] { threadRun(); } );
    }

    void stop()
    {
        std::lock_guard<std::mutex> life_lk( life_mutex );
        {
            // 持锁修改等待谓词，避免丢失唤醒
            std::lock_guard<std::mutex> lk( mutex_lock );
            flag_stop = true;
        }
        condition.notify_all();
        if ( worker.joinable() )
        {
            worker.join();
        }
    }

    std::uint64_t addTask( LoopTask task, uint32_t intervalms )
    {
        if ( !task )
        {
            return 0;
        }
        auto e        = std::make_shared<Entry>();
        e->task       = std::move( task );
        e->intervalms = intervalms;
        e->next_due   = std::chrono::steady_clock::now();  // 首次注册立即到期
        std::lock_guard<std::mutex> lk( mutex_lock );
        e->id = next_id++;
        entries.push_back( std::move( e ) );
        condition.notify_all();
        return next_id - 1;
    }

    bool removeTask( std::uint64_t id )
    {
        std::lock_guard<std::mutex> lk( mutex_lock );
        for ( auto it = entries.begin(); it != entries.end(); ++it )
        {
            if ( ( *it )->id == id )
            {
                ( *it )->active = false;
                entries.erase( it );
                return true;
            }
        }
        return false;
    }

    //==============================================================
    // 成员数据
    //==============================================================
    std::atomic_bool flag_stop    = false;
    std::atomic_bool flag_running = false;

    std::vector<std::shared_ptr<Entry>> entries;  // guarded by mutex_lock
    std::uint64_t next_id = 1;                    // guarded by mutex_lock

    std::thread worker;
    std::mutex life_mutex;  // 串行化 start/stop，join 不得持 mutex_lock
    mutable std::mutex mutex_lock;
    std::condition_variable condition;

    std::atomic<std::uint64_t> executed { 0 };
    std::atomic<std::uint64_t> errors { 0 };

    std::uint32_t idle_ms;
};

YLoopTaskQueue::YLoopTaskQueue( uint32_t cycle_idle_ms )
    : DATA_INIT_UNIQUE( YLoopTaskQueue, cycle_idle_ms )
{
}

YLoopTaskQueue::~YLoopTaskQueue() = default;

void YLoopTaskQueue::start()
{
    _pdata->start();
}

void YLoopTaskQueue::stop()
{
    _pdata->stop();
}

bool YLoopTaskQueue::isRunning() const
{
    return _pdata->flag_running;
}

std::uint64_t YLoopTaskQueue::addTask( LoopTask task, uint32_t intervalms )
{
    return _pdata->addTask( std::move( task ), intervalms );
}

bool YLoopTaskQueue::removeTask( std::uint64_t id )
{
    return _pdata->removeTask( id );
}

std::size_t YLoopTaskQueue::taskCount() const
{
    std::lock_guard<std::mutex> lk( _pdata->mutex_lock );
    return _pdata->entries.size();
}

YLoopTaskQueue::Stats YLoopTaskQueue::stats() const
{
    Stats s;
    s.executed = _pdata->executed.load( std::memory_order_relaxed );
    s.errors   = _pdata->errors.load( std::memory_order_relaxed );
    return s;
}

}  // namespace yy