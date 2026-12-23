/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   小工具单测：UUID 生成/校验 + 版本号比较
 * @file    test_small_tools.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>

#include "yy/YUuid.h"
#include "yy/YVersion.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "uuid generate format" )
{
    std::string u = YUuid::uuidGenerate();
    CHECK( u.length() == 36 );
    CHECK( u[ 8 ] == '-' );
    CHECK( u[ 13 ] == '-' );
    CHECK( u[ 18 ] == '-' );
    CHECK( u[ 23 ] == '-' );
    CHECK( u[ 14 ] == '4' );
}

TEST_CASE( "uuid isUuid validation" )
{
    CHECK( YUuid::isUuid( "f47ac10b-58cc-4372-a567-0e02b2c3d479" ) );
    CHECK( YUuid::isUuid( "F47AC10B-58CC-4372-A567-0E02B2C3D479" ) );
    CHECK_FALSE( YUuid::isUuid( "not-a-uuid" ) );
    CHECK_FALSE( YUuid::isUuid( "" ) );
    CHECK_FALSE( YUuid::isUuid( "f47ac10b-58cc-4372-a567-0e02b2c3d47" ) );
}

TEST_CASE( "uuid generate uniqueness" )
{
    std::string u1 = YUuid::uuidGenerate();
    std::string u2 = YUuid::uuidGenerate();
    CHECK( u1 != u2 );
}

TEST_CASE( "version set and get" )
{
    YVersion v;
    v.setVersion( 1, 2, 3, 4 );
    CHECK( v.getVersion() == "1.2.3.4" );

    v.setVersion( 1, 2 );
    CHECK( v.getVersion() == "1.2" );
}

TEST_CASE( "version comparison" )
{
    YVersion v1, v2;
    v1.setVersion( 1, 2, 3 );
    v2.setVersion( 1, 2, 4 );
    CHECK( v1 < v2 );
    CHECK_FALSE( v1 > v2 );
    CHECK( !( v1 == v2 ) );

    v2.setVersion( 1, 2, 3 );
    CHECK( v1 == v2 );
    CHECK_FALSE( v1 < v2 );
}

TEST_CASE( "version from string" )
{
    YVersion v;
    bool ok = v.setVersion( "1.2.3" );
    CHECK( ok );
    CHECK( v.getVersion() == "1.2.3" );

    ok = v.setVersion( "invalid" );
    CHECK_FALSE( ok );
}
