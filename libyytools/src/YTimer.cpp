/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   定时器实现：单一调度线程 + 线程池回调投递
 * @file    YTimer.cpp
 * **********************************************************************/

#include "yy/YTimer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <vector>

#include "library_runtime.h"
#include "yy/YDebugLog.h"
#include "yy/YTaskThreadPool.h"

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

struct YQueueTimerData;
using TimerDataPtr = std::shared_ptr<YQueueTimerData>;

struct YQueueTimerData
{
    DELETE_COPY_MOVE( YQueueTimerData )

    YQueueTimerData() = default;

    ~YQueueTimerData();

    void start();

    void stop();

    void restart();

    void timeout();

    uint64_t mIntervalms    = 0;
    uint64_t nextTimeoutNum = LONG_MAX;
    TimerTask mcallback     = []() {};
    bool mbRepeat           = false;
    bool mbActive           = false;
    bool mbTimeOut          = false;
    bool mbAutoDelete       = false;
};

namespace {

// 非拥有自定义池指针：nullptr 表示使用运行时默认池；调用者销毁自定义池前必须复位。
std::atomic<YTaskThreadPool*> gpCustomPool { nullptr };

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
        stopAndJoin();
    }

    bool isRunning() const noexcept
    {
        return mbRun.load( std::memory_order_acquire );
    }

    bool resetTimer( uint64_t time, YQueueTimerData* pTimer );

    bool insertTimer( YQueueTimerData* pTimer );

    void removeTimer( YQueueTimerData* pTimer );

    bool startOnce( const TimerDataPtr& ptimer );

    void stopTimer()
    {
        std::map<void*, TimerDataPtr> onceToRelease;
        {
            std::unique_lock<std::shared_mutex> lk( mMutex );
            mbRun.store( false, std::memory_order_release );
            mTimepointQueue.clear();
            onceToRelease.swap( mOnceCallGroup );
        }
        mQueueCondVar.notify_all();
        // 锁外释放 shared_ptr：~YQueueTimerData 会回调 removeTimer()，不能重入 mMutex。
        onceToRelease.clear();
    }

    void stopAndJoin()
    {
        stopTimer();
        std::lock_guard<std::mutex> joinLock( join_mutex );
        if ( mThread.joinable()
             && mThread.get_id() != std::this_thread::get_id() )
        {
            mThread.join();
        }
    }

private:
    struct DueItem
    {
        YQueueTimerData* data;
        TimerDataPtr keep_alive;
    };

    void timeOutCtrl( uint64_t nowMs )
    {
        std::vector<DueItem> list;
        {
            std::unique_lock<std::shared_mutex> lk( mMutex );
            for ( auto it = mTimepointQueue.begin();
                  it != mTimepointQueue.end() && it->first <= nowMs; )
            {
                YQueueTimerData* ptimer = it->second;
                it = mTimepointQueue.erase( it );

                TimerDataPtr keep;
                auto onceIt = mOnceCallGroup.find( ptimer );
                if ( onceIt != mOnceCallGroup.end() )
                {
                    keep = onceIt->second;
                }

                if ( ptimer->mbRepeat )
                {
                    ptimer->nextTimeoutNum = nowMs + ptimer->mIntervalms;
                    mTimepointQueue.emplace( ptimer->nextTimeoutNum, ptimer );
                }
                else if ( ptimer->mbAutoDelete )
                {
                    if ( onceIt != mOnceCallGroup.end() )
                    {
                        mOnceCallGroup.erase( onceIt );
                    }
                }
                // 非一次定时器或仍需保活的对象加入执行列表；一次定时器上面
                // 已从表移除的 shared_ptr 用局部变量保活到 timeout() 完成。
                list.push_back( DueItem { ptimer, std::move( keep ) } );
            }
        }
        mQueueCondVar.notify_all();

        for ( auto& item : list )
        {
            item.data->timeout();
        }
    }

    void startTimer()
    {
        while ( mbRun.load( std::memory_order_acquire ) )
        {
            uint64_t now = 0;
            {
                std::unique_lock<std::shared_mutex> ul( mMutex );
                mQueueCondVar.wait( ul, [ this ]() {
                    return !mbRun.load( std::memory_order_acquire )
                           || !mTimepointQueue.empty();
                } );
                if ( !mbRun.load( std::memory_order_acquire ) )
                {
                    return;
                }

                const uint64_t nextTimeOut = mTimepointQueue.begin()->first;
                now                       = getNowMs();
                if ( now < nextTimeOut )
                {
                    const uint64_t delta = std::min<uint64_t>(
                        nextTimeOut - now, static_cast<uint64_t>( LONG_MAX ) );
                    mQueueCondVar.wait_for(
                        ul,
                        time_ms( delta ),
                        [ this, nextTimeOut ]() {
                            return !mbRun.load( std::memory_order_acquire )
                                   || mTimepointQueue.empty()
                                   || mTimepointQueue.begin()->first
                                          < nextTimeOut;
                        } );
                    continue;
                }
            }

            timeOutCtrl( now );
        }
    }

private:
    std::atomic_bool mbRun { true };
    std::shared_mutex mMutex;
    std::condition_variable_any mQueueCondVar;
    std::multimap<uint64_t, YQueueTimerData*> mTimepointQueue;
    std::thread mThread;
    std::map<void*, TimerDataPtr> mOnceCallGroup;
    std::mutex join_mutex;
};

std::shared_ptr<TimerSystem> timerSnapshot( bool create )
{
    std::lock_guard<std::mutex> lock( detail::runtimeResourceMutex() );
    auto& slot = detail::runtimeTimerSlot();
    if ( !slot )
    {
        if ( !create || !detail::runtimeWorkAllowed() )
        {
            return nullptr;
        }
        slot = std::make_shared<TimerSystem>();
    }
    return std::static_pointer_cast<TimerSystem>( slot );
}

bool TimerSystem::insertTimer( YQueueTimerData* pTimer )
{
    {
        std::unique_lock<std::shared_mutex> lg( mMutex );
        if ( !mbRun.load( std::memory_order_acquire ) )
        {
            return false;
        }
        mTimepointQueue.emplace( pTimer->nextTimeoutNum, pTimer );
    }
    mQueueCondVar.notify_one();
    return true;
}

bool TimerSystem::resetTimer( uint64_t time, YQueueTimerData* pTimer )
{
    {
        std::unique_lock<std::shared_mutex> lg( mMutex );
        if ( !mbRun.load( std::memory_order_acquire ) )
        {
            return false;
        }
        mTimepointQueue.erase( time );
        mTimepointQueue.emplace( pTimer->nextTimeoutNum, pTimer );
    }
    mQueueCondVar.notify_one();
    return true;
}

void TimerSystem::removeTimer( YQueueTimerData* pTimer )
{
    {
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

bool TimerSystem::startOnce( const TimerDataPtr& ptimer )
{
    {
        std::unique_lock<std::shared_mutex> lg( mMutex );
        if ( !mbRun.load( std::memory_order_acquire ) )
        {
            return false;
        }
        mOnceCallGroup[ ptimer.get() ] = ptimer;
        mTimepointQueue.emplace( ptimer->nextTimeoutNum, ptimer.get() );
    }
    mQueueCondVar.notify_one();
    return true;
}

}  // namespace

namespace detail {

void shutdownTimerSystemServices()
{
    std::shared_ptr<void> holder;
    {
        std::lock_guard<std::mutex> lock( runtimeResourceMutex() );
        holder = std::move( runtimeTimerSlot() );
    }
    auto timerSystem = std::static_pointer_cast<TimerSystem>( holder );
    if ( timerSystem )
    {
        timerSystem->stopAndJoin();
    }
}

}  // namespace detail

void stopTimerSystem()
{
    detail::shutdownTimerSystemServices();
}

YQueueTimerData::~YQueueTimerData()
{
    stop();
}

void YQueueTimerData::start()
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
    auto sys       = timerSnapshot( true );
    if ( sys && sys->insertTimer( this ) )
    {
        mbActive  = true;
        mbTimeOut = false;
    }
}

void YQueueTimerData::stop()
{
    if ( auto sys = timerSnapshot( false ) )
    {
        sys->removeTimer( this );
    }
    mbActive  = false;
    mbTimeOut = false;
}

void YQueueTimerData::restart()
{
    const uint64_t last = nextTimeoutNum;
    nextTimeoutNum      = getNowMs() + mIntervalms;
    auto sys            = timerSnapshot( false );
    if ( sys && sys->resetTimer( last, this ) )
    {
        mbActive  = true;
        mbTimeOut = false;
    }
    else
    {
        mbActive = false;
    }
}

void YQueueTimerData::timeout()
{
    mbTimeOut = true;
    if ( !mbRepeat )
    {
        mbActive = false;
    }

    if ( !detail::runtimeWorkAllowed() )
    {
        return;
    }

    if ( YTaskThreadPool* customPool = gpCustomPool.load( std::memory_order_acquire ) )
    {
        if ( !customPool->isStop() )
        {
            customPool->pushFront( mcallback );
        }
        return;
    }

    if ( YTaskThreadPool* pool = detail::defaultPoolIfRunning() )
    {
        pool->pushFront( mcallback );
    }
}

void YQueueTimer::setDefaultThreadPool( YTaskThreadPool* pool )
{
    // 非拥有指针：nullptr 恢复默认池；调用者负责自定义池寿命并在析构前复位。
    gpCustomPool.store( pool, std::memory_order_release );
}

void YQueueTimer::laterWorkOnce( TimerTask&& task, int64_t intervalms )
{
    if ( intervalms <= 0 )
    {
        yyError( "Timer interval error! Timer cannot start!" );
        return;
    }
    auto p          = std::make_shared<YQueueTimerData>();
    p->mcallback    = std::move( task );
    p->mIntervalms  = static_cast<uint64_t>( intervalms );
    p->mbRepeat     = false;
    p->mbAutoDelete = true;
    p->mbActive     = true;
    p->nextTimeoutNum = getNowMs() + p->mIntervalms;

    auto sys = timerSnapshot( true );
    if ( !sys || !sys->startOnce( p ) )
    {
        p->mbActive = false;
    }
}

YQueueTimer::YQueueTimer( uint64_t intervalms, bool bRepeat )
    : DATA_NEW( YQueueTimer )
{
    _pdata->mIntervalms = intervalms;
    _pdata->mbRepeat    = bRepeat;
}

YQueueTimer::YQueueTimer( uint64_t intervalms,
                          TimerTask&& call,
                          bool bRepeat )
    : DATA_NEW( YQueueTimer )
{
    _pdata->mIntervalms = intervalms;
    _pdata->mcallback   = std::move( call );
    _pdata->mbRepeat    = bRepeat;
}

YQueueTimer::YQueueTimer( TimerTask&& call, bool bRepeat )
    : DATA_NEW( YQueueTimer )
{
    _pdata->mIntervalms = 0;
    _pdata->mcallback   = std::move( call );
    _pdata->mbRepeat    = bRepeat;
}

YQueueTimer::~YQueueTimer()
{
    DATA_DELET
}

void YQueueTimer::setCallBack( TimerTask&& call ) const
{
    _pdata->mcallback = std::move( call );
}

void YQueueTimer::start( uint64_t intervalms ) const
{
    _pdata->mIntervalms = intervalms;
    _pdata->start();
}

void YQueueTimer::start() const
{
    _pdata->start();
}

void YQueueTimer::restart() const
{
    _pdata->restart();
}

void YQueueTimer::stop() const
{
    _pdata->stop();
}

bool YQueueTimer::isActive() const
{
    return _pdata->mbActive;
}

bool YQueueTimer::isTimeOut() const
{
    return _pdata->mbTimeOut;
}

uint64_t YQueueTimer::getInterval() const
{
    return _pdata->mIntervalms;
}

}  // namespace yy
