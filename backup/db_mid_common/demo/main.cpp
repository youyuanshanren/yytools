/**
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * @brief
 * @file main.cpp
 * @author yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date 2023-04-20 19:11
 * @remarks
 */

#include <sys/syscall.h>
#include <unistd.h>

#include <iostream>

#include "bst_debug_log.h"
#include "bst_mid_common.h"
#include "test.h"

inline int64_t getPid()
{
    auto pid = getpid();
    // static auto pid = syscall(SYS_getpid);
    return pid;
}

inline int64_t getTid()
{
    return syscall(SYS_gettid);
}

using namespace db;

int main(int argc, const char* argv[])
{
    // CmdLineParserTest();
    CShareMemoryTest();
    //  TaskThreadPoolTest();
    //  QueueTimerTest();

    MessageLogger::setGlobalCategory("Test");

    // MessageLogger::setLevel(Level_Notice);

    bstError("tid:%ld  pid:%ld", getTid(), getPid());

    bstFatal("bstFatal:%s %d", "ssss", 12334);
    bstCritica("bstCritica");
    bstError("bstError");
    bstWarning("bstWarning");
    bstNotice("bstNotice");
    bstInfo("bstInfo");
    bstDebug("bstDebug");
    bstTrace("bstTrace");

    std::cin >> argc;
    return 0;
}
