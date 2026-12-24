/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack 公共成员注册表（YY_PACK_MEMBERS）与各族 _X 派生宏测试
 * @file    test_yypack_members.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * 覆盖：
 * - YY_PACK_MEMBERS 一次登记，TEXT / PRINT / JSON / TOML / STRUCT_STR /
 *   BUFFER / STREAM 各 _X 派生宏复用成员列表；
 * - JSON_X 与全 O 组 YY_PACK_JSON 输出等价，且可同时驱动 XML；
 * - 完整宏与派生宏混用（同类型不同族）互不冲突；
 * - 嵌套结构体派生递归正常。
 ************************************************************************/
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "yy/yypack_buffer.h"
#include "yy/yypack_json.h"
#include "yy/yypack_print.h"
#include "yy/yypack_stream.h"
#include "yy/yypack_struct_str.h"
#include "yy/yypack_text.h"
#include "yy/yypack_toml.h"
#include "yy/yypack_xml.h"

#include "catch.hpp"

// 注意：各族宏须在全局命名空间调用（模板显式特化要求），
// 故此处不使用匿名 namespace。

struct MemberPoint
{
    int x;
    int y;
};
YY_PACK_MEMBERS( MemberPoint, x, y );
YY_PACK_TEXT_X( MemberPoint );
YY_PACK_PRINT_X( MemberPoint );
YY_PACK_JSON_X( MemberPoint );
YY_PACK_TOML_X( MemberPoint );
YY_PACK_STRUCT_STR_X( MemberPoint );
YY_PACK_BUFFER_X( MemberPoint );
YY_PACK_STREAM_X( MemberPoint );

struct MemberCfg
{
    int         id;
    std::string name;
    MemberPoint origin;
};
YY_PACK_MEMBERS( MemberCfg, id, name, origin );
YY_PACK_TEXT_X( MemberCfg );
YY_PACK_PRINT_X( MemberCfg );
YY_PACK_JSON_X( MemberCfg );
YY_PACK_STRUCT_STR_X( MemberCfg );
YY_PACK_BUFFER_X( MemberCfg );
YY_PACK_STREAM_X( MemberCfg );

// 对照：全 O 组手工声明，验证 JSON_X 与等价完整宏输出一致
struct HandCfg
{
    int         id;
    std::string name;
    MemberPoint origin;
};
YY_PACK_JSON( HandCfg, O( id, name, origin ) );

// 完整宏与派生宏混用：TEXT 用完整宏，PRINT / JSON 走派生产物
struct MixedCfg
{
    int         id;
    std::string name;
};
YY_PACK_MEMBERS( MixedCfg, id, name );
YY_PACK_TEXT( MixedCfg, id, name );
YY_PACK_PRINT_X( MixedCfg );
YY_PACK_JSON_X( MixedCfg );

// 容器成员：JSON / BUFFER / STREAM 派生（STRUCT_STR 不支持容器）
struct ContainerCfg
{
    int              id;
    std::vector<int> channels;
};
YY_PACK_MEMBERS( ContainerCfg, id, channels );
YY_PACK_JSON_X( ContainerCfg );
YY_PACK_BUFFER_X( ContainerCfg );
YY_PACK_STREAM_X( ContainerCfg );

TEST_CASE( "YY_PACK_MEMBERS 派生 TEXT / PRINT", "[yypack][member]" )
{
    MemberCfg cfg { 7, "cam0", { 4, 5 } };

    const std::string txt = yy::text::toString( cfg, "cfg" );
    REQUIRE( txt.find( "MemberCfg cfg = {" ) != std::string::npos );
    REQUIRE( txt.find( ".id = 7," ) != std::string::npos );
    REQUIRE( txt.find( ".origin = {" ) != std::string::npos );
    REQUIRE( txt.find( ".x = 4," ) != std::string::npos );

    std::ostringstream os;
    os << cfg;
    REQUIRE( os.str().find( "MemberCfg{" ) == 0 );
    REQUIRE( os.str().find( "id=7" ) != std::string::npos );
    REQUIRE( os.str().find( "origin={x=4,y=5}" ) != std::string::npos );
}

TEST_CASE( "YY_PACK_JSON_X 与全 O 组 YY_PACK_JSON 等价", "[yypack][member]" )
{
    MemberCfg cfg { 7, "cam0", { 4, 5 } };
    HandCfg   hand { 7, "cam0", { 4, 5 } };

    const std::string derived = yypack::json_pack::encode( cfg );
    const std::string manual  = yypack::json_pack::encode( hand );
    REQUIRE( !derived.empty() );
    REQUIRE( derived == manual );

    MemberCfg   back {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( derived, back, &err ) );
    REQUIRE( back.id == 7 );
    REQUIRE( back.name == "cam0" );
    REQUIRE( back.origin.x == 4 );
    REQUIRE( back.origin.y == 5 );
}

TEST_CASE( "YY_PACK_JSON_X 同时驱动 XML", "[yypack][member]" )
{
    MemberPoint in { 3, 4 };
    std::string text = yypack::xml_pack::encode( in, "MemberPoint" );
    REQUIRE( !text.empty() );

    MemberPoint out {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    REQUIRE( out.x == 3 );
    REQUIRE( out.y == 4 );
}

TEST_CASE( "YY_PACK_TOML_X 派生往返", "[yypack][member]" )
{
    MemberPoint in { 3, 4 };
    std::string text = yypack::toml_pack::encode( in );
    REQUIRE( !text.empty() );

    MemberPoint out {};
    std::string err;
    REQUIRE( yypack::toml_pack::decode( text, out, &err ) );
    REQUIRE( out.x == 3 );
    REQUIRE( out.y == 4 );
}

TEST_CASE( "YY_PACK_STRUCT_STR_X 派生嵌套渲染", "[yypack][member]" )
{
    MemberCfg cfg { 7, "cam0", { 4, 5 } };
    const std::string txt = yy::structToStr( cfg, "cfg" );
    REQUIRE( txt.find( "MemberCfg cfg = {" ) != std::string::npos );
    REQUIRE( txt.find( ".id = 7," ) != std::string::npos );
    REQUIRE( txt.find( ".origin = {" ) != std::string::npos );
}

TEST_CASE( "YY_PACK_BUFFER_X / YY_PACK_STREAM_X 派生往返", "[yypack][member]" )
{
    MemberCfg cfg { 7, "cam0", { 4, 5 } };

    uint8_t mem[ 256 ];
    size_t  used = 0;
    REQUIRE( yy::buffer::write( cfg, mem, sizeof( mem ), &used ) );

    MemberCfg   back {};
    size_t      consumed = 0;
    REQUIRE( yy::buffer::read( back, mem, used, &consumed ) );
    REQUIRE( consumed == used );
    REQUIRE( back.id == 7 );
    REQUIRE( back.name == "cam0" );
    REQUIRE( back.origin.x == 4 );
    REQUIRE( back.origin.y == 5 );

    yy::DataStream ds;
    ds << cfg;

    yy::DataStream in( ds.dataPtr(), ds.size() );
    MemberCfg     sback {};
    in >> sback;
    REQUIRE( sback.id == 7 );
    REQUIRE( sback.name == "cam0" );
    REQUIRE( sback.origin.y == 5 );
}

TEST_CASE( "YY_PACK_MEMBERS 容器成员派生 JSON 往返", "[yypack][member]" )
{
    ContainerCfg cfg { 9, { 1, 2, 3 } };
    const std::string text = yypack::json_pack::encode( cfg );
    REQUIRE( text.find( "\"channels\":[1,2,3]" ) != std::string::npos );

    ContainerCfg back {};
    std::string  err;
    REQUIRE( yypack::json_pack::decode( text, back, &err ) );
    REQUIRE( back.id == 9 );
    REQUIRE( back.channels == std::vector<int> { 1, 2, 3 } );
}

TEST_CASE( "完整宏与派生宏同类型混用无冲突", "[yypack][member]" )
{
    MixedCfg cfg { 5, "mix" };

    const std::string txt = yy::text::toString( cfg, "cfg" );
    REQUIRE( txt.find( "MixedCfg cfg = {" ) != std::string::npos );

    std::ostringstream os;
    os << cfg;
    REQUIRE( os.str().find( "MixedCfg{" ) == 0 );

    const std::string json = yypack::json_pack::encode( cfg );
    REQUIRE( json.find( "\"id\":5" ) != std::string::npos );
    REQUIRE( json.find( "\"name\":\"mix\"" ) != std::string::npos );
}
