/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    crash_exit.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-06-02 13:22
 * **********************************************************************
 * @remarks
 *    1) SIGHUP       2) SIGINT      3) SIGQUIT
 *    4) SIGILL       5) SIGTRAP     6) SIGABRT
 *    7) SIGBUS       8) SIGFPE      9) SIGKILL
 *   10) SIGUSR1     11) SIGSEGV     12) SIGUSR2
 *   13) SIGPIPE     14) SIGALRM     15) SIGTERM
 *   16) SIGSTKFLT   17) SIGCHLD     18) SIGCONT
 *   19) SIGSTOP     20) SIGTSTP     21) SIGTTIN
 *   22) SIGTTOU     23) SIGURG      24) SIGXCPU
 *   25) SIGXFSZ     26) SIGVTALRM   27) SIGPROF
 *   28) SIGWINCH    29) SIGIO       30) SIGPWR
 *   31) SIGSYS      34) SIGRTMIN    35) SIGRTMIN+1
 *   36) SIGRTMIN+2  37) SIGRTMIN+3  38) SIGRTMIN+4
 *   39) SIGRTMIN+5  40) SIGRTMIN+6  41) SIGRTMIN+7
 *   42) SIGRTMIN+8  43) SIGRTMIN+9  44) SIGRTMIN+10
 *   45) SIGRTMIN+11 46) SIGRTMIN+12 47) SIGRTMIN+13
 *   48) SIGRTMIN+14 49) SIGRTMIN+15 50) SIGRTMAX-14
 *   51) SIGRTMAX-13 52) SIGRTMAX-12 53) SIGRTMAX-11
 *   54) SIGRTMAX-10 55) SIGRTMAX-9  56) SIGRTMAX-8
 *   57) SIGRTMAX-7  58) SIGRTMAX-6  59) SIGRTMAX-5
 *   60) SIGRTMAX-4  61) SIGRTMAX-3  62) SIGRTMAX-2
 *   63) SIGRTMAX-1  64) SIGRTMAX
 ************************************************************************/
#pragma once
#include <functional>
#include <mutex>
#include <utility>
#include <vector>

#if defined( _WIN32 )
// SEH 回调需 EXCEPTION_POINTERS / LONG WINAPI
#include <windows.h>
#endif

#include "yy/global_macro.h"

using ExitTask = std::function<void( int32_t )>;

namespace yy {
namespace detail {
struct CoreObjects;
}

class CrashExit
{
    DELETE_COPY_MOVE( CrashExit )

public:
    /************************************************************************
     * @brief   获取 CrashExit 回调表实例
     * @return  CrashExit&
     * **********************************************************************
     * @remarks 由库内核心静态对象普通持有，正常退出协调器先于其析构执行。
     ************************************************************************/
    static CrashExit& getCrashExit();

    /************************************************************************
     * @brief   注册正常退出时的外部资源清理回调（不在异常信号中执行）
     * @param   handle 稳定句柄（重复 handle 忽略）
     * @param   task 回调函数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void regeditSigalWork( void* handle, ExitTask&& task );
    /************************************************************************
     * @brief   remove Siga Work
     * @param   handle
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void removeSigaWork( void* handle );

    /************************************************************************
     * @brief   销毁 CrashExit 对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~CrashExit();

protected:
    /************************************************************************
     * @brief   do Work
     * @param   id
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void doWork( int32_t id = -1 );

#if defined( _WIN32 )
    /************************************************************************
     * @brief   SEH 未处理异常回调（__stdcall）
     * @param   ep 异常信息
     * @return  EXCEPTION_EXECUTE_HANDLER
     * **********************************************************************
     * @remarks 必须是带调用约定的静态成员函数：无捕获 lambda 转成
     *          __stdcall 函数指针时 GCC 按标准拒绝，MSVC 宽松接受。
     ************************************************************************/
    static LONG WINAPI uncaughtExceptionFilter( EXCEPTION_POINTERS* ep );
#endif

    /************************************************************************
     * @brief   构造 CrashExit 对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    CrashExit();

private:
    friend struct detail::CoreObjects;

    using SignalHandlerFn = void ( * )( int );
    std::vector<std::pair<void*, ExitTask>> _listTask;
    std::mutex _mutex;
    std::vector<std::pair<int, SignalHandlerFn>> _previousSignals;
#if defined( _WIN32 )
    LPTOP_LEVEL_EXCEPTION_FILTER _previousFilter = nullptr;
    bool _filterRegistered = false;
#endif
};
}  // namespace yy
