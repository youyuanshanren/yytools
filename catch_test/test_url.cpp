/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   URL 单测：解析各分量、重组往返一致性、百分号编解码、query 解析
 * @file    test_url.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <map>
#include <string>

#include "yy/url.h"

#include "catch.hpp"

TEST_CASE( "parse full http url" )
{
    yy::Url u =
        yy::parseUrl( "http://user:pass@example.com:8080/path/to/file?a=1&b=2#frag" );
    REQUIRE( u.valid );
    CHECK( u.scheme == "http" );
    CHECK( u.user == "user" );
    CHECK( u.password == "pass" );
    CHECK( u.host == "example.com" );
    CHECK( u.port == 8080 );
    CHECK( u.path == "/path/to/file" );
    CHECK( u.query == "a=1&b=2" );
    CHECK( u.fragment == "frag" );
}

TEST_CASE( "parse scheme lowercased" )
{
    yy::Url u = yy::parseUrl( "MQTT://broker.local:1883/topic" );
    CHECK( u.valid );
    CHECK( u.scheme == "mqtt" );
    CHECK( u.host == "broker.local" );
    CHECK( u.port == 1883 );
    CHECK( u.path == "/topic" );
}

TEST_CASE( "parse no port and no path" )
{
    yy::Url u = yy::parseUrl( "https://example.com" );
    CHECK( u.valid );
    CHECK( u.scheme == "https" );
    CHECK( u.host == "example.com" );
    CHECK( u.port == 0 );
    CHECK( u.path.empty() );
    CHECK( u.query.empty() );
}

TEST_CASE( "parse ipv6 host with brackets" )
{
    yy::Url u = yy::parseUrl( "ftp://[::1]:21/data" );
    CHECK( u.valid );
    CHECK( u.scheme == "ftp" );
    CHECK( u.host == "::1" );
    CHECK( u.port == 21 );
    CHECK( u.path == "/data" );

    // 重组时 IPv6 重新加方括号
    CHECK( yy::urlToString( u ) == "ftp://[::1]:21/data" );
}

TEST_CASE( "parse percent-encoded user and path" )
{
    yy::Url u = yy::parseUrl( "http://us%40er:p%40ss@host/a%20b/c?x=%E4%B8%AD" );
    CHECK( u.valid );
    CHECK( u.user == "us@er" );
    CHECK( u.password == "p@ss" );
    CHECK( u.path == "/a b/c" );  // path 中 '+' 不解码，%20 解码为空格
    CHECK( u.query == "x=%E4%B8%AD" );  // query 保留原始串
}

TEST_CASE( "parse relative path only" )
{
    yy::Url u = yy::parseUrl( "/relative/path/file.txt" );
    CHECK( u.valid );
    CHECK( u.scheme.empty() );
    CHECK( u.host.empty() );
    CHECK( u.path == "/relative/path/file.txt" );
}

TEST_CASE( "parse empty and invalid" )
{
    CHECK_FALSE( yy::parseUrl( "" ).valid );
    // 无 scheme / 无 host / 无 path → 空
    yy::Url u = yy::parseUrl( "://nonsense" );
    CHECK( u.scheme.empty() );
}

TEST_CASE( "url round trip" )
{
    const char* urls[] = {
        "http://example.com",
        "https://user@host:443/a/b?x=1",
        "mqtt://broker:1883/",
        "ftp://[2001:db8::1]:21/path",
        "http://host/a%20b?c=d%20e#f%20g",
    };
    for ( const char* raw : urls )
    {
        INFO( raw );
        yy::Url u = yy::parseUrl( raw );
        REQUIRE( u.valid );
        CHECK( yy::urlToString( u ) == raw );
    }
}

TEST_CASE( "url encode decode" )
{
    // 默认保留 '/'
    CHECK( yy::urlEncode( "a b/c?d=e" ) == "a%20b/c%3Fd%3De" );
    // encodeSlash=true 连 '/' 也编码
    CHECK( yy::urlEncode( "a/b", true ) == "a%2Fb" );
    // unreserved 不编码
    CHECK( yy::urlEncode( "A-Za-z0-9-_.~" ) == "A-Za-z0-9-_.~" );

    // 解码：plusToSpace 默认 true
    CHECK( yy::urlDecode( "a+b%20c" ) == "a b c" );
    // path 语义：'+' 保留
    CHECK( yy::urlDecode( "a+b", false ) == "a+b" );
    // 非法 %XX 保留字面 '%'
    CHECK( yy::urlDecode( "%ZZ" ) == "%ZZ" );
    // 往返
    std::string s = "hello 世界!@#$%^&*()";
    CHECK( yy::urlDecode( yy::urlEncode( s, true ) ) == s );
}

TEST_CASE( "build and parse query" )
{
    std::map<std::string, std::string> params;
    params[ "a" ]       = "1";
    params[ "b" ]       = "hello world";
    params[ "c" ]       = "a&b=c";
    std::string q       = yy::buildQuery( params );
    // map 有序：a, b, c
    CHECK( q == "a=1&b=hello%20world&c=a%26b%3Dc" );

    auto parsed = yy::parseQuery( q );
    CHECK( parsed.size() == 3 );
    CHECK( parsed[ "a" ] == "1" );
    CHECK( parsed[ "b" ] == "hello world" );
    CHECK( parsed[ "c" ] == "a&b=c" );

    // 带前导 '?'、缺省值、'+' 解码
    auto p2 = yy::parseQuery( "?x=&y=100&z=a+b" );
    CHECK( p2[ "x" ].empty() );
    CHECK( p2[ "y" ] == "100" );
    CHECK( p2[ "z" ] == "a b" );
}
