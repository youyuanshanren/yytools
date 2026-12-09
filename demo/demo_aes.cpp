/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::aesEncryptBlock / aesCtrCrypt / aesCfbEncrypt 使用演示
 *          重点验证 FIPS-197 官方测试向量（自研密码实现的正确性依据）
 * @file    demo_aes.cpp
 * @author  yongliang.wang (yououanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "yy/aes.h"
#include "yy/base64.h"

namespace {

/// 字节数组转十六进制字符串
std::string toHex( const uint8_t* p, size_t n )
{
    static const char* kDigits = "0123456789abcdef";
    std::string        out;
    out.reserve( n * 2 );
    for ( size_t i = 0; i < n; ++i )
    {
        out.push_back( kDigits[ p[ i ] >> 4 ] );
        out.push_back( kDigits[ p[ i ] & 0x0F ] );
    }
    return out;
}

/// 十六进制字符串解码为字节数组
void fromHex( const std::string& hex, uint8_t* out )
{
    auto value = []( char c ) -> int
    {
        if ( c >= '0' && c <= '9' ) return c - '0';
        if ( c >= 'a' && c <= 'f' ) return c - 'a' + 10;
        if ( c >= 'A' && c <= 'F' ) return c - 'A' + 10;
        return 0;
    };
    for ( size_t i = 0; i * 2 + 1 < hex.size(); ++i )
    {
        out[ i ] = static_cast<uint8_t>( ( value( hex[ 2 * i ] ) << 4 )
                                         | value( hex[ 2 * i + 1 ] ) );
    }
}

/// 校验一条 FIPS-197 测试向量
bool checkVector( const char* name,
                  size_t keyLen,
                  const char* keyHex,
                  const char* plainHex,
                  const char* expectHex )
{
    uint8_t key[ 32 ] = { 0 };
    uint8_t plain[ 16 ];
    uint8_t expect[ 16 ];
    uint8_t cipher[ 16 ];
    uint8_t back[ 16 ];

    fromHex( keyHex, key );
    fromHex( plainHex, plain );
    fromHex( expectHex, expect );

    if ( !yy::aesEncryptBlock( key, keyLen, plain, cipher ) )
    {
        std::printf( "  %-8s 加密接口调用失败\n", name );
        return false;
    }
    const bool encOk = memcmp( cipher, expect, 16 ) == 0;

    yy::aesDecryptBlock( key, keyLen, cipher, back );
    const bool decOk = memcmp( back, plain, 16 ) == 0;

    std::printf( "  %-8s 期望 %s\n", name, expectHex );
    std::printf( "  %-8s 实际 %s   [%s]\n", name, toHex( cipher, 16 ).c_str(),
                 encOk ? "PASS" : "FAIL" );
    std::printf( "  %-8s 解密还原明文 [%s]\n\n", name, decOk ? "PASS" : "FAIL" );
    return encOk && decOk;
}

}  // namespace

int main()
{
    std::printf( "=== AES Demo (FIPS-197 自检) ===\n\n" );

    // ---------------------------------------------------------------
    // 测试1: FIPS-197 附录 C 官方测试向量
    // ---------------------------------------------------------------
    std::printf( "[Test 1] FIPS-197 标准测试向量\n" );
    bool allOk = true;
    allOk &= checkVector( "AES-128",
                          16,
                          "000102030405060708090a0b0c0d0e0f",
                          "00112233445566778899aabbccddeeff",
                          "69c4e0d86a7b0430d8cdb78070b4c55a" );
    allOk &= checkVector( "AES-192",
                          24,
                          "000102030405060708090a0b0c0d0e0f1011121314151617",
                          "00112233445566778899aabbccddeeff",
                          "dda97ca4864cdfe06eaf70a0ec0d7191" );
    allOk &= checkVector( "AES-256",
                          32,
                          "000102030405060708090a0b0c0d0e0f1011121314151617"
                          "18191a1b1c1d1e1f",
                          "00112233445566778899aabbccddeeff",
                          "8ea2b7ca516745bfeafc49904b496089" );

    // ---------------------------------------------------------------
    // 测试2: CTR 模式往返一致性
    // ---------------------------------------------------------------
    std::printf( "[Test 2] CTR 模式\n" );
    uint8_t key[ 32 ];
    uint8_t iv[ 16 ];
    for ( int i = 0; i < 32; ++i )
    {
        key[ i ] = static_cast<uint8_t>( i );
    }
    for ( int i = 0; i < 16; ++i )
    {
        iv[ i ] = static_cast<uint8_t>( 0xF0 + i );
    }
    std::vector<uint8_t> plain( 100 );
    for ( size_t i = 0; i < plain.size(); ++i )
    {
        plain[ i ] = static_cast<uint8_t>( i * 7 + 3 );
    }
    std::vector<uint8_t> cipher( plain.size() );
    std::vector<uint8_t> back( plain.size() );

    yy::aesCtrCrypt( key, sizeof( key ), iv, plain.data(), plain.size(),
                     cipher.data() );
    yy::aesCtrCrypt( key, sizeof( key ), iv, cipher.data(), cipher.size(),
                     back.data() );
    const bool ctrOk = plain == back;
    const bool ctrDiff =
        memcmp( plain.data(), cipher.data(), plain.size() ) != 0;
    std::printf( "  往返还原一致        : %s\n", ctrOk ? "PASS" : "FAIL" );
    std::printf( "  密文 != 明文        : %s\n", ctrDiff ? "PASS" : "FAIL" );
    std::printf( "  密文前 32 字节      : %s\n",
                 toHex( cipher.data(), 32 ).c_str() );
    allOk &= ctrOk && ctrDiff;

    // 同 key+iv 必须得到同密文；换 iv 必须得到不同密文
    std::vector<uint8_t> cipher2( plain.size() );
    yy::aesCtrCrypt( key, sizeof( key ), iv, plain.data(), plain.size(),
                     cipher2.data() );
    const bool same = cipher == cipher2;
    uint8_t iv2[ 16 ];
    memcpy( iv2, iv, 16 );
    iv2[ 0 ] ^= 0x01;
    std::vector<uint8_t> cipher3( plain.size() );
    yy::aesCtrCrypt( key, sizeof( key ), iv2, plain.data(), plain.size(),
                     cipher3.data() );
    const bool diff = cipher != cipher3;
    std::printf( "  同 iv 结果可复现    : %s\n", same ? "PASS" : "FAIL" );
    std::printf( "  换 iv 结果不同      : %s\n", diff ? "PASS" : "FAIL" );
    allOk &= same && diff;

    // ---------------------------------------------------------------
    // 测试3: CFB 模式（加解密为两个独立函数）
    // ---------------------------------------------------------------
    std::printf( "\n[Test 3] CFB 模式\n" );
    yy::aesCfbEncrypt( key, sizeof( key ), iv, plain.data(), plain.size(),
                       cipher.data() );
    yy::aesCfbDecrypt( key, sizeof( key ), iv, cipher.data(), cipher.size(),
                       back.data() );
    const bool cfbOk = plain == back;
    std::printf( "  往返还原一致        : %s\n", cfbOk ? "PASS" : "FAIL" );
    allOk &= cfbOk;

    // ---------------------------------------------------------------
    // 测试4: 随机 IV
    // ---------------------------------------------------------------
    std::printf( "\n[Test 4] 随机 IV\n" );
    uint8_t ivA[ 16 ];
    uint8_t ivB[ 16 ];
    yy::aesRandomIv( ivA );
    yy::aesRandomIv( ivB );
    const bool ivDiff = memcmp( ivA, ivB, 16 ) != 0;
    std::printf( "  IV A  : %s\n", toHex( ivA, 16 ).c_str() );
    std::printf( "  IV B  : %s\n", toHex( ivB, 16 ).c_str() );
    std::printf( "  两次生成不同        : %s\n", ivDiff ? "PASS" : "FAIL" );
    allOk &= ivDiff;

    // ---------------------------------------------------------------
    // 测试5: 非法密钥长度应被拒绝
    // ---------------------------------------------------------------
    std::printf( "\n[Test 5] 参数校验\n" );
    uint8_t bad[ 16 ];
    memset( bad, 0, sizeof( bad ) );
    const bool badRejected =
        !yy::aesEncryptBlock( key, 20, bad, bad );  // 20 字节不是合法长度
    std::printf( "  非法密钥长度被拒绝  : %s\n", badRejected ? "PASS" : "FAIL" );
    allOk &= badRejected;

    std::printf( "\n%s\n",
                 allOk ? "=== AES 全部测试通过 ===" : "=== AES 存在失败项 ===" );
    return allOk ? 0 : 1;
}
