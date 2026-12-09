/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   调用栈单测：非空输出、帧号格式、skip 参数生效
 * @file    test_backtrace.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>

#include "yy/backtrace.h"

#include "catch.hpp"

static std::string callFromInnerFunction()
{
    // 此处栈至少包含：本函数 -> TEST_CASE 调用者 -> catch 框架 -> main
    return yy::backtraceString( 0, 64 );
}

TEST_CASE( "backtrace produces frames" )
{
    std::string trace = callFromInnerFunction();
    INFO( trace );
    CHECK_FALSE( trace.empty() );
    // 每帧以 "#数字" 开头
    CHECK( trace.find( "#00" ) != std::string::npos );
    // 至少有 2 帧（本函数 + 调用者）
    size_t frame_count = 0;
    size_t pos         = 0;
    while ( ( pos = trace.find( "#", pos ) ) != std::string::npos )
    {
        ++frame_count;
        ++pos;
    }
    CHECK( frame_count >= 2 );
}

TEST_CASE( "backtrace skip removes top frames" )
{
    std::string full  = yy::backtraceString( 0, 64 );
    std::string skip2 = yy::backtraceString( 2, 64 );
    INFO( "full:\n" << full << "\nskip2:\n" << skip2 );
    // skip 后帧数应减少（去掉了 backtraceString 自身及调用点附近帧）
    auto countHash = []( const std::string& s )
    {
        size_t n = 0, p = 0;
        while ( ( p = s.find( "#", p ) ) != std::string::npos )
        {
            ++n;
            ++p;
        }
        return n;
    };
    CHECK( countHash( skip2 ) <= countHash( full ) );
    // skip 后第一帧编号为 #02（起始编号随 skip 递增）
    CHECK( skip2.find( "#02" ) != std::string::npos );
}

TEST_CASE( "backtrace maxDepth clamp" )
{
    CHECK( yy::backtraceString( 0, 0 ).empty() );
    CHECK( yy::backtraceString( 0, -1 ).empty() );
    // maxDepth=1 只返回一帧
    std::string one = yy::backtraceString( 0, 1 );
    size_t cnt = 0, p = 0;
    while ( ( p = one.find( "#", p ) ) != std::string::npos )
    {
        ++cnt;
        ++p;
    }
    CHECK( cnt == 1 );
}

TEST_CASE( "printBacktrace does not crash" )
{
    // 仅验证不崩溃；输出到 /dev/null 避免污染测试日志
    FILE* f = std::fopen( "/dev/null", "w" );
    REQUIRE( f != nullptr );
    yy::printBacktrace( f, 0, 8 );
    std::fclose( f );
    // nullptr 回退到 stderr 也不应崩溃
    yy::printBacktrace( nullptr, 0, 1 );
    CHECK( true );
}
