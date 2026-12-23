/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   base64 模块单测：RFC 4648 向量与严格解码校验
 * @file    test_base64.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>

#include "yy/YBase64.h"

#include "catch.hpp"

TEST_CASE( "base64 encode RFC 4648 test vectors (with padding)" )
{
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* expect[] = { "",         "Zg==",     "Zm8=",    "Zm9v",
                             "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string enc =
            yy::base64Encode( plain[ i ], std::string( plain[ i ] ).size() );
        INFO( "plain=\"" << plain[ i ] << "\"" );
        CHECK( enc == expect[ i ] );
    }
}

TEST_CASE( "base64 encode without padding" )
{
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* expect[] = { "",       "Zg",      "Zm8",     "Zm9v",
                             "Zm9vYg", "Zm9vYmE", "Zm9vYmFy" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string enc = yy::base64Encode(
            plain[ i ], std::string( plain[ i ] ).size(), false );
        INFO( "plain=\"" << plain[ i ] << "\"" );
        CHECK( enc == expect[ i ] );
    }
}

TEST_CASE( "base64 decode padded vectors" )
{
    const char* encoded[] = { "",         "Zg==",     "Zm8=",    "Zm9v",
                              "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy" };
    const char* plain[]   = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string out;
        bool ok = yy::base64Decode( encoded[ i ], out );
        INFO( "encoded=\"" << encoded[ i ] << "\"" );
        CHECK( ok );
        CHECK( out == plain[ i ] );
    }
}

TEST_CASE( "base64 decode unpadded input accepted" )
{
    // 不带填充的合法输入（末组 2/3 字符）同样可解
    const char* encoded[] = { "Zg",     "Zm8",     "Zm9v",
                              "Zm9vYg", "Zm9vYmE", "Zm9vYmFy" };
    const char* plain[]   = { "f", "fo", "foo", "foob", "fooba", "foobar" };
    for ( int i = 0; i < 6; ++i )
    {
        std::string out;
        bool ok = yy::base64Decode( encoded[ i ], out );
        INFO( "encoded=\"" << encoded[ i ] << "\"" );
        CHECK( ok );
        CHECK( out == plain[ i ] );
    }
}

TEST_CASE( "base64 decode rejects illegal input" )
{
    const char* bad[] = {
        "A",      // 长度 %4 == 1
        "Zm9vY",  // 不带填充且长度 %4 == 1
        "A=",     // 带填充但总长非 4 的倍数
        "A===",   // 填充超过 2 个
        "====",
        "=",       // 仅填充
        "AB=C",    // '=' 出现在中部
        "Zg==x",   // '=' 非末尾
        "A B",     // 空格
        "AB\tCD",  // 制表符
        "AB\nCD",  // 换行符
        "AB*CD",   // 字母表外字符
        "AB~CD",  "AB-CD",
        "Zm9v!",  // '!'
    };
    for ( const char* s : bad )
    {
        std::string out = "sentinel";
        bool ok         = yy::base64Decode( s, out );
        INFO( "input=\"" << s << "\"" );
        CHECK_FALSE( ok );
        CHECK( out.empty() );  // 失败时保证 out 为空
    }
}

TEST_CASE( "base64 decode empty and binary roundtrip" )
{
    std::string out;
    CHECK( yy::base64Decode( "", out ) );
    CHECK( out.empty() );

    // 全 0..255 字节值两轮往返
    std::string binary;
    for ( int round = 0; round < 2; ++round )
    {
        for ( int i = 0; i < 256; ++i )
        {
            binary.push_back( static_cast<char>( i ) );
        }
    }
    std::string enc = yy::base64Encode( binary.data(), binary.size() );
    std::string dec;
    REQUIRE( yy::base64Decode( enc, dec ) );
    CHECK( dec == binary );

    // nullptr 与 len=0
    CHECK( yy::base64Encode( nullptr, 0 ).empty() );
    CHECK( yy::base64Encode( "", 0, false ).empty() );
}

TEST_CASE( "base64url encode RFC 4648 url alphabet" )
{
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* expect[] = { "",       "Zg",      "Zm8",     "Zm9v",
                             "Zm9vYg", "Zm9vYmE", "Zm9vYmFy" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string enc =
            yy::base64UrlEncode( plain[ i ], std::string( plain[ i ] ).size() );
        INFO( "plain=\"" << plain[ i ] << "\"" );
        CHECK( enc == expect[ i ] );  // 默认不带填充
        // 带填充时与标准 base64 完全一致（这些向量里没有 +/）
        std::string padded = yy::base64UrlEncode(
            plain[ i ], std::string( plain[ i ] ).size(), true );
        CHECK( padded
               == yy::base64Encode( plain[ i ],
                                    std::string( plain[ i ] ).size() ) );
    }
}

TEST_CASE( "base64url replaces + and / with - and _" )
{
    std::string raw;
    raw.push_back( static_cast<char>( 0xFB ) );
    raw.push_back( static_cast<char>( 0xFF ) );
    raw.push_back( static_cast<char>( 0xBF ) );
    // 111110 111111 111110 111111 -> + / + /
    CHECK( yy::base64Encode( raw.data(), raw.size() ) == "+/+/" );
    CHECK( yy::base64UrlEncode( raw.data(), raw.size() ) == "-_-_" );
    CHECK( yy::base64UrlEncode( std::string_view( raw ) ) == "-_-_" );

    // 解码同时接受 url 字母表与标准字母表
    std::string out;
    REQUIRE( yy::base64UrlDecode( "-_-_", out ) );
    CHECK( out == raw );
    REQUIRE( yy::base64UrlDecode( "+/+/", out ) );
    CHECK( out == raw );
}

TEST_CASE( "base64url decode accepts padded and unpadded input" )
{
    const char* encoded[] = { "",       "Zg",      "Zg==",     "Zm8",
                              "Zm8=",   "Zm9v",    "Zm9vYg",   "Zm9vYg==",
                              "Zm9vYmE=", "Zm9vYmFy" };
    const char* plain[]   = { "",   "f",  "f",  "fo", "fo", "foo",
                              "foob", "foob", "fooba", "foobar" };
    for ( int i = 0; i < 10; ++i )
    {
        std::string out;
        const bool ok = yy::base64UrlDecode( encoded[ i ], out );
        INFO( "encoded=\"" << encoded[ i ] << "\"" );
        CHECK( ok );
        CHECK( out == plain[ i ] );
    }
}

TEST_CASE( "base64url decode rejects illegal input" )
{
    const char* bad[] = { "A", "Zg===", "Z g", "Zg==x", "AB-CD=", "=", "====" };
    for ( const char* s : bad )
    {
        std::string out = "sentinel";
        const bool ok   = yy::base64UrlDecode( s, out );
        INFO( "input=\"" << s << "\"" );
        CHECK_FALSE( ok );
        CHECK( out.empty() );
    }
}

TEST_CASE( "base32 encode RFC 4648 test vectors" )
{
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* expect[] = { "",           "MY======",       "MZXQ====",
                             "MZXW6===",   "MZXW6YQ=",      "MZXW6YTB",
                             "MZXW6YTBOI======" };
    for ( int i = 0; i < 7; ++i )
    {
        const std::string enc =
            yy::base32Encode( plain[ i ], std::string( plain[ i ] ).size() );
        INFO( "plain=\"" << plain[ i ] << "\"" );
        CHECK( enc == expect[ i ] );
    }
}

TEST_CASE( "base32 encode without padding" )
{
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    const char* expect[] = { "",       "MY",       "MZXQ",     "MZXW6",
                             "MZXW6YQ", "MZXW6YTB", "MZXW6YTBOI" };
    for ( int i = 0; i < 7; ++i )
    {
        const std::string enc = yy::base32Encode(
            std::string_view( plain[ i ] ), false );
        INFO( "plain=\"" << plain[ i ] << "\"" );
        CHECK( enc == expect[ i ] );
    }
}

TEST_CASE( "base32 decode padded / unpadded / lowercase" )
{
    const char* padded[] = { "",           "MY======",       "MZXQ====",
                             "MZXW6===",   "MZXW6YQ=",      "MZXW6YTB",
                             "MZXW6YTBOI======" };
    const char* plain[]  = { "", "f", "fo", "foo", "foob", "fooba", "foobar" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string out;
        const bool ok = yy::base32Decode( padded[ i ], out );
        INFO( "encoded=\"" << padded[ i ] << "\"" );
        CHECK( ok );
        CHECK( out == plain[ i ] );
    }

    const char* unpadded[] = { "",     "MY",       "MZXQ",     "MZXW6",
                               "MZXW6YQ", "MZXW6YTB", "MZXW6YTBOI" };
    for ( int i = 0; i < 7; ++i )
    {
        std::string out;
        CHECK( yy::base32Decode( unpadded[ i ], out ) );
        CHECK( out == plain[ i ] );
    }

    // 解码忽略大小写
    std::string out;
    REQUIRE( yy::base32Decode( "mzxw6ytboi", out ) );
    CHECK( out == "foobar" );

    // 空串
    CHECK( yy::base32Decode( "", out ) );
    CHECK( out.empty() );
    CHECK( yy::base32Encode( nullptr, 0 ).empty() );
}

TEST_CASE( "base32 decode rejects illegal input" )
{
    const char* bad[] = {
        "M",                 // 长度 %8 == 1
        "MZX",               // 长度 %8 == 3
        "MZXW6Y",            // 长度 %8 == 6
        "MY=======",         // 填充过多且长度非 8 的倍数
        "MZXW6YTB========",  // 填充 8 个，非法
        "MZ=XW6===",         // '=' 出现在中部
        "MZ======",          // 尾部填充位非 0
        "MZXW6YTB!",         // 字母表外字符
        "MZXW6YT1",          // '1' 不在字母表 A-Z2-7 内
        "MZXW 6YTB",         // 空格
    };
    for ( const char* s : bad )
    {
        std::string out = "sentinel";
        const bool ok   = yy::base32Decode( s, out );
        INFO( "input=\"" << s << "\"" );
        CHECK_FALSE( ok );
        CHECK( out.empty() );
    }

    // "MY======" 是合法输入（容易被误判为非法，这里正向确认一次）
    std::string out;
    CHECK( yy::base32Decode( "MY======", out ) );
    CHECK( out == "f" );
}

TEST_CASE( "base32 binary roundtrip for every length 0..64" )
{
    std::string data;
    for ( int i = 0; i < 64; ++i )
    {
        data.push_back( static_cast<char>( ( i * 37 + 11 ) & 0xFF ) );
        const std::string enc = yy::base32Encode( data.data(), data.size() );
        std::string dec;
        REQUIRE( yy::base32Decode( enc, dec ) );
        INFO( "len=" << data.size() );
        CHECK( dec == data );
        // 不带填充的编码同样可解
        const std::string enc2 =
            yy::base32Encode( data.data(), data.size(), false );
        std::string dec2;
        REQUIRE( yy::base32Decode( enc2, dec2 ) );
        CHECK( dec2 == data );
    }
}
