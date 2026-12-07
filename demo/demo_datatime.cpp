/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 获取当前时间戳
 * @file    demo_datatime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>

#include "yy/datatime.h"
#include "yy/library_guard.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Datatime Demo ===\n" << std::endl;

    // 测试1: 获取当前时间戳
    std::cout << "[Test 1] Get current timestamp" << std::endl;
    std::cout << "  DayTime: " << yy::getCurrentTimestamp() << std::endl;
    std::cout << "  DayTimeMs: " << yy::getCurrentTimestamp( yy::E_DayTimeMs )
              << std::endl;
    std::cout << "  DayTimeUs: " << yy::getCurrentTimestamp( yy::E_DayTimeUs )
              << std::endl;
    std::cout << std::endl;

    // 测试2: 格式化时间字符串
    std::cout << "[Test 2] Format timestamp" << std::endl;
    std::cout << "  Format %Y-%m-%d: " << yy::getCurrentTimestamp( "%Y-%m-%d" )
              << std::endl;
    std::cout << "  Format %H:%M:%S: " << yy::getCurrentTimestamp( "%H:%M:%S" )
              << std::endl;
    std::cout << "  Format %c: " << yy::getCurrentTimestamp( "%c" )
              << std::endl;
    std::cout << std::endl;

    // 测试3: 获取毫秒计数
    std::cout << "[Test 3] Get milliseconds count" << std::endl;
    int64_t ms = yy::getMilliSecondsCount();
    std::cout << "  Milliseconds since epoch: " << ms << std::endl;
    std::cout << std::endl;

    // 测试4: 获取分钟计数
    std::cout << "[Test 4] Get minute count" << std::endl;
    int minutes = yy::getCurrentTimeMinuteCount();
    std::cout << "  Minutes since start of day: " << minutes << std::endl;
    std::cout << std::endl;

    // 测试5: 获取文件写入时间
    std::cout << "[Test 5] Get file write/read time" << std::endl;
    int64_t fileTime = yy::getWriteReadTimeSecondCount( __FILE__ );
    std::cout << "  Current file time (seconds): " << fileTime << std::endl;
    std::cout << std::endl;

    std::cout << "=== Datatime demo completed! ===" << std::endl;
    return 0;
}