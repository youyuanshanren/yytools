/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    crash_exit.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-06-02 13:29
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "crash_exit.h"

#ifdef _WIN32
#include <csignal>
#include <windows.h>
#else
#include <sys/signal.h>
#endif

namespace yy {

void CrashExit::regeditSigalWork( void* handle, ExitTask&& task )
{
    std::scoped_lock ul( _mutex );
    _listTask.emplace( handle, task );
}

void CrashExit::removeSigaWork( void* handle )
{
    std::lock_guard<std::mutex> ul( _mutex );
    _listTask.erase( handle );
}

CrashExit::~CrashExit() = default;

void CrashExit::doWork( int32_t id )
{
    for ( auto& it : _listTask )
    {
        it.second( id );
    }
    _listTask.clear();
}

CrashExit::CrashExit()
{
    auto normalExit = []()
    {
        auto& crash = CrashExit::getCrashExit();
        crash.doWork();
    };

    ::atexit( normalExit );

    auto abnormalExit = []( int32_t id )
    {
        auto& crash = CrashExit::getCrashExit();
        crash.doWork( id );
        exit( id );
    };

#ifdef _WIN32
    // Windows: register handlers for signals available on this platform
    uint8_t exit_group[] = {
        SIGINT, SIGILL, SIGFPE, SIGSEGV, SIGTERM, SIGABRT,
    };

    for ( auto i : exit_group )
    {
        ::signal( i, abnormalExit );
    }

    // Register Windows Structured Exception Handler via
    // SetUnhandledExceptionFilter This catches access violations, etc. that
    // don't map to C signals
    ::SetUnhandledExceptionFilter(
        []( EXCEPTION_POINTERS* ep ) -> LONG
        {
            auto& crash = CrashExit::getCrashExit();
            crash.doWork(
                static_cast<int32_t>( ep->ExceptionRecord->ExceptionCode ) );
            return EXCEPTION_EXECUTE_HANDLER;
        } );
#else
    // Linux: register handlers for all POSIX signals
    uint8_t exit_group[] = {
        SIGHUP,
        SIGINT,
        SIGQUIT,
        SIGILL,
        SIGTRAP,
        SIGBUS,
        SIGSEGV,
        SIGFPE,
        SIGIOT,
        SIGKILL,
        /*SIGPIPE,*/ SIGTERM,
        SIGSTOP,
        SIGTSTP,
        SIGTTOU,
        SIGTTIN,
        SIGXFSZ,
        SIGPROF,
        SIGUSR1,
        SIGUSR2,
        SIGVTALRM,
    };

    for ( auto i : exit_group )
    {
        ::signal( i, abnormalExit );
    }
#endif
}
}  // namespace yy
