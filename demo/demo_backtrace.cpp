/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   调用栈采集与打印演示
 * @file    demo_backtrace.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <iostream>
#include <string>

#include "yy/YBacktrace.h"

using namespace yy;

namespace {

std::string level3()
{
    return YBacktrace::backtraceString( 1, 32 );
}

std::string level2()
{
    return level3();
}

}  // namespace

int main()
{
    std::cout << "=== YBacktrace demo ===" << std::endl;

    // 手动打印调用栈
    std::cout << "  backtraceString(skip=1):" << std::endl;
    std::string trace = YBacktrace::backtraceString( 1, 32 );
    std::cout << trace << std::endl;

    // 通过嵌套调用打印
    std::cout << "  backtraceString via nested call:" << std::endl;
    std::string trace2 = level2();
    std::cout << trace2 << std::endl;

    // 打印到 stderr
    std::cout << "  printBacktrace(stderr):" << std::endl;
    YBacktrace::printBacktrace( stderr, 1, 16 );

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
