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

#include <cstdio>
#include <mutex>

#include "yy/backtrace.h"

#ifdef _WIN32
#include <csignal>
#include <windows.h>
#else
// <sys/signal.h> 是 Linux 专有；QNX / Android 用标准 C++ <csignal>。
#include <csignal>
#endif

namespace yy {

#ifdef _WIN32
/************************************************************************
 * @brief   SEH 未处理异常回调
 * @param   ep 异常信息
 * @return  EXCEPTION_EXECUTE_HANDLER，交回系统结束进程
 * @remarks 见头文件声明：必须是 __stdcall 静态成员函数，不能用
 *          无捕获 lambda 隐式转换（GCC 不允许忽略调用约定）
 ************************************************************************/
LONG WINAPI CrashExit::uncaughtExceptionFilter( EXCEPTION_POINTERS* ep )
{
    std::fprintf( stderr,
                  "crash: SEH exception 0x%08lx, backtrace:\n",
                  static_cast<unsigned long>(
                      ep->ExceptionRecord->ExceptionCode ) );
    yy::printBacktrace( stderr, 2 );
    std::fflush( stderr );

    auto& crash = CrashExit::getCrashExit();
    crash.doWork( static_cast<int32_t>( ep->ExceptionRecord->ExceptionCode ) );
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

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
    // 在持锁状态下把任务移出，随后在不持锁时执行
    // （任务内部可能调用 removeSigaWork，否则会导致死锁）
    std::map<void*, ExitTask> tasks;
    {
        std::lock_guard<std::mutex> ul( _mutex );
        tasks.swap( _listTask );
    }

    for ( auto& it : tasks )
    {
        it.second( id );
    }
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
        // 尽力打印调用栈，便于定位崩溃点（信号上下文中 dladdr/demangle 并非
        // 严格异步信号安全，此处为诊断用途，失败也不影响后续退出流程）
        std::fprintf( stderr, "crash: received signal %d, backtrace:\n", id );
        yy::printBacktrace( stderr, 2 );
        std::fflush( stderr );

        auto& crash = CrashExit::getCrashExit();
        crash.doWork( id );
        exit( id );
    };

#ifdef _WIN32
    // Windows：注册本平台支持的信号处理函数
    uint8_t exit_group[] = {
        SIGINT, SIGILL, SIGFPE, SIGSEGV, SIGTERM, SIGABRT,
    };

    for ( auto i : exit_group )
    {
        ::signal( i, abnormalExit );
    }

    // 通过 SetUnhandledExceptionFilter 注册 Windows 结构化异常处理
    // 函数，用于捕获访问违例等无法映射到 C 信号的异常
    ::SetUnhandledExceptionFilter( uncaughtExceptionFilter );
#else
    // Linux：注册所有 POSIX 信号的处理函数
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
