/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   紧凑序列化与原文一致
 * @file    test_json.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>
#include <vector>

#include "yy/json.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

TEST_CASE( "json parse and dump roundtrip" )
{
    std::string err;
    yy::json j;
    CHECK( yy::jsonParse( R"({"a":1,"b":"x","c":[1,2,3]})", j, &err ) );
    CHECK( err.empty() );
    CHECK( j.is_object() );

    // 紧凑序列化与原文一致
    std::string compact = yy::jsonDump( j, false, &err );
    CHECK( compact == R"({"a":1,"b":"x","c":[1,2,3]})" );
    CHECK( err.empty() );

    // pretty 输出带换行缩进
    std::string pretty = yy::jsonDump( j, true, &err );
    CHECK( pretty.find( '\n' ) != std::string::npos );
    CHECK( err.empty() );

    // 解析 -> 序列化 -> 再解析 往返一致
    yy::json j2;
    CHECK( yy::jsonParse( compact, j2, &err ) );
    CHECK( yy::jsonDump( j2 ) == compact );

    // 不带 err 参数同样不抛
    CHECK( !yy::jsonDump( j ).empty() );
}

TEST_CASE( "json dot path get" )
{
    std::string err;
    yy::json j;
    REQUIRE( yy::jsonParse(
        R"({"device":{"name":"meter-001","nested":{"deep":42}},"flags":[true,false],"nums":[1,2]})",
        j,
        &err ) );

    std::string name;
    CHECK( yy::jsonGet( j, "device.name", name ) );
    CHECK( name == "meter-001" );

    int deep = 0;
    CHECK( yy::jsonGet( j, "device.nested.deep", deep ) );
    CHECK( deep == 42 );

    // 数组整体取出
    std::vector<int> nums;
    CHECK( yy::jsonGet( j, "nums", nums ) );
    CHECK( nums.size() == 2 );
    CHECK( nums[ 0 ] == 1 );
    CHECK( nums[ 1 ] == 2 );

    // 路径不存在：返回 false 且不修改 out
    int v = 7;
    CHECK_FALSE( yy::jsonGet( j, "device.not_exist", v ) );
    CHECK( v == 7 );

    // 中间层不是对象
    CHECK_FALSE( yy::jsonGet( j, "device.name.x", v ) );
    CHECK( v == 7 );

    // 非法路径（空段/空串）
    CHECK_FALSE( yy::jsonGet( j, "device..name", v ) );
    CHECK_FALSE( yy::jsonGet( j, ".device", v ) );
    CHECK_FALSE( yy::jsonGet( j, "device.", v ) );
    CHECK_FALSE( yy::jsonGet( j, "", v ) );

    // 类型不符：返回 false 且不修改 out
    std::string str;
    CHECK_FALSE( yy::jsonGet( j, "device.nested.deep", str ) );
    CHECK( str.empty() );
}

TEST_CASE( "json value fallback to default" )
{
    std::string err;
    yy::json j;
    REQUIRE( yy::jsonParse(
        R"({"num":100,"str":"hello","flag":true,"arr":[1,2]})", j, &err ) );

    CHECK( yy::jsonValue( j, "num", 0 ) == 100 );
    CHECK( yy::jsonValue( j, "flag", false ) == true );
    CHECK( yy::jsonValue( j, "str", std::string( "d" ) ) == "hello" );

    // 路径不存在 -> 默认值
    CHECK( yy::jsonValue( j, "missing", 999 ) == 999 );
    CHECK( yy::jsonValue( j, "missing.suffix", 3.5 ) == 3.5 );

    // 类型不符 -> 默认值
    CHECK( yy::jsonValue( j, "str", 123 ) == 123 );
    CHECK( yy::jsonValue( j, "num", std::string( "d" ) ) == "d" );
    CHECK( yy::jsonValue( j, "arr", 0 ) == 0 );

    // 默认值本身参与 T 推导（double）
    CHECK( yy::jsonValue( j, "num", 0.5 ) == 100.0 );
}

TEST_CASE( "invalid json returns false with err" )
{
    yy::json j;
    std::string err;

    CHECK_FALSE( yy::jsonParse( "{ not valid }", j, &err ) );
    CHECK_FALSE( err.empty() );

    err.clear();
    CHECK_FALSE( yy::jsonParse( "[1,2,]", j, &err ) );
    CHECK_FALSE( err.empty() );

    // 空串非法
    err.clear();
    CHECK_FALSE( yy::jsonParse( "", j, &err ) );
    CHECK_FALSE( err.empty() );

    // 不带 err 参数同样不抛
    CHECK_FALSE( yy::jsonParse( "###", j ) );

    // 失败时 out 保持原值不变
    yy::json keep = yy::json::object();
    keep[ "k" ]   = 1;
    CHECK_FALSE( yy::jsonParse( "bad", keep, &err ) );
    CHECK( keep
           == yy::json::object( {
               { "k", 1 }
    } ) );

    // 空对象/空数组合法
    yy::json empty;
    CHECK( yy::jsonParse( "{}", empty, &err ) );
    CHECK( empty.empty() );
    CHECK( yy::jsonParse( "[]", empty, &err ) );
}

TEST_CASE( "json dump error reported via err" )
{
    // 非法 UTF-8 内容 dump 抛 type_error，适配层转为空串 + err
    yy::json badStr = std::string( "\xff\xfe", 2 );
    std::string err;
    std::string out = yy::jsonDump( badStr, false, &err );
    CHECK( out.empty() );
    CHECK_FALSE( err.empty() );

    // 正常对象不受影响
    out = yy::jsonDump( yy::json::object( {
                            { "k", 1 }
    } ),
                        false,
                        &err );
    CHECK( out == R"({"k":1})" );
    CHECK( err.empty() );
}

TEST_CASE( "array and nested object traversal" )
{
    std::string err;
    yy::json j;
    REQUIRE( yy::jsonParse(
        R"({"sensors":[{"id":1,"type":"temperature"},{"id":2,"type":"pressure"}],"meta":{"version":"1.0"}})",
        j,
        &err ) );

    // 遍历数组：借助 jsonValue 逐元素取值
    int total = 0;
    std::vector<std::string> types;
    REQUIRE( j.contains( "sensors" ) );
    CHECK( j[ "sensors" ].is_array() );
    for ( const auto& item : j[ "sensors" ] )
    {
        CHECK( item.is_object() );
        total += yy::jsonValue( item, "id", 0 );
        types.push_back( yy::jsonValue( item, "type", std::string() ) );
    }
    CHECK( total == 3 );
    REQUIRE( types.size() == 2 );
    CHECK( types[ 0 ] == "temperature" );
    CHECK( types[ 1 ] == "pressure" );

    // 遍历嵌套对象
    int count = 0;
    for ( auto it = j[ "meta" ].begin(); it != j[ "meta" ].end(); ++it )
    {
        CHECK( it.key() == "version" );
        CHECK( it.value() == "1.0" );
        ++count;
    }
    CHECK( count == 1 );

    // 修改数组元素后重新序列化生效
    j[ "sensors" ][ 0 ][ "id" ] = 10;
    std::string out             = yy::jsonDump( j, false, &err );
    CHECK( err.empty() );
    CHECK( out.find( "\"id\":10" ) != std::string::npos );
}
