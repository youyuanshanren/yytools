/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   注册常驻任务：心跳（200ms 间隔）+ 快速计数（10ms 间隔）
 * @file    demo_loop_task_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

/************************************************************************
 * @brief   yy::YLoopTaskQueue 循环任务队列示例
 * **********************************************************************
 * @remarks
 * 演示：注册常驻周期任务（心跳 + 快速计数）、每任务独立间隔、
 *       运行中动态移除、执行统计、stop。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

#include "yy/YLibraryGuard.h"
#include "yy/YLoopTaskQueue.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== YLoopTaskQueue Demo ===\n" << std::endl;

    yy::YLoopTaskQueue queue;  // 每圈最小休眠 1ms（默认）

    // 注册常驻任务：心跳（200ms 间隔）+ 快速计数（10ms 间隔）
    std::atomic<int> heartbeat { 0 };
    std::atomic<int> ticks { 0 };
    auto hb_id = queue.addTask(
        [ & ]
        {
            heartbeat.fetch_add( 1 );
            std::cout << "  [heartbeat] beat " << heartbeat.load() << std::endl;
        },
        200 );
    auto tick_id = queue.addTask( [ & ] { ticks.fetch_add( 1 ); }, 10 );
    std::cout << "[Test 1] Registered tasks: " << queue.taskCount()
              << std::endl;

    queue.start();
    std::this_thread::sleep_for( std::chrono::milliseconds( 700 ) );
    std::cout << "  after 700ms, heartbeat: " << heartbeat.load()
              << ", ticks: " << ticks.load() << std::endl;
    std::cout << std::endl;

    // 运行中动态移除快速计数任务，心跳继续
    std::cout << "[Test 2] Remove tick task while running" << std::endl;
    queue.removeTask( tick_id );
    const auto tick_snapshot = ticks.load();
    std::this_thread::sleep_for( std::chrono::milliseconds( 300 ) );
    std::cout << "  ticks frozen at: " << tick_snapshot << " (now "
              << ticks.load() << ")"
              << ", heartbeat: " << heartbeat.load()
              << ", taskCount: " << queue.taskCount() << std::endl;
    std::cout << std::endl;

    // 统计 + 停止
    std::cout << "[Test 3] Stats and stop" << std::endl;
    queue.removeTask( hb_id );
    queue.stop();
    auto st = queue.stats();
    std::cout << "  executed: " << st.executed << ", errors: " << st.errors
              << std::endl;

    std::cout << "\n=== Demo finished ===" << std::endl;
    return 0;
}