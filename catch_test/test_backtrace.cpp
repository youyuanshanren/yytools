/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   调用栈采集与打印单测
 * @file    test_backtrace.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/YBacktrace.h"

#include "catch.hpp"

using namespace yy;

namespace {

std::string innerCall( int skip, int maxDepth )
{
    return YBacktrace::backtraceString( skip, maxDepth );
}

}  // namespace

TEST_CASE( "backtraceString returns non-empty string" )
{
    std::string trace = YBacktrace::backtraceString( 0, 64 );
    CHECK_FALSE( trace.empty() );
}

TEST_CASE( "backtraceString skip frames" )
{
    std::string direct = YBacktrace::backtraceString( 1, 64 );
    std::string viaInner = innerCall( 2, 64 );
    CHECK_FALSE( direct.empty() );
    CHECK_FALSE( viaInner.empty() );
}

TEST_CASE( "printBacktrace does not crash" )
{
    YBacktrace::printBacktrace( stderr, 1, 16 );
    SUCCEED( "printBacktrace completed without crash" );
}
