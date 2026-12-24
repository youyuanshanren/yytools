/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yypack_toml.cpp（YY_PACK_TOML 宏编解码测试）
 * @file    test_yypack_toml.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks TOML 后端使用独立的 YY_PACK_TOML 宏（非 YY_PACK_JSON）
 ************************************************************************/
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "yy/yypack_toml.h"

#include "catch.hpp"

struct TomlBasic
{
    bool        b;
    int         i;
    unsigned    u;
    long long   ll;
    double      d;
    float       f;
    std::string s;
};
YY_PACK_TOML( TomlBasic, O( b, i, u, ll, d, f, s ) );

struct TomlDevice
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};
YY_PACK_TOML( TomlDevice, O( id, name ), M( serial ), O( channels ) );

struct TomlContainers
{
    std::vector<int>           v;
    std::list<std::string>     l;
    std::set<int>              st;
    std::map<std::string, int> m;
};
YY_PACK_TOML( TomlContainers, O( v, l, st, m ) );

struct TomlInner
{
    int x;
    int y;
};
YY_PACK_TOML( TomlInner, O( x, y ) );

struct TomlOuter
{
    TomlInner              in;
    std::vector<TomlInner> list;
};
YY_PACK_TOML( TomlOuter, O( in, list ) );

TEST_CASE( "toml basic roundtrip", "[yypack][toml]" )
{
    TomlBasic cfg { true, -42, 7u, 123456789LL, 3.14159, 2.718f, "hello" };
    std::string text = yypack::toml_pack::encode( cfg );
    REQUIRE_FALSE( text.empty() );

    TomlBasic out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( text, out, &err );
    REQUIRE( ok );
    REQUIRE( err.empty() );
    REQUIRE( out.b == cfg.b );
    REQUIRE( out.i == cfg.i );
    REQUIRE( out.u == cfg.u );
    REQUIRE( out.ll == cfg.ll );
    REQUIRE( out.d == Approx( cfg.d ) );
    REQUIRE( out.f == Approx( cfg.f ) );
    REQUIRE( out.s == cfg.s );
}

TEST_CASE( "toml containers roundtrip", "[yypack][toml]" )
{
    TomlContainers cfg;
    cfg.v = { 1, 2, 3 };
    cfg.l = { "a", "b" };
    cfg.st = { 10, 20 };
    cfg.m  = { { "k1", 1 }, { "k2", 2 } };

    std::string text = yypack::toml_pack::encode( cfg );
    REQUIRE_FALSE( text.empty() );

    TomlContainers out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( text, out, &err );
    REQUIRE( ok );
    REQUIRE( out.v == cfg.v );
    REQUIRE( out.l == cfg.l );
    REQUIRE( out.st == cfg.st );
    REQUIRE( out.m == cfg.m );
}

TEST_CASE( "toml nested struct roundtrip", "[yypack][toml]" )
{
    TomlOuter cfg;
    cfg.in = { 3, 4 };
    cfg.list = { { 1, 2 }, { 5, 6 } };

    std::string text = yypack::toml_pack::encode( cfg );
    REQUIRE_FALSE( text.empty() );

    TomlOuter out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( text, out, &err );
    REQUIRE( ok );
    REQUIRE( out.in.x == cfg.in.x );
    REQUIRE( out.in.y == cfg.in.y );
    REQUIRE( out.list.size() == cfg.list.size() );
    REQUIRE( out.list[0].x == cfg.list[0].x );
    REQUIRE( out.list[1].y == cfg.list[1].y );
}

TEST_CASE( "toml mandatory field missing throws", "[yypack][toml]" )
{
    // 缺少必填 serial 字段
    const char* bad = R"(
id = 1
name = "cam0"
)";
    TomlDevice out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( bad, out, &err );
    REQUIRE_FALSE( ok );
    REQUIRE_FALSE( err.empty() );
}

TEST_CASE( "toml parse error with line info", "[yypack][toml]" )
{
    // 第 3 行有语法错误（= 后缺少值）
    const char* bad = R"(
id = 1
name =
)";
    TomlBasic out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( bad, out, &err );
    REQUIRE_FALSE( ok );
    // err 应包含 toml 行号
    REQUIRE( err.find( "line" ) != std::string::npos );
}

TEST_CASE( "toml with comments parses fine", "[yypack][toml]" )
{
    // TOML 原生支持 # 注释（行注释）
    const char* src = R"(
# 设备配置
id = 7           # 设备号
name = "cam0"    # 名称
serial = "SN001" # 序列号
channels = [1, 2, 3]
)";
    TomlDevice out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( src, out, &err );
    REQUIRE( ok );
    REQUIRE( out.id == 7 );
    REQUIRE( out.name == "cam0" );
    REQUIRE( out.serial == "SN001" );
    REQUIRE( out.channels.size() == 3 );
}

TEST_CASE( "toml float to int narrowing", "[yypack][toml]" )
{
    // TOML float 节点赋给 int 字段：截断（与 JsonNode 行为对齐）
    const char* src = R"(
i = 42.9
)";
    TomlBasic out {};
    std::string err;
    bool ok = yypack::toml_pack::decode( src, out, &err );
    REQUIRE( ok );
    REQUIRE( out.i == 42 );
}

TEST_CASE( "toml encode produces valid toml text", "[yypack][toml]" )
{
    TomlDevice cfg { 1, "cam0", "SN001", { 1, 2, 3 } };
    std::string text = yypack::toml_pack::encode( cfg );
    // 输出应包含键名
    REQUIRE( text.find( "id" ) != std::string::npos );
    REQUIRE( text.find( "name" ) != std::string::npos );
    REQUIRE( text.find( "serial" ) != std::string::npos );
}

//=============================================================================
// 健壮性：部分成员声明 / decode_default
//=============================================================================

// 成员多于声明：未声明成员不参与编解码
struct TomlPartial
{
    int         id;
    std::string name;
    int         hidden;  // 未声明
};
YY_PACK_TOML( TomlPartial, O( id ), O( name ) );

TEST_CASE( "toml partial member declaration", "[yypack][toml]" )
{
    TomlPartial in { 7, "cam0", 42 };
    const std::string text = yypack::toml_pack::encode( in );
    REQUIRE( text.find( "id = 7" ) != std::string::npos );
    CHECK( text.find( "hidden" ) == std::string::npos );

    TomlPartial out { 1, "x", 99 };
    std::string err;
    REQUIRE( yypack::toml_pack::decode( text, out, &err ) );
    CHECK( out.id == 7 );
    CHECK( out.name == "cam0" );
    CHECK( out.hidden == 99 );  // 未声明成员保持原值
}

TEST_CASE( "toml decode default semantics", "[yypack][toml]" )
{
    std::string err;

    // decode_default：缺失可选字段为类型默认值（serial 为 M 必填，须提供）
    TomlDevice d;  // 不初始化
    REQUIRE( yypack::toml_pack::decode_default( "id = 5\nserial = \"S\"\n", d, &err ) );
    CHECK( d.id == 5 );
    CHECK( d.name.empty() );
    CHECK( d.channels.empty() );

    // decode_default：M 必填缺失失败，原值不动
    TomlDevice keep { 9, "orig", "S1", { 1 } };
    CHECK_FALSE( yypack::toml_pack::decode_default( "id = 1\n", keep, &err ) );
    CHECK( keep.id == 9 );
    CHECK( keep.name == "orig" );

    // decode_default：语法错误失败，原值不动
    CHECK_FALSE( yypack::toml_pack::decode_default( "bad ==", keep, &err ) );
    CHECK( keep.id == 9 );
}
