/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_simple_debug.cpp
 * @file    test_yy_simple_debug.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/debug_simple.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

void testSimple()
{
    yyFatal( "yyFatal:%s %d", "ssss", 12334 );
    yyCritica( "yyCritica" );
    yyError( "yyError" );
    yyWarning( "yyWarning" );
    yyNotice( "yyNotice" );
    yyInfo( "yyInfo" );
    yyDebug( "yyDebug" );
    yyTrace( "yyTrace" );
}

TEST_CASE( "simple debug" )
{
    testSimple();
    CHECK( 1 == 1 );
}