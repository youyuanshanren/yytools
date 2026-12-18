/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_data_stream.cpp
 * @file    test_data_stream.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <array>
#include <deque>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include "yy/yypack_data_stream.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "data stream primitive types" )
{
    SECTION( "integers round trip" )
    {
        DataStream ds;
        ds.writeInt32( -12345 );
        ds.writeUInt64( 0xFEDCBA9876543210ULL );
        ds.writeInt16( -300 );
        ds.writeUInt8( 250 );
        ds.writeBool( true );
        ds.writeDouble( 3.14159265358979 );
        ds.writeFloat( 2.5f );

        DataStream in( ds.data() );
        int32_t  i32 = 0;
        uint64_t u64 = 0;
        int16_t  i16 = 0;
        uint8_t  u8  = 0;
        bool     b   = false;
        double   d   = 0;
        float    f   = 0;

        in >> i32 >> u64 >> i16 >> u8 >> b >> d >> f;

        CHECK( in.ok() );
        CHECK( i32 == -12345 );
        CHECK( u64 == 0xFEDCBA9876543210ULL );
        CHECK( i16 == -300 );
        CHECK( u8 == 250 );
        CHECK( b == true );
        CHECK( d == 3.14159265358979 );
        CHECK( f == 2.5f );
    }

    SECTION( "string round trip" )
    {
        const string s = "hello 世界 \x01 binary";
        DataStream   ds;
        ds.writeString( s );
        CHECK( ds.data().size() == 4 + s.size() );  // 4 字节长度前缀

        DataStream  in( ds.data() );
        string      out;
        in.readString( out );
        CHECK( in.ok() );
        CHECK( out == s );
    }

    SECTION( "empty string" )
    {
        DataStream ds;
        ds.writeString( "" );
        DataStream in( ds.data() );
        string     out = "dirty";
        in.readString( out );
        CHECK( in.ok() );
        CHECK( out.empty() );
    }
}

TEST_CASE( "data stream sequential objects" )
{
    // 核心用法：往同一条流里连续写多个对象，再按顺序读回
    DataStream ds;
    ds.writeHeader();

    const string name = "yytools";
    const int32_t id  = 20261211;
    const double v    = 1.25;

    ds << name << id << v;

    DataStream in( ds.data() );
    REQUIRE( in.readHeader() == true );
    CHECK( in.version() == 1 );

    string rname;
    int32_t rid = 0;
    double rv   = 0;
    in >> rname >> rid >> rv;

    CHECK( in.ok() );
    CHECK( rname == name );
    CHECK( rid == id );
    CHECK( rv == v );
}

TEST_CASE( "data stream stl containers" )
{
    SECTION( "vector" )
    {
        vector<int> v { 1, 2, 3 };
        DataStream  ds;
        ds << v;
        DataStream in( ds.data() );
        vector<int> out;
        in >> out;
        CHECK( out == v );
    }

    SECTION( "vector of bool" )
    {
        vector<bool> v { true, false, true, true };
        DataStream    ds;
        ds << v;
        DataStream  in( ds.data() );
        vector<bool> out;
        in >> out;
        CHECK( in.ok() );
        CHECK( out == v );
    }

    SECTION( "list deque set" )
    {
        list<int>   l { 3, 1, 2 };
        deque<string> d { "a", "b" };
        set<int>    s { 5, 4 };

        DataStream ds;
        ds << l << d << s;

        DataStream  in( ds.data() );
        list<int>   rl;
        deque<string> rd;
        set<int>    rs;
        in >> rl >> rd >> rs;
        CHECK( rl == l );
        CHECK( rd == d );
        CHECK( rs == s );
    }

    SECTION( "map and unordered map" )
    {
        map<string, int>             m { { "a", 1 }, { "b", 2 } };
        unordered_map<int, string>   um { { 1, "one" }, { 2, "two" } };

        DataStream ds;
        ds << m << um;

        DataStream              in( ds.data() );
        map<string, int>       rm;
        unordered_map<int, string> rum;
        in >> rm >> rum;
        CHECK( rm == m );
        CHECK( rum == um );
    }

    SECTION( "unordered set" )
    {
        unordered_set<int> us { 1, 2, 3 };
        DataStream         ds;
        ds << us;
        DataStream        in( ds.data() );
        unordered_set<int> rus;
        in >> rus;
        CHECK( rus == us );
    }

    SECTION( "array pair tuple" )
    {
        array<int, 3>      arr { 1, 2, 3 };
        pair<int, string>  pr { 7, "seven" };
        tuple<int, double, string> tp { 1, 2.0, "three" };

        DataStream ds;
        ds << arr << pr << tp;

        DataStream               in( ds.data() );
        array<int, 3>            rarr;
        pair<int, string>        rpr;
        tuple<int, double, string> rtp;
        in >> rarr >> rpr >> rtp;
        CHECK( rarr == arr );
        CHECK( rpr == pr );
        CHECK( rtp == tp );
    }

    SECTION( "optional" )
    {
        optional<int> hasValue { 42 };
        optional<int> noValue {};

        DataStream ds;
        ds << hasValue << noValue;

        DataStream    in( ds.data() );
        optional<int> r1;
        optional<int> r2;
        in >> r1 >> r2;
        CHECK( in.ok() );
        CHECK( r1.has_value() );
        CHECK( r1.value() == 42 );
        CHECK( r2.has_value() == false );
    }

    SECTION( "variant" )
    {
        variant<int, string> v1 = 5;
        variant<int, string> v2 = string( "text" );

        DataStream ds;
        ds << v1 << v2;

        DataStream            in( ds.data() );
        variant<int, string>  r1;
        variant<int, string>  r2;
        in >> r1 >> r2;
        CHECK( in.ok() );
        CHECK( r1.index() == 0 );
        CHECK( get<int>( r1 ) == 5 );
        CHECK( r2.index() == 1 );
        CHECK( get<string>( r2 ) == "text" );
    }

    SECTION( "nested containers" )
    {
        vector<map<string, vector<int>>> nested {
            { { "a", { 1, 2 } } },
            { { "b", { 3 } } } };

        DataStream ds;
        ds << nested;

        DataStream                        in( ds.data() );
        vector<map<string, vector<int>>> out;
        in >> out;
        CHECK( in.ok() );
        CHECK( out == nested );
    }
}

TEST_CASE( "data stream byte order" )
{
    SECTION( "big endian and little endian differ" )
    {
        DataStream be;
        be.setByteOrder( ByteOrder::BigEndian );
        be.writeUInt32( 0x01020304 );

        DataStream le;
        le.setByteOrder( ByteOrder::LittleEndian );
        le.writeUInt32( 0x01020304 );

        CHECK( be.data() != le.data() );
        CHECK( be.data()[ 0 ] == 0x01 );
        CHECK( le.data()[ 0 ] == 0x04 );
    }

    SECTION( "default is big endian" )
    {
        DataStream ds;
        CHECK( ds.byteOrder() == ByteOrder::BigEndian );
    }

    SECTION( "cross byte order decode" )
    {
        DataStream be;
        be.setByteOrder( ByteOrder::BigEndian );
        be.writeUInt32( 0x01020304 );

        DataStream in( be.data() );
        in.setByteOrder( ByteOrder::BigEndian );
        uint32_t v = 0;
        in.readUInt32( v );
        CHECK( v == 0x01020304 );
    }
}

TEST_CASE( "data stream header" )
{
    DataStream ds;
    ds.setVersion( 7 );
    REQUIRE( ds.writeHeader() == true );

    DataStream in( ds.data() );
    REQUIRE( in.readHeader() == true );
    CHECK( in.version() == 7 );
    CHECK( in.byteOrder() == ByteOrder::BigEndian );

    SECTION( "bad magic is rejected" )
    {
        vector<uint8_t> bad = ds.data();
        bad[ 0 ]            = 'X';
        DataStream in2( bad );
        CHECK( in2.readHeader() == false );
        CHECK( in2.status() == DataStream::Status::InvalidData );
    }
}

TEST_CASE( "data stream error paths" )
{
    SECTION( "read past end" )
    {
        DataStream ds;
        ds.writeUInt8( 1 );

        DataStream in( ds.data() );
        uint32_t   v = 0;
        CHECK( in.readUInt32( v ) == false );
        CHECK( in.status() == DataStream::Status::ReadPastEnd );
        CHECK( in.errorString().empty() == false );
    }

    SECTION( "truncated string is rejected" )
    {
        DataStream ds;
        ds.writeUInt32( 1000 );  // 声称有 1000 字节，实际没有

        DataStream in( ds.data() );
        string     s;
        CHECK( in.readString( s ) == false );
        CHECK( in.status() == DataStream::Status::InvalidData );
    }

    SECTION( "oversized container is rejected" )
    {
        DataStream ds;
        ds.writeUInt32( 0xFFFFFFFF );

        DataStream in( ds.data() );
        in.setMaxElementCount( 16 );
        vector<int> v;
        CHECK( in.read( v ) == false );
        CHECK( in.status() == DataStream::Status::InvalidData );
    }

    SECTION( "write mode cannot be read" )
    {
        DataStream ds;
        uint32_t   v = 0;
        CHECK( ds.readUInt32( v ) == false );
        CHECK( ds.status() == DataStream::Status::NotReadable );
    }

    SECTION( "read mode cannot be written" )
    {
        DataStream in( vector<uint8_t>{ 1, 2, 3 } );
        CHECK( in.writeUInt8( 9 ) == false );
        CHECK( in.status() == DataStream::Status::NotWritable );
    }
}

TEST_CASE( "data stream buffer access" )
{
    DataStream ds;
    ds.writeUInt32( 1 );      // 4 字节
    ds.writeString( "abc" );  // 4 字节长度前缀 + 3 字节内容

    CHECK( ds.size() == 11 );
    CHECK( ds.pos() == ds.size() );

    auto taken = ds.takeData();
    CHECK( taken.size() == 11 );
    CHECK( ds.size() == 0 );
}
