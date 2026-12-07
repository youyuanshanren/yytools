/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    timer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:59
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/timer.h"

#include <atomic>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <exception>
#include <map>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <thread>

#include "yy/debug_log.h"
#include "yy/task_thread_pool.h"

namespace yy {
using std::chrono::steady_clock;
using time_ms = std::chrono::milliseconds;

const steady_clock::time_point gSysStart = steady_clock::now();

uint64_t getNowMs()
{
    return std::chrono::duration_cast<time_ms>( steady_clock::now()
                                                - gSysStart )
        .count();
}

//============================
TaskThreadPool* gpPool = nullptr;

struct QueueTimerData
{
    DELETE_COPY_MOVE( QueueTimerData )

    QueueTimerData() = default;

    ~QueueTimerData();

    void start();

    void stop();

    void restart();

    void timeout();

    //==============================================================
    // 成员数据
    //==============================================================
    uint64_t mIntervalms    = 0;
    uint64_t nextTimeoutNum = LONG_MAX;
    TimerTask mcallback     = []() {};
    bool mbRepeat           = false;
    bool mbActive           = false;
    bool mbTimeOut          = false;
    bool mbAutoDelete       = false;
};

using TimerDataPtr = std::shared_ptr<QueueTimerData>;

class TimerSystem
{
    DELETE_COPY_MOVE( TimerSystem )

public:
    TimerSystem() noexcept
    {
        mThread = std::thread( [ this ]() { startTimer(); } );
    }

    ~TimerSystem()
    {
        stopTimer();

        if ( mThread.joinable() )
        {
            mThread.join();
        }
    }

    void resetTimer( uint64_t time, QueueTimerData* pTimer )
    {
        {
            // std::lock_guard<std::recursive_mutex> lg(mMutex);
            std::unique_lock<std::shared_mutex> lg( mMutex );
            mTimepointQueue.erase( time );
            mTimepointQueue.emplace( pTimer->nextTimeoutNum, pTimer );
        }
        mQueueCondVar.notify_one();
    }

    void insertTimer( QueueTimerData* pTimer )
    {
        {
            // std::lock_guard<std::recursive_mutex> lg(mMutex);
            std::unique_lock<std::shared_mutex> lg( mMutex );
            mTimepointQueue.emplace( pTimer->nextTimeoutNum, pTimer );
        }
        mQueueCondVar.notify_one();
    }

    void removeTimer( QueueTimerData* pTimer )
    {
        {
            // std::lock_guard<std::recursive_mutex> lg(mMutex);
            std::unique_lock<std::shared_mutex> lg( mMutex );
            for ( auto it = mTimepointQueue.begin();
                  it != mTimepointQueue.end(); )
            {
                if ( it->second == pTimer )
                {
                    it = mTimepointQueue.erase( it );
                }
                else
                {
                    ++it;
                }
            }
        }
        mQueueCondVar.notify_one();
    }

    void insertOnceCall( TimerDataPtr& ptimer )
    {
        mOnceCallGroup.emplace( ptimer.get(), std::move( ptimer ) );
    }

    void stopTimer()
    {
        mbRun = false;
        mTimepointQueue.clear();
        mOnceCallGroup.clear();
        mQueueCondVar.notify_all();
    }

protected:
    void timeOutCtrl( uint64_t nextTimeOut )
    {
        std::set<QueueTimerData*> list;
        {
            // std::lock_guard<std::recursive_mutex> guard(mMutex);
            std::unique_lock<std::shared_mutex> lg( mMutex );

            auto timers = mTimepointQueue.equal_range( nextTimeOut );
            for ( auto i = timers.first; i != timers.second; ++i )
            {
                QueueTimerData* ptimer = i->second;
                list.insert( ptimer );
            }

            for ( auto* ptimer : list )
            {
                // 计算下一次超时时间点
                if ( ptimer->mbRepeat )
                {
                    ptimer->nextTimeoutNum = getNowMs() + ptimer->mIntervalms;
                    mTimepointQueue.emplace( ptimer->nextTimeoutNum, ptimer );
                }
            }

            mTimepointQueue.erase( nextTimeOut );
        }

        for ( const auto& i : list )
        {
            i->timeout();
            if ( i->mbAutoDelete )
            {
                // BUG：可能崩溃
                mOnceCallGroup.erase( i );
            }
        }
    }

    void startTimer()
    {
        while ( mbRun )
        {
            {
                // std::unique_lock<std::recursive_mutex> ul(mMutex);
                std::unique_lock<std::shared_mutex> ul( mMutex );
                if ( mTimepointQueue.empty() )
                {
                    mQueueCondVar.wait( ul );
                }
            }

            // 若 mTimepointQueue 为空，可能长时间睡眠
            if ( !mbRun )
            {
                return;
            }

            uint64_t nextTimeOut = 0;
            {
                // std::lock_guard<std::recursive_mutex> guard(mMutex);
                std::shared_lock<std::shared_mutex> lock( mMutex );
                if ( !mTimepointQueue.empty() )
                {
                    // 获取下一个时间点
                    auto it     = mTimepointQueue.begin();
                    nextTimeOut = it->first;
                }
                else
                {
                    continue;
                }
            }

            // 超时，调用所有定时器的回调
            if ( getNowMs() >= nextTimeOut )
            {
                timeOutCtrl( nextTimeOut );
                // 第 179 行 mTimepointQueue 擦除值后可能为空
                {
                    // std::lock_guard<std::recursive_mutex> guard(mMutex);
                    std::shared_lock<std::shared_mutex> lock( mMutex );
                    if ( mTimepointQueue.empty() )
                    {
                        continue;
                    }
                }
            }

            // 计算睡眠时间
            int64_t sleep_time = 0;
            {
                // std::lock_guard<std::recursive_mutex> guard(mMutex);
                std::shared_lock<std::shared_mutex> lock( mMutex );
                if ( !mTimepointQueue.empty() )
                {
                    auto i = mTimepointQueue.begin();

                    sleep_time = TO_LONG( i->first - getNowMs() );
                    if ( sleep_time <= 0 )
                    {
                        continue;
                    }
                }
                else
                {
                    continue;
                }
            }

            {
                // std::unique_lock<std::recursive_mutex> ul(mMutex);
                std::unique_lock<std::shared_mutex> ul( mMutex );
                mQueueCondVar.wait_for( ul, time_ms( sleep_time ) );

                if ( !mbRun )
                {
                    return;
                }
            }
        }
    }

private:
    std::atomic_bool mbRun = true;
    // std::recursive_mutex mMutex;
    std::shared_mutex mMutex;

    std::condition_variable_any mQueueCondVar;
    std::multimap<uint64_t, QueueTimerData*> mTimepointQueue;
    std::thread mThread;
    std::map<void*, TimerDataPtr> mOnceCallGroup;
};

TimerSystem gtimesystem;

void stopTimerSystem()
{
    gtimesystem.stopTimer();
}

QueueTimerData::~QueueTimerData()
{
    stop();
}

void QueueTimerData::start()
{
    if ( mIntervalms <= 0 )
    {
        yyError( "Timer interval error! Timer cannot start!" );
        return;
    }

    if ( mbActive )
    {
        yyError( "The timer continues to work without reset" );
        return;
    }

    nextTimeoutNum = getNowMs() + mIntervalms;
    mbActive       = true;
    mbTimeOut      = false;
    gtimesystem.insertTimer( this );
}

void QueueTimerData::stop()
{
    gtimesystem.removeTimer( this );
    mbActive  = false;
    mbTimeOut = false;
}

void QueueTimerData::restart()
{
    auto last      = nextTimeoutNum;
    nextTimeoutNum = getNowMs() + mIntervalms;
    mbActive       = true;
    mbTimeOut      = false;
    gtimesystem.resetTimer( last, this );
}

void QueueTimerData::timeout()
{
    mbTimeOut = true;

    if ( !mbRepeat )
    {
        // 单次定时器触发后不再处于激活状态
        mbActive = false;
    }

    if ( gpPool == nullptr )
    {
        gpPool = &TaskThreadPool::getDefaultQueue();
    }
    // 回调函数先在另一个线程中被调用
    gpPool->pushFront( mcallback );
}

void QueueTimer::setDefaultThreadPool( TaskThreadPool* pool )
{
    if ( pool != nullptr )
    {
        try
        {
            // 若指针无效，将抛出异常
            auto err = pool->isTaskEmpty();
            NO_USED( err );
            gpPool = pool;
        }
        catch ( const std::exception& )
        {
            yyError( "parameter pool is invalid!" );
        }
    }
}

void QueueTimer::laterWorkOnce( TimerTask&& task, int64_t intervalms )
{
    auto p          = std::make_shared<QueueTimerData>();
    p->mcallback    = task;
    p->mIntervalms  = intervalms;
    p->mbAutoDelete = true;
    p->start();
    gtimesystem.insertOnceCall( p );
}

QueueTimer::QueueTimer( uint64_t intervalms, bool bRepeat )
    : DATA_NEW( QueueTimer )
{
    _pdata->mIntervalms = intervalms;
    _pdata->mbRepeat    = bRepeat;
}

QueueTimer::QueueTimer( uint64_t intervalms, TimerTask&& call, bool bRepeat )
    : DATA_NEW( QueueTimer )
{
    _pdata->mIntervalms = intervalms;
    _pdata->mcallback   = call;
    _pdata->mbRepeat    = bRepeat;
}

QueueTimer::QueueTimer( TimerTask&& call, bool bRepeat )
    : DATA_NEW( QueueTimer )
{
    _pdata->mcallback = call;
    _pdata->mbRepeat  = bRepeat;
}

QueueTimer::~QueueTimer()
{
    DATA_DELET
}

void QueueTimer::setCallBack( TimerTask&& call ) const
{
    _pdata->mcallback = call;
}

void QueueTimer::start( uint64_t intervalms ) const
{
    _pdata->mIntervalms = intervalms;
    _pdata->start();
}

void QueueTimer::start() const
{
    _pdata->start();
}

void QueueTimer::restart() const
{
    _pdata->restart();
}

void QueueTimer::stop() const
{
    _pdata->stop();
}

bool QueueTimer::isActive() const
{
    return _pdata->mbActive;
}

bool QueueTimer::isTimeOut() const
{
    return _pdata->mbTimeOut;
}

uint64_t QueueTimer::getInterval() const
{
    return _pdata->mIntervalms;
}
}  // namespace yy
