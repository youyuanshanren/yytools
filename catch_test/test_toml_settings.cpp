/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YToml.h 单测：直接使用 toml++ 解析、取值、错误行号、序列化往返
 * @file    test_toml_settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "yy/YFs.h"
#include "yy/YToml.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "toml parse and access" )
{
    const std::string text = R"toml(
# 注释
top = 123

[network]
addr = "127.0.0.1"
port = 9000
enabled = false
ratio = 0.5
)toml";

    toml::parse_result result = toml::parse( text );
    REQUIRE_FALSE( result.failed() );
    TomlTable tbl = std::move( result ).table();

    CHECK( tbl[ "top" ].value<int64_t>() == 123 );
    CHECK( tbl[ "network" ][ "addr" ].value<std::string>() == "127.0.0.1" );
    CHECK( tbl[ "network" ][ "port" ].value<int64_t>() == 9000 );
    CHECK_FALSE( tbl[ "network" ][ "enabled" ].value_or<bool>( true ) );
    CHECK( tbl[ "network" ][ "ratio" ].value<double>() == 0.5 );

    tbl[ "network" ].as_table()->erase( "port" );
    CHECK_FALSE( tbl[ "network" ][ "port" ].node() );
}

TEST_CASE( "toml parse error carries line" )
{
    toml::parse_result result = toml::parse( "a = 1\nbad line here\nc = 3\n" );
    REQUIRE( result.failed() );
    CHECK( result.error().source().begin.line == 2 );
    CHECK_FALSE( result.error().description().empty() );
}

TEST_CASE( "toml save load roundtrip" )
{
    yy::YTempDir dir( "", "yy_toml_save_" );
    const std::string path = dir.path() + "/save.toml";

    TomlTable tbl;
    TomlTable user;
    user.insert_or_assign( "name", "wang" );
    user.insert_or_assign( "age", int64_t( 42 ) );
    user.insert_or_assign( "admin", true );
    user.insert_or_assign( "score", 99.5 );
    tbl.insert_or_assign( "user", std::move( user ) );

    std::ostringstream oss;
    oss << tbl;
    {
        std::ofstream out( path );
        REQUIRE( out.good() );
        out << oss.str();
    }

    std::ifstream in( path );
    REQUIRE( in.good() );
    std::ostringstream loaded;
    loaded << in.rdbuf();
    toml::parse_result result = toml::parse( loaded.str() );
    REQUIRE_FALSE( result.failed() );
    TomlTable tbl2 = std::move( result ).table();

    CHECK( tbl2[ "user" ][ "name" ].value<std::string>() == "wang" );
    CHECK( tbl2[ "user" ][ "age" ].value<int64_t>() == 42 );
    CHECK( tbl2[ "user" ][ "admin" ].value<bool>() == true );
    CHECK( tbl2[ "user" ][ "score" ].value<double>() == 99.5 );
}
