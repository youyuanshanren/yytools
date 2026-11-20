/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    task_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:54
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/task_thread_pool.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <malloc.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "yy/debug_log.h"
#include "yy/exception.h"

using std::lock_guard;
using std::mutex;
using std::unique_lock;

namespace yy {

struct TaskThreadPoolData
{
    DELETE_COPY_MOVE( TaskThreadPoolData )

    TaskThreadPoolData() = default;

    ~TaskThreadPoolData() { waitStop(); }

    void threadRun()
    {
        flag_running = true;
#ifdef _WIN32
        auto tid = static_cast<int64_t>( GetCurrentThreadId() );
#else
        auto tid = syscall( SYS_gettid );
#endif
    BEGIN:
        try
        {
            yyNotice( "workrun run! TID: %ld", tid );
            while ( !flag_stop )
            {
                TaskWork task;
                {
                    std::unique_lock<std::mutex> ul( mutex_lock );
                    condition.wait(
                        ul,
                        [ this ]()
                        { return !task_queue.empty() || flag_stop; } );

                    if ( flag_stop && task_queue.empty() )
                    {
                        break;
                    }

                    task = std::move( task_queue.front() );
                    task_queue.pop_front();
                }

                task();
            }
            yyNotice( "workrun exit! TID %ld", tid );
        }
        catch ( ... )
        {
            yyCritica( "workrun TID %ld get exetion", tid );
            yy::ProcessCatchExeption();

            yyNotice( "restart workrun!" );

#ifndef _WIN32
    // 注意！若使用 glibc，调用 malloc_trim 释放内存；Android bionic 无此函数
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
        for ( uint32_t i = static_cast<uint32_t>( thread_pool.size() );
              i < threadNum;
              i++ )
        {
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

    //==============================================================
    // 成员数据
    //==============================================================
    std::atomic_bool flag_stop    = false;
    std::atomic_bool flag_running = false;

    std::deque<TaskWork> task_queue;
    std::vector<std::thread> thread_pool;
    mutable std::mutex mutex_lock;
    std::condition_variable condition;
};

TaskThreadPool::TaskThreadPool() noexcept
    : DATA_NEW_UNIQUE( TaskThreadPool )
{
}

TaskThreadPool::TaskThreadPool( uint32_t threadNum ) noexcept
    : TaskThreadPool()
{
    _pdata->startRun( threadNum );
}

TaskThreadPool::~TaskThreadPool() = default;

void TaskThreadPool::startRun( uint32_t threadNum )
{
    _pdata->startRun( threadNum );
}

void TaskThreadPool::waitStop()
{
    _pdata->waitStop();
}

void TaskThreadPool::tryStop()
{
    _pdata->tryStop();
}

bool TaskThreadPool::isTaskEmpty() const
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    return _pdata->task_queue.empty();
}

bool TaskThreadPool::isStop() const
{
    return _pdata->flag_stop;
}

bool TaskThreadPool::isRunning() const
{
    return _pdata->flag_running;
}

void TaskThreadPool::clearTask()
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    _pdata->task_queue.clear();
}

void TaskThreadPool::pushBack( TaskWork&& task )
{
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        _pdata->task_queue.emplace_back( std::move( task ) );
    }

    _pdata->condition.notify_all();
}

void TaskThreadPool::pushBack( const TaskWork& task )
{
    TaskWork work( task );
    pushBack( std::move( work ) );
}

void TaskThreadPool::pushFront( const TaskWork& task )
{
    TaskWork work( task );
    pushFront( std::move( work ) );
}

void TaskThreadPool::pushFront( TaskWork&& task )
{
    {
        lock_guard<mutex> lg( _pdata->mutex_lock );
        _pdata->task_queue.emplace_front( std::move( task ) );
    }

    _pdata->condition.notify_all();
}

uint32_t TaskThreadPool::getTaskNum() const
{
    lock_guard<mutex> lg( _pdata->mutex_lock );
    return static_cast<uint32_t>( _pdata->task_queue.size() );
}

TaskThreadPool& TaskThreadPool::GetDefaultQueue()
{
    // 注意：有意泄漏。定时器和 atexit 处理函数可能在静态析构之后
    // 仍推送任务；若线程池已销毁，退出时会崩溃。
    static TaskThreadPool* pool = new TaskThreadPool( 1 );
    return *pool;
}

}  // namespace yy
