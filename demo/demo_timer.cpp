/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 单次延迟任务
 * @file    demo_timer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <chrono>
#include <iostream>
#include <thread>

#include "yy/YLibraryGuard.h"
#include "yy/YTaskThreadPool.h"
#include "yy/YTimer.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== YQueueTimer Demo ===\n" << std::endl;

    // 启动默认线程池
    yy::YTaskThreadPool::getDefaultQueue().startRun( 2 );

    // 测试1: 单次延迟任务
    std::cout << "[Test 1] One-time delayed task" << std::endl;
    yy::YQueueTimer::laterWorkOnce(
        []() { std::cout << "  One-time task executed!" << std::endl; }, 500 );
    std::this_thread::sleep_for( std::chrono::milliseconds( 600 ) );
    std::cout << std::endl;

    // 测试2: 创建定时器实例（单次执行）
    std::cout << "[Test 2] Timer instance (one-time)" << std::endl;
    auto timer1 = std::make_unique<yy::YQueueTimer>(
        []() { std::cout << "  Single-shot timer fired!" << std::endl; },
        false  // 不重复
    );
    timer1->start( 300 );
    std::cout << "  Timer started, waiting..." << std::endl;
    std::this_thread::sleep_for( std::chrono::milliseconds( 400 ) );
    std::cout << "  Timer active: " << std::boolalpha << timer1->isActive()
              << std::endl;
    std::cout << std::endl;

    // 测试3: 创建定时器实例（重复执行）
    std::cout << "[Test 3] Timer instance (repeating)" << std::endl;
    int counter = 0;
    auto timer2 = std::make_unique<yy::YQueueTimer>(
        [ &counter ]()
        {
            std::cout << "  Repeating timer fired! Count: " << ++counter
                      << std::endl;
        },
        true  // 重复执行
    );
    timer2->start( 200 );
    std::cout << "  Repeating timer started" << std::endl;
    std::this_thread::sleep_for( std::chrono::milliseconds( 700 ) );
    timer2->stop();
    std::cout << "  Timer stopped. Total fires: " << counter << std::endl;
    std::cout << std::endl;

    // 测试4: 设置回调函数
    std::cout << "[Test 4] Set callback function" << std::endl;
    auto timer3 = std::make_unique<yy::YQueueTimer>( 500, false );
    timer3->setCallBack(
        []()
        {
            std::cout << "  Callback set via setCallBack() executed!"
                      << std::endl;
        } );
    timer3->start();
    std::this_thread::sleep_for( std::chrono::milliseconds( 600 ) );
    std::cout << std::endl;

    // 测试5: 检查定时器状态
    std::cout << "[Test 5] Timer status checks" << std::endl;
    auto timer4 = std::make_unique<yy::YQueueTimer>( 1000, false );
    std::cout << "  Before start - active: " << std::boolalpha
              << timer4->isActive() << std::endl;
    timer4->start();
    std::cout << "  After start - active: " << std::boolalpha
              << timer4->isActive() << std::endl;
    std::cout << "  Interval: " << timer4->getInterval() << " ms" << std::endl;
    timer4->stop();
    std::cout << "  After stop - active: " << std::boolalpha
              << timer4->isActive() << std::endl;
    std::cout << std::endl;

    // 测试6: restart
    std::cout << "[Test 6] Timer restart" << std::endl;
    auto timer5 = std::make_unique<yy::YQueueTimer>( 200, false );
    timer5->start();
    std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    timer5->restart();
    std::cout << "  Timer restarted" << std::endl;
    std::this_thread::sleep_for( std::chrono::milliseconds( 300 ) );
    std::cout << std::endl;

    // 线程池停止由 guard 析构统一处理（tryStop + join）

    std::cout << "=== YQueueTimer demo completed! ===" << std::endl;
    return 0;
}