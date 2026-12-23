/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_version.cpp
 * @file    test_yy_version.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YVersion.h"

#include "catch.hpp"

TEST_CASE( "version test" )
{
    yy::YVersion v1( 0, 1 );
    CHECK( v1.getVersion() == "0.1" );

    yy::YVersion v2( 0, 1, 1 );
    CHECK( v2.getVersion() == "0.1.1" );

    yy::YVersion v3( 1, 1, 1, 1 );
    CHECK( v3.getVersion() == "1.1.1.1" );

    yy::YVersion v4;
    v4.setVersion( "1.1.1.0.sdkflja;lkd" );
    CHECK( v4.getVersion() == "1.1.1.0" );

    yy::YVersion v5;
    CHECK_FALSE( v5.setVersion( "adsfaadfal" ) );

    yy::YVersion v6;
    v6.setVersion( "0", "1", "1" );
    CHECK( v6.getVersion() == "0.1.1" );

    CHECK( v2 > v1 );
    CHECK( v3 > v2 );
    CHECK( v4 < v3 );
    CHECK( v6 == v2 );
}