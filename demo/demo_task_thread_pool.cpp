/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 使用默认线程池
 * @file    demo_task_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <chrono>
#include <future>
#include <iostream>
#include <thread>

#include "yy/YLibraryGuard.h"
#include "yy/YTaskThreadPool.h"

void simpleTask( int id )
{
    std::cout << "Task " << id << " started" << std::endl;
    std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    std::cout << "Task " << id << " completed" << std::endl;
}

int computeTask( int a, int b )
{
    std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
    return a + b;
}

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== YTaskThreadPool Demo ===\n" << std::endl;

    // 测试1: 使用默认线程池
    std::cout << "[Test 1] Default thread pool" << std::endl;
    yy::YTaskThreadPool& pool = yy::YTaskThreadPool::getDefaultQueue();
    pool.startRun( 2 );

    for ( int i = 1; i <= 5; ++i )
    {
        pool.pushBack( [ i ]() { simpleTask( i ); } );
    }

    std::this_thread::sleep_for( std::chrono::milliseconds( 300 ) );
    std::cout << "  Tasks pending: " << pool.getTaskNum() << std::endl;
    std::cout << std::endl;

    // 测试2: 使用commit获取返回值
    std::cout << "[Test 2] Task with return value (commit)" << std::endl;
    auto future1 = pool.commit( computeTask, 10, 20 );
    auto future2 = pool.commit( computeTask, 30, 40 );

    int result1 = future1.get();
    int result2 = future2.get();
    std::cout << "  Result 1: 10 + 20 = " << result1 << std::endl;
    std::cout << "  Result 2: 30 + 40 = " << result2 << std::endl;
    std::cout << std::endl;

    // 测试3: pushFront 优先级任务
    std::cout << "[Test 3] Priority task (pushFront)" << std::endl;
    pool.pushBack(
        []()
        {
            std::this_thread::sleep_for( std::chrono::milliseconds( 200 ) );
            std::cout << "  Low priority task completed" << std::endl;
        } );
    pool.pushFront(
        []() { std::cout << "  High priority task completed" << std::endl; } );
    std::this_thread::sleep_for( std::chrono::milliseconds( 250 ) );
    std::cout << std::endl;

    // 测试4: 检查线程池状态
    std::cout << "[Test 4] Pool status" << std::endl;
    std::cout << "  Is running: " << std::boolalpha << pool.isRunning()
              << std::endl;
    std::cout << "  Is stopped: " << std::boolalpha << pool.isStop()
              << std::endl;
    std::cout << "  Task queue empty: " << std::boolalpha << pool.isTaskEmpty()
              << std::endl;
    std::cout << std::endl;

    // 测试5: 创建自定义线程池
    std::cout << "[Test 5] Custom thread pool" << std::endl;
    yy::YTaskThreadPool customPool( 4 );
    customPool.startRun();

    for ( int i = 1; i <= 8; ++i )
    {
        customPool.pushBack(
            [ i ]()
            {
                std::cout << "  Custom pool task " << i << " done" << std::endl;
            } );
    }
    std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    std::cout << std::endl;

    // 测试6: 停止线程池
    std::cout << "[Test 6] Stop thread pools" << std::endl;
    customPool.waitStop();
    pool.waitStop();
    std::cout << "  Thread pools stopped" << std::endl;
    std::cout << std::endl;

    std::cout << "=== YTaskThreadPool demo completed! ===" << std::endl;
    return 0;
}