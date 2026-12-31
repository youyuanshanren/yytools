/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   正常退出外部清理回调表与异常信号入口
 * @file    crash_exit.cpp
 * **********************************************************************/

#include "crash_exit.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "library_runtime.h"
#include "yy/YBacktrace.h"
#include "yy/YLibraryGuard.h"

#ifdef _WIN32
#include <csignal>
#include <windows.h>
#else
// <sys/signal.h> 是 Linux 专有；QNX / Android 用标准 C++ <csignal>。
#include <csignal>
#endif

namespace yy {

CrashExit& CrashExit::getCrashExit()
{
    return detail::crashExitObject();
}

#ifdef _WIN32
LONG WINAPI CrashExit::uncaughtExceptionFilter( EXCEPTION_POINTERS* ep )
{
    std::fprintf(
        stderr,
        "crash: SEH exception 0x%08lx, backtrace:\n",
        static_cast<unsigned long>( ep->ExceptionRecord->ExceptionCode ) );
    YBacktrace::printBacktrace( stderr, 2 );
    std::fflush( stderr );

    // 只收敛库内静态资源状态，不执行用户任务表或释放用户对象。
    releaseInternalResources( InternalReleaseMode::SignalHandler );
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

void CrashExit::regeditSigalWork( void* handle, ExitTask&& task )
{
    std::lock_guard<std::mutex> lock( _mutex );
    const auto found = std::find_if(
        _listTask.begin(),
        _listTask.end(),
        [ handle ]( const auto& item ) { return item.first == handle; } );
    if ( found == _listTask.end() )
    {
        _listTask.emplace_back( handle, std::move( task ) );
    }
}

void CrashExit::removeSigaWork( void* handle )
{
    std::lock_guard<std::mutex> lock( _mutex );
    _listTask.erase(
        std::remove_if(
            _listTask.begin(),
            _listTask.end(),
            [ handle ]( const auto& item )
            { return item.first == handle; } ),
        _listTask.end() );
}

CrashExit::~CrashExit()
{
    for ( const auto& item : _previousSignals )
    {
        ::signal( item.first, item.second );
    }
#if defined( _WIN32 )
    if ( _filterRegistered )
    {
        ::SetUnhandledExceptionFilter( _previousFilter );
    }
#endif

    std::vector<std::pair<void*, ExitTask>> remaining;
    {
        std::lock_guard<std::mutex> lock( _mutex );
        remaining.swap( _listTask );
    }
    remaining.clear();
}

void CrashExit::doWork( int32_t id )
{
    // 仅供正常退出 atexit 路径调用；换出后无锁执行，允许回调内部注销。
    std::vector<std::pair<void*, ExitTask>> tasks;
    {
        std::lock_guard<std::mutex> lock( _mutex );
        tasks.swap( _listTask );
    }

    for ( auto& item : tasks )
    {
        try
        {
            if ( item.second )
            {
                item.second( id );
            }
        }
        catch ( ... )
        {
            // 单个外部清理回调异常不能阻断后续资源释放。
        }
    }
}

CrashExit::CrashExit()
{
    // 统一 atexit 由 library_runtime.cpp 在核心对象构造完成后注册，避免
    // ~CrashExit 先于 normalExit 执行。此处只登记信号入口并保存原 handler。
    auto abnormalExit = []( int32_t id )
    {
        // 尽力打印调用栈；诊断失败不影响后续状态收敛和退出。
        std::fprintf( stderr, "crash: received signal %d, backtrace:\n", id );
        YBacktrace::printBacktrace( stderr, 2 );
        std::fflush( stderr );

        releaseInternalResources( InternalReleaseMode::SignalHandler );
#if defined( _WIN32 )
        ::_exit( id );
#else
        ::_Exit( 128 + id );
#endif
    };

#ifdef _WIN32
    const int exitGroup[] = {
        SIGINT, SIGILL, SIGFPE, SIGSEGV, SIGTERM, SIGABRT,
    };
#else
    // 不注册不可捕获的 SIGKILL / SIGSTOP。
    const int exitGroup[] = {
        SIGHUP, SIGINT,  SIGQUIT, SIGILL, SIGTRAP, SIGBUS,  SIGSEGV,
        SIGFPE, SIGIOT,  SIGTERM, SIGTSTP, SIGTTOU, SIGTTIN, SIGXFSZ,
        SIGPROF, SIGUSR1, SIGUSR2, SIGVTALRM,
    };
#endif

    for ( const int sig : exitGroup )
    {
        const auto previous = ::signal( sig, abnormalExit );
        if ( previous != SIG_ERR )
        {
            _previousSignals.emplace_back( sig, previous );
        }
    }

#ifdef _WIN32
    _previousFilter    = ::SetUnhandledExceptionFilter( uncaughtExceptionFilter );
    _filterRegistered  = true;
#endif
}

}  // namespace yy
