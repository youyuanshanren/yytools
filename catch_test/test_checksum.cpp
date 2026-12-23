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
#include <cstring>
#include <string>

#include "yy/YChecksum.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "crc32 standard check value" )
{
    // 校验串 "123456789" 的标准 CRC32 = 0xCBF43926（zlib/PNG/Ethernet）
    CHECK( YChecksum::crc32( "123456789", 9 ) == 0xCBF43926u );
    // 空串 = 0
    CHECK( YChecksum::crc32( "", 0 ) == 0x00000000u );
    // nullptr / 0 长度安全
    CHECK( YChecksum::crc32( nullptr, 0 ) == 0x00000000u );
}

TEST_CASE( "crc32 streaming consistency" )
{
    // 流式：分块传入，结果应与一次性传入一致
    const char* data = "The quick brown fox jumps over the lazy dog";
    size_t len = std::strlen( data );
    uint32_t whole = YChecksum::crc32( data, len );
    uint32_t part1 = YChecksum::crc32( data, len / 2 );
    uint32_t part2 = YChecksum::crc32( data + len / 2, len - len / 2, part1 );
    CHECK( whole == part2 );
}

TEST_CASE( "crc16 ccitt standard check value" )
{
    // 校验串 "123456789" 的标准 CRC16-CCITT-FALSE = 0x29B1
    CHECK( YChecksum::crc16Ccitt( "123456789", 9 ) == 0x29B1 );
    // 空串 = 0xFFFF（init 值）
    CHECK( YChecksum::crc16Ccitt( "", 0 ) == 0xFFFF );
}

TEST_CASE( "crc16 modbus standard check value" )
{
    // 校验串 "123456789" 的标准 CRC16-Modbus = 0x4B37
    CHECK( YChecksum::crc16Modbus( "123456789", 9 ) == 0x4B37 );
    // 空串 = 0xFFFF
    CHECK( YChecksum::crc16Modbus( "", 0 ) == 0xFFFF );
}

TEST_CASE( "adler32 standard check value" )
{
    // 校验串 "123456789" 的标准 Adler32 = 0x091E01DE
    CHECK( YChecksum::adler32( "123456789", 9 ) == 0x091E01DEu );
    // 空串 = 0x00000001
    CHECK( YChecksum::adler32( "", 0 ) == 0x00000001u );
    // nullptr / 0 长度安全
    CHECK( YChecksum::adler32( nullptr, 0 ) == 0x00000001u );
}

TEST_CASE( "adler32 streaming consistency" )
{
    const char* data = "Wikipedia";
    size_t len = std::strlen( data );
    uint32_t whole = YChecksum::adler32( data, len );
    uint32_t part1 = YChecksum::adler32( data, 3 );
    uint32_t part2 = YChecksum::adler32( data + 3, len - 3, part1 );
    CHECK( whole == part2 );
}
