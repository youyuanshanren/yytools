/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   hash_fast 单测：xxHash32/64 官方向量与流式一致性、
 *          MurmurHash3 x86_32 / x64_128 参考值
 * @file    test_hash_fast.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 期望值来源：
 * - 空串 xxHash 为官方文档给出的标准向量；
 * - 其余向量与独立 Python 参考实现逐条比对一致，
 *   其中 MurmurHash3("foo") 同时与 mmh3 官方输出一致。
 ************************************************************************/
#include <cstdint>
#include <string>

#include "yy/YHashFast.h"

#include "catch.hpp"

TEST_CASE( "xxHash32 official and reference vectors" )
{
    using yy::xxHash32;
    // 官方向量：空串 seed=0
    CHECK( xxHash32( "", 0 ) == 0x02CC5D05u );
    CHECK( xxHash32( nullptr, 0 ) == 0x02CC5D05u );
    CHECK( xxHash32( "a", 1 ) == 0x550D7456u );
    CHECK( xxHash32( "abc", 3 ) == 0x32D153FFu );
    CHECK( xxHash32( "hello", 5 ) == 0xFB0077F9u );
    CHECK( xxHash32( "Hello, world!", 13 ) == 0x31B7405Du );
    CHECK( xxHash32( "The quick brown fox jumps over the lazy dog", 43 )
           == 0xE85EA4DEu );

    // 种子参与计算
    CHECK( xxHash32( "", 0, 1 ) != 0x02CC5D05u );
    CHECK( xxHash32( "abc", 3, 7 ) != xxHash32( "abc", 3 ) );
}

TEST_CASE( "xxHash64 official and reference vectors" )
{
    using yy::xxHash64;
    // 官方向量：空串 seed=0
    CHECK( xxHash64( "", 0 ) == 0xEF46DB3751D8E999ULL );
    CHECK( xxHash64( nullptr, 0 ) == 0xEF46DB3751D8E999ULL );
    CHECK( xxHash64( "a", 1 ) == 0xD24EC4F1A98C6E5BULL );
    CHECK( xxHash64( "abc", 3 ) == 0x44BC2CF5AD770999ULL );
    CHECK( xxHash64( "hello", 5 ) == 0x26C7827D889F6DA3ULL );
    CHECK( xxHash64( "Hello, world!", 13 ) == 0xF58336A78B6F9476ULL );
    CHECK( xxHash64( "The quick brown fox jumps over the lazy dog", 43 )
           == 0x0B242D361FDA71BCULL );

    CHECK( xxHash64( "", 0, 1 ) != 0xEF46DB3751D8E999ULL );
}

TEST_CASE( "MurmurHash3 x86_32 reference vectors" )
{
    using yy::murmurHash3_x86_32;
    CHECK( murmurHash3_x86_32( "", 0 ) == 0u );
    CHECK( murmurHash3_x86_32( "a", 1 ) == 0x3C2569B2u );
    CHECK( murmurHash3_x86_32( "abc", 3 ) == 0xB3DD93FAu );
    CHECK( murmurHash3_x86_32( "hello", 5 ) == 0x248BFA47u );
    CHECK( murmurHash3_x86_32( "Hello, world!", 13 ) == 0xC0363E43u );
    // mmh3.hash("foo") == -156908512（有符号）== 0xF6A5C420
    CHECK( murmurHash3_x86_32( "foo", 3 ) == 0xF6A5C420u );
    CHECK( murmurHash3_x86_32( "The quick brown fox jumps over the lazy dog",
                               43 )
           == 0x2E4FF723u );
}

TEST_CASE( "MurmurHash3 x64_128 reference vectors" )
{
    using yy::murmurHash3_x64_128;
    uint64_t h1 = 0;
    uint64_t h2 = 0;

    // mmh3.hash64("foo") == (-2129773440516405919, 9128664383759220103)
    murmurHash3_x64_128( "foo", 3, 0, h1, h2 );
    CHECK( h1 == 16316970633193145697ULL );
    CHECK( h2 == 9128664383759220103ULL );

    murmurHash3_x64_128( "", 0, 0, h1, h2 );
    CHECK( h1 == 0u );
    CHECK( h2 == 0u );

    // seed 参与计算
    uint64_t s1 = 0;
    uint64_t s2 = 0;
    murmurHash3_x64_128( "foo", 3, 1, s1, s2 );
    CHECK( s1 != 16316970633193145697ULL );
}

TEST_CASE( "xxHash streaming equals one-shot for every chunk size" )
{
    std::string data;
    data.reserve( 1000 );
    for ( int i = 0; i < 1000; ++i )
    {
        data.push_back( static_cast<char>( ( i * 7 + 3 ) & 0xFF ) );
    }

    const uint32_t one32 = yy::xxHash32( data.data(), data.size(), 42 );
    const uint64_t one64 = yy::xxHash64( data.data(), data.size(), 42 );

    for ( size_t chunk = 1; chunk <= 40; ++chunk )
    {
        yy::YXxHash32 a( 42 );
        yy::YXxHash64 b( 42 );
        for ( size_t pos = 0; pos < data.size(); pos += chunk )
        {
            const size_t n =
                ( pos + chunk <= data.size() ) ? chunk : ( data.size() - pos );
            a.update( data.data() + pos, n );
            b.update( data.data() + pos, n );
        }
        INFO( "chunk=" << chunk );
        CHECK( a.digest() == one32 );
        CHECK( b.digest() == one64 );
        // digest 不改状态，可重复调用
        CHECK( a.digest() == one32 );
        CHECK( b.digest() == one64 );
    }

    // 逐字节灌入也必须一致
    yy::YXxHash32 c( 42 );
    yy::YXxHash64 d( 42 );
    for ( char ch : data )
    {
        c.update( &ch, 1 );
        d.update( &ch, 1 );
    }
    CHECK( c.digest() == one32 );
    CHECK( d.digest() == one64 );

    // reset 之后重新计算
    c.reset( 42 );
    d.reset( 42 );
    c.update( data.data(), data.size() );
    d.update( data.data(), data.size() );
    CHECK( c.digest() == one32 );
    CHECK( d.digest() == one64 );
}

TEST_CASE( "xxHash 16/32 byte boundary lengths" )
{
    // 覆盖 xxHash32 的 16 字节分块与 xxHash64 的 32 字节分块边界
    std::string data;
    for ( int i = 0; i < 96; ++i )
    {
        data.push_back( static_cast<char>( i * 13 + 5 ) );
        const size_t n = data.size();
        yy::YXxHash32 a;
        yy::YXxHash64 b;
        a.update( data.data(), n );
        b.update( data.data(), n );
        CHECK( a.digest() == yy::xxHash32( data.data(), n ) );
        CHECK( b.digest() == yy::xxHash64( data.data(), n ) );
    }
}
