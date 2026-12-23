/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   hash 模块单测：MD5 / SHA1 / SHA256 标准向量与流式一致性
 * @file    test_hash.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/YHash.h"

#include "catch.hpp"

TEST_CASE( "md5 standard vectors (RFC 1321)" )
{
    CHECK( yy::YMd5::hex( "", 0 ) == "d41d8cd98f00b204e9800998ecf8427e" );
    CHECK( yy::YMd5::hex( "a", 1 ) == "0cc175b9c0f1b6a831c399e269772661" );
    CHECK( yy::YMd5::hex( "abc", 3 ) == "900150983cd24fb0d6963f7d28e17f72" );
    CHECK( yy::YMd5::hex( "message digest", 14 )
           == "f96b697d7cb7938d525a2f31aaf161d0" );
    CHECK( yy::YMd5::hex( "abcdefghijklmnopqrstuvwxyz", 26 )
           == "c3fcd3d76192e4007dfb496cca67e13b" );
    CHECK( yy::YMd5::hex( "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
                         "0123456789",
                         62 )
           == "d174ab98d277d9f5a5611c2c9f419d9f" );
    CHECK( yy::YMd5::hex( "1234567890123456789012345678901234567890"
                         "1234567890123456789012345678901234567890",
                         80 )
           == "57edf4a22be3c955ac49da2e2107b67a" );
}

TEST_CASE( "sha1 standard vectors (RFC 3174)" )
{
    CHECK( yy::YSha1::hex( "", 0 )
           == "da39a3ee5e6b4b0d3255bfef95601890afd80709" );
    CHECK( yy::YSha1::hex( "abc", 3 )
           == "a9993e364706816aba3e25717850c26c9cd0d89d" );
    CHECK( yy::YSha1::hex(
               "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56 )
           == "84983e441c3bd26ebaae4aa1f95129e5e54670f1" );
    CHECK( yy::YSha1::hex( "The quick brown fox jumps over the lazy dog", 43 )
           == "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12" );

    // 一百万个 'a'（分 1000 次、每次 1000 字节灌入）
    const std::string block( 1000, 'a' );
    yy::YSha1 sha1;
    for ( int i = 0; i < 1000; ++i )
    {
        sha1.update( block.data(), block.size() );
    }
    CHECK( sha1.hex() == "34aa973cd4c4daa4f61eeb2bdbad27316534016f" );
}

TEST_CASE( "sha256 standard vectors (FIPS 180-4)" )
{
    CHECK(
        yy::YSha256::hex( "", 0 )
        == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );
    CHECK(
        yy::YSha256::hex( "abc", 3 )
        == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
    CHECK(
        yy::YSha256::hex(
            "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56 )
        == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" );
    CHECK(
        yy::YSha256::hex( "The quick brown fox jumps over the lazy dog", 43 )
        == "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592" );
}

TEST_CASE( "streaming update equals one-shot digest" )
{
    // 覆盖跨块边界的各种消息长度（64 字节块前后）
    const std::string messages[] = {
        "",
        "a",
        "abc",
        std::string( 63, 'x' ),
        std::string( 64, 'x' ),
        std::string( 65, 'x' ),
        std::string( 127, 'y' ),
        std::string( 128, 'y' ),
        std::string( 129, 'y' ),
        std::string( 200, 'z' ),
    };
    const size_t chunk_sizes[] = { 1, 3, 7, 64, 100 };

    for ( const auto& msg : messages )
    {
        // 一次性结果
        std::string md5_expect    = yy::YMd5::hex( msg.data(), msg.size() );
        std::string sha1_expect   = yy::YSha1::hex( msg.data(), msg.size() );
        std::string sha256_expect = yy::YSha256::hex( msg.data(), msg.size() );

        for ( size_t chunk : chunk_sizes )
        {
            yy::YMd5 md5;
            yy::YSha1 sha1;
            yy::YSha256 sha256;
            size_t pos = 0;
            while ( pos < msg.size() )
            {
                size_t n = ( msg.size() - pos < chunk ) ? ( msg.size() - pos )
                                                        : chunk;
                md5.update( msg.data() + pos, n );
                sha1.update( msg.data() + pos, n );
                sha256.update( msg.data() + pos, n );
                pos += n;
            }
            INFO( "msg size=" << msg.size() << ", chunk=" << chunk );
            CHECK( md5.hex() == md5_expect );
            CHECK( sha1.hex() == sha1_expect );
            CHECK( sha256.hex() == sha256_expect );
        }
    }
}

TEST_CASE( "digest and hex output forms" )
{
    yy::YSha256 sha256;
    sha256.update( "abc", 3 );
    std::string raw = sha256.final();
    CHECK( raw.size() == 32 );           // 原始摘要 32 字节
    CHECK( sha256.hex().size() == 64 );  // hex 字符串 64 字符
    CHECK(
        sha256.hex()
        == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );

    // final() 缓存语义：重复调用结果一致
    CHECK( sha256.final() == raw );
    CHECK( sha256.hex() == yy::YSha256::hex( "abc", 3 ) );

    // 小写校验
    std::string hex = sha256.hex();
    bool lower      = true;
    for ( char c : hex )
    {
        lower = lower && !( ( c >= 'A' ) && ( c <= 'Z' ) );
    }
    CHECK( lower );
}

TEST_CASE( "reset and reuse" )
{
    yy::YMd5 md5;
    md5.update( "abc", 3 );
    CHECK( md5.hex() == "900150983cd24fb0d6963f7d28e17f72" );

    md5.reset();
    CHECK( md5.hex() == "d41d8cd98f00b204e9800998ecf8427e" );  // 空输入摘要

    md5.update( "a", 1 );
    md5.update( "b", 1 );
    md5.update( "c", 1 );
    CHECK( md5.hex() == "900150983cd24fb0d6963f7d28e17f72" );

    // final() 后再次 update 开始新一轮
    md5.update( "abc", 3 );
    CHECK( md5.hex() == "900150983cd24fb0d6963f7d28e17f72" );

    // digest 与 hex 静态方法一致性：digest 字节串手动 hex 编码后 == hex() 输出
    std::string raw16 = yy::YMd5::digest( "abc", 3 );
    CHECK( raw16.size() == 16 );
    std::string manual_hex;
    const char* digits = "0123456789abcdef";
    for ( size_t i = 0; i < raw16.size(); ++i )
    {
        unsigned char c = static_cast<unsigned char>( raw16[ i ] );
        manual_hex.push_back( digits[ c >> 4 ] );
        manual_hex.push_back( digits[ c & 0x0F ] );
    }
    CHECK( manual_hex == "900150983cd24fb0d6963f7d28e17f72" );
    CHECK( manual_hex == yy::YMd5::hex( "abc", 3 ) );
}

TEST_CASE( "null and zero-length input tolerated" )
{
    yy::YMd5 md5;
    md5.update( nullptr, 0 );
    md5.update( "abc", 0 );
    CHECK( md5.hex() == "d41d8cd98f00b204e9800998ecf8427e" );
    CHECK( yy::YSha1::digest( nullptr, 0 ).size() == 20 );
    CHECK( yy::YSha256::digest( nullptr, 0 ).size() == 32 );
}
