/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_datatime.cpp
 * @file    test_datatime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：三种时间戳格式、自定义格式、毫秒计数、当天分钟数、
 *       文件 mtime 读取。setSystemTime 需要 root 且会改系统时钟，不测。
 ************************************************************************/

#include <chrono>
#include <regex>
#include <string>

#include "yy/datatime.h"
#include "yy/fs.h"

#include "catch.hpp"

TEST_CASE( "timestamp formats" )
{
    const std::regex dayTime(
        "^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2}$" );
    const std::regex dayTimeMs(
        "^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2}:\\d{3}$" );
    const std::regex dayTimeUs(
        "^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2}:\\d{6}$" );

    const std::string s1 = yy::getCurrentTimestamp( yy::E_DayTime );
    const std::string s2 = yy::getCurrentTimestamp( yy::E_DayTimeMs );
    const std::string s3 = yy::getCurrentTimestamp( yy::E_DayTimeUs );
    CHECK( std::regex_match( s1, dayTime ) );
    CHECK( std::regex_match( s2, dayTimeMs ) );
    CHECK( std::regex_match( s3, dayTimeUs ) );

    // 自定义格式
    const std::string date = yy::getCurrentTimestamp( "%Y-%m-%d" );
    CHECK( std::regex_match( date, std::regex( "^\\d{4}-\\d{2}-\\d{2}$" ) ) );

    // 指定时间点（纪元）也只校验结构，避免依赖本地时区
    yy::TimePoint epoch = std::chrono::system_clock::from_time_t( 0 );
    const std::string fixed = yy::getTimestamp( epoch, yy::E_DayTime );
    CHECK( std::regex_match( fixed, dayTime ) );
}

TEST_CASE( "milliseconds and minute count" )
{
    // getMilliSecondsCount 用 steady_clock：是单调毫秒计数，不是 Unix 纪元
    const int64_t ms1 = yy::getMilliSecondsCount();
    const int64_t ms2 = yy::getMilliSecondsCount();
    CHECK( ms1 > 0 );
    CHECK( ms2 >= ms1 );

    const int minutes = yy::getCurrentTimeMinuteCount();
    CHECK( minutes >= 0 );
    CHECK( minutes < 24 * 60 );
}

TEST_CASE( "file mtime seconds" )
{
    yy::fs::TempDir dir( "", "yy_datatime_" );
    REQUIRE( dir.ok() );
    const std::string path = dir.path() + "/mtime.txt";

    yy::fs::file f;
    REQUIRE( f.open( path, 'w' ) );
    const std::string text = "hello";
    REQUIRE( f.write( text.data(), text.size() ) == text.size() );
    f.close();

    const int64_t seconds = yy::getWriteReadTimeSecondCount( path.c_str() );
    CHECK( seconds > 0 );

    const yy::fs::StatInfo info = yy::fs::getInfo( path );
    REQUIRE( info.exist );
    CHECK( seconds == info.mtime_sec );

    CHECK( yy::getWriteReadTimeSecondCount(
               ( dir.path() + "/missing.txt" ).c_str() )
           == 0 );
}
