/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yypack_xml.cpp（YY_PACK_JSON XML 编解码测试）
 * @file    test_yypack_xml.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks XML 后端与 json 后端共用 YY_PACK_JSON 宏声明的结构体
 ************************************************************************/
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "yy/yypack_xml.h"

#include "catch.hpp"

struct XmlBasic
{
    bool               b;
    int                i;
    unsigned int       u;
    long long          ll;
    unsigned long long ull;
    double             d;
    float              f;
    std::string        s;
};
YY_PACK_JSON( XmlBasic, O( b, i, u, ll, ull, d, f, s ) );

struct XmlDevice
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};
YY_PACK_JSON( XmlDevice,
              O( id ),
              O( name ),
              M( serial ),
              A( channels, "xml:channels,vl@channel" ) );

struct XmlContainers
{
    std::vector<int>       v;
    std::list<std::string> l;
    std::set<int>          st;
    std::map<std::string, int> m;
};
YY_PACK_JSON( XmlContainers, O( v, l, st, m ) );

struct XmlInner
{
    int x;
    int y;
};
YY_PACK_JSON( XmlInner, O( x, y ) );

struct XmlOuter
{
    XmlInner              in;
    std::vector<XmlInner> list;
};
YY_PACK_JSON( XmlOuter, O( in, list ) );

struct XmlAttr
{
    int         id;
    std::string name;
    int         version;
};
YY_PACK_JSON( XmlAttr, O( id ), O( name ), X( F( ATTR ), version ) );

struct XmlContent
{
    std::string text;
};
YY_PACK_JSON( XmlContent, X( F( XML_CONTENT ), text ) );

struct XmlCdata
{
    std::string desc;
};
YY_PACK_JSON( XmlCdata, A( desc, "xml:desc,cdata" ) );

struct XmlSbs
{
    std::vector<int> ids;
};
YY_PACK_JSON( XmlSbs, A( ids, "xml:ids,sbs" ) );

enum class XmlColor : int
{
    Red   = 1,
    Green = 2
};

struct XmlEnum
{
    XmlColor color;
};
YY_PACK_JSON( XmlEnum, O( color ) );

struct XmlPtr
{
    std::shared_ptr<int> ptr;
};
YY_PACK_JSON( XmlPtr, O( ptr ) );

struct XmlOe
{
    std::string name;
    int         count;
};
YY_PACK_JSON( XmlOe, X( F( OE ), name, count ) );

TEST_CASE( "yypack xml basic types roundtrip" )
{
    XmlBasic in {};
    in.b   = true;
    in.i   = -123;
    in.u   = 4000000000U;
    in.ll  = -1234567890123LL;
    in.ull = 123456789012345ULL;
    in.d   = 3.25;
    in.f   = 0.5F;
    in.s   = "hello 世界";

    std::string text = yypack::xml_pack::encode( in, "XmlBasic" );
    CHECK( text.find( "<b>true</b>" ) != std::string::npos );
    CHECK( text.find( "<i>-123</i>" ) != std::string::npos );
    CHECK( text.find( "<s>hello 世界</s>" ) != std::string::npos );

    XmlBasic   out {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    CHECK( err.empty() );
    CHECK( out.b == in.b );
    CHECK( out.i == in.i );
    CHECK( out.u == in.u );
    CHECK( out.ll == in.ll );
    CHECK( out.ull == in.ull );
    CHECK( out.d == in.d );
    CHECK( out.f == in.f );
    CHECK( out.s == in.s );
}

TEST_CASE( "yypack xml device struct" )
{
    XmlDevice in { 7, "cam0", "SN-ABC", { 1, 2, 3 } };
    std::string text = yypack::xml_pack::encode( in, "XmlDevice" );
    // 数组元素标签由别名 vl@channel 指定
    CHECK( text.find( "<channel>1</channel>" ) != std::string::npos );
    CHECK( text.find( "<channel>3</channel>" ) != std::string::npos );
    CHECK( text.find( "<serial>SN-ABC</serial>" ) != std::string::npos );

    XmlDevice out {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    CHECK( err.empty() );
    CHECK( out.id == 7 );
    CHECK( out.name == "cam0" );
    CHECK( out.serial == "SN-ABC" );
    CHECK( out.channels == in.channels );

    // pretty 缩进输出
    std::string pretty = yypack::xml_pack::encode( in, "XmlDevice", 2, ' ' );
    CHECK( pretty.find( '\n' ) != std::string::npos );
    CHECK( pretty.find( "  <channel>1</channel>" ) != std::string::npos );
}

TEST_CASE( "yypack xml containers and nested" )
{
    XmlContainers c;
    c.v  = { 1, 2, 3 };
    c.l  = { "a", "b" };
    c.st = { 5, 4 };
    c.m  = { { "x", 1 }, { "y", 2 } };

    std::string       text = yypack::xml_pack::encode( c, "XmlContainers" );
    XmlContainers     out {};
    std::string       err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    CHECK( err.empty() );
    CHECK( out.v == c.v );
    CHECK( out.l == c.l );
    CHECK( out.st == c.st );
    CHECK( out.m == c.m );

    XmlOuter outer;
    outer.in   = { 3, 4 };
    outer.list = { { 1, 2 }, { 5, 6 } };
    std::string outerText =
        yypack::xml_pack::encode( outer, "XmlOuter" );
    XmlOuter   outerOut {};
    REQUIRE( yypack::xml_pack::decode( outerText, outerOut, &err ) );
    CHECK( outerOut.in.x == 3 );
    CHECK( outerOut.in.y == 4 );
    REQUIRE( outerOut.list.size() == 2 );
    CHECK( outerOut.list[ 1 ].x == 5 );
    CHECK( outerOut.list[ 1 ].y == 6 );
}

TEST_CASE( "yypack xml attribute and content flags" )
{
    XmlAttr in { 9, "dev", 2 };
    std::string text = yypack::xml_pack::encode( in, "XmlAttr" );
    // ATTR：version 落地为属性
    CHECK( text.find( R"(version="2")" ) != std::string::npos );
    CHECK( text.find( "<version>" ) == std::string::npos );

    XmlAttr   out {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    CHECK( err.empty() );
    CHECK( out.id == 9 );
    CHECK( out.name == "dev" );
    CHECK( out.version == 2 );

    // 属性直查：缺元素时回退属性
    REQUIRE( yypack::xml_pack::decode(
        "<XmlAttr id=\"1\" name=\"n\" version=\"3\"/>", out, &err ) );
    CHECK( out.version == 3 );

    XmlContent content;
    content.text = "plain content";
    std::string ctext = yypack::xml_pack::encode( content, "XmlContent" );
    CHECK( ctext.find( "<XmlContent>plain content</XmlContent>" ) !=
           std::string::npos );
    XmlContent cout {};
    REQUIRE( yypack::xml_pack::decode( ctext, cout, &err ) );
    CHECK( cout.text == "plain content" );
}

TEST_CASE( "yypack xml cdata and sbs aliases" )
{
    XmlCdata cd;
    cd.desc = "raw <text> & stuff";
    std::string ctext = yypack::xml_pack::encode( cd, "XmlCdata" );
    CHECK( ctext.find( "<![CDATA[raw <text> & stuff]]>" ) !=
           std::string::npos );
    XmlCdata cdout {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( ctext, cdout, &err ) );
    CHECK( cdout.desc == "raw <text> & stuff" );

    XmlSbs sbs;
    sbs.ids = { 10, 20, 30 };
    std::string stext = yypack::xml_pack::encode( sbs, "XmlSbs" );
    // sbs：无容器标签，元素平铺
    CHECK( stext.find( "<XmlSbs><ids>10</ids>" ) != std::string::npos );
    XmlSbs sbsout {};
    REQUIRE( yypack::xml_pack::decode( stext, sbsout, &err ) );
    CHECK( sbsout.ids == sbs.ids );
}

TEST_CASE( "yypack xml enum shared_ptr oe flags" )
{
    XmlEnum e { XmlColor::Green };
    std::string text = yypack::xml_pack::encode( e, "XmlEnum" );
    CHECK( text.find( "<color>2</color>" ) != std::string::npos );
    XmlEnum    eout {};
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, eout, &err ) );
    CHECK( eout.color == XmlColor::Green );

    XmlPtr p {};
    p.ptr = std::make_shared<int>( 42 );
    std::string ptext = yypack::xml_pack::encode( p, "XmlPtr" );
    XmlPtr     pout {};
    REQUIRE( yypack::xml_pack::decode( ptext, pout, &err ) );
    REQUIRE( pout.ptr != nullptr );
    CHECK( *pout.ptr == 42 );

    XmlOe oe {};
    CHECK( yypack::xml_pack::encode( oe, "XmlOe" ) == "<XmlOe/>" );
    oe.name  = "x";
    oe.count = 2;
    CHECK( yypack::xml_pack::encode( oe, "XmlOe" ) ==
           "<XmlOe><name>x</name><count>2</count></XmlOe>" );
}

TEST_CASE( "yypack xml error paths" )
{
    XmlDevice v {};
    std::string err;
    CHECK_FALSE( yypack::xml_pack::decode( "<XmlDevice>", v, &err ) );
    CHECK_FALSE( err.empty() );

    err.clear();
    // M(serial) 缺失：必填字段缺失失败
    CHECK_FALSE(
        yypack::xml_pack::decode( "<XmlDevice><id>1</id></XmlDevice>",
                                  v,
                                  &err ) );
    CHECK_FALSE( err.empty() );

    err.clear();
    // 类型不符：id 期望整数却为文本
    XmlBasic b {};
    CHECK_FALSE( yypack::xml_pack::decode(
        "<XmlBasic><i>not-a-number</i></XmlBasic>", b, &err ) );
    CHECK_FALSE( err.empty() );

    err.clear();
    // 未知元素忽略；缺失可选字段保持默认
    XmlDevice ok { 1, "n", "s", { 4 } };
    REQUIRE( yypack::xml_pack::decode(
        "<XmlDevice><id>1</id><name>n</name><serial>s</serial>"
        "<channels><channel>4</channel></channels>"
        "<extra>ignored</extra></XmlDevice>",
        ok,
        &err ) );
    CHECK( ok.channels.size() == 1 );

    err.clear();
    CHECK_FALSE( yypack::xml_pack::decode_file(
        "no_such_yypack_xml_file.xml", v, &err ) );
    CHECK_FALSE( err.empty() );

    // 低层解码抛异常
    yypack::XmlDecoder de;
    CHECK_THROWS_AS(
        de.decode( std::string( "<XmlDevice>" ), v ), std::runtime_error );
}

//=============================================================================
// 健壮性：部分成员声明 / decode_default
//=============================================================================

// 成员多于声明：未声明成员不参与编解码
struct XmlPartial
{
    int         id;
    std::string name;
    int         hidden;  // 未声明
};
YY_PACK_JSON( XmlPartial, O( id ), O( name ) );

TEST_CASE( "yypack xml partial member declaration" )
{
    XmlPartial in { 7, "cam0", 42 };
    const std::string text = yypack::xml_pack::encode( in, "XmlPartial" );
    REQUIRE( text.find( "<id>7</id>" ) != std::string::npos );
    CHECK( text.find( "hidden" ) == std::string::npos );

    XmlPartial out { 1, "x", 99 };
    std::string err;
    REQUIRE( yypack::xml_pack::decode( text, out, &err ) );
    CHECK( out.id == 7 );
    CHECK( out.name == "cam0" );
    CHECK( out.hidden == 99 );  // 未声明成员保持原值
}

TEST_CASE( "yypack xml decode default semantics" )
{
    std::string err;

    // decode_default：缺失可选字段为类型默认值（serial 为 M 必填，须提供）
    XmlDevice d;  // 不初始化
    REQUIRE( yypack::xml_pack::decode_default(
        "<XmlDevice><id>5</id><serial>S</serial></XmlDevice>", d, &err ) );
    CHECK( d.id == 5 );
    CHECK( d.name.empty() );
    CHECK( d.channels.empty() );

    // decode_default：类型不符失败，原值不动
    XmlDevice keep { 9, "orig", "S1", { 1 } };
    CHECK_FALSE( yypack::xml_pack::decode_default(
        "<XmlDevice><id>not-a-number</id></XmlDevice>", keep, &err ) );
    CHECK( keep.id == 9 );
    CHECK( keep.name == "orig" );
}
