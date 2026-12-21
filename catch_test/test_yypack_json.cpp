/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yypack_json.cpp（YY_PACK_JSON JSON 编解码测试）
 * @file    test_yypack_json.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-18
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#if !defined( _MSC_VER )
#include <sys/time.h>
#else
struct timeval
{
    long tv_sec;
    long tv_usec;
};
#endif

#include "yy/yypack_data_stream.h"
#include "yy/yypack_json.h"

#include "catch.hpp"

struct TestDeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};
YY_PACK_REFLECT( TestDeviceConfig, id, name, serial, channels );
YY_PACK_JSON( TestDeviceConfig,
              X(F(OE), name),
              M(serial),
              X(F(SL), channels) );

struct TestIntOnly
{
    int id;
};
YY_PACK_JSON( TestIntOnly, O(id) );

struct TestOe
{
    std::string name;
    int         count;
};
YY_PACK_JSON( TestOe, X(F(OE), name, count) );

struct TestEn
{
    std::string      name;
    std::vector<int> items;
};
YY_PACK_JSON( TestEn, X(F(EN), name, items) );

struct TestOeEn
{
    std::string name;
};
YY_PACK_JSON( TestOeEn, X(F(OE, EN), name) );

struct TestMandatory
{
    int         id;
    std::string name;
};
YY_PACK_JSON( TestMandatory, M(id), O(name) );

struct TestBasic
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
YY_PACK_JSON( TestBasic, O(b, i, u, ll, ull, d, f, s) );

struct TestContainers
{
    std::vector<int>                   v;
    std::list<std::string>             l;
    std::set<int>                      st;
    std::map<std::string, int>         m;
    std::map<int, std::string>         im;
    std::unordered_map<std::string, int> um;
};
YY_PACK_JSON( TestContainers, O(v, l, st, m, im, um) );

struct TestArrays
{
    char name[ 64 ];
    int  nums[ 3 ];
};
YY_PACK_JSON( TestArrays, O(name, nums) );

struct TestInner
{
    int x;
    int y;
};
YY_PACK_JSON( TestInner, O(x, y) );

struct TestOuter
{
    TestInner              in;
    std::vector<TestInner> list;
};
YY_PACK_JSON( TestOuter, O(in, list) );

enum class TestColor : int
{
    Red   = 1,
    Green = 2
};

struct TestEnum
{
    TestColor color;
};
YY_PACK_JSON( TestEnum, O(color) );

struct TestPtr
{
    std::shared_ptr<int> ptr;
};
YY_PACK_JSON( TestPtr, O(ptr) );

struct TestAlias
{
    long        uid;
    std::string name;
};
YY_PACK_JSON( TestAlias, A(uid, "id xml:xid"), O(name) );

struct TestAliasFlag
{
    std::string name;
    int         id;
};
YY_PACK_JSON( TestAliasFlag, AF(F(OE), name, "n"), O(id) );

struct TestBase1
{
    std::string mail;
};
YY_PACK_JSON( TestBase1, O(mail) );

struct TestBase2
{
    long version;
};
YY_PACK_JSON( TestBase2, O(version) );

struct TestDerived : TestBase1, TestBase2
{
    long        uid;
    std::string name;
};
YY_PACK_JSON( TestDerived, I(TestBase1, TestBase2), A(uid, "id"), O(name) );

struct TestBitField
{
    unsigned short ver : 8;
    unsigned short len : 8;
    std::string    name;
};
YY_PACK_JSON( TestBitField, B(F(0), ver, len), O(name) );

struct TestCustom
{
    unsigned int uid;
    std::string  name;
};

namespace yypack {

template <class Decoder>
bool hexint_decode( Decoder&      de,
                    TestCustom&   self,
                    const char*   name,
                    unsigned int& data,
                    const Extend* ext )
{
    (void)self;
    std::string raw;
    bool        ret = de.decode( name, raw, ext );
    if ( ret )
    {
        try
        {
            data = static_cast<unsigned int>(
                std::stoul( raw, nullptr, 16 ) );
        }
        catch ( ... )
        {
            return false;
        }
    }
    return ret;
}

template <class Encoder>
bool hexint_encode( Encoder&           en,
                    const TestCustom&  self,
                    const char*        name,
                    const unsigned int& data,
                    const Extend*      ext )
{
    (void)self;
    char buf[ 64 ];
    std::snprintf( buf, sizeof( buf ), "%x", data );
    return en.encode( name, buf, ext );
}

}  // namespace yypack

YY_PACK_JSON( TestCustom, C(hexint, F(0), uid), O(name) );

YY_PACK_REFLECT( timeval, tv_sec, tv_usec );
YY_PACK_JSON( timeval, O(tv_sec, tv_usec) );

struct TestReflectOnly
{
    int         a;
    std::string b;
};
YY_PACK_REFLECT( TestReflectOnly, a, b );

TEST_CASE( "yypack json basic types" )
{
    TestBasic in {};
    in.b   = true;
    in.i   = -123;
    in.u   = 4000000000U;
    in.ll  = -1234567890123LL;
    in.ull = 123456789012345ULL;
    in.d   = 3.25;
    in.f   = 0.5F;
    in.s   = "hello 世界";

    std::string text = yypack::json_pack::encode( in );
    TestBasic   out {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( text, out, &err ) );
    CHECK( err.empty() );
    CHECK( out.b == in.b );
    CHECK( out.i == in.i );
    CHECK( out.u == in.u );
    CHECK( out.ll == in.ll );
    CHECK( out.ull == in.ull );
    CHECK( out.d == Approx( in.d ) );
    CHECK( out.f == Approx( in.f ) );
    CHECK( out.s == in.s );
}

TEST_CASE( "yypack json containers arrays nested" )
{
    TestContainers c;
    c.v  = { 1, 2, 3 };
    c.l  = { "a", "b" };
    c.st = { 5, 4 };
    c.m  = { { "x", 1 }, { "y", 2 } };
    c.im = { { 7, "seven" }, { 8, "eight" } };
    c.um = { { "one", 1 }, { "two", 2 } };

    std::string       text = yypack::json_pack::encode( c );
    TestContainers    out {};
    std::string       err;
    REQUIRE( yypack::json_pack::decode( text, out, &err ) );
    CHECK( out.v == c.v );
    CHECK( out.l == c.l );
    CHECK( out.st == c.st );
    CHECK( out.m == c.m );
    CHECK( out.im == c.im );
    CHECK( out.um == c.um );

    TestArrays a {};
    std::snprintf( a.name, sizeof( a.name ), "%s", "cam0" );
    a.nums[ 0 ] = 1;
    a.nums[ 1 ] = 2;
    a.nums[ 2 ] = 3;
    std::string  atext = yypack::json_pack::encode( a );
    TestArrays   aout {};
    REQUIRE( yypack::json_pack::decode( "{\"name\":\"hello\",\"nums\":[9,8]}",
                                        aout,
                                        &err ) );
    CHECK( std::string( aout.name ) == "hello" );
    CHECK( aout.nums[ 0 ] == 9 );
    CHECK( aout.nums[ 1 ] == 8 );
    CHECK( aout.nums[ 2 ] == 0 );
    CHECK( atext.find( "\"name\":\"cam0\"" ) != std::string::npos );

    TestOuter outer;
    outer.in = { 3, 4 };
    outer.list = { { 1, 2 }, { 5, 6 } };
    std::string outerText = yypack::json_pack::encode( outer );
    TestOuter   outerOut {};
    REQUIRE( yypack::json_pack::decode( outerText, outerOut, &err ) );
    CHECK( outerOut.in.x == 3 );
    CHECK( outerOut.in.y == 4 );
    REQUIRE( outerOut.list.size() == 2 );
    CHECK( outerOut.list[ 1 ].x == 5 );
    CHECK( outerOut.list[ 1 ].y == 6 );
}

TEST_CASE( "yypack json enum shared_ptr" )
{
    TestEnum e { TestColor::Green };
    std::string text = yypack::json_pack::encode( e );
    CHECK( text == "{\"color\":2}" );
    TestEnum    eout {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( text, eout, &err ) );
    CHECK( eout.color == TestColor::Green );

    TestPtr p {};
    std::string pText = yypack::json_pack::encode( p );
    CHECK( pText == "{\"ptr\":null}" );
    TestPtr pout {};
    REQUIRE( yypack::json_pack::decode( "{\"ptr\":42}", pout, &err ) );
    REQUIRE( pout.ptr != nullptr );
    CHECK( *pout.ptr == 42 );
    TestPtr pnull {};
    pnull.ptr = std::make_shared<int>( 5 );
    CHECK( yypack::json_pack::decode( "{\"ptr\":null}", pnull, &err ) );
    REQUIRE( pnull.ptr != nullptr );
    CHECK( *pnull.ptr == 5 );
}

TEST_CASE( "yypack json reflect json combined" )
{
    TestDeviceConfig cfg { 7, "cam0", "SN-ABC", { 1, 2, 3 } };
    std::string       text = yypack::json_pack::encode( cfg );
    CHECK( text.find( "\"id\":7" ) != std::string::npos );
    CHECK( text.find( "\"name\":\"cam0\"" ) != std::string::npos );
    CHECK( text.find( "\"serial\":\"SN-ABC\"" ) != std::string::npos );
    CHECK( text.find( "\"channels\":[1,2,3]" ) != std::string::npos );

    TestDeviceConfig out {};
    std::string      err;
    REQUIRE( yypack::json_pack::decode( text, out, &err ) );
    CHECK( out.id == 7 );
    CHECK( out.name == "cam0" );
    CHECK( out.serial == "SN-ABC" );
    CHECK( out.channels == cfg.channels );

    // 同一份 YY_PACK_REFLECT 驱动 DataStream
    yy::DataStream ds;
    REQUIRE( ds.write( cfg ) );
    yy::DataStream in( ds.data() );
    TestDeviceConfig back {};
    REQUIRE( in.read( back ) );
    CHECK( in.ok() );
    CHECK( back.id == cfg.id );
    CHECK( back.name == cfg.name );
    CHECK( back.serial == cfg.serial );
    CHECK( back.channels == cfg.channels );

    // 仅 REFLECT 也能驱动 DataStream
    TestReflectOnly ro { 11, "ro" };
    yy::DataStream  ds2;
    REQUIRE( ds2.write( ro ) );
    yy::DataStream  in2( ds2.data() );
    TestReflectOnly ro2 {};
    REQUIRE( in2.read( ro2 ) );
    CHECK( ro2.a == 11 );
    CHECK( ro2.b == "ro" );
}

TEST_CASE( "yypack json flags oe en m sl" )
{
    TestOe oe {};
    CHECK( yypack::json_pack::encode( oe ) == "{}" );
    oe.name  = "x";
    oe.count = 2;
    CHECK( yypack::json_pack::encode( oe ) == "{\"name\":\"x\",\"count\":2}" );

    TestEn en {};
    std::string enText = yypack::json_pack::encode( en );
    CHECK( enText == "{\"name\":null,\"items\":null}" );

    TestOeEn oeen {};
    CHECK( yypack::json_pack::encode( oeen ) == "{}" );

    // M 缺失
    TestMandatory m {};
    std::string   err;
    CHECK_FALSE( yypack::json_pack::decode( "{}", m, &err ) );
    CHECK_FALSE( err.empty() );
    err.clear();
    CHECK( yypack::json_pack::decode( "{\"id\":1}", m, &err ) );
    CHECK( m.id == 1 );
    CHECK( err.empty() );

    // 低层解码抛异常
    yypack::JsonDecoder de;
    CHECK_THROWS_AS( de.decode( std::string( "{}" ), m ), std::runtime_error );

    // SL pretty 数组单行
    TestDeviceConfig cfg { 1, "n", "s", { 1, 2, 3 } };
    std::string      pretty = yypack::json_pack::encode( cfg, 2, ' ' );
    CHECK( pretty.find( "\"channels\": [1, 2, 3]" ) != std::string::npos );
}

TEST_CASE( "yypack json alias inheritance bitfield custom" )
{
    std::string err;
    TestAlias   a { 123, "Pony" };
    std::string atext = yypack::json_pack::encode( a );
    CHECK( atext.find( "\"id\":123" ) != std::string::npos );
    CHECK( atext.find( "\"uid\"" ) == std::string::npos );
    TestAlias aout {};
    REQUIRE( yypack::json_pack::decode( "{\"id\":123,\"name\":\"Pony\"}",
                                        aout,
                                        &err ) );
    CHECK( aout.uid == 123 );
    CHECK( aout.name == "Pony" );

    TestAliasFlag af { "", 5 };
    CHECK( yypack::json_pack::encode( af ) == "{\"id\":5}" );
    af.name = "abc";
    CHECK( yypack::json_pack::encode( af )
           == "{\"n\":\"abc\",\"id\":5}" );

    TestDerived d;
    d.mail    = "pony@xpack.com";
    d.version = 2019;
    d.uid     = 123;
    d.name    = "Pony";
    std::string dtext = yypack::json_pack::encode( d );
    TestDerived dout;
    REQUIRE( yypack::json_pack::decode(
        "{\"mail\":\"pony@xpack.com\",\"version\":2019,\"id\":123,"
        "\"name\":\"Pony\"}",
        dout,
        &err ) );
    CHECK( dout.mail == d.mail );
    CHECK( dout.version == d.version );
    CHECK( dout.uid == d.uid );
    CHECK( dout.name == d.name );
    CHECK( dtext.find( "\"id\":123" ) != std::string::npos );

    TestBitField bf;
    bf.ver  = 4;
    bf.len  = 20;
    bf.name = "IPv4";
    std::string bfText = yypack::json_pack::encode( bf );
    TestBitField bfout {};
    REQUIRE( yypack::json_pack::decode( bfText, bfout, &err ) );
    CHECK( bfout.ver == 4 );
    CHECK( bfout.len == 20 );
    CHECK( bfout.name == "IPv4" );

    TestCustom c { 255, "ff" };
    std::string ctext = yypack::json_pack::encode( c );
    CHECK( ctext.find( "\"uid\":\"ff\"" ) != std::string::npos );
    TestCustom cout {};
    REQUIRE( yypack::json_pack::decode( ctext, cout, &err ) );
    CHECK( cout.uid == 255 );
    CHECK( cout.name == "ff" );
}

TEST_CASE( "yypack json third party timeval" )
{
    timeval tv { 1700000000, 500 };
    std::string text = yypack::json_pack::encode( tv );
    timeval     back {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( text, back, &err ) );
    CHECK( back.tv_sec == tv.tv_sec );
    CHECK( back.tv_usec == tv.tv_usec );
}

TEST_CASE( "yypack json error paths" )
{
    TestIntOnly v {};
    std::string err;
    CHECK_FALSE( yypack::json_pack::decode( "{bad", v, &err ) );
    CHECK_FALSE( err.empty() );

    err.clear();
    CHECK_FALSE( yypack::json_pack::decode( "{\"id\":\"abc\"}", v, &err ) );
    CHECK_FALSE( err.empty() );

    // 未知字段忽略；缺失可选字段保持默认
    err.clear();
    REQUIRE( yypack::json_pack::decode( "{\"id\":5,\"extra\":true}", v, &err ) );
    CHECK( v.id == 5 );
    TestIntOnly empty {};
    REQUIRE( yypack::json_pack::decode( "{}", empty, &err ) );
    CHECK( empty.id == 0 );

    // 文件不存在
    err.clear();
    CHECK_FALSE( yypack::json_pack::decode_file(
        "no_such_yypack_json_file.json", v, &err ) );
    CHECK_FALSE( err.empty() );

    // 低层解析/类型异常
    yypack::JsonDecoder de;
    CHECK_THROWS_AS( de.decode( std::string( "{bad" ), v ), std::runtime_error );
    CHECK_THROWS_AS( de.decode( std::string( "{\"id\":\"abc\"}" ), v ), std::runtime_error );
}

//=============================================================================
// JSON 族独立性：YY_PACK_JSON 可独立使用（无需先声明反射）
//=============================================================================

struct TestJsonStandalone
{
    int         id;
    std::string name;
};
// 只声明 JSON 族，不声明 YY_PACK_REFLECT
YY_PACK_JSON( TestJsonStandalone, O(id), O(name) );

struct TestJsonAbsorbBase
{
    int         id;
    std::string serial;
};
// 声明了反射：JSON 里未显式写到的成员会被自动吸收
YY_PACK_REFLECT( TestJsonAbsorbBase, id, serial );
YY_PACK_JSON( TestJsonAbsorbBase, X(F(OE), serial) );

TEST_CASE( "yypack json standalone without reflect" )
{
    // JSON 族宏独立可用：不需要 YY_PACK_REFLECT
    TestJsonStandalone v { 5, "abc" };

    const std::string text = yypack::json_pack::encode( v );
    CHECK( text.find( "\"id\":5" ) != std::string::npos );
    CHECK( text.find( "\"name\":\"abc\"" ) != std::string::npos );

    TestJsonStandalone back {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( text, back, &err ) );
    CHECK( back.id == 5 );
    CHECK( back.name == "abc" );
}

TEST_CASE( "yypack json absorb reflect members" )
{
    // 有反射元数据时，JSON 里未显式声明的成员会被自动吸收
    TestJsonAbsorbBase v { 7, "sn-001" };

    const std::string text = yypack::json_pack::encode( v );
    CHECK( text.find( "\"id\":7" ) != std::string::npos );
    CHECK( text.find( "sn-001" ) != std::string::npos );

    TestJsonAbsorbBase back {};
    std::string err;
    REQUIRE( yypack::json_pack::decode( text, back, &err ) );
    CHECK( back.id == 7 );
    CHECK( back.serial == "sn-001" );
}
