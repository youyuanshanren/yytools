/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   库内部静态资源生命周期协调实现
 * @file    library_runtime.cpp
 * **********************************************************************/

#include "library_runtime.h"

#include <atomic>
#include <condition_variable>
#include <cstdlib>

#include "crash_exit.h"
#include "yy/YDebugLog.h"
#include "yy/YLibraryGuard.h"
#include "yy/YTaskThreadPool.h"

#ifndef YY_TOOLS_DBG_LEV
#define YY_TOOLS_DBG_LEV yy::Level_Error
#endif

namespace yy::detail {

namespace {

enum class GateState : int
{
    Running = 0,
    Stopping,
    Stopped,
    EmergencyQuiescing,
};

// 静态存储期的原子控制量：信号模式只访问这些无锁变量，不解引用任何对象指针。
std::atomic<GateState> g_gate { GateState::Running };
std::atomic<bool> g_log_allowed { true };
std::atomic<bool> g_process_exit_started { false };

// 以下 shared_ptr 默认构造为常量初始化；对象内容只在 resourceMutex 下替换，
// 并在进程退出回调中显式清空，静态析构不依赖跨 TU 顺序。
std::shared_ptr<void> g_timer_slot;
std::shared_ptr<void> g_log_slot;
std::shared_ptr<YTaskThreadPool> g_default_pool;

std::mutex& controlMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::condition_variable& controlCv()
{
    static std::condition_variable cv;
    return cv;
}

bool& normalShutdownRunning()
{
    static bool running = false;
    return running;
}

int& libraryGuardCount()
{
    static int count = 0;
    return count;
}

// CoreObjects 先构造完成（其析构随之登记），随后才注册 atexit(onProcessExit)。
// 因此正常退出时 onProcessExit 一定先于 ~CoreObjects 和各静态互斥量析构。
void onProcessExit();

}  // namespace
}  // namespace yy::detail

namespace yy::detail {

struct CoreObjects
{
    CrashExit crash;

    void runNormalExitTasks() { crash.doWork(); }

    ~CoreObjects()
    {
        releaseInternalResources( InternalReleaseMode::Normal );
    }
};

namespace {

CoreObjects& coreObjects()
{
    static CoreObjects objects;
    return objects;
}

std::mutex& resourceMutexImpl()
{
    static std::mutex mutex;
    return mutex;
}

void onProcessExit()
{
    bool expected = false;
    if ( !g_process_exit_started.compare_exchange_strong( expected, true ) )
    {
        return;
    }

    // 当前核心对象由 CoreObjects 构造完成后才注册的 atexit 回调保证尚未析构。
    coreObjects().runNormalExitTasks();
    releaseInternalResources( InternalReleaseMode::Normal );
    destroyDefaultPoolObject();
}

void ensurePrimitivesInitialized()
{
    static const bool initialized = []()
    {
        // 先构造退出后仍需安全存活的互斥量/条件变量，再构造核心对象，最后注册 atexit。
        (void)controlMutex();
        (void)controlCv();
        (void)normalShutdownRunning();
        (void)libraryGuardCount();
        (void)resourceMutexImpl();
        (void)coreObjects();
        std::atexit( &onProcessExit );
        return true;
    }();
    (void)initialized;
}

std::shared_ptr<YTaskThreadPool> defaultPoolSnapshot()
{
    std::lock_guard<std::mutex> lock( resourceMutexImpl() );
    return g_default_pool;
}

void releaseNormalImpl( bool resetGuards )
{
    // 不允许在日志 worker 自己的调用栈上同步销毁/回收自身队列对象。
    if ( isInternalLogWorkerThread() )
    {
        return;
    }
    std::unique_lock<std::mutex> lock( controlMutex() );
    if ( resetGuards )
    {
        libraryGuardCount() = 0;
    }
    if ( normalShutdownRunning() )
    {
        controlCv().wait( lock, []() { return !normalShutdownRunning(); } );
        return;
    }
    if ( g_gate.load( std::memory_order_acquire ) == GateState::Stopped )
    {
        return;
    }

    normalShutdownRunning() = true;
    g_gate.store( GateState::Stopping, std::memory_order_release );
    lock.unlock();

    // 顺序：停并 join 定时器源头 -> 停并 join 默认池 -> 停日志 worker 并释放文件状态。
    shutdownTimerSystemServices();
    stopDefaultPoolWorkers();
    shutdownLogSystemServices();

    lock.lock();
    g_gate.store( GateState::Stopped, std::memory_order_release );
    normalShutdownRunning() = false;
    lock.unlock();
    controlCv().notify_all();
}

}  // namespace

void ensureRuntimeInitialized()
{
    ensurePrimitivesInitialized();
}

CrashExit& crashExitObject()
{
    ensureRuntimeInitialized();
    return coreObjects().crash;
}

std::mutex& runtimeResourceMutex()
{
    ensureRuntimeInitialized();
    return resourceMutexImpl();
}

std::shared_ptr<void>& runtimeTimerSlot()
{
    return g_timer_slot;
}

std::shared_ptr<void>& runtimeLogSlot()
{
    return g_log_slot;
}

YTaskThreadPool& defaultPoolObject()
{
    ensureRuntimeInitialized();
    std::lock_guard<std::mutex> lock( resourceMutexImpl() );
    if ( !g_default_pool )
    {
        g_default_pool = std::make_shared<YTaskThreadPool>();
    }
    if ( runtimeWorkAllowed() && g_default_pool->getStats().total_workers == 0 )
    {
        g_default_pool->startRun( 1 );
    }
    return *g_default_pool;
}

YTaskThreadPool* defaultPoolIfRunning() noexcept
{
    if ( !runtimeWorkAllowed() )
    {
        return nullptr;
    }
    try
    {
        std::lock_guard<std::mutex> lock( resourceMutexImpl() );
        if ( !runtimeWorkAllowed() )
        {
            return nullptr;
        }
        if ( !g_default_pool )
        {
            g_default_pool = std::make_shared<YTaskThreadPool>();
        }
        if ( g_default_pool->getStats().total_workers == 0 )
        {
            g_default_pool->startRun( 1 );
        }
        return g_default_pool.get();
    }
    catch ( ... )
    {
        return nullptr;
    }
}

void stopDefaultPoolWorkers()
{
    auto pool = defaultPoolSnapshot();
    if ( pool )
    {
        pool->waitStop();
        pool->clearTask();
    }
}

void destroyDefaultPoolObject()
{
    std::shared_ptr<YTaskThreadPool> pool;
    {
        std::lock_guard<std::mutex> lock( resourceMutexImpl() );
        pool.swap( g_default_pool );
    }
    pool.reset();
}

bool runtimeWorkAllowed() noexcept
{
    return g_gate.load( std::memory_order_acquire ) == GateState::Running;
}

bool runtimeLogAllowed() noexcept
{
    return g_log_allowed.load( std::memory_order_acquire );
}

void runtimeSetLogAllowed( bool allowed ) noexcept
{
    g_log_allowed.store( allowed, std::memory_order_release );
}

}  // namespace yy::detail

namespace yy {

void releaseInternalResources( InternalReleaseMode mode )
{
    using detail::GateState;

    if ( mode == InternalReleaseMode::SignalHandler )
    {
        // 严格只访问 lock-free 原子量；绝不加锁、绝不触碰 RuntimeCore 或任务表。
        auto& gate       = detail::g_gate;
        auto& logAllowed = detail::g_log_allowed;
        if ( !gate.is_lock_free() || !logAllowed.is_lock_free() )
        {
            return;
        }
        logAllowed.store( false, std::memory_order_release );
        GateState state = gate.load( std::memory_order_acquire );
        for ( ;; )
        {
            if ( state == GateState::Stopped
                 || state == GateState::EmergencyQuiescing )
            {
                return;
            }
            const GateState target = GateState::EmergencyQuiescing;
            if ( gate.compare_exchange_weak( state,
                                             target,
                                             std::memory_order_release,
                                             std::memory_order_relaxed ) )
            {
                return;
            }
        }
    }

    detail::ensureRuntimeInitialized();
    detail::releaseNormalImpl( true );
}

}  // namespace yy

namespace yy::detail {

void libraryGuardAcquire()
{
    ensureRuntimeInitialized();
    bool first = false;
    {
        std::lock_guard<std::mutex> lock( controlMutex() );
        first = ( libraryGuardCount() == 0 );
        ++libraryGuardCount();
        if ( g_gate.load( std::memory_order_acquire ) != GateState::Running )
        {
            g_gate.store( GateState::Running, std::memory_order_release );
        }
        runtimeSetLogAllowed( true );
    }

    // 首个 Guard 预启动默认池并应用默认日志配置；嵌套 Guard 不改运行状态。
    if ( first )
    {
        defaultPoolObject();
        YMessageLoggerCtrl::setGlobalCategory( "YyTools" );
        YMessageLoggerCtrl::setLevel( YY_TOOLS_DBG_LEV );
    }
}

void libraryGuardRelease()
{
    {
        std::lock_guard<std::mutex> lock( controlMutex() );
        int& count = libraryGuardCount();
        if ( count <= 0 )
        {
            return;
        }
        --count;
        if ( count != 0 )
        {
            return;
        }
    }
    releaseNormalImpl( false );
}

}  // namespace yy::detail
