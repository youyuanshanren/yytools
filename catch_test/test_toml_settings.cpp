/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YTomlSettings 单测：读写、类型、语法错误带行号、save/load 往返
 * @file    test_toml_settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstdio>
#include <string>

#include "yy/YFs.h"
#include "yy/YTomlSettings.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "toml settings basic test" )
{
    YTomlSettings s;

    // 类型化写入
    s.setString( "network.addr", "0.0.0.0" );
    s.setInt( "network.port", 8080 );
    s.setBool( "network.tls", true );
    s.setDouble( "ratio", 0.75 );
    s.setString( "top_level", "root value" );

    CHECK( s.getString( "network.addr" ) == "0.0.0.0" );
    CHECK( s.getInt( "network.port" ) == 8080 );
    CHECK( s.getBool( "network.tls" ) == true );
    CHECK( s.getDouble( "ratio" ) == 0.75 );
    CHECK( s.getString( "top_level" ) == "root value" );

    // 默认值
    CHECK( s.getInt( "nope", -1 ) == -1 );
    CHECK( s.getString( "nope", "x" ) == "x" );
    CHECK_FALSE( s.getBool( "nope", false ) );

    // contains / remove
    CHECK( s.contains( "network.port" ) );
    REQUIRE( s.remove_key( "network.port" ) );
    CHECK_FALSE( s.contains( "network.port" ) );
    // 删空节后再取该节其他键
    CHECK( s.getString( "network.addr" ) == "0.0.0.0" );
    REQUIRE( s.remove_key( "network.addr" ) );
    REQUIRE( s.remove_key( "network.tls" ) );
    // network 节已空被自动移除
    CHECK_FALSE( s.contains( "network.addr" ) );

    // 非法键（"section." 结尾）被忽略
    s.setInt( "bad.", 1 );
    CHECK_FALSE( s.contains( "bad." ) );
}

TEST_CASE( "toml settings parse test" )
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

    // 用 RAII 临时目录隔离
    yy::YTempDir dir( "", "yy_toml_test_" );
    REQUIRE_FALSE( dir.path().empty() );
    const std::string path = dir.path() + "/test.toml";
    {
        FILE* f = std::fopen( path.c_str(), "w" );
        REQUIRE( f != nullptr );
        std::fwrite( text.data(), 1, text.size(), f );
        std::fclose( f );
    }

    YTomlSettings s( path );
    CHECK( s.path() == path );
    CHECK( s.getInt( "top" ) == 123 );
    CHECK( s.getString( "network.addr" ) == "127.0.0.1" );
    CHECK( s.getInt( "network.port" ) == 9000 );
    CHECK_FALSE( s.getBool( "network.enabled" ) );
    CHECK( s.getDouble( "network.ratio" ) == 0.5 );

    // 语法错误：err 必须带行号
    const std::string bad_path = dir.path() + "/bad.toml";
    {
        FILE* f = std::fopen( bad_path.c_str(), "w" );
        REQUIRE( f != nullptr );
        // 第 2 行缺 '='
        std::fprintf( f, "a = 1\nbad line here\nc = 3\n" );
        std::fclose( f );
    }
    std::string err;
    YTomlSettings s2;
    REQUIRE_FALSE( s2.load( bad_path, &err ) );
    CHECK_FALSE( err.empty() );
    CHECK( err.find( "line" ) != std::string::npos );

    // 文件不存在
    YTomlSettings s3;
    REQUIRE_FALSE( s3.load( dir.path() + "/nope.toml", &err ) );
    CHECK_FALSE( err.empty() );
}

TEST_CASE( "toml settings save load roundtrip" )
{
    yy::YTempDir dir( "", "yy_toml_save_" );
    const std::string path = dir.path() + "/save.toml";
    {
        // 构造时即绑定 path（与 YIniSettings 语义一致）
        YTomlSettings s( path );
        s.setString( "user.name", "wang" );
        s.setInt( "user.age", 42 );
        s.setBool( "user.admin", true );
        s.setDouble( "user.score", 99.5 );
        std::string err;
        REQUIRE( s.save( &err ) );
    }
    YTomlSettings s;
    std::string err;
    REQUIRE( s.load( path, &err ) );
    CHECK( s.getString( "user.name" ) == "wang" );
    CHECK( s.getInt( "user.age" ) == 42 );
    CHECK( s.getBool( "user.admin" ) == true );
    CHECK( s.getDouble( "user.score" ) == 99.5 );
}
