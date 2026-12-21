/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   BUFFER 族 / STREAM 族单元测试
 * @file    test_yypack_binary.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * ************************************************************************
 * @remarks
 * 覆盖：
 * - BUFFER 族：指定内存区写入 / 读取解析往返、容量边界、截断数据；
 * - STREAM 族：流式连续读写、文件保存与载入、嵌套结构体、容器往返；
 * - 两族的成员自定义二进制编解码。
 ************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"

#include "catch.hpp"

// 注意：各族宏须在全局命名空间调用（模板显式特化要求），
// 故此处不使用匿名 namespace。

struct BinaryPoint
{
    int x;
    int y;
};
YY_PACK_STREAM( BinaryPoint, x, y );
YY_PACK_BUFFER( BinaryPoint, x, y );

struct BinaryDeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
    BinaryPoint      origin;
};
YY_PACK_STREAM( BinaryDeviceConfig, id, name, channels, origin );
YY_PACK_BUFFER( BinaryDeviceConfig, id, name, channels, origin );

struct BinaryHeader
{
    uint32_t id;
    uint32_t size;
};

// ---- 成员自定义二进制编解码：varint 紧凑编码 ----
bool binaryEncodeVarint( yy::DataStream& s, const uint32_t& value, const char* )
{
    uint32_t v = value;
    do
    {
        uint8_t byte = static_cast<uint8_t>( v & 0x7F );
        v >>= 7;
        if ( v != 0 )
        {
            byte |= 0x80;
        }
        if ( !s.writeUInt8( byte ) )
        {
            return false;
        }
    } while ( v != 0 );
    return true;
}

bool binaryDecodeVarint( yy::DataStream& s, uint32_t& value, const char* )
{
    uint32_t v    = 0;
    int      shift = 0;
    uint8_t  byte  = 0;
    do
    {
        if ( !s.readUInt8( byte ) )
        {
            return false;
        }
        v |= static_cast<uint32_t>( byte & 0x7F ) << shift;
        shift += 7;
    } while ( ( byte & 0x80 ) != 0 && shift < 35 );
    value = v;
    return true;
}

YY_PACK_STREAM_MEMBER( BinaryHeader, C( binaryEncodeVarint, binaryDecodeVarint, id ), O(size) );
YY_PACK_BUFFER_MEMBER( BinaryHeader, C( binaryEncodeVarint, binaryDecodeVarint, id ), O(size) );

TEST_CASE( "BUFFER 族内存区往返", "[yypack][buffer]" )
{
    BinaryDeviceConfig cfg { 7, "cam0", { 1, 2, 3 }, { 4, 5 } };

    uint8_t mem[ 256 ] = { 0 };
    size_t  used = 0;
    REQUIRE( yy::buffer::write( cfg, mem, sizeof( mem ), &used ) );
    REQUIRE( used > 0 );

    BinaryDeviceConfig back;
    size_t            consumed = 0;
    REQUIRE( yy::buffer::read( back, mem, used, &consumed ) );
    REQUIRE( consumed == used );
    REQUIRE( back.id == cfg.id );
    REQUIRE( back.name == cfg.name );
    REQUIRE( back.channels == cfg.channels );
    REQUIRE( back.origin.x == cfg.origin.x );
    REQUIRE( back.origin.y == cfg.origin.y );
}

TEST_CASE( "BUFFER 族容量不足被拒绝", "[yypack][buffer]" )
{
    BinaryDeviceConfig cfg { 7, "cam0", { 1, 2, 3 }, { 4, 5 } };

    uint8_t small[ 4 ] = { 0 };
    size_t  used      = 0;
    REQUIRE_FALSE( yy::buffer::write( cfg, small, sizeof( small ), &used ) );
}

TEST_CASE( "BUFFER 族截断数据解析失败", "[yypack][buffer]" )
{
    BinaryDeviceConfig cfg { 7, "cam0", { 1, 2, 3 }, { 4, 5 } };

    uint8_t mem[ 256 ] = { 0 };
    size_t  used = 0;
    REQUIRE( yy::buffer::write( cfg, mem, sizeof( mem ), &used ) );

    // 只给一半数据，读取必须失败而不是越界
    BinaryDeviceConfig back;
    REQUIRE_FALSE( yy::buffer::read( back, mem, used / 2, nullptr ) );
}

TEST_CASE( "BUFFER 族面向对象写法", "[yypack][buffer]" )
{
    BinaryDeviceConfig cfg { 9, "cam1", { 7 }, { 1, 2 } };

    uint8_t mem[ 256 ] = { 0 };
    yy::BufferWriter writer( mem, sizeof( mem ) );
    writer << cfg;
    REQUIRE( writer.ok() );
    REQUIRE( writer.written() > 0 );

    yy::BufferReader reader( mem, writer.written() );
    BinaryDeviceConfig back;
    reader >> back;
    REQUIRE( reader.ok() );
    REQUIRE( back.id == 9 );
    REQUIRE( back.name == "cam1" );
}

TEST_CASE( "STREAM 族连续读写", "[yypack][stream]" )
{
    BinaryDeviceConfig a { 1, "a", { 1 }, { 2, 3 } };
    BinaryDeviceConfig b { 2, "b", { 2 }, { 3, 4 } };

    yy::DataStream ds;
    ds.writeHeader();
    REQUIRE( ds.write( a ) );
    REQUIRE( ds.write( b ) );

    yy::DataStream in( ds.data() );
    REQUIRE( in.readHeader() );

    BinaryDeviceConfig ra;
    BinaryDeviceConfig rb;
    REQUIRE( in.read( ra ) );
    REQUIRE( in.read( rb ) );
    REQUIRE( ra.id == 1 );
    REQUIRE( ra.name == "a" );
    REQUIRE( rb.id == 2 );
    REQUIRE( rb.channels == std::vector<int>{ 2 } );
}

TEST_CASE( "STREAM 族文件保存与载入", "[yypack][stream]" )
{
    const std::string path = "test_yypack_binary_tmp.bin";

    BinaryDeviceConfig cfg { 5, "disk", { 3, 4 }, { 5, 6 } };

    yy::DataStream ds;
    ds.writeHeader();
    REQUIRE( ds.write( cfg ) );
    REQUIRE( ds.saveToFile( path ) );

    yy::DataStream in;
    REQUIRE( in.loadFromFile( path ) );
    REQUIRE( in.readHeader() );

    BinaryDeviceConfig back;
    REQUIRE( in.read( back ) );
    REQUIRE( back.id == 5 );
    REQUIRE( back.name == "disk" );
    REQUIRE( back.channels == std::vector<int>{ 3, 4 } );

    std::remove( path.c_str() );
}

TEST_CASE( "STREAM 族成员自定义编解码", "[yypack][stream]" )
{
    BinaryHeader h { 300, 42 };

    yy::DataStream ds;
    REQUIRE( ds.write( h ) );

    yy::DataStream in( ds.data() );
    BinaryHeader back { 0, 0 };
    REQUIRE( in.read( back ) );
    REQUIRE( back.id == 300 );
    REQUIRE( back.size == 42 );
}

TEST_CASE( "BUFFER 族成员自定义编解码", "[yypack][buffer]" )
{
    BinaryHeader h { 300, 42 };

    uint8_t mem[ 64 ] = { 0 };
    size_t  used = 0;
    REQUIRE( yy::buffer::write( h, mem, sizeof( mem ), &used ) );

    BinaryHeader back { 0, 0 };
    REQUIRE( yy::buffer::read( back, mem, used, nullptr ) );
    REQUIRE( back.id == 300 );
    REQUIRE( back.size == 42 );
}

TEST_CASE( "BUFFER 与 STREAM 两族元数据互相独立", "[yypack][buffer][stream]" )
{
    REQUIRE( yy::detail::is_yypack_buffer<BinaryDeviceConfig>::value );
    REQUIRE( yy::detail::is_yypack_stream<BinaryDeviceConfig>::value );
    REQUIRE( !yy::detail::is_yypack_buffer<int>::value );
    REQUIRE( !yy::detail::is_yypack_stream<int>::value );
}

// 同一类型同时声明 BUFFER 与 STREAM 两族：两族元数据必须彼此独立，
// 成员顺序可以不同，且各自往返正确
struct BinaryBoth
{
    int         a;
    std::string b;
};
YY_PACK_BUFFER( BinaryBoth, a, b );
YY_PACK_STREAM( BinaryBoth, b, a );

TEST_CASE( "BUFFER 与 STREAM 两族元数据独立", "[yypack][buffer][stream]" )
{
    BinaryBoth x { 1, "zz" };

    // BUFFER 路径：按 BufferFields 顺序 (a, b)
    uint8_t mem[ 64 ] = { 0 };
    size_t  used = 0;
    REQUIRE( yy::buffer::write( x, mem, sizeof( mem ), &used ) );

    // STREAM 路径：按 StreamFields 顺序 (b, a)
    yy::DataStream ds;
    REQUIRE( ds.write( x ) );

    // 两族写出的字节布局不同（成员顺序不同），但都能正确往返
    REQUIRE( used == ds.size() );
    REQUIRE( std::memcmp( mem, ds.dataPtr(), used ) != 0 );

    BinaryBoth backBuffer {};
    REQUIRE( yy::buffer::read( backBuffer, mem, used, nullptr ) );
    REQUIRE( backBuffer.a == 1 );
    REQUIRE( backBuffer.b == "zz" );

    yy::DataStream in( ds.dataPtr(), ds.size() );
    BinaryBoth backStream {};
    REQUIRE( in.read( backStream ) );
    REQUIRE( backStream.a == 1 );
    REQUIRE( backStream.b == "zz" );
}
