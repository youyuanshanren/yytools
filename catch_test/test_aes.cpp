/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   AES 加解密单测：FIPS-197 官方测试向量 + CTR/CFB 往返
 * @file    test_aes.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstring>
#include <vector>

#include "yy/YAes.h"

#include "catch.hpp"

using namespace yy;

namespace {

const uint8_t aes128_key[ 16 ] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
                                    0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d,
                                    0x0e, 0x0f };
const uint8_t aes128_pt[ 16 ] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66,
                                  0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd,
                                  0xee, 0xff };
const uint8_t aes128_ct[ 16 ] = { 0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04,
                                  0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4,
                                  0xc5, 0x5a };

}  // namespace

TEST_CASE( "aes encrypt block FIPS-197 AES-128" )
{
    uint8_t out[ 16 ];
    bool ok = YAes::aesEncryptBlock( aes128_key, 16, aes128_pt, out );
    CHECK( ok );
    CHECK( std::memcmp( out, aes128_ct, 16 ) == 0 );
}

TEST_CASE( "aes decrypt block round-trip" )
{
    uint8_t dec[ 16 ];
    bool ok = YAes::aesDecryptBlock( aes128_key, 16, aes128_ct, dec );
    CHECK( ok );
    CHECK( std::memcmp( dec, aes128_pt, 16 ) == 0 );
}

TEST_CASE( "aes CTR round-trip" )
{
    uint8_t key[ 16 ] = { 0 };
    uint8_t iv[ 16 ] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10 };
    std::vector<uint8_t> plaintext = { 'H', 'e', 'l', 'l', 'o', ',', ' ', 'W',
                                       'o', 'r', 'l', 'd', '!', 0 };
    std::vector<uint8_t> ciphertext( plaintext.size() );
    std::vector<uint8_t> decrypted( plaintext.size() );

    bool ok = YAes::aesCtrCrypt( key, 16, iv, plaintext.data(), plaintext.size(),
                                 ciphertext.data() );
    CHECK( ok );
    bool ok2 = YAes::aesCtrCrypt( key, 16, iv, ciphertext.data(),
                                  ciphertext.size(), decrypted.data() );
    CHECK( ok2 );
    CHECK( std::memcmp( plaintext.data(), decrypted.data(), plaintext.size() )
           == 0 );
}

TEST_CASE( "aes CFB encrypt/decrypt round-trip" )
{
    uint8_t key[ 16 ] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                          0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10 };
    uint8_t iv[ 16 ] = { 0 };
    std::vector<uint8_t> plaintext = { 'T', 'e', 's', 't', ' ', 'C', 'F', 'B',
                                       0 };
    std::vector<uint8_t> ciphertext( plaintext.size() );
    std::vector<uint8_t> decrypted( plaintext.size() );

    bool ok = YAes::aesCfbEncrypt( key, 16, iv, plaintext.data(),
                                   plaintext.size(), ciphertext.data() );
    CHECK( ok );
    bool ok2 = YAes::aesCfbDecrypt( key, 16, iv, ciphertext.data(),
                                    ciphertext.size(), decrypted.data() );
    CHECK( ok2 );
    CHECK( std::memcmp( plaintext.data(), decrypted.data(), plaintext.size() )
           == 0 );
}

TEST_CASE( "aes invalid key length returns false" )
{
    uint8_t out[ 16 ];
    bool ok = YAes::aesEncryptBlock( aes128_key, 15, aes128_pt, out );
    CHECK_FALSE( ok );
    ok = YAes::aesEncryptBlock( aes128_key, 17, aes128_pt, out );
    CHECK_FALSE( ok );
}

TEST_CASE( "aes random iv is 16 bytes" )
{
    uint8_t iv[ 16 ];
    YAes::aesRandomIv( iv );
    bool allZero = true;
    for ( int i = 0; i < 16; ++i )
    {
        if ( iv[ i ] != 0 )
        {
            allZero = false;
        }
    }
    CHECK_FALSE( allZero );
}
