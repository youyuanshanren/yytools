/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   HMAC 单测：RFC 2104/2202/4231 标准向量、流式一致性、长密钥压缩、
 *          final() 后复用
 * @file    test_hmac.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>

#include "yy/YHash.h"

#include "catch.hpp"

TEST_CASE( "hmac-sha256 rfc4231 vectors" )
{
    // 空密钥 + 空数据
    CHECK( yy::HmacSha256::hex( "", 0, "", 0 )
           == "b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad" );

    // Case 1: key = 20 x 0x0b, data = "Hi There"
    const std::string key20b( 20, '\x0b' );
    CHECK( yy::HmacSha256::hex( key20b.data(), key20b.size(), "Hi There", 8 )
           == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7" );

    // Case 2: key = "Jefe", data = "what do ya want for nothing?"
    CHECK( yy::HmacSha256::hex( "Jefe", 4, "what do ya want for nothing?", 28 )
           == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );
    // std::string 便捷重载
    CHECK( yy::HmacSha256::hex( std::string( "Jefe" ),
                                std::string( "what do ya want for nothing?" ) )
           == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );

    // Case 6: 密钥长于块大小（131 字节），触发先哈希压缩密钥分支
    const std::string long_key( 131, '\xaa' );
    const std::string data50dd( 50, '\xdd' );
    CHECK( yy::HmacSha256::hex( long_key.data(), long_key.size(), data50dd.data(),
                                data50dd.size() )
           == "124c7d2385aa1743aaad12204e3464f06305fd1a6d291250fa564dceffab0c8a" );
}

TEST_CASE( "hmac-md5 rfc2104 vector" )
{
    const std::string key16b( 16, '\x0b' );
    CHECK( yy::HmacMd5::hex( key16b.data(), key16b.size(), "Hi There", 8 )
           == "9294727a3638bb1c13f48ef8158bfc9d" );
}

TEST_CASE( "hmac-sha1 rfc2202 vector" )
{
    const std::string key20b( 20, '\x0b' );
    CHECK( yy::HmacSha1::hex( key20b.data(), key20b.size(), "Hi There", 8 )
           == "b617318655057264e28bc0b6fb378c8ef146be00" );
}

TEST_CASE( "hmac streaming equals one-shot" )
{
    const std::string key( 20, '\x0b' );
    const std::string msg =
        "The quick brown fox jumps over the lazy dog. "
        "Repeated chunks to exercise block boundaries.";
    const size_t chunks[] = { 1, 3, 7, 64, 100, 255 };

    for ( size_t chunk : chunks )
    {
        yy::HmacSha256 h;
        h.reset( key.data(), key.size() );
        size_t pos = 0;
        while ( pos < msg.size() )
        {
            size_t n = ( msg.size() - pos < chunk ) ? ( msg.size() - pos ) : chunk;
            h.update( msg.data() + pos, n );
            pos += n;
        }
        INFO( "chunk=" << chunk );
        CHECK( h.hex() == yy::HmacSha256::hex( key.data(), key.size(),
                                               msg.data(), msg.size() ) );
    }
}

TEST_CASE( "hmac reset and reuse semantics" )
{
    yy::HmacSha256 h( "Jefe", 4 );
    h.update( "what do ya want for nothing?", 28 );
    CHECK( h.hex()
           == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );

    // final() 后再次 update 以同一密钥开始新一轮
    h.update( "what do ya want for nothing?", 28 );
    CHECK( h.hex()
           == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );

    // final() 缓存：重复调用结果一致
    std::string once = h.final();
    CHECK( h.final() == once );

    // 更换密钥：结果变化
    h.reset( "other", 5 );
    h.update( "what do ya want for nothing?", 28 );
    CHECK( h.hex() !=
           "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843" );

    // 摘要长度
    CHECK( yy::HmacSha256::digest( "k", 1, "d", 1 ).size() == 32 );
    CHECK( yy::HmacMd5::digest( "k", 1, "d", 1 ).size() == 16 );
    CHECK( yy::HmacSha1::digest( "k", 1, "d", 1 ).size() == 20 );
}

TEST_CASE( "hmac empty / null safety" )
{
    // 未设密钥的默认对象：final 返回空
    yy::HmacSha256 h;
    CHECK( h.final().empty() );
    h.update( "x", 1 );  // 无密钥时 update 被忽略
    CHECK( h.final().empty() );

    // nullptr / 0 长度不崩溃
    CHECK( yy::HmacSha256::hex( nullptr, 0, nullptr, 0 )
           == yy::HmacSha256::hex( "", 0, "", 0 ) );
}
