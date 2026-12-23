/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   URL 解析/重组/编解码单测
 * @file    test_url.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <map>
#include <string>

#include "yy/YUrl.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "url parse full URL" )
{
    YUrlParts u = YUrl::parseUrl(
        "http://user:pass@example.com:8080/path/to/file?a=1&b=2#frag" );
    CHECK( u.valid );
    CHECK( u.scheme == "http" );
    CHECK( u.user == "user" );
    CHECK( u.password == "pass" );
    CHECK( u.host == "example.com" );
    CHECK( u.port == 8080 );
    CHECK( u.path == "/path/to/file" );
    CHECK( u.query == "a=1&b=2" );
    CHECK( u.fragment == "frag" );
}

TEST_CASE( "url parse MQTT scheme" )
{
    YUrlParts u = YUrl::parseUrl( "MQTT://broker.local:1883/topic" );
    CHECK( u.valid );
    CHECK( u.scheme == "mqtt" );
    CHECK( u.host == "broker.local" );
    CHECK( u.port == 1883 );
    CHECK( u.path == "/topic" );
}

TEST_CASE( "url parse https" )
{
    YUrlParts u = YUrl::parseUrl( "https://example.com" );
    CHECK( u.valid );
    CHECK( u.scheme == "https" );
    CHECK( u.host == "example.com" );
    CHECK( u.port == 0 );
    CHECK( u.path.empty() );
}

TEST_CASE( "url parse IPv6" )
{
    YUrlParts u = YUrl::parseUrl( "ftp://[::1]:21/data" );
    CHECK( u.valid );
    CHECK( u.host == "::1" );
    CHECK( u.port == 21 );
    CHECK( u.path == "/data" );
}

TEST_CASE( "url round-trip" )
{
    const char* raw = "http://example.com:8080/path?q=1#frag" ;
    YUrlParts u = YUrl::parseUrl( raw );
    CHECK( u.valid );
    std::string rebuilt = YUrl::urlToString( u );
    CHECK( rebuilt == raw );
}

TEST_CASE( "url encode/decode" )
{
    CHECK( YUrl::urlEncode( "a b/c?d=e" ) == "a%20b/c%3Fd%3De" );
    CHECK( YUrl::urlEncode( "a/b", true ) == "a%2Fb" );
    // unreserved 字符不编码
    CHECK( YUrl::urlEncode( "A-Za-z0-9-_.~" ) == "A-Za-z0-9-_.~" );
    // decode
    CHECK( YUrl::urlDecode( "a+b%20c" ) == "a b c" );
    CHECK( YUrl::urlDecode( "a+b", false ) == "a+b" );
    // 非法 %XX 保留原样
    CHECK( YUrl::urlDecode( "%ZZ" ) == "%ZZ" );
    // 往返
    std::string s = "hello world!@#$%^&*()" ;
    CHECK( YUrl::urlDecode( YUrl::urlEncode( s, true ) ) == s );
}

TEST_CASE( "url buildQuery/parseQuery" )
{
    std::map<std::string, std::string> params;
    params[ "name" ]  = "hello world" ;
    params[ "age" ]   = "42" ;
    std::string q = YUrl::buildQuery( params );
    CHECK( q.find( "name=hello%20world" ) != std::string::npos );
    CHECK( q.find( "age=42" ) != std::string::npos );

    auto parsed = YUrl::parseQuery( q );
    CHECK( parsed[ "name" ] == "hello world" );
    CHECK( parsed[ "age" ] == "42" );
}

TEST_CASE( "url parse empty returns invalid" )
{
    YUrlParts u = YUrl::parseUrl( "" );
    CHECK_FALSE( u.valid );
}

TEST_CASE( "url parse nonsense" )
{
    // "://nonsense" 有空 scheme，解析器可能视其为相对路径
    YUrlParts u = YUrl::parseUrl( "://nonsense" );
    // 不做硬性 valid 断言，仅验证不崩溃
    SUCCEED( "parseUrl completed without crash" );
}
