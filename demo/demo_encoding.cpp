/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: detect - 内存数据编码检测
 * @file    demo_encoding.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#include "yy/encoding.h"
#include "yy/library_guard.h"

namespace {

void dumpHex( const std::string& label, const std::string& data )
{
    std::cout << "  " << label << " (" << data.size() << " bytes): ";
    for ( const char c : data )
    {
        std::cout << ( c >= 0x20 && static_cast<unsigned char>( c ) < 0x7F
                           ? std::string( 1, c )
                           : std::string() );
    }
    std::cout << " |";
    for ( const char c : data )
    {
        char buf[ 8 ];
        std::snprintf(
            buf, sizeof( buf ), " %02X", static_cast<unsigned char>( c ) );
        std::cout << buf;
    }
    std::cout << std::endl;
}

}  // namespace

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Encoding Demo ===" << std::endl << std::endl;

    // 测试1: detect - 内存数据编码检测
    std::cout << "[Test 1] detect" << std::endl;
    {
        // UTF-8 的 "中文测试"
        const std::string utf8_cn =
            "\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95";
        // GBK 的 "中文测试"
        const std::string gbk_cn   = "\xD6\xD0\xCE\xC4\xB2\xE2\xCA\xD4";
        const std::string utf8_bom = "\xEF\xBB\xBF" + utf8_cn;
        const std::string u16le  = std::string( "\xFF\xFE\x2D\x00\x3D\x00", 6 );
        const std::string ascii  = "plain ascii 123";
        const std::string latin1 = "caf\xE9";

        struct Sample
        {
            const char* name;
            const std::string& data;
        };

        const Sample samples[] = {
            { "utf8(中文测试)", utf8_cn  },
            { "gbk(中文测试)",  gbk_cn   },
            { "utf8+bom",       utf8_bom },
            { "utf16le+bom",    u16le    },
            { "ascii",          ascii    },
            { "latin1(café)",   latin1   },
        };
        for ( const Sample& s : samples )
        {
            std::cout << "  " << s.name << " -> "
                      << yy::encodingName(
                             yy::detect( s.data.data(), s.data.size() ) )
                      << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试2: detectFile - 文件编码检测
    std::cout << "[Test 2] detectFile" << std::endl;
    {
        const char* tmp_name = "yy_demo_encoding_sample.txt";
        {
            std::ofstream ofs( tmp_name, std::ios::binary );
            ofs << "\xD6\xD0\xCE\xC4\xB2\xE2\xCA\xD4";  // GBK 的 "中文测试"
        }
        std::cout << "  " << tmp_name << " -> "
                  << yy::encodingName( yy::detectFile( tmp_name ) )
                  << std::endl;
        std::cout << "  missing_file.txt -> "
                  << yy::encodingName( yy::detectFile( "missing_file.txt" ) )
                  << std::endl;
        std::remove( tmp_name );
    }
    std::cout << std::endl;

    // 测试3: convert - GBK ↔ UTF-8 转换
    std::cout << "[Test 3] convert GBK <-> UTF-8" << std::endl;
    {
        const std::string utf8_cn =
            "\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95";
        std::string out, err;
        if ( yy::convert( utf8_cn,
                          out,
                          yy::TextEncoding::UTF8,
                          yy::TextEncoding::GBK,
                          &err ) )
        {
            dumpHex( "UTF8 -> GBK", out );
        }
        else
        {
            std::cout << "  UTF8 -> GBK failed: " << err << std::endl;
        }

        std::string back;
        if ( yy::convert( out,
                          back,
                          yy::TextEncoding::GBK,
                          yy::TextEncoding::UTF8,
                          &err ) )
        {
            dumpHex( "GBK -> UTF8", back );
            std::cout << "  roundtrip equal: "
                      << ( back == utf8_cn ? "yes" : "no" ) << std::endl;
        }
        else
        {
            std::cout << "  GBK -> UTF8 failed: " << err << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试4: convert - Latin1 ↔ UTF-8（纯手工路径，全平台可用）
    std::cout << "[Test 4] convert Latin1 <-> UTF-8" << std::endl;
    {
        std::string out, err;
        yy::convert( "caf\xE9",
                     out,
                     yy::TextEncoding::Latin1,
                     yy::TextEncoding::UTF8,
                     &err );
        dumpHex( "Latin1 -> UTF8", out );
        std::string back;
        yy::convert(
            out, back, yy::TextEncoding::UTF8, yy::TextEncoding::Latin1, &err );
        dumpHex( "UTF8 -> Latin1", back );
    }
    std::cout << std::endl;

    // 测试5: convert - 非法数据报错（严格模式）
    std::cout << "[Test 5] convert error handling" << std::endl;
    {
        std::string out, err;
        const std::string truncated( 1, '\xD6' );  // GBK 双字节首字节被截断
        const bool ok = yy::convert( truncated,
                                     out,
                                     yy::TextEncoding::GBK,
                                     yy::TextEncoding::UTF8,
                                     &err );
        std::cout << "  convert truncated GBK: ok=" << ( ok ? "yes" : "no" )
                  << " err=\"" << err << "\"" << std::endl;
    }
    std::cout << std::endl;

    std::cout << "=== Encoding demo completed! ===" << std::endl;
    return 0;
}
