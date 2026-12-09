/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   校验和单测：CRC32 / CRC16-CCITT / CRC16-Modbus / Adler32 的
 *          标准校验串 "123456789" 检查值，以及流式（分块）一致性
 * @file    test_checksum.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <string>

#include "yy/checksum.h"

#include "catch.hpp"

TEST_CASE( "crc32 standard check value" )
{
    // 校验串 "123456789" 的标准 CRC32 = 0xCBF43926（zlib/PNG/Ethernet）
    CHECK( yy::crc32( "123456789", 9 ) == 0xCBF43926u );
    // 空串 = 0
    CHECK( yy::crc32( "", 0 ) == 0x00000000u );
    // nullptr / 0 长度安全
    CHECK( yy::crc32( nullptr, 0 ) == 0x00000000u );
}

TEST_CASE( "crc16-ccitt-false standard check value" )
{
    // poly=0x1021 init=0xFFFF 不反射："123456789" => 0x29B1
    CHECK( yy::crc16Ccitt( "123456789", 9 ) == 0x29B1u );
    // 空串 = 初始值 0xFFFF
    CHECK( yy::crc16Ccitt( "", 0 ) == 0xFFFFu );
}

TEST_CASE( "crc16-modbus standard check value" )
{
    // poly=0xA001 反射 init=0xFFFF："123456789" => 0x4B37
    CHECK( yy::crc16Modbus( "123456789", 9 ) == 0x4B37u );
    CHECK( yy::crc16Modbus( "", 0 ) == 0xFFFFu );
}

TEST_CASE( "adler32 standard check value" )
{
    // "123456789" => 0x091E01DE；空串 => 0x00000001
    CHECK( yy::adler32( "123456789", 9 ) == 0x091E01DEu );
    CHECK( yy::adler32( "", 0 ) == 0x00000001u );
}

TEST_CASE( "streaming checksum equals one-shot" )
{
    const std::string msg =
        "The quick brown fox jumps over the lazy dog. "
        "Padding to cross many block boundaries for adler32 modulo test. "
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. "
        "Sed do eiusmod tempor incididunt ut labore et dolore magna aliqua.";
    const size_t chunks[] = { 1, 2, 3, 7, 16, 64, 100, 255 };

    const uint32_t crc32_whole   = yy::crc32( msg.data(), msg.size() );
    const uint16_t ccitt_whole   = yy::crc16Ccitt( msg.data(), msg.size() );
    const uint16_t modbus_whole  = yy::crc16Modbus( msg.data(), msg.size() );
    const uint32_t adler_whole   = yy::adler32( msg.data(), msg.size() );

    for ( size_t chunk : chunks )
    {
        uint32_t c32 = 0;
        uint16_t cc  = 0xFFFF;
        uint16_t mb  = 0xFFFF;
        uint32_t ad  = 1;
        size_t pos   = 0;
        while ( pos < msg.size() )
        {
            size_t n = ( msg.size() - pos < chunk ) ? ( msg.size() - pos ) : chunk;
            c32 = yy::crc32( msg.data() + pos, n, c32 );
            cc  = yy::crc16Ccitt( msg.data() + pos, n, cc );
            mb  = yy::crc16Modbus( msg.data() + pos, n, mb );
            ad  = yy::adler32( msg.data() + pos, n, ad );
            pos += n;
        }
        INFO( "chunk=" << chunk );
        CHECK( c32 == crc32_whole );
        CHECK( cc == ccitt_whole );
        CHECK( mb == modbus_whole );
        CHECK( ad == adler_whole );
    }
}

TEST_CASE( "checksum concatenation property" )
{
    // 分段累计 = 整串一次性计算（验证 init/xor 语义在流式下自洽）
    const std::string a = "12345";
    const std::string b = "6789";
    const std::string whole = a + b;

    uint32_t c = yy::crc32( a.data(), a.size() );
    c          = yy::crc32( b.data(), b.size(), c );
    CHECK( c == yy::crc32( whole.data(), whole.size() ) );

    uint32_t ad = yy::adler32( a.data(), a.size() );
    ad          = yy::adler32( b.data(), b.size(), ad );
    CHECK( ad == yy::adler32( whole.data(), whole.size() ) );
}
