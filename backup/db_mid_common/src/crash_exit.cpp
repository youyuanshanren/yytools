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

#include <sys/signal.h>

void db::CrashExit::regeditSigalWork(void* handle, ExitTask&& task)
{
    std::lock_guard<std::mutex> ul(_mutex);
    _listTask.emplace(handle, task);
}

void db::CrashExit::removeSigaWork(void* handle)
{
    std::lock_guard<std::mutex> ul(_mutex);
    _listTask.erase(handle);
}

db::CrashExit::~CrashExit() = default;

void db::CrashExit::doWork(int32_t id)
{
    for (auto& it : _listTask)
    {
        it.second(id);
    }
    _listTask.clear();
}

db::CrashExit::CrashExit()
{
    auto normalExit = []() {
        auto& crash = CrashExit::getCrashExit();
        crash.doWork();
    };

    ::atexit(normalExit);

    auto abnormalExit = [](int32_t id) {
        auto& crash = CrashExit::getCrashExit();
        crash.doWork(id);
        exit(id);
    };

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

    for (auto i : exit_group)
    {
        ::signal(i, abnormalExit);
    }
}
