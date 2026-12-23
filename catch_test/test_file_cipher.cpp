/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   file_cipher 模块单测：加解密往返 / 错误密钥 / SHA 校验 /
 *          进度中止 / 自定义 YStreamCipher 注入
 * @file    test_file_cipher.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "yy/YFileCipher.h"
#include "yy/YHash.h"

#include "catch.hpp"

namespace {

/// 将字节内容写入文件
bool write_file( const char* path, const std::string& content )
{
    FILE* fp = fopen( path, "wb" );
    if ( fp == nullptr )
    {
        return false;
    }
    bool ok =
        content.empty()
        || fwrite( content.data(), 1, content.size(), fp ) == content.size();
    fclose( fp );
    return ok;
}

/// 读取整个文件内容
std::string readFile( const char* path, bool* ok = nullptr )
{
    FILE* fp = fopen( path, "rb" );
    if ( fp == nullptr )
    {
        if ( ok != nullptr )
        {
            *ok = false;
        }
        return "";
    }
    std::string out;
    char buf[ 4096 ];
    size_t n;
    while ( ( n = fread( buf, 1, sizeof( buf ), fp ) ) > 0 )
    {
        out.append( buf, n );
    }
    fclose( fp );
    if ( ok != nullptr )
    {
        *ok = true;
    }
    return out;
}

/// 生成伪随机内容（LCG，保证可复现）
std::string makePseudoRandom( size_t len )
{
    std::string out;
    out.reserve( len );
    uint32_t seed = 1234567u;
    while ( out.size() < len )
    {
        seed = seed * 1664525u + 1013904223u;
        out.push_back( static_cast<char>( ( seed >> 16 ) & 0xFF ) );
    }
    return out;
}

/// 测试文件名（运行结束统一清理）
const char* kPlain   = "yy_test_plain.bin";
const char* kCipher  = "yy_test_cipher.bin";
const char* kDecrypt = "yy_test_decrypt.bin";

}  // namespace

TEST_CASE( "file cipher roundtrip with various sizes" )
{
    // 覆盖：空文件、1 字节、单段、恰好一段、一段余一字节、跨多段
    const size_t sizes[] = { 0, 1, 100, 4096, 4097, 4096 * 3 + 123 };
    for ( size_t size : sizes )
    {
        std::string content = ( size == 0 ) ? "" : makePseudoRandom( size );
        REQUIRE( write_file( kPlain, content ) );

        yy::FileCipherOptions opt;
        opt.key          = "test-key";
        opt.segment_size = 4096;

        std::string err;
        REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );

        // 头格式校验
        bool read_ok       = false;
        std::string cipher = readFile( kCipher, &read_ok );
        REQUIRE( read_ok );
        REQUIRE( cipher.size() == yy::YFileCipher::kHeaderSize + size );
        CHECK( memcmp( cipher.data(), yy::YFileCipher::kMagic, 6 ) == 0 );
        // 密文体 != 明文（非平凡加密）
        if ( size > 0 )
        {
            CHECK( memcmp( cipher.data() + yy::YFileCipher::kHeaderSize,
                           content.data(),
                           size )
                   != 0 );
        }

        err.clear();
        REQUIRE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );
        bool dec_ok           = false;
        std::string decrypted = readFile( kDecrypt, &dec_ok );
        REQUIRE( dec_ok );
        INFO( "size=" << size );
        CHECK( decrypted == content );

        remove( kPlain );
        remove( kCipher );
        remove( kDecrypt );
    }
}

TEST_CASE( "file cipher wrong key fails with sha error" )
{
    std::string content = makePseudoRandom( 10000 );
    REQUIRE( write_file( kPlain, content ) );

    yy::FileCipherOptions enc_opt;
    enc_opt.key = "right-key";
    std::string err;
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, enc_opt, &err ) );

    yy::FileCipherOptions dec_opt;
    dec_opt.key = "wrong-key";
    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt( kCipher, kDecrypt, dec_opt, &err ) );
    CHECK( err.find( "SHA256" ) != std::string::npos );  // sha 校验失败提示
    // 失败后不残留输出文件
    FILE* fp = fopen( kDecrypt, "rb" );
    CHECK( fp == nullptr );

    // 正确密钥可解
    REQUIRE( yy::YFileCipher::decrypt( kCipher, kDecrypt, enc_opt, &err ) );
    CHECK( readFile( kDecrypt ) == content );

    remove( kPlain );
    remove( kCipher );
    remove( kDecrypt );
}

TEST_CASE( "file cipher detects corrupted ciphertext" )
{
    std::string content = makePseudoRandom( 10000 );
    REQUIRE( write_file( kPlain, content ) );

    yy::FileCipherOptions opt;
    opt.key = "key";
    std::string err;
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );

    // 篡改密文体中间一个字节
    bool ok            = false;
    std::string cipher = readFile( kCipher, &ok );
    REQUIRE( ok );
    cipher[ yy::YFileCipher::kHeaderSize + 7777 ] = static_cast<char>(
        cipher[ yy::YFileCipher::kHeaderSize + 7777 ] ^ 0xFF );
    REQUIRE( write_file( kCipher, cipher ) );

    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );
    CHECK( err.find( "SHA256" ) != std::string::npos );

    // 头部损坏（magic 篡改）
    REQUIRE( write_file( kPlain, content ) );
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );
    cipher = readFile( kCipher, &ok );
    REQUIRE( ok );
    cipher[ 0 ] = 'X';
    REQUIRE( write_file( kCipher, cipher ) );
    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );

    // 截断文件（长度与头不符）
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );
    cipher = readFile( kCipher, &ok );
    REQUIRE( ok );
    cipher.resize( yy::YFileCipher::kHeaderSize + 100 );  // 截断密文体
    REQUIRE( write_file( kCipher, cipher ) );
    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );

    remove( kPlain );
    remove( kCipher );
    remove( kDecrypt );
}

TEST_CASE( "file cipher progress callback and abort" )
{
    std::string content = makePseudoRandom( 4096 * 4 );
    REQUIRE( write_file( kPlain, content ) );

    yy::FileCipherOptions opt;
    opt.key          = "key";
    opt.segment_size = 4096;

    // 进度记录：加密完成时 done 应到达 total
    std::vector<std::pair<size_t, size_t>> ticks;
    opt.progress = [ &ticks ]( size_t done, size_t total )
    {
        ticks.emplace_back( done, total );
        return true;
    };
    std::string err;
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );
    REQUIRE_FALSE( ticks.empty() );
    CHECK( ticks.back().first == ticks.back().second );
    CHECK( ticks.back().second == content.size() );

    // 返回 false 中止加密
    yy::FileCipherOptions abort_opt;
    abort_opt.key          = "key";
    abort_opt.segment_size = 4096;
    abort_opt.progress     = []( size_t done, size_t ) { return done < 4096; };
    err.clear();
    CHECK_FALSE( yy::YFileCipher::encrypt( kPlain, kCipher, abort_opt, &err ) );
    CHECK( err.find( "中止" ) != std::string::npos );

    // 返回 false 中止解密
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );
    yy::FileCipherOptions dec_abort;
    dec_abort.key      = "key";
    dec_abort.progress = []( size_t done, size_t ) { return done < 4096; };
    err.clear();
    CHECK_FALSE(
        yy::YFileCipher::decrypt( kCipher, kDecrypt, dec_abort, &err ) );

    remove( kPlain );
    remove( kCipher );
    remove( kDecrypt );
}

namespace {

/// 测试用自定义流式加密器：固定字节 XOR（体现 YStreamCipher 可注入）
class TestXorCipher : public yy::YStreamCipher
{
public:
    void transform( uint8_t* buf, size_t len, uint64_t seq ) override
    {
        (void)seq;
        for ( size_t i = 0; i < len; ++i )
        {
            buf[ i ] ^= 0x5A;
        }
    }
};

}  // namespace

TEST_CASE( "file cipher with custom YStreamCipher injection" )
{
    std::string content = makePseudoRandom( 1000 );
    REQUIRE( write_file( kPlain, content ) );

    TestXorCipher cipher;

    yy::FileCipherOptions enc_opt;
    enc_opt.key          = "ignored";
    enc_opt.segment_size = 4096;
    enc_opt.cipher       = &cipher;
    std::string err;
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, enc_opt, &err ) );

    // 注入的加密器确实生效：密文体 = 明文 XOR 0x5A
    bool ok                 = false;
    std::string cipher_data = readFile( kCipher, &ok );
    REQUIRE( ok );
    std::string expect_cipher;
    expect_cipher.reserve( content.size() );
    for ( char c : content )
    {
        expect_cipher.push_back(
            static_cast<char>( static_cast<uint8_t>( c ) ^ 0x5A ) );
    }
    CHECK( memcmp( cipher_data.data() + yy::YFileCipher::kHeaderSize,
                   expect_cipher.data(),
                   content.size() )
           == 0 );

    // 同一注入实现解密往返
    yy::FileCipherOptions dec_opt;
    dec_opt.key    = "ignored";
    dec_opt.cipher = &cipher;
    err.clear();
    REQUIRE( yy::YFileCipher::decrypt( kCipher, kDecrypt, dec_opt, &err ) );
    CHECK( readFile( kDecrypt ) == content );

    remove( kPlain );
    remove( kCipher );
    remove( kDecrypt );
}

TEST_CASE( "file cipher invalid inputs" )
{
    yy::FileCipherOptions opt;
    opt.key = "key";

    // 输入文件不存在
    std::string err;
    CHECK_FALSE( yy::YFileCipher::encrypt(
        "yy_test_no_such_file.bin", kCipher, opt, &err ) );
    CHECK_FALSE( err.empty() );
    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt(
        "yy_test_no_such_file.bin", kDecrypt, opt, &err ) );
    CHECK_FALSE( err.empty() );

    // 非法 segment_size
    REQUIRE( write_file( kPlain, "hello" ) );
    yy::FileCipherOptions bad_opt = opt;
    bad_opt.segment_size          = 0;
    err.clear();
    CHECK_FALSE( yy::YFileCipher::encrypt( kPlain, kCipher, bad_opt, &err ) );
    bad_opt.segment_size = yy::YFileCipher::kMaxSegmentSize + 1;
    err.clear();
    CHECK_FALSE( yy::YFileCipher::encrypt( kPlain, kCipher, bad_opt, &err ) );

    // 随机内容不是合法密文（magic 不匹配）
    REQUIRE( write_file( kCipher, "not a cipher file" ) );
    err.clear();
    CHECK_FALSE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );

    // 空文件加解密往返
    REQUIRE( write_file( kPlain, "" ) );
    err.clear();
    REQUIRE( yy::YFileCipher::encrypt( kPlain, kCipher, opt, &err ) );
    err.clear();
    REQUIRE( yy::YFileCipher::decrypt( kCipher, kDecrypt, opt, &err ) );
    CHECK( readFile( kDecrypt ).empty() );

    remove( kPlain );
    remove( kCipher );
    remove( kDecrypt );
}
