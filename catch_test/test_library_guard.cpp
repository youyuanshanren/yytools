/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_library_guard.cpp
 * @file    test_library_guard.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YLibraryGuard.h：引用计数嵌套、顺序重启、停机后默认池拒绝入队。
 ************************************************************************/

#include "yy/YLibraryGuard.h"
#include "yy/YTaskThreadPool.h"

#include <atomic>
#include <chrono>
#include <thread>

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "library guard construct and destruct on stack" )
{
    LibraryGuard guard;
    SUCCEED( "construct without crash" );
    // 出作用域析构
}

namespace {

bool runOnePoolTask()
{
    auto& pool = YTaskThreadPool::getDefaultQueue();
    std::atomic<int> done { 0 };
    if ( !pool.pushBack( [ &done ]() { done.store( 1 ); } ) )
    {
        return false;
    }
    for ( int i = 0; i < 200 && done.load() == 0; ++i )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
    }
    return done.load() == 1;
}

}  // namespace

TEST_CASE( "library guard sequential instances restart services" )
{
    {
        LibraryGuard first;
        CHECK( runOnePoolTask() );
    }
    CHECK( YTaskThreadPool::getDefaultQueue().isStop() );
    {
        LibraryGuard second;
        CHECK( runOnePoolTask() );
    }
}

TEST_CASE( "library guard nested scopes keep outer services alive" )
{
    LibraryGuard outer;
    {
        LibraryGuard inner;
        CHECK( runOnePoolTask() );
    }
    CHECK_FALSE( YTaskThreadPool::getDefaultQueue().isStop() );
    CHECK( runOnePoolTask() );
}

TEST_CASE( "library guard destructs in reverse construction order" )
{
    auto& pool = YTaskThreadPool::getDefaultQueue();
    {
        LibraryGuard a;
        {
            LibraryGuard b;
            LibraryGuard c;
        }
        CHECK_FALSE( pool.isStop() );
        CHECK( runOnePoolTask() );
    }
    CHECK( pool.isStop() );
    CHECK_FALSE( pool.pushBack( []() {} ) );
    pool.pushFront( []() {} );
    CHECK( pool.getTaskNum() == 0 );
}
