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
#include <map>
#include <mutex>

#if defined( _WIN32 )
// SEH 回调需 EXCEPTION_POINTERS / LONG WINAPI
#include <windows.h>
#endif

#include "yy/global_macro.h"

using ExitTask = std::function<void( int32_t )>;

namespace yy {
class CrashExit
{
    DELETE_COPY_MOVE( CrashExit )

public:
    /************************************************************************
     * @brief   获取 Crash Exit
     * @return  CrashExit&
     * **********************************************************************
     * @remarks  注意：有意泄漏（永不销毁）。atexit(normalExit) 回调在构造
        函数内注册，即先于本函数局部静态对象的析构函数注册。退出时
        析构函数会先运行并销毁 _listTask，随后 normalExit 将使用已
        销毁的对象（双重释放）。保持泄漏可使其一直存活。
     ************************************************************************/
    static CrashExit& getCrashExit()
    {
        static CrashExit* crash = new CrashExit();
        return *crash;
    }

    /************************************************************************
     * @brief   regedit Sigal Work
     * @param   handle
     * @param   task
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
    std::map<void*, ExitTask> _listTask;
    std::mutex _mutex;
};
}  // namespace yy
