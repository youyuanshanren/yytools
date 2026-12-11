/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_aes.cpp
 * @file    test_aes.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：FIPS-197 官方分组向量（128/192/256）、CTR/CFB 往返、
 *       非整块长度、参数非法路径。
 ************************************************************************/

#include <cstdint>
#include <string>
#include <vector>

#include "yy/aes.h"

#include "catch.hpp"

namespace {

std::vector<uint8_t> hexToBytes( const std::string& hex )
{
    std::vector<uint8_t> out;
    out.reserve( hex.size() / 2 );
    for ( size_t i = 0; i + 1 < hex.size(); i += 2 )
    {
        out.push_back( static_cast<uint8_t>(
            std::stoi( hex.substr( i, 2 ), nullptr, 16 ) ) );
    }
    return out;
}

std::string bytesToHex( const uint8_t* data, size_t len )
{
    static const char* digits = "0123456789abcdef";
    std::string        out;
    out.reserve( len * 2 );
    for ( size_t i = 0; i < len; ++i )
    {
        out.push_back( digits[ data[ i ] >> 4 ] );
        out.push_back( digits[ data[ i ] & 0x0F ] );
    }
    return out;
}

}  // namespace

TEST_CASE( "aes fips-197 block vectors" )
{
    const std::string plainHex = "00112233445566778899aabbccddeeff";
    const auto        plain    = hexToBytes( plainHex );

    struct Case
    {
        const char* key;
        const char* cipher;
    };

    const Case cases[] = {
        { "000102030405060708090a0b0c0d0e0f",
          "69c4e0d86a7b0430d8cdb78070b4c55a" },
        { "000102030405060708090a0b0c0d0e0f1011121314151617",
          "dda97ca4864cdfe06eaf70a0ec0d7191" },
        { "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
          "8ea2b7ca516745bfeafc49904b496089" },
    };

    for ( const auto& c : cases )
    {
        const auto key = hexToBytes( c.key );
        REQUIRE( key.size() >= 16 );

        uint8_t enc[ 16 ] = { 0 };
        CHECK( yy::aesEncryptBlock( key.data(), key.size(), plain.data(), enc ) );
        CHECK( bytesToHex( enc, 16 ) == c.cipher );

        uint8_t dec[ 16 ] = { 0 };
        CHECK( yy::aesDecryptBlock( key.data(), key.size(), enc, dec ) );
        CHECK( bytesToHex( dec, 16 ) == plainHex );
    }
}

TEST_CASE( "aes ctr roundtrip" )
{
    std::vector<uint8_t> key( 32, 0x11 );
    uint8_t              iv[ 16 ];
    for ( size_t i = 0; i < 16; ++i )
    {
        iv[ i ] = static_cast<uint8_t>( i );
    }

    const std::string plain =
        "The quick brown fox jumps over the lazy dog. 0123456789";
    std::vector<uint8_t> enc( plain.size() );
    std::vector<uint8_t> dec( plain.size() );

    CHECK( yy::aesCtrCrypt( key.data(),
                            key.size(),
                            iv,
                            reinterpret_cast<const uint8_t*>( plain.data() ),
                            plain.size(),
                            enc.data() ) );
    CHECK( enc != std::vector<uint8_t>( plain.begin(), plain.end() ) );

    CHECK( yy::aesCtrCrypt( key.data(),
                            key.size(),
                            iv,
                            enc.data(),
                            enc.size(),
                            dec.data() ) );
    CHECK( std::string( dec.begin(), dec.end() ) == plain );
}

TEST_CASE( "aes cfb roundtrip" )
{
    std::vector<uint8_t> key( 24, 0x22 );
    uint8_t              iv[ 16 ] = { 0 };
    iv[ 15 ]                     = 1;

    const std::string    plain = "CFB-128 流式模式，长度不是 16 的整数倍。";
    std::vector<uint8_t> enc( plain.size() );
    std::vector<uint8_t> dec( plain.size() );

    CHECK( yy::aesCfbEncrypt( key.data(),
                              key.size(),
                              iv,
                              reinterpret_cast<const uint8_t*>( plain.data() ),
                              plain.size(),
                              enc.data() ) );
    CHECK( yy::aesCfbDecrypt( key.data(),
                              key.size(),
                              iv,
                              enc.data(),
                              enc.size(),
                              dec.data() ) );
    CHECK( std::string( dec.begin(), dec.end() ) == plain );

    // 同一 key/iv/明文必须得到同一密文（CFB 是确定性的）
    std::vector<uint8_t> enc2( plain.size() );
    CHECK( yy::aesCfbEncrypt( key.data(),
                              key.size(),
                              iv,
                              reinterpret_cast<const uint8_t*>( plain.data() ),
                              plain.size(),
                              enc2.data() ) );
    CHECK( enc == enc2 );
}

TEST_CASE( "aes invalid arguments" )
{
    uint8_t key[ 32 ]  = { 0 };
    uint8_t iv[ 16 ]   = { 0 };
    uint8_t block[ 16 ] = { 0 };
    uint8_t out[ 16 ]  = { 0 };

    CHECK_FALSE( yy::aesEncryptBlock( nullptr, 16, block, out ) );
    CHECK_FALSE( yy::aesEncryptBlock( key, 15, block, out ) );
    CHECK_FALSE( yy::aesEncryptBlock( key, 16, nullptr, out ) );
    CHECK_FALSE( yy::aesDecryptBlock( key, 16, block, nullptr ) );

    CHECK_FALSE( yy::aesCtrCrypt( nullptr, 16, iv, block, 16, out ) );
    CHECK_FALSE( yy::aesCtrCrypt( key, 16, nullptr, block, 16, out ) );
    CHECK_FALSE( yy::aesCtrCrypt( key, 16, iv, nullptr, 16, out ) );

    // inLen == 0 时允许空指针（空数据往返）
    CHECK( yy::aesCtrCrypt( key, 16, iv, nullptr, 0, nullptr ) );
}
