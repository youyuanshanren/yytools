/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   UTF-8 的 "中文测试"
 * @file    test_encoding.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstdio>
#include <fstream>
#include <string>

#include "yy/YEncoding.h"

#include "catch.hpp"

namespace {

// UTF-8 的 "中文测试"
const std::string k_utf8_cn =
    "\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95";
// GBK 的 "中文测试"
const std::string k_gbk_cn = "\xD6\xD0\xCE\xC4\xB2\xE2\xCA\xD4";

}  // namespace

TEST_CASE( "encoding detect bom test" )
{
    using namespace yy;
    // UTF-8 BOM
    const std::string utf8_bom = "\xEF\xBB\xBF" + k_utf8_cn;
    CHECK( YEncoding::detect( utf8_bom.data(), utf8_bom.size() )
           == YTextEncoding::UTF8_BOM );
    // UTF-16LE BOM（含 NUL 字节，必须显式指定长度构造）
    const std::string u16le = std::string( "\xFF\xFE\x2D\x00\x3D\x00", 6 );
    CHECK( YEncoding::detect( u16le.data(), u16le.size() ) == YTextEncoding::UTF16LE );
    // UTF-16BE BOM
    const std::string u16be = std::string( "\xFE\xFF\x00\x2D\x00\x3D", 6 );
    CHECK( YEncoding::detect( u16be.data(), u16be.size() ) == YTextEncoding::UTF16BE );
    // 无 BOM 的 UTF-16 启发式（ASCII 内容交替 0 字节）
    const std::string u16le_nobom =
        std::string( "\x41\x00\x42\x00\x43\x00", 6 );
    CHECK( YEncoding::detect( u16le_nobom.data(), u16le_nobom.size() )
           == YTextEncoding::UTF16LE );
    const std::string u16be_nobom =
        std::string( "\x00\x41\x00\x42\x00\x43", 6 );
    CHECK( YEncoding::detect( u16be_nobom.data(), u16be_nobom.size() )
           == YTextEncoding::UTF16BE );
}

TEST_CASE( "encoding detect content test" )
{
    using namespace yy;
    const std::string ascii = "plain ascii 123";
    CHECK( YEncoding::detect( ascii.data(), ascii.size() ) == YTextEncoding::ASCII );

    CHECK( YEncoding::detect( k_utf8_cn.data(), k_utf8_cn.size() ) == YTextEncoding::UTF8 );
    CHECK( YEncoding::detect( k_gbk_cn.data(), k_gbk_cn.size() ) == YTextEncoding::GBK );

    // 拉丁系 UTF-8（全部码点位于拉丁补充区）优先判 UTF-8
    const std::string utf8_accents = "caf\xC3\xA9";  // café 的 UTF-8
    CHECK( YEncoding::detect( utf8_accents.data(), utf8_accents.size() )
           == YTextEncoding::UTF8 );
    // Latin-1（无法配对成 GBK、非法 UTF-8）
    const std::string latin1 = "caf\xE9";
    CHECK( YEncoding::detect( latin1.data(), latin1.size() ) == YTextEncoding::Latin1 );

    // 空数据
    CHECK( YEncoding::detect( nullptr, 0 ) == YTextEncoding::Unknown );
    const std::string empty;
    CHECK( YEncoding::detect( empty.data(), empty.size() ) == YTextEncoding::Unknown );
}

TEST_CASE( "encoding detect file test" )
{
    using namespace yy;
    const char* tmp_name = "yy_test_encoding_gbk.tmp";
    {
        std::ofstream ofs( tmp_name, std::ios::binary );
        REQUIRE( ofs.is_open() );
        ofs << k_gbk_cn;
    }
    CHECK( YEncoding::detectFile( tmp_name ) == YTextEncoding::GBK );
    std::remove( tmp_name );

    // 文件不存在
    CHECK( YEncoding::detectFile( "no_such_file_yy_encoding.bin" )
           == YTextEncoding::Unknown );

    // UTF-8 BOM 文件
    const char* tmp_bom = "yy_test_encoding_utf8bom.tmp";
    {
        std::ofstream ofs( tmp_bom, std::ios::binary );
        REQUIRE( ofs.is_open() );
        ofs << "\xEF\xBB\xBF" << k_utf8_cn;
    }
    CHECK( YEncoding::detectFile( tmp_bom ) == YTextEncoding::UTF8_BOM );
    std::remove( tmp_bom );
}

// Android bionic 不提供 iconv，GBK / UTF-16 转码明确返回 false（见
// docs/yytools已实现模块.md 的平台矩阵），因此这两个跨码页用例只在
// 有 iconv 的平台（Linux / QNX / Windows）上执行。
#if !defined( __ANDROID__ )
TEST_CASE( "encoding convert gbk utf8 test" )
{
    using namespace yy;
    std::string out;
    std::string err;

    // UTF8 -> GBK
    REQUIRE( YEncoding::convert(
        k_utf8_cn, out, YTextEncoding::UTF8, YTextEncoding::GBK, &err ) );
    CHECK( err.empty() );
    CHECK( out == k_gbk_cn );

    // GBK -> UTF8 往返一致
    std::string back;
    REQUIRE(
        YEncoding::YEncoding::convert( out, back, YTextEncoding::GBK, YTextEncoding::UTF8, &err ) );
    CHECK( err.empty() );
    CHECK( back == k_utf8_cn );

    // 不传 err 参数亦可
    std::string out2;
    REQUIRE(
        YEncoding::YEncoding::convert( k_utf8_cn, out2, YTextEncoding::UTF8, YTextEncoding::GBK ) );
    CHECK( out2 == k_gbk_cn );
}

TEST_CASE( "encoding convert utf16 test" )
{
    using namespace yy;
    const std::string src = k_utf8_cn + "ABC123";
    std::string out;
    std::string back;
    std::string err;

    // UTF8 <-> UTF16LE 往返
    REQUIRE(
        YEncoding::YEncoding::convert( src, out, YTextEncoding::UTF8, YTextEncoding::UTF16LE, &err ) );
    CHECK( err.empty() );
    CHECK( out.size() >= src.size() );  // 至少 2 字节/字符
    REQUIRE(
        YEncoding::YEncoding::convert( out, back, YTextEncoding::UTF16LE, YTextEncoding::UTF8, &err ) );
    CHECK( back == src );

    // UTF8 <-> UTF16BE 往返
    back.clear();
    REQUIRE(
        YEncoding::YEncoding::convert( src, out, YTextEncoding::UTF8, YTextEncoding::UTF16BE, &err ) );
    REQUIRE(
        YEncoding::YEncoding::convert( out, back, YTextEncoding::UTF16BE, YTextEncoding::UTF8, &err ) );
    CHECK( back == src );
}
#endif  // !__ANDROID__

TEST_CASE( "encoding convert latin1 utf8 test" )
{
    using namespace yy;
    std::string out;
    std::string err;

    // Latin1 -> UTF8
    REQUIRE( YEncoding::convert(
        "caf\xE9", out, YTextEncoding::Latin1, YTextEncoding::UTF8, &err ) );
    CHECK( out == "caf\xC3\xA9" );

    // UTF8 -> Latin1 往返
    std::string back;
    REQUIRE(
        YEncoding::YEncoding::convert( out, back, YTextEncoding::UTF8, YTextEncoding::Latin1, &err ) );
    CHECK( back == "caf\xE9" );

    // UTF8 含 Latin-1 无法表示的字符（中文）
    CHECK_FALSE( YEncoding::convert(
        k_utf8_cn, out, YTextEncoding::UTF8, YTextEncoding::Latin1, &err ) );
    CHECK_FALSE( err.empty() );
    CHECK( out.empty() );
}

TEST_CASE( "encoding convert edge test" )
{
    using namespace yy;
    std::string out;
    std::string err;

    // 同编码直接拷贝
    REQUIRE(
        YEncoding::YEncoding::convert( "same", out, YTextEncoding::UTF8, YTextEncoding::UTF8, &err ) );
    CHECK( out == "same" );
    REQUIRE(
        YEncoding::YEncoding::convert( k_gbk_cn, out, YTextEncoding::GBK, YTextEncoding::GBK, &err ) );
    CHECK( out == k_gbk_cn );

    // UTF8_BOM 按 UTF-8 处理（hex 转义后接字母需断开拼接，避免转义吞字）
    REQUIRE( YEncoding::YEncoding::convert( "\xEF\xBB\xBF"
                      "abc",
                      out,
                      YTextEncoding::UTF8_BOM,
                      YTextEncoding::UTF8,
                      &err ) );
    CHECK( out
           == "\xEF\xBB\xBF"
              "abc" );
    REQUIRE( YEncoding::convert(
        "abc", out, YTextEncoding::UTF8, YTextEncoding::UTF8_BOM, &err ) );
    CHECK( out == "abc" );

    // ASCII -> 单字节系恒等
    REQUIRE( YEncoding::convert(
        "abc123", out, YTextEncoding::ASCII, YTextEncoding::GBK, &err ) );
    CHECK( out == "abc123" );
    REQUIRE( YEncoding::convert(
        "abc123", out, YTextEncoding::ASCII, YTextEncoding::UTF8, &err ) );
    CHECK( out == "abc123" );

    // 未知编码报错
    CHECK_FALSE(
        YEncoding::YEncoding::convert( "x", out, YTextEncoding::Unknown, YTextEncoding::UTF8, &err ) );
    CHECK_FALSE( err.empty() );
    CHECK_FALSE(
        YEncoding::YEncoding::convert( "x", out, YTextEncoding::UTF8, YTextEncoding::Unknown, &err ) );
    CHECK_FALSE( err.empty() );

#if !defined( __ANDROID__ )
    // 截断的 GBK 双字节（首字节后缺失尾字节）
    const std::string truncated( 1, '\xD6' );
    CHECK_FALSE( YEncoding::convert(
        truncated, out, YTextEncoding::GBK, YTextEncoding::UTF8, &err ) );
    CHECK_FALSE( err.empty() );
    CHECK( out.empty() );

    // 非法字节序列（0xFF 不属于合法 UTF-8 首字节/GBK 尾字节范围）
    const std::string illegal( "\x41\xFF\x42" );
    CHECK_FALSE(
        YEncoding::YEncoding::convert( illegal, out, YTextEncoding::UTF8, YTextEncoding::GBK, &err ) );
    CHECK_FALSE( err.empty() );
#endif
}
