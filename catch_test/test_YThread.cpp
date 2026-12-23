/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YThread.cpp
 * @file    test_YThread.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YThread.h：函数式启动 + wait、子类化 execute() 启动、
 * isRunning/isFinished 状态机、重复启动拒绝、detach、属性设置不崩溃。
 ************************************************************************/

#include "yy/YThread.h"

#include "catch.hpp"

#include <atomic>
#include <chrono>
#include <thread>

using namespace yy;

TEST_CASE( "YThread function start and wait" )
{
    std::atomic<int> counter( 0 );
    YThread t;
    REQUIRE( t.start( [ &counter ] { counter = 42; } ) );
    CHECK( t.isRunning() );
    t.wait();
    CHECK( !t.isRunning() );
    CHECK( t.isFinished() );
    CHECK( counter.load() == 42 );
    CHECK( t.threadId() != 0 );
}

TEST_CASE( "YThread subclass execute override" )
{
    struct Worker : YThread
    {
        std::atomic<int>* value;
        explicit Worker( std::atomic<int>* v )
            : value( v )
        {
        }
        void execute() override { *value = 7; }
    };

    std::atomic<int> v( 0 );
    Worker w( &v );
    REQUIRE( w.start() );
    w.wait();
    CHECK( v.load() == 7 );
    CHECK( w.isFinished() );
}

TEST_CASE( "YThread default execute is empty" )
{
    YThread t;
    REQUIRE( t.start() );
    t.wait();
    CHECK( t.isFinished() );
}

TEST_CASE( "YThread double start rejected" )
{
    std::atomic<bool> done( false );
    YThread t;
    REQUIRE( t.start( [ &done ] { done = true; } ) );
    CHECK( !t.start( [] {} ) );  // 已在运行，拒绝
    t.wait();
    CHECK( done.load() );
    CHECK( !t.start( [] {} ) );  // 已结束（终态），拒绝
}

TEST_CASE( "YThread wait before start returns immediately" )
{
    YThread t;
    t.wait();  // 未启动，无副作用
    CHECK( !t.isRunning() );
}

TEST_CASE( "YThread detach" )
{
    std::atomic<int> counter( 0 );
    // 对象生命周期覆盖到线程结束：分离线程 outlive 对象属 UB
    //（runWrapper 仍会访问对象成员），PImpl 化后堆内存会被真正释放，
    // 原「栈内存碰巧未回收」的侥幸不再成立，故此处保持对象存活。
    YThread t;
    REQUIRE( t.start( [ &counter ] {
        std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
        counter = 2;
    } ) );
    t.detach();
    // 分离后对象析构不 join、不崩溃；线程继续跑完
    for ( int i = 0; i < 100 && counter.load() < 2; ++i )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
    }
    CHECK( counter.load() == 2 );
}

TEST_CASE( "YThread attribute setters do not crash" )
{
    std::atomic<int> counter( 0 );
    YThread t;
    t.setPriority( YThreadPriority::High );
    t.setName( "yy-test-thread" );
    t.setAffinity( 0x1 );  // 绑第 0 核（容器内可能失败，不崩溃即可）
    REQUIRE( t.start( [ &counter, &t ] {
        t.setPriority( YThreadPriority::Normal );  // 运行中改优先级
        counter = 1;
    } ) );
    t.wait();
    CHECK( counter.load() == 1 );
}

TEST_CASE( "YThread currentThreadId is stable in thread" )
{
    int64_t mainId = YThread::currentThreadId();
    std::atomic<int64_t> seen( 0 );
    YThread t;
    REQUIRE( t.start( [ &seen, mainId ] {
        seen = YThread::currentThreadId();
        (void)mainId;
    } ) );
    t.wait();
    CHECK( seen.load() != 0 );
    CHECK( seen.load() != mainId );  // 工作线程与主线程不同
}
