/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_log_pattern.cpp
 * @file    test_yy_log_pattern.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖（T-20 验收）：自定义 pattern 各占位符（时间字段 / 级别 / 线程 ID /
 * 文件名 / 行号 / 函数名 / 消息体）、%% 字面量、未知占位符原样输出、
 * %^...%$ 颜色区间、setPattern("") 恢复默认格式（默认输出与历史版本
 * 逐字节一致的形状校验）。
 *
 * 输出捕获方式：dup2 重定向 stdout 到临时文件（POSIX）。
 * Windows 无 dup2，本文件用例按平台跳过。
 * 本文件用 setSyncType 同步输出以便在捕获闭包内完成写入；
 * 同步类型为进程级设置，仅影响本测试二进制。
 ************************************************************************/

#define DEFINE_MOD_NAME "test_pattern"
#include "yy/YDebugLog.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

#include "catch.hpp"

using namespace yy;

#ifdef _WIN32
// MinGW 的 dup/dup2/fileno/close 带下划线前缀（io.h）
#include <io.h>
#else
#include <unistd.h>
#endif

namespace {

/************************************************************************
 * @brief   捕获 fn 期间的 stdout 输出（dup2 重定向）
 ************************************************************************/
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

/// 去掉 ANSI 颜色转义序列（默认格式头部带级别颜色）
std::string stripAnsi( const std::string& s )
{
    std::string out;
    for ( size_t i = 0; i < s.size(); )
    {
        if ( s[ i ] == '\033' && i + 1 < s.size() && s[ i + 1 ] == '[' )
        {
            i += 2;
            while ( i < s.size()
                    && !( s[ i ] >= '@' && s[ i ] <= '~' ) )
            {
                ++i;
            }
            if ( i < s.size() )
            {
                ++i;  // 吃掉终止字符
            }
            continue;
        }
        out.push_back( s[ i++ ] );
    }
    return out;
}

/// 默认格式的形状： " [时间][类别][模块][级别字符][tid][文件:行][函数]:消息"
bool looksLikeDefaultFormat( const std::string& lineRaw )
{
    const std::string line = stripAnsi( lineRaw );
    // 逐字段数括号：7 对，最后一对以 "]:" 结束
    int brackets = 0;
    for ( const char c : line )
    {
        if ( c == '[' )
        {
            ++brackets;
        }
    }
    if ( brackets != 7 )
    {
        return false;
    }
    // 首个字符是空格，头尾形如 " [...][...]:消息\n"
    return line.size() > 2 && line[ 0 ] == ' '
           && line.find( "]:" ) != std::string::npos;
}

}  // namespace

TEST_CASE( "log pattern placeholders" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    // 占位符覆盖：级别名 / 模块 / 文件:行 / 函数 / 消息体
    const std::string out = captureStdout(
        [ & ]
        {
            YMessageLoggerCtrl::setPattern( "%l|%n|%s:%#|%!|%v" );
            yyInfo( "pattern_message_marker" );
        } );

    YMessageLoggerCtrl::setPattern( "" );  // 恢复默认，避免影响其他用例

    CHECK( out.find( "Info" ) != std::string::npos );
    CHECK( out.find( "test_pattern" ) != std::string::npos );
    CHECK( out.find( "test_yy_log_pattern.cpp:" ) != std::string::npos );
    CHECK( out.find( "pattern_message_marker\n" ) != std::string::npos );
}

TEST_CASE( "log pattern time fields and thread id" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    const std::string out = captureStdout(
        [ & ]
        {
            YMessageLoggerCtrl::setPattern( "%Y-%m-%d %H:%M:%S.%e [%L][%t] %v" );
            yyInfo( "time_fields_marker" );
        } );

    YMessageLoggerCtrl::setPattern( "" );

    // 形如 "2026-12-21 10:00:00.123 [I][12345] time_fields_marker"
    CHECK( out.size() > 25 );
    // 年-月-日格式
    const size_t d1 = out.find( '-' );
    REQUIRE( d1 != std::string::npos );
    CHECK( d1 == 4 );
    // 毫秒字段三位数字
    const size_t dot = out.find( '.' );
    REQUIRE( dot != std::string::npos );
    for ( int i = 1; i <= 3; ++i )
    {
        CHECK( ( out[ dot + i ] >= '0' && out[ dot + i ] <= '9' ) );
    }
    // 短级别字符（Info -> 'I'）
    CHECK( out.find( "[I]" ) != std::string::npos );
    // 线程 ID 字段为纯数字
    const size_t tidStart = out.find( "][" ) + 2;
    CHECK( ( out[ tidStart ] >= '0' && out[ tidStart ] <= '9' ) );
}

TEST_CASE( "log pattern literal percent and unknown placeholder" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    // %% 字面量；%q 未知占位符按原样输出（只告警一次，此处不校验告警）
    const std::string out = captureStdout(
        [ & ]
        {
            YMessageLoggerCtrl::setPattern( "a%%b|%q|%v" );
            yyInfo( "literal_marker" );
        } );

    YMessageLoggerCtrl::setPattern( "" );

    CHECK( out.find( "a%b|%q|literal_marker" ) != std::string::npos );
}

TEST_CASE( "log pattern color range" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    // %^...%$ 只包裹级别名：控制台输出应含 ANSI 转义
    const std::string out = captureStdout(
        [ & ]
        {
            YMessageLoggerCtrl::setPattern( "%^%l%$|%v" );
            yyError( "color_marker" );
        } );

    YMessageLoggerCtrl::setPattern( "" );

    // Error 的颜色码（BOLDRED）出现且以 RESET 结束
    CHECK( out.find( "\033[" ) != std::string::npos );
    CHECK( out.find( "\033[1m\033[31m" ) != std::string::npos );
    CHECK( out.find( "\033[0m" ) != std::string::npos );
    CHECK( out.find( "color_marker" ) != std::string::npos );
}

TEST_CASE( "log pattern reset to default keeps legacy shape" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setOutType( Out_Console );

    // 先设自定义再恢复默认：输出应回到历史格式的形状（7 对方括号 + "]:"）
    const std::string out = captureStdout(
        [ & ]
        {
            YMessageLoggerCtrl::setPattern( "%v" );
            YMessageLoggerCtrl::setPattern( "" );
            yyInfo( "default_shape_marker" );
        } );

    // 默认路径消息体经 std::cout 单独输出；头（fwrite）+ 消息均被捕获
    bool headOk = false;
    bool msgOk  = false;
    size_t start = 0;
    while ( start <= out.size() )
    {
        const size_t nl = out.find( '\n', start );
        const std::string line =
            out.substr( start, ( nl == std::string::npos )
                                    ? std::string::npos
                                    : ( nl - start ) );
        if ( looksLikeDefaultFormat( line ) )
        {
            headOk = true;
        }
        if ( line.find( "default_shape_marker" ) != std::string::npos )
        {
            msgOk = true;
        }
        if ( nl == std::string::npos )
        {
            break;
        }
        start = nl + 1;
    }
    CHECK( headOk );
    CHECK( msgOk );
}
