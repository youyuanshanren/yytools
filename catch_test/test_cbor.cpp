/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::cborEncode / cborDecode 单测：往返、截断、非法输入
 * @file    test_cbor.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * 与 Python cbor2 的互通由外部脚本验证（见 docs/yytools已实现模块.md
 * 验证记录 2026-12-22 行），本用例只覆盖库内往返与错误路径。
 ************************************************************************/

#include <cmath>
#include <string>

#include "yy/YCbor.h"
#include "yy/YJson.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "cbor roundtrip test" )
{
    // 基础标量
    json j1 = { { "str", "hello 世界" },
                { "int", -42 },
                { "uint", 300 },
                { "flt", 3.14 },
                { "bool", true },
                { "nil", nullptr },
                { "arr", json::array( { 1, "two", false } ) } };

    std::string bytes;
    std::string err;
    REQUIRE( cborEncode( j1, bytes, &err ) );
    CHECK( err.empty() );
    CHECK( bytes.size() > 10 );

    json back;
    REQUIRE( cborDecode( bytes, back, &err ) );
    CHECK( back == j1 );

    // 边界空对象 / 空数组 / 空串
    for ( const auto& j : { json::object(), json::array(), json( "" ),
                            json( 0 ), json( -0.0 ), json( true ) } )
    {
        std::string b;
        REQUIRE( cborEncode( j, b ) );
        json r;
        REQUIRE( cborDecode( b, r ) );
        CHECK( r == j );
    }

    // double 精度往返
    const json j2 = { { "pi", 3.141592653589793 },
                      { "big", 1.0e100 },
                      { "tiny", 1.0e-100 } };
    std::string b2;
    REQUIRE( cborEncode( j2, b2 ) );
    json r2;
    REQUIRE( cborDecode( b2, r2 ) );
    CHECK( r2 == j2 );
}

TEST_CASE( "cbor error path test" )
{
    std::string err;
    json out;

    // 空串解码
    CHECK_FALSE( cborDecode( "", out, &err ) );
    CHECK_FALSE( err.empty() );

    // 截断：合法 CBOR 头声明 100 字节但只给 2 字节
    const std::string truncated = std::string( "\xa5\x68", 2 );  // map(5) + str(8)
    CHECK_FALSE( cborDecode( truncated, out, &err ) );
    CHECK_FALSE( err.empty() );

    // 非法首字节（未分配的 major 127 头）
    const std::string bogus = std::string( "\xff", 1 );
    CHECK_FALSE( cborDecode( bogus, out, &err ) );

    // 尾随多余字节：strict=true 应判失败
    std::string bytes;
    REQUIRE( cborEncode( json( 42 ), bytes ) );
    bytes.push_back( 'X' );  // 追加垃圾
    CHECK_FALSE( cborDecode( bytes, out, &err ) );

    // encode 失败路径理论上不可达（nlohmann 任意 json 都可编码），
    // 但 err 出参契约需保证成功时被清空
    std::string dirty = "stale";
    REQUIRE( cborEncode( json( 1 ), dirty, &err ) );
    CHECK( err.empty() );
    CHECK( dirty != "stale" );
}
