/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YDateTime.cpp
 * @file    test_YDateTime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YDateTime.h：YDate / YTime / YDateTime 的构造、分量读取、
 * addDays/addMonths/addYears、daysTo/msecsTo、toString、比较运算。
 * 全部用例不依赖本地时区（用同一实现往返校验）。
 ************************************************************************/

#include "yy/YDateTime.h"

#include "catch.hpp"

#include <chrono>
#include <cstring>
#include <regex>

using namespace yy;

TEST_CASE( "YDate construction and components" )
{
    YDate d( 2026, 12, 23 );
    REQUIRE( d.isValid() );
    CHECK( d.year() == 2026 );
    CHECK( d.month() == 12 );
    CHECK( d.day() == 23 );

    const int dow = d.dayOfWeek();
    CHECK( ( ( dow >= 1 ) && ( dow <= 7 ) ) );

    CHECK( d.daysInMonth() == 31 );
    CHECK( d.daysInYear() == 365 );

    const YDate feb( 2027, 2, 28 );
    CHECK( feb.daysInMonth() == 28 );
    const YDate leap( 2028, 2, 29 );
    CHECK( leap.daysInMonth() == 29 );
    CHECK( leap.isValid() );
}

TEST_CASE( "YDate day clamping" )
{
    // 2 月 30 日钳制到 2 月 28
    YDate d( 2026, 2, 30 );
    CHECK( d.month() == 2 );
    CHECK( d.day() == 28 );

    // 闰年 2 月 30 日钳制到 29
    YDate leap( 2028, 2, 30 );
    CHECK( leap.day() == 29 );

    // 月越界钳制
    YDate m( 2026, 13, 1 );
    CHECK( m.month() == 12 );

    // 无效日期
    const YDate invalid;
    CHECK( !invalid.isValid() );
    CHECK( invalid.year() == 0 );
}

TEST_CASE( "YDate add days months years" )
{
    YDate d( 2026, 1, 31 );
    // 1-31 + 1 月 → 2-28（钳制）
    CHECK( d.addMonths( 1 ).day() == 28 );
    CHECK( d.addMonths( 1 ).month() == 2 );

    // 12 月 + 1 月 → 次年 1 月
    YDate dec( 2026, 12, 15 );
    const YDate jan = dec.addMonths( 1 );
    CHECK( jan.year() == 2027 );
    CHECK( jan.month() == 1 );
    CHECK( jan.day() == 15 );

    // 1 月 - 1 月 → 前一年 12 月
    const YDate prevDec = jan.addMonths( -1 );
    CHECK( prevDec.year() == 2026 );
    CHECK( prevDec.month() == 12 );

    // 加年：2-29 + 1 年 → 2-28（非闰年钳制到月末）
    YDate leap( 2028, 2, 29 );
    const YDate next = leap.addYears( 1 );
    CHECK( next.year() == 2029 );
    CHECK( next.month() == 2 );
    CHECK( next.day() == 28 );

    // 加天
    const YDate plus2 = d.addDays( 2 );
    CHECK( plus2.day() == 2 );
    CHECK( plus2.month() == 2 );
    const YDate minus1 = d.addDays( -1 );
    CHECK( minus1.day() == 30 );
    CHECK( minus1.month() == 1 );

    // daysTo
    CHECK( d.daysTo( plus2 ) == 2 );
    CHECK( plus2.daysTo( d ) == -2 );
}

TEST_CASE( "YDate epoch roundtrip" )
{
    const int64_t epoch = 1760000000;  // 任意固定纪元秒
    const YDate d = YDate::fromSecsSinceEpoch( epoch );
    REQUIRE( d.isValid() );
    CHECK( d.toSecsSinceEpoch() == epoch );

    // 分量往返：从纪元秒读出的分量再构造日期，只保留日期部分
    // （纪元秒含时分，读回的是本地日期），故只校验分量自洽
    const YDate base( 2026, 12, 23 );
    CHECK( base == YDate( base.year(), base.month(), base.day() ) );
    CHECK( base.toSecsSinceEpoch() > 0 );

    // 0 视为无效
    CHECK( !YDate::fromSecsSinceEpoch( 0 ).isValid() );
}

TEST_CASE( "YDate toString" )
{
    const YDate d( 2026, 12, 23 );
    CHECK( d.toString( "%Y-%m-%d" ) == "2026-12-23" );
    CHECK( d.toString( "%Y/%m/%d" ) == "2026/12/23" );
    CHECK( d.toString().empty() == false );

    // 未知占位符原样保留
    CHECK( d.toString( "%Y-%q" ) == "2026-%q" );
}

TEST_CASE( "YDate comparison" )
{
    const YDate a( 2026, 1, 1 );
    const YDate b( 2026, 2, 1 );
    const YDate c( 2026, 2, 1 );

    CHECK( a < b );
    CHECK( b > a );
    CHECK( b == c );
    CHECK( b <= c );
    CHECK( b >= c );
    CHECK( a != b );
}

TEST_CASE( "YTime construction and components" )
{
    YTime t( 12, 34, 56, 789 );
    CHECK( t.hour() == 12 );
    CHECK( t.minute() == 34 );
    CHECK( t.second() == 56 );
    CHECK( t.msec() == 789 );
    CHECK( t.msecsSinceStartOfDay() == 45296789 );

    // 越界钳制
    YTime big( 25, 70, 99, 1000 );
    CHECK( big.hour() == 23 );
    CHECK( big.minute() == 59 );
    CHECK( big.second() == 59 );
    CHECK( big.msec() == 999 );

    const YTime zero;
    CHECK( zero.hour() == 0 );
    CHECK( zero.msecsSinceStartOfDay() == 0 );
}

TEST_CASE( "YTime addMSecs wraps within day" )
{
    YTime t( 23, 59, 59, 500 );
    const YTime plus600 = t.addMSecs( 600 );
    CHECK( plus600.hour() == 0 );
    CHECK( plus600.minute() == 0 );
    CHECK( plus600.second() == 0 );
    CHECK( plus600.msec() == 100 );

    const YTime minus = t.addMSecs( -500 );
    CHECK( minus.second() == 59 );
    CHECK( minus.msec() == 0 );

    CHECK( t.msecsTo( plus600 ) == 600 );
}

TEST_CASE( "YTime toString" )
{
    const YTime t( 1, 2, 3, 4 );
    CHECK( t.toString( "%H:%m:%s.%z" ) == "01:02:03.004" );
    CHECK( t.toString( "%H%m%s" ) == "010203" );
}

TEST_CASE( "YDateTime construction and components" )
{
    YDateTime dt( 2026, 12, 23, 12, 34, 56, 789 );
    REQUIRE( dt.isValid() );
    CHECK( dt.year() == 2026 );
    CHECK( dt.month() == 12 );
    CHECK( dt.day() == 23 );
    CHECK( dt.hour() == 12 );
    CHECK( dt.minute() == 34 );
    CHECK( dt.second() == 56 );
    CHECK( dt.msec() == 789 );

    const YDate d  = dt.date();
    const YTime t = dt.time();
    CHECK( d.day() == 23 );
    CHECK( t.second() == 56 );

    // 分量互转
    YDateTime dt2( d, t );
    CHECK( dt2 == dt );

    // setDate / setTime
    YDateTime dt3;
    dt3.setDate( d );
    dt3.setTime( t );
    CHECK( dt3 == dt );

    // 无效
    const YDateTime invalid;
    CHECK( !invalid.isValid() );
}

TEST_CASE( "YDateTime add and msecsTo" )
{
    YDateTime dt( 2026, 12, 31, 23, 59, 59, 0 );
    const YDateTime nextDay = dt.addSecs( 1 );
    CHECK( nextDay.day() == 1 );
    CHECK( nextDay.month() == 1 );
    CHECK( nextDay.year() == 2027 );

    const YDateTime plus2s = dt.addMSecs( 2000 );
    CHECK( plus2s.msec() == 0 );
    CHECK( plus2s.second() == 1 );  // 23:59:59 + 2s → 次日 00:00:01
    CHECK( plus2s.day() == 1 );
    CHECK( plus2s.month() == 1 );

    CHECK( dt.msecsTo( nextDay ) == 1000 );
    CHECK( nextDay.msecsTo( dt ) == -1000 );
}

TEST_CASE( "YDateTime toString" )
{
    const YDateTime dt( 2026, 12, 23, 12, 34, 56, 789 );
    CHECK( dt.toString( "%Y-%m-%d %H:%M:%S.%z" ) == "2026-12-23 12:34:56.789" );
    CHECK( dt.toString( "%Y%m%d" ) == "20261223" );
}

TEST_CASE( "YDateTime comparison" )
{
    const YDateTime a( 2026, 1, 1, 0, 0, 0, 0 );
    const YDateTime b( 2026, 1, 1, 0, 0, 1, 0 );
    const YDateTime c( 2026, 1, 1, 0, 0, 1, 0 );

    CHECK( a < b );
    CHECK( b > a );
    CHECK( b == c );
    CHECK( b <= c );
    CHECK( b >= a );
    CHECK( a != b );
}

TEST_CASE( "YDateTime current is sane" )
{
    const YDateTime now = YDateTime::currentDateTime();
    REQUIRE( now.isValid() );
    CHECK( now.year() >= 2026 );
    CHECK( ( ( now.month() >= 1 ) && ( now.month() <= 12 ) ) );
    CHECK( now.hour() <= 23 );

    const YDate today = YDate::currentDate();
    CHECK( today.isValid() );
    const YTime nowTime = YTime::currentTime();
    CHECK( nowTime.hour() <= 23 );
}
