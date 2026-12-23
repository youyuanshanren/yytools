/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::dtoa 单测：往返精度、边界值、与 toDouble 配对
 * @file    test_dtoa.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cmath>
#include <limits>
#include <string>

#include "yy/YDtoa.h"
#include "yy/YString.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "dtoa roundtrip test" )
{
    // 典型值：dtoa -> toDouble 必须往返一致
    const double cases[] = { 0.0,
                             -0.0,
                             1.0,
                             -1.0,
                             3.141592653589793,
                             2.718281828459045,
                             1.0 / 3.0,
                             123456789.123456789,
                             1.0e100,
                             1.0e-100,
                             std::numeric_limits<double>::max(),
                             std::numeric_limits<double>::min(),
                             std::numeric_limits<double>::epsilon() };
    for ( const double v : cases )
    {
        const std::string s = dtoa( v );
        CHECK_FALSE( s.empty() );
        const double back = YString::toDouble( s, 0.0 );
        CHECK( back == v );
    }

    // float 往返
    const float fcases[] = { 0.0f, 1.5f, -2.25f, 3.14f, 1e-5f };
    for ( const float v : fcases )
    {
        const std::string s = dtoa( v );
        const float back = static_cast<float>( YString::toDouble( s, 0.0 ) );
        CHECK( back == v );
    }
}

TEST_CASE( "dtoa special values test" )
{
    // inf / nan：不抛异常，返回非空串
    const std::string inf = dtoa( std::numeric_limits<double>::infinity() );
    CHECK_FALSE( inf.empty() );
    const std::string nan = dtoa( std::numeric_limits<double>::quiet_NaN() );
    CHECK_FALSE( nan.empty() );

    // 负数带 '-'
    CHECK( dtoa( -42.0 ).front() == '-' );
    // 零不带符号（C++ to_chars 语义，-0 输出 "0"）
    CHECK( dtoa( 0.0 ) == "0" );
}
