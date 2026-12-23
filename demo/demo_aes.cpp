/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   AES 加解密演示：FIPS-197 测试向量 + CTR/CFB
 * @file    demo_aes.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

#include "yy/YAes.h"

using namespace yy;

int main()
{
    std::cout << "=== YAes demo ===" << std::endl;

    // FIPS-197 AES-128 测试向量
    uint8_t key[ 16 ] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                          0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f };
    uint8_t pt[ 16 ] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                         0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff };
    uint8_t ct[ 16 ];

    bool ok = YAes::aesEncryptBlock( key, 16, pt, ct );
    std::cout << "  aesEncryptBlock: " << ( ok ? "ok" : "failed" ) << std::endl;
    std::cout << "  ciphertext: ";
    for ( int i = 0; i < 16; ++i )
    {
        std::printf( "%02x", ct[ i ] );
    }
    std::cout << std::endl;

    // 解密验证
    uint8_t dec[ 16 ];
    ok = YAes::aesDecryptBlock( key, 16, ct, dec );
    std::cout << "  aesDecryptBlock: " << ( ok ? "ok" : "failed" ) << std::endl;
    std::cout << "  round-trip: " << ( std::memcmp( pt, dec, 16 ) == 0 ? "match" : "mismatch" )
              << std::endl;

    // CTR 模式
    uint8_t iv[ 16 ] = { 0 };
    std::string plaintext = "Hello, AES CTR mode!";
    std::vector<uint8_t> ciphertext( plaintext.size() );
    ok = YAes::aesCtrCrypt( key, 16, iv,
                            reinterpret_cast<const uint8_t*>( plaintext.data() ),
                            plaintext.size(), ciphertext.data() );
    std::cout << "  aesCtrCrypt encrypt: " << ( ok ? "ok" : "failed" ) << std::endl;

    std::vector<uint8_t> decrypted( plaintext.size() );
    ok = YAes::aesCtrCrypt( key, 16, iv, ciphertext.data(), ciphertext.size(),
                            decrypted.data() );
    std::cout << "  aesCtrCrypt decrypt: " << ( ok ? "ok" : "failed" ) << std::endl;
    std::cout << "  plaintext: "
              << std::string( reinterpret_cast<char*>( decrypted.data() ),
                              decrypted.size() )
              << std::endl;

    // 随机 IV
    uint8_t randomIv[ 16 ];
    YAes::aesRandomIv( randomIv );
    std::cout << "  aesRandomIv: ";
    for ( int i = 0; i < 16; ++i )
    {
        std::printf( "%02x", randomIv[ i ] );
    }
    std::cout << std::endl;

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
