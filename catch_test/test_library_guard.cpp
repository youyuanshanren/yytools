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
 * 覆盖 yy/YLibraryGuard.h：栈上构造/析构不崩溃、两个 LibraryGuard
 * 先后构造析构（shutdown 幂等）、作用域嵌套。本测试只验证「正常 +
 * 边界不崩溃」，不校验内部资源状态。
 ************************************************************************/

#include "yy/YLibraryGuard.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "library guard construct and destruct on stack" )
{
    LibraryGuard guard;
    SUCCEED( "construct without crash" );
    // 出作用域析构
}

TEST_CASE( "library guard sequential instances are idempotent" )
{
    {
        LibraryGuard first;
    }
    // 第一个实例析构（shutdown）后，第二个实例再次 init + shutdown
    {
        LibraryGuard second;
    }
    SUCCEED( "sequential init and shutdown without crash" );
}

TEST_CASE( "library guard nested scopes" )
{
    LibraryGuard outer;
    {
        LibraryGuard inner;
        // 内层析构先于外层
    }
    // 外层析构在后，幂等 shutdown 不崩溃
    SUCCEED( "nested scopes destruct in order" );
}

TEST_CASE( "library guard destructs in reverse construction order" )
{
    LibraryGuard a;
    LibraryGuard b;
    LibraryGuard c;
    // a b c 逆序析构
}
