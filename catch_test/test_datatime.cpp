/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   日期时间工具单测：时间戳格式化、单调时钟
 * @file    test_datatime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstring>
#include <string>

#include "yy/YDateTime.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "getCurrentTimestamp returns non-empty string" )
{
    const char* ts = YDateTime::getCurrentTimestamp();
    CHECK( ts != nullptr );
    CHECK( std::strlen( ts ) > 0 );
}

TEST_CASE( "getCurrentTimestamp with format" )
{
    const char* ts = YDateTime::getCurrentTimestamp( "%Y-%m-%d" );
    CHECK( ts != nullptr );
    // 应包含数字
    bool hasDigit = false;
    for ( const char* p = ts; *p; ++p )
    {
        if ( *p >= '0' && *p <= '9' )
        {
            hasDigit = true;
            break;
        }
    }
    CHECK( hasDigit );
}

TEST_CASE( "getMilliSecondsCount is monotonic" )
{
    int64_t t1 = YDateTime::getMilliSecondsCount();
    int64_t t2 = YDateTime::getMilliSecondsCount();
    // 第二次应 >= 第一次（单调递增或相等）
    CHECK( t2 >= t1 );
}

TEST_CASE( "getCurrentTimeMinuteCount returns reasonable value" )
{
    int minutes = YDateTime::getCurrentTimeMinuteCount();
    // 0~1439 范围内（一天内的分钟数）
    CHECK( minutes >= 0 );
    CHECK( minutes < 1440 );
}
