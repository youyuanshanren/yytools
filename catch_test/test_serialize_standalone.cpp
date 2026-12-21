/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_serialize_standalone.cpp
 * @file    test_serialize_standalone.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/standalone/serialize.h：基础类型 roundtrip、XSER_OUT 类外宏
 * 自定义结构体（含 std::string / vector / map / 嵌套结构）roundtrip、
 * serializer/deserializer 流式多次读写、截断缓冲与空缓冲失败路径、
 * 外部 buffer 便捷 API、类内 SERIALIZE_BEGIN/END 宏。
 * 注：工程按 C++17 编译，SERIALIZE_CPP20 分支（span API）不在此覆盖；
 *     SERIALIZE_COMPRESS 未定义，压缩接口不在覆盖范围。
 ************************************************************************/

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "yy/standalone/serialize.h"

#include "catch.hpp"

using namespace std;
// 注：yy/standalone/serialize.h 独立于 yy 命名空间（全局 namespace serialize），
// 本文件不引入 using namespace yy。

//-------------------------------------------------------------------------
// 测试用自定义结构体（类外 XSER_OUT 声明，见头文件使用示例）
//-------------------------------------------------------------------------

struct XsPerson
{
    int         id;
    std::string name;
    double      score;
};

XSER_OUT( XsPerson, id, name, score )

struct XsInner
{
    int         a;
    std::string tag;
};

XSER_OUT( XsInner, a, tag )

struct XsOuter
{
    XsInner                      inner;
    std::vector< int >           nums;
    std::map< int, std::string > dict;
};

XSER_OUT( XsOuter, inner, nums, dict )

// 类内宏定义的结构体（SERIALIZE_BEGIN / SERIALIZE_MEM / SERIALIZE_END）
SERIALIZE_BEGIN( XsMacroStruct )
SERIALIZE_MEM( int, x )
SERIALIZE_MEM( std::string, s )
SERIALIZE_END( XsMacroStruct )

TEST_CASE( "serialize basic types roundtrip" )
{
    SECTION( "integer" )
    {
        const int32_t       in = 123456;
        std::vector< char > buf;
        REQUIRE( serialize::write( in, buf ) );
        CHECK( buf.size() == sizeof( int32_t ) );

        int32_t out = 0;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "double" )
    {
        const double        in = 3.14159265358979;
        std::vector< char > buf;
        REQUIRE( serialize::write( in, buf ) );

        double out = 0;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "empty string" )
    {
        const std::string   in;
        std::vector< char > buf;
        REQUIRE( serialize::write( in, buf ) );

        std::string out = "placeholder";
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out.empty() );
    }

    SECTION( "string" )
    {
        const std::string   in( "hello serialize" );
        std::vector< char > buf;
        REQUIRE( serialize::write( in, buf ) );
        CHECK( buf.size() > in.size() );  // 长度前缀 + 内容

        std::string out;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }
}

TEST_CASE( "serialize containers roundtrip" )
{
    SECTION( "vector of int" )
    {
        const std::vector< int > in { 1, -2, 3, 0, 100 };
        std::vector< char >      buf;
        REQUIRE( serialize::write( in, buf ) );

        std::vector< int > out;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "vector of string" )
    {
        const std::vector< std::string > in { "a", "bb", "", "ccc" };
        std::vector< char >              buf;
        REQUIRE( serialize::write( in, buf ) );

        std::vector< std::string > out;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "nested vector" )
    {
        const std::vector< std::vector< int > > in { { 1, 2 }, {}, { 3 } };
        std::vector< char >                     buf;
        REQUIRE( serialize::write( in, buf ) );

        std::vector< std::vector< int > > out;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "map int to string" )
    {
        const std::map< int, std::string > in {
            { 1, "one" }, { 2, "two" }, { 10, "ten" } };
        std::vector< char > buf;
        REQUIRE( serialize::write( in, buf ) );

        std::map< int, std::string > out;
        REQUIRE( serialize::read( out, buf ) );
        CHECK( out == in );
    }

    SECTION( "empty containers" )
    {
        const std::vector< int > emptyVec;
        std::map< int, int >     emptyMap;

        std::vector< char > bufVec;
        REQUIRE( serialize::write( emptyVec, bufVec ) );
        std::vector< int > outVec { 7 };
        REQUIRE( serialize::read( outVec, bufVec ) );
        CHECK( outVec.empty() );

        std::vector< char > bufMap;
        REQUIRE( serialize::write( emptyMap, bufMap ) );
        std::map< int, int > outMap;
        outMap[ 1 ] = 2;
        REQUIRE( serialize::read( outMap, bufMap ) );
        CHECK( outMap.empty() );
    }
}

TEST_CASE( "serialize XSER_OUT struct roundtrip" )
{
    const XsPerson in { 42, "zhang_san", 95.5 };

    std::vector< char > buf;
    REQUIRE( serialize::write( in, buf ) );

    XsPerson out;
    out.id    = -1;
    out.name  = "old";
    out.score = 0;
    REQUIRE( serialize::read( out, buf ) );
    CHECK( out.id == 42 );
    CHECK( out.name == "zhang_san" );
    CHECK( out.score == 95.5 );
}

TEST_CASE( "serialize nested struct with containers roundtrip" )
{
    XsOuter in;
    in.inner.a   = 7;
    in.inner.tag = "inner-tag";
    in.nums      = { 10, 20, 30 };
    in.dict      = { { 1, "math" }, { 2, "art" } };

    std::vector< char > buf;
    REQUIRE( serialize::write( in, buf ) );

    XsOuter out;
    REQUIRE( serialize::read( out, buf ) );
    CHECK( out.inner.a == 7 );
    CHECK( out.inner.tag == "inner-tag" );
    CHECK( out.nums == in.nums );
    CHECK( out.dict == in.dict );
}

TEST_CASE( "serialize streaming multiple write and read" )
{
    serialize::serializer ser;

    const int32_t          iVal = -1234;
    const string           sVal = "stream";
    const vector< double > dVal { 1.5, 2.5 };
    ser.serialize( iVal );
    ser.serialize( sVal );
    ser.serialize( dVal );
    // 同一对象多次追加也应正确读回
    ser.serialize( static_cast< uint32_t >( 7 ) );
    ser.serialize( static_cast< uint32_t >( 9 ) );

    const serialize::buffer& buf = ser.getBuffer();
    CHECK( buf.size() > 0 );
    CHECK( buf.data() != nullptr );

    serialize::deserializer deser( buf.data(), buf.size() );
    CHECK( deser.remaining() == buf.size() );

    int32_t          iOut = 0;
    string           sOut;
    vector< double > dOut;
    uint32_t         u1 = 0;
    uint32_t         u2 = 0;
    REQUIRE( deser.deserialize( iOut ) );
    CHECK( iOut == iVal );
    REQUIRE( deser.deserialize( sOut ) );
    CHECK( sOut == sVal );
    REQUIRE( deser.deserialize( dOut ) );
    CHECK( dOut == dVal );
    REQUIRE( deser.deserialize( u1 ) );
    CHECK( u1 == 7 );
    REQUIRE( deser.deserialize( u2 ) );
    CHECK( u2 == 9 );

    CHECK( deser.remaining() == 0 );
    CHECK( deser.position() == buf.size() );

    // 数据耗尽后再读应失败
    int32_t extra = 0;
    CHECK_FALSE( deser.deserialize( extra ) );
}

TEST_CASE( "serialize truncated buffer read fails" )
{
    SECTION( "int truncated" )
    {
        std::vector< char > buf;
        REQUIRE( serialize::write( static_cast< int32_t >( 5 ), buf ) );

        int32_t out = 0;
        // 从 4 字节截到 2 字节
        std::vector< char > cut( buf.begin(), buf.begin() + 2 );
        CHECK_FALSE( serialize::read( out, cut ) );
    }

    SECTION( "string content truncated" )
    {
        std::vector< char > buf;
        REQUIRE( serialize::write( std::string( "abcdef" ), buf ) );

        // 只保留长度前缀（去掉全部内容）
        std::vector< char > cut( buf.begin(), buf.begin() + sizeof( size_t ) );
        std::string         out;
        CHECK_FALSE( serialize::read( out, cut ) );
    }

    SECTION( "string length truncated" )
    {
        std::vector< char > buf;
        REQUIRE( serialize::write( std::string( "abcdef" ), buf ) );

        std::vector< char > cut( buf.begin(), buf.begin() + 2 );
        std::string         out;
        CHECK_FALSE( serialize::read( out, cut ) );
    }

    SECTION( "XSER_OUT struct truncated" )
    {
        std::vector< char > buf;
        REQUIRE( serialize::write( XsPerson { 1, "name", 2.0 }, buf ) );

        XsPerson            out;
        std::vector< char > cut( buf.begin(), buf.begin() + buf.size() / 2 );
        CHECK_FALSE( serialize::read( out, cut ) );
    }
}

TEST_CASE( "serialize empty buffer fails" )
{
    SECTION( "deserializeFromVector with empty vector" )
    {
        const std::vector< char > empty;
        int32_t                   out = 0;
        CHECK_FALSE( serialize::read( out, empty ) );

        std::string strOut = "keep";
        CHECK_FALSE( serialize::read( strOut, empty ) );
        // 失败路径不触碰目标对象
        CHECK( strOut == "keep" );
    }

    SECTION( "deserializer with zero size" )
    {
        serialize::deserializer deser( nullptr, 0 );
        int32_t                 out = 0;
        CHECK_FALSE( deser.deserialize( out ) );
        CHECK( deser.remaining() == 0 );
    }
}

TEST_CASE( "serialize to external buffer roundtrip" )
{
    SECTION( "object to buffer" )
    {
        const XsPerson in { 9, "buf_person", 60.5 };

        char   buf[ 256 ];
        size_t outSize = 0;
        REQUIRE( serialize::write( in, buf, sizeof( buf ), outSize ) );
        CHECK( outSize > 0 );

        XsPerson out;
        REQUIRE( serialize::read( out, buf, outSize ) );
        CHECK( out.id == 9 );
        CHECK( out.name == "buf_person" );
        CHECK( out.score == 60.5 );
    }

    SECTION( "buffer too small fails" )
    {
        const XsPerson in { 1, "a_very_long_name_for_overflow", 1.0 };

        char   tiny[ 2 ];
        size_t outSize = 0;
        CHECK_FALSE( serialize::write( in, tiny, sizeof( tiny ), outSize ) );
    }

    SECTION( "vector to buffer" )
    {
        const std::vector< int > in { 4, 5, 6 };

        char   buf[ 128 ];
        size_t outSize = 0;
        REQUIRE( serialize::write( in, buf, sizeof( buf ), outSize ) );

        std::vector< int > out;
        REQUIRE( serialize::read( out, buf, outSize ) );
        CHECK( out == in );
    }
}

TEST_CASE( "serialize SERIALIZE_BEGIN END macro struct" )
{
    // 类内宏生成的成员函数在默认 SERIALIZE_BODY / DESERIALIZE_BODY_RET
    // （均为空体 / 恒 true）下：serialize 不产出字节、deserialize 直接成功。
    // 本用例锁定该现状行为；成员级真实序列化请走 XSER_OUT 路线。
    XsMacroStruct obj;
    obj.x = 5;
    obj.s = "macro";

    serialize::serializer ser;
    obj.serialize( ser );
    CHECK( ser.getBuffer().size() == 0 );

    serialize::deserializer deser( nullptr, 0 );
    CHECK( obj.deserialize( deser ) );
}
