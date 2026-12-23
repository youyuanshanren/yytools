/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YEndian.cpp
 * @file    test_YEndian.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YEndian.h：16/32/64 位主机 <-> 网络转换、往返一致性、
 * store/load 原语、isBigEndian。
 ************************************************************************/

#include "yy/YEndian.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "YEndian roundtrip 16 bit" )
{
    const uint16_t v = 0x1234u;
    const uint16_t be = YEndian::toNetwork( v );
    const uint16_t back = YEndian::toHost( be );
    CHECK( back == v );

    // 大端序下数值不变（小端序下高低字节交换）
    if ( YEndian::isBigEndian() )
    {
        CHECK( be == v );
    }
    else
    {
        CHECK( be == 0x3412u );
    }
}

TEST_CASE( "YEndian roundtrip 32 bit" )
{
    const uint32_t v = 0x12345678u;
    const uint32_t be = YEndian::toNetwork( v );
    CHECK( YEndian::toHost( be ) == v );
    if ( !YEndian::isBigEndian() )
    {
        CHECK( be == 0x78563412u );
    }
}

TEST_CASE( "YEndian roundtrip 64 bit" )
{
    const uint64_t v = 0x0102030405060708ull;
    const uint64_t be = YEndian::toNetwork( v );
    CHECK( YEndian::toHost( be ) == v );
    if ( !YEndian::isBigEndian() )
    {
        CHECK( be == 0x0807060504030201ull );
    }
}

TEST_CASE( "YEndian store load primitives" )
{
    char buf[ 8 ] = { 0 };

    YEndian::store16( 0x1234u, buf );
    CHECK( YEndian::load16( buf ) == 0x1234u );

    YEndian::store32( 0x12345678u, buf );
    CHECK( YEndian::load32( buf ) == 0x12345678u );

    YEndian::store64( 0x0102030405060708ull, buf );
    CHECK( YEndian::load64( buf ) == 0x0102030405060708ull );
}

TEST_CASE( "YEndian store produces big endian memory layout" )
{
    // store16 无论主机字节序，内存序恒为大端：0x1234 → 12 34
    char buf[ 2 ] = { 0 };
    YEndian::store16( 0x1234u, buf );
    CHECK( static_cast<unsigned char>( buf[ 0 ] ) == 0x12u );
    CHECK( static_cast<unsigned char>( buf[ 1 ] ) == 0x34u );

    char buf4[ 4 ] = { 0 };
    YEndian::store32( 0x12345678u, buf4 );
    CHECK( static_cast<unsigned char>( buf4[ 0 ] ) == 0x12u );
    CHECK( static_cast<unsigned char>( buf4[ 1 ] ) == 0x34u );
    CHECK( static_cast<unsigned char>( buf4[ 2 ] ) == 0x56u );
    CHECK( static_cast<unsigned char>( buf4[ 3 ] ) == 0x78u );
}
