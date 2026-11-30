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

#include "yy/base64.h"

#define CATCH_CONFIG_MAIN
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
