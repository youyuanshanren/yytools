/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   哈希 / Base64 / 文件加解密演示
 * @file    demo_hash_base64.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 演示内容：
 * 1. MD5 / SHA1 / SHA256 标准测试向量；
 * 2. 流式分段 update 与一次性摘要结果一致性；
 * 3. Base64 / Base64url / Base32 RFC 4648 标准向量编解码往返；
 * 4. 约 10MB 临时文件的 encrypt/decrypt 往返（含进度回调）。
 ************************************************************************/
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "yy/YBase64.h"
#include "yy/YFileCipher.h"
#include "yy/YHash.h"
#include "yy/YLibraryGuard.h"

namespace {

/// 简单 LCG 伪随机数生成器（保证跨平台演示数据一致）
uint32_t nextRand( uint32_t& seed )
{
    seed = seed * 1664525u + 1013904223u;
    return seed;
}

}  // namespace

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Hash / Base64 / YFileCipher Demo ===" << std::endl;

    // ---------------------------------------------------------------
    // 测试1: 标准测试向量（一次性静态方法）
    // ---------------------------------------------------------------
    std::cout << "\n[Test 1] One-shot standard test vectors" << std::endl;
    std::cout << "  MD5(\"\")                = " << yy::YMd5::hex( "", 0 )
              << std::endl;
    std::cout << "  MD5(\"abc\")             = " << yy::YMd5::hex( "abc", 3 )
              << std::endl;
    std::cout << "  SHA1(\"\")               = " << yy::YSha1::hex( "", 0 )
              << std::endl;
    std::cout << "  SHA1(\"abc\")            = " << yy::YSha1::hex( "abc", 3 )
              << std::endl;
    std::cout << "  SHA256(\"\")             = " << yy::YSha256::hex( "", 0 )
              << std::endl;
    std::cout << "  SHA256(\"abc\")          = " << yy::YSha256::hex( "abc", 3 )
              << std::endl;

    // ---------------------------------------------------------------
    // 测试2: 流式分段 update 与一次性结果一致
    // ---------------------------------------------------------------
    std::cout << "\n[Test 2] Streaming update equals one-shot" << std::endl;
    const char* msg = "The quick brown fox jumps over the lazy dog";
    size_t msg_len  = strlen( msg );

    yy::YMd5 md5;
    for ( size_t i = 0; i < msg_len; ++i )
    {
        md5.update( msg + i, 1 );  // 逐字节灌入
    }
    std::cout << "  MD5 byte-by-byte  = " << md5.hex() << std::endl;
    std::cout << "  MD5 one-shot      = " << yy::YMd5::hex( msg, msg_len )
              << std::endl;

    yy::YSha256 sha;
    size_t pos = 0;
    while ( pos < msg_len )
    {
        size_t chunk = ( msg_len - pos < 5 ) ? ( msg_len - pos )
                                             : 5;  // 5 字节分段
        sha.update( msg + pos, chunk );
        pos += chunk;
    }
    std::cout << "  SHA256 chunked(5) = " << sha.hex() << std::endl;
    std::cout << "  SHA256 one-shot   = " << yy::YSha256::hex( msg, msg_len )
              << std::endl;

    // ---------------------------------------------------------------
    // 测试3: Base64 RFC 4648 标准向量
    // ---------------------------------------------------------------
    std::cout << "\n[Test 3] Base64 RFC 4648 test vectors" << std::endl;
    const char* b64_plain[] = {
        "", "f", "fo", "foo", "foob", "fooba", "foobar"
    };
    const char* b64_expect[] = { "",         "Zg==",     "Zm8=",    "Zm9v",
                                 "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy" };
    for ( size_t i = 0; i < sizeof( b64_plain ) / sizeof( b64_plain[ 0 ] );
          ++i )
    {
        std::string enc =
            yy::base64Encode( b64_plain[ i ], strlen( b64_plain[ i ] ) );
        std::string dec;
        bool ok = yy::base64Decode( enc, dec );
        std::cout << "  \"" << b64_plain[ i ] << "\" -> \"" << enc << "\""
                  << " (decode "
                  << ( ok && dec == b64_plain[ i ] ? "OK" : "FAIL" ) << ")"
                  << std::endl;
        if ( enc != b64_expect[ i ] )
        {
            std::cout << "  !! expect \"" << b64_expect[ i ] << "\""
                      << std::endl;
        }
    }

    // ---------------------------------------------------------------
    // 测试4: Base64url / Base32 编解码
    // ---------------------------------------------------------------
    std::cout << "\n[Test 4] Base64url / Base32" << std::endl;
    const char* u_plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* u_expect[] = { "",       "Zg",      "Zm8",     "Zm9v",
                               "Zm9vYg", "Zm9vYmE", "Zm9vYmFy" };
    const char* b32_expect[] = { "",           "MY======",       "MZXQ====",
                                 "MZXW6===",   "MZXW6YQ=",      "MZXW6YTB",
                                 "MZXW6YTBOI======" };
    for ( size_t i = 0; i < 7; ++i )
    {
        const size_t len = strlen( u_plain[ i ] );
        const std::string u  = yy::base64UrlEncode( u_plain[ i ], len );
        const std::string b  = yy::base32Encode( u_plain[ i ], len );
        std::string u_dec, b_dec;
        const bool u_ok = yy::base64UrlDecode( u, u_dec );
        const bool b_ok = yy::base32Decode( b, b_dec );
        std::cout << "  \"" << u_plain[ i ] << "\" -> url \"" << u
                  << "\" (" << ( u == u_expect[ i ] && u_ok ? "OK" : "FAIL" )
                  << ") / base32 \"" << b << "\" ("
                  << ( b == b32_expect[ i ] && b_ok ? "OK" : "FAIL" ) << ")"
                  << std::endl;
    }

    // ---------------------------------------------------------------
    // 测试5: 约 10MB 文件加解密往返
    // ---------------------------------------------------------------
    std::cout << "\n[Test 5] YFileCipher roundtrip on ~10MB temp file"
              << std::endl;
    const size_t kFileSize   = 10 * 1024 * 1024;
    const char* plain_path   = "yy_demo_plain.bin";
    const char* cipher_path  = "yy_demo_cipher.bin";
    const char* decrypt_path = "yy_demo_decrypt.bin";

    // 生成伪随机明文文件
    bool gen_ok = true;
    {
        FILE* fp = fopen( plain_path, "wb" );
        if ( fp == nullptr )
        {
            gen_ok = false;
        }
        else
        {
            std::vector<uint8_t> buf( 64 * 1024 );
            uint32_t seed  = 20261126u;
            size_t written = 0;
            while ( written < kFileSize )
            {
                size_t chunk = ( kFileSize - written < buf.size() )
                                   ? ( kFileSize - written )
                                   : buf.size();
                for ( size_t i = 0; i < chunk; ++i )
                {
                    buf[ i ] = static_cast<uint8_t>( nextRand( seed ) >> 16 );
                }
                gen_ok = gen_ok && fwrite( buf.data(), 1, chunk, fp ) == chunk;
                written += chunk;
            }
            fclose( fp );
        }
    }
    std::cout << "  generate plain file(10MB): " << ( gen_ok ? "OK" : "FAIL" )
              << std::endl;

    if ( gen_ok )
    {
        yy::FileCipherOptions opt;
        opt.key             = "yytools-demo-key";
        opt.segment_size    = 64 * 1024;
        size_t last_percent = 0;
        opt.progress        = [ &last_percent ]( size_t done, size_t total )
        {
            size_t percent = total > 0 ? done * 100 / total : 100;
            if ( percent / 25 > last_percent / 25 )  // 每 25% 打印一次
            {
                last_percent = percent;
                std::cout << "    progress: " << percent << "%" << std::endl;
            }
            return true;
        };

        std::string err;
        bool enc_ok =
            yy::YFileCipher::encrypt( plain_path, cipher_path, opt, &err );
        std::cout << "  encrypt: " << ( enc_ok ? "OK" : "FAIL" )
                  << ( enc_ok ? "" : ( " err=" + err ) ) << std::endl;

        err.clear();
        bool dec_ok =
            enc_ok
            && yy::YFileCipher::decrypt( cipher_path, decrypt_path, opt, &err );
        std::cout << "  decrypt: " << ( dec_ok ? "OK" : "FAIL" )
                  << ( dec_ok ? "" : ( " err=" + err ) ) << std::endl;

        // 往返一致性：明文 SHA256 == 解密结果 SHA256
        std::string sha_plain;
        {
            // 用流式方式计算大文件摘要，避免整读内存
            FILE* fp = fopen( plain_path, "rb" );
            yy::YSha256 sp;
            std::vector<uint8_t> buf( 64 * 1024 );
            size_t n;
            while ( fp && ( n = fread( buf.data(), 1, buf.size(), fp ) ) > 0 )
            {
                sp.update( buf.data(), n );
            }
            if ( fp )
            {
                fclose( fp );
            }
            sha_plain = sp.hex();
        }
        std::string sha_dec;
        {
            FILE* fp = fopen( decrypt_path, "rb" );
            yy::YSha256 sd;
            std::vector<uint8_t> buf( 64 * 1024 );
            size_t n;
            while ( fp && ( n = fread( buf.data(), 1, buf.size(), fp ) ) > 0 )
            {
                sd.update( buf.data(), n );
            }
            if ( fp )
            {
                fclose( fp );
            }
            sha_dec = sd.hex();
        }
        std::cout << "  plain   sha256 = " << sha_plain << std::endl;
        std::cout << "  decrypt sha256 = " << sha_dec << std::endl;
        std::cout << "  roundtrip: "
                  << ( dec_ok && sha_plain == sha_dec ? "OK" : "FAIL" )
                  << std::endl;
    }

    // 清理临时文件
    remove( plain_path );
    remove( cipher_path );
    remove( decrypt_path );

    std::cout << "\n=== Hash / Base64 / YFileCipher demo completed! ==="
              << std::endl;
    return 0;
}
