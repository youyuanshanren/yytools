/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::backtrace 使用演示：在嵌套调用中手动打印调用栈
 *          （崩溃时自动打印调用栈的能力由 CrashExit 内部集成，见
 *          libyytools/src/crash_exit.cpp，此处仅演示公开 API）
 * @file    demo_backtrace.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/backtrace.h"

static void levelC()
{
    std::printf( "---- 手动调用 yy::printBacktrace(stdout, 1) ----\n" );
    // skip=1 去掉 printBacktrace 自身这一帧
    yy::printBacktrace( stdout, 1 );
}

static void levelB()
{
    levelC();
}

static void levelA()
{
    levelB();
}

int main()
{
    levelA();

    std::printf( "\n---- 也可以拿到字符串自行处理（取前 4 帧）----\n" );
    std::string trace = yy::backtraceString( 1, 4 );
    std::fputs( trace.c_str(), stdout );
    return 0;
}
