/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   日志重写回归：Qt 风格 << 流式输出、级别过滤参数不求值、
 *          超长消息不截断、流式与 pattern 组合
 * @file    test_yy_debug_stream.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * 通过 dup2 重定向 stdout 为临时文件捕获输出；同步模式保证捕获完整。
 ************************************************************************/

#define DEFINE_MOD_NAME "test_stream"
#include "yy/YDebugLog.h"
#include "yy/yypack_print.h"

#include <cstdio>
#include <functional>
#include <string>

#include "catch.hpp"

using namespace yy;

struct YLogDeviceConfig
{
    int id { 0 };
    std::string name;
};

YY_PACK_PRINT( YLogDeviceConfig, id, name );

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace {

struct StreamCustom
{
    int a { 0 };
    const char* name { "" };
};

std::ostream& operator<<( std::ostream& os, const StreamCustom& v )
{
    os << "custom(" << v.a << "," << v.name << ")";
    return os;
}

std::string captureStdout( const std::function<void()>& fn )
{
    std::fflush( stdout );
#ifdef _WIN32
    const int savedFd = ::_dup( ::_fileno( stdout ) );
#else
    const int savedFd = ::dup( ::fileno( stdout ) );
#endif

    FILE* tmp = ::tmpfile();
    REQUIRE( tmp != nullptr );
#ifdef _WIN32
    ::_dup2( ::_fileno( tmp ), ::_fileno( stdout ) );
#else
    ::dup2( ::fileno( tmp ), ::fileno( stdout ) );
#endif

    fn();

    std::fflush( stdout );
    std::cout.flush();

#ifdef _WIN32
    ::_dup2( savedFd, ::_fileno( stdout ) );
    ::_close( savedFd );
#else
    ::dup2( savedFd, ::fileno( stdout ) );
    ::close( savedFd );
#endif

    ::rewind( tmp );
    std::string out;
    char buf[ 1024 ];
    size_t n = 0;
    while ( ( n = ::fread( buf, 1, sizeof( buf ), tmp ) ) > 0 )
    {
        out.append( buf, n );
    }
    ::fclose( tmp );
    return out;
}

std::string stripAnsi( const std::string& s )
{
    std::string out;
    for ( size_t i = 0; i < s.size(); )
    {
        if ( s[ i ] == '\033' && i + 1 < s.size() && s[ i + 1 ] == '[' )
        {
            i += 2;
            while ( i < s.size() && !( s[ i ] >= '@' && s[ i ] <= '~' ) )
            {
                ++i;
            }
            if ( i < s.size() )
            {
                ++i;
            }
            continue;
        }
        out.push_back( s[ i++ ] );
    }
    return out;
}

}  // namespace

TEST_CASE( "stream basic values and custom type" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );
    YMessageLoggerCtrl::setPattern( "" );

    const std::string out = captureStdout(
        []()
        {
            yyInfo() << "stream_marker " << 42 << " " << -7 << " " << 3.5
                     << " " << std::string( "str" )
                     << " " << StreamCustom { 9, "ok" };
        } );

    CHECK( out.find( "stream_marker 42 -7 3.5 str custom(9,ok)\n" )
           != std::string::npos );
    // 位置信息仍在默认头部
    CHECK( out.find( "test_yy_debug_stream.cpp:" ) != std::string::npos );
}

TEST_CASE( "printf style filtered level does not evaluate arguments" )
{
    YMessageLoggerCtrl::setLevel( Level_Error );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );
    YMessageLoggerCtrl::setPattern( "" );

    int counter = 0;
    const std::string out = captureStdout(
        [ & ]()
        {
            yyInfo( "should_not_print %d", ++counter );
            yyWarning( "should_not_print %d", ++counter );
            yyError( "error_should_print %d", ++counter );
        } );

    CHECK( counter == 1 );
    CHECK( out.find( "should_not_print" ) == std::string::npos );
    CHECK( out.find( "error_should_print 1" ) != std::string::npos );

    YMessageLoggerCtrl::setLevel( Level_All );
}

TEST_CASE( "stream respects level filter and pattern" )
{
    YMessageLoggerCtrl::setLevel( Level_Error );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    const std::string out = captureStdout(
        []()
        {
            yyInfo() << "stream_filtered";
            yyError() << "stream_error";
        } );

    const std::string plain = stripAnsi( out );
    CHECK( plain.find( "stream_filtered" ) == std::string::npos );
    CHECK( plain.find( "stream_error" ) != std::string::npos );

    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setPattern( "%l|%n|%v" );
    const std::string patOut = captureStdout(
        []() { yyWarning() << "pattern_stream_marker"; } );
    YMessageLoggerCtrl::setPattern( "" );

    CHECK( patOut.find( "Warning|test_stream|pattern_stream_marker\n" )
           != std::string::npos );
}

TEST_CASE( "yypack print reflection works with YDebug stream" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );
    YMessageLoggerCtrl::setPattern( "%v" );

    const std::string out = captureStdout(
        []()
        {
            YLogDeviceConfig cfg { 7, "cam0" };
            yyInfo() << "cfg=" << cfg;
        } );

    YMessageLoggerCtrl::setPattern( "" );

    CHECK( out.find( "cfg=YLogDeviceConfig{id=7,name=\"cam0\"}\n" )
           != std::string::npos );
}

TEST_CASE( "long printf message is not truncated" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );
    YMessageLoggerCtrl::setPattern( "" );

    std::string big( 3000, 'x' );
    big += "_TAIL_MARKER";

    const std::string out = captureStdout(
        [ & ]() { yyInfo( "%s", big.c_str() ); } );

    CHECK( out.find( "xxxxxxxxxxxxxxxxxxxx" ) != std::string::npos );
    CHECK( out.find( "_TAIL_MARKER\n" ) != std::string::npos );
}
