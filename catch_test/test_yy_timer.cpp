/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_timer.cpp
 * @file    test_yy_timer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <thread>

#include "yy/debug_simple.h"
#include "yy/timer.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;

TEST_CASE( "timer basic test" )
{
    SECTION( "timer constructor and start" )
    {
        QueueTimer t1( 50, false );
        CHECK( t1.isActive() == false );
        t1.start();
        CHECK( t1.isActive() == true );
        this_thread::sleep_for( chrono::milliseconds( 100 ) );
        CHECK( t1.isActive() == false );
    }

    SECTION( "timer with callback" )
    {
        atomic<int> count { 0 };
        QueueTimer t2( 50, [ &count ]() { count++; }, false );
        t2.start();
        this_thread::sleep_for( chrono::milliseconds( 100 ) );
        CHECK( count == 1 );
    }

    SECTION( "timer repeat" )
    {
        atomic<int> count { 0 };
        QueueTimer t3( 30, [ &count ]() { count++; }, true );
        t3.start();
        this_thread::sleep_for( chrono::milliseconds( 100 ) );
        t3.stop();
        CHECK( count >= 2 );
        CHECK( count <= 4 );
    }
}