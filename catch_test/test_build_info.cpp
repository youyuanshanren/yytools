/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   test_build_info：yytools 库版本与构建信息单元测试
 * @file    test_build_info.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-30
 * **********************************************************************
 * @remarks
 *   覆盖：语义版本分段、git 短码格式、__DATE__/__TIME__ 时间戳、
 *   单行版本标记、versionBanner 一致性，以及 logVersion 可正常调用。
 *   通用 YVersion 数值版本类的用例见 test_yy_version.cpp。
 ************************************************************************/

#include <string>

#include "catch.hpp"

#include "yy/YVersion.h"

namespace {

bool allDigits( const std::string& s )
{
    if ( s.empty() )
    {
        return false;
    }
    for ( char c : s )
    {
        if ( c < '0' || c > '9' )
        {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE( "yytools 语义版本号与分段 API 一致", "[version]" )
{
    const std::string v = yy::version();
    REQUIRE( !v.empty() );

    const size_t dot1 = v.find( '.' );
    const size_t dot2 = ( dot1 == std::string::npos ) ? std::string::npos
                                                      : v.find( '.', dot1 + 1 );
    REQUIRE( dot1 != std::string::npos );
    REQUIRE( dot2 != std::string::npos );
    REQUIRE( v.find( '.', dot2 + 1 ) == std::string::npos );

    const std::string major = v.substr( 0, dot1 );
    const std::string minor = v.substr( dot1 + 1, dot2 - dot1 - 1 );
    const std::string patch = v.substr( dot2 + 1 );
    REQUIRE( allDigits( major ) );
    REQUIRE( allDigits( minor ) );
    REQUIRE( allDigits( patch ) );

    REQUIRE( yy::versionMajor() == std::stoi( major ) );
    REQUIRE( yy::versionMinor() == std::stoi( minor ) );
    REQUIRE( yy::versionPatch() == std::stoi( patch ) );
}

TEST_CASE( "yytools git 提交短码格式合法", "[version]" )
{
    const std::string g = yy::gitCommit();
    REQUIRE( !g.empty() );

    if ( g == "unknown" )
    {
        SUCCEED( "非 git 构建环境，gitCommit 退化 unknown" );
        return;
    }

    std::string hash    = g;
    const size_t suffix = hash.find( "-dirty" );
    if ( suffix != std::string::npos )
    {
        REQUIRE( suffix == hash.size() - 6 );
        hash = hash.substr( 0, suffix );
    }

    REQUIRE( hash.size() >= 4 );
    REQUIRE( hash.size() <= 40 );
    for ( char c : hash )
    {
        const bool hex = ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' );
        REQUIRE( hex );
    }
}

TEST_CASE( "yytools 编译时间戳符合 __DATE__ __TIME__ 布局", "[version]" )
{
    const std::string ts = yy::buildTimestamp();
    REQUIRE( ts.size() == 20 );
    REQUIRE( ts[ 3 ] == ' ' );
    REQUIRE( ts[ 6 ] == ' ' );
    REQUIRE( ts[ 11 ] == ' ' );
    REQUIRE( ts[ 14 ] == ':' );
    REQUIRE( ts[ 17 ] == ':' );
}

TEST_CASE( "yytools buildString 包含全部版本要素且 banner 一致", "[version]" )
{
    const std::string full = yy::buildString();
    REQUIRE( !full.empty() );
    REQUIRE( full.find( "[yytools]" ) != std::string::npos );
    REQUIRE( full.find( yy::version() ) != std::string::npos );
    REQUIRE( full.find( yy::gitCommit() ) != std::string::npos );
    REQUIRE( full.find( yy::buildTimestamp() ) != std::string::npos );
    REQUIRE( full.find( "build=" ) != std::string::npos );

    REQUIRE( yy::versionBanner() == full );
}

TEST_CASE( "yytools logVersion 可正常调用并链接", "[version]" )
{
    // 默认日志走控制台异步输出；此处仅验证符号链接与调用不崩溃，
    // 用户回调（setUserMessageHandler）路径由 YDebugLog 既有测试覆盖。
    REQUIRE_NOTHROW( yy::logVersion() );
}
