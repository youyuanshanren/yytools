/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   非加密哈希演示：xxHash32 / xxHash64 / MurmurHash3
 * @file    demo_hash_fast.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 演示内容：
 * 1. 官方标准向量（空串 seed=0）；
 * 2. 多种输入的 32 / 64 / 128 位哈希输出；
 * 3. 分块流式与一次性结果一致性；
 * 4. 约 64MB 数据的吞吐量参考（仅用于同机对比，不做跨平台结论）。
 ************************************************************************/
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "yy/YHashFast.h"

int main()
{
    std::printf( "==== 非加密哈希演示 ====\n" );

    // ---------------------------------------------------------------
    // 1) 官方标准向量
    // ---------------------------------------------------------------
    std::printf( "\n[1] 官方标准向量（空串, seed=0）\n" );
    const uint32_t e32 = yy::xxHash32( "", 0 );
    const uint64_t e64 = yy::xxHash64( "", 0 );
    std::printf( "  xxHash32(\"\") = 0x%08X (期望 0x02CC5D05) %s\n", e32,
                 e32 == 0x02CC5D05u ? "OK" : "FAIL" );
    std::printf( "  xxHash64(\"\") = 0x%016llX (期望 0xEF46DB3751D8E999) %s\n",
                 static_cast<unsigned long long>( e64 ),
                 e64 == 0xEF46DB3751D8E999ULL ? "OK" : "FAIL" );

    // ---------------------------------------------------------------
    // 2) 常见输入的三种哈希
    // ---------------------------------------------------------------
    std::printf( "\n[2] 常见输入\n" );
    const char* samples[] = { "a", "abc", "hello", "Hello, world!",
                              "The quick brown fox jumps over the lazy dog" };
    for ( const char* s : samples )
    {
        uint64_t h1 = 0;
        uint64_t h2 = 0;
        const size_t n = std::string( s ).size();
        yy::murmurHash3_x64_128( s, n, 0, h1, h2 );
        std::printf( "  %-45s xxh32=0x%08X xxh64=0x%016llX mm3_32=0x%08X\n", s,
                     yy::xxHash32( s, n ),
                     static_cast<unsigned long long>( yy::xxHash64( s, n ) ),
                     yy::murmurHash3_x86_32( s, n ) );
        std::printf( "  %-45s mm3_128=(0x%016llX, 0x%016llX)\n", "",
                     static_cast<unsigned long long>( h1 ),
                     static_cast<unsigned long long>( h2 ) );
    }

    // ---------------------------------------------------------------
    // 3) 流式一致性
    // ---------------------------------------------------------------
    std::printf( "\n[3] 分块流式 == 一次性\n" );
    std::string data;
    for ( int i = 0; i < 1000; ++i )
    {
        data.push_back( static_cast<char>( i * 7 + 3 ) );
    }
    const uint32_t one32 = yy::xxHash32( data.data(), data.size() );
    const uint64_t one64 = yy::xxHash64( data.data(), data.size() );
    bool all_ok = true;
    for ( size_t chunk = 1; chunk <= 37; ++chunk )
    {
        yy::YXxHash32 a;
        yy::YXxHash64 b;
        for ( size_t pos = 0; pos < data.size(); pos += chunk )
        {
            const size_t n =
                ( pos + chunk <= data.size() ) ? chunk : ( data.size() - pos );
            a.update( data.data() + pos, n );
            b.update( data.data() + pos, n );
        }
        all_ok = all_ok && a.digest() == one32 && b.digest() == one64;
    }
    std::printf( "  37 种分块大小全部一致: %s\n", all_ok ? "OK" : "FAIL" );

    // ---------------------------------------------------------------
    // 4) 吞吐量参考
    // ---------------------------------------------------------------
    std::printf( "\n[4] 吞吐量（约 64MB，单线程）\n" );
    const size_t kSize = 64u * 1024u * 1024u;
    std::vector<char> big( kSize );
    uint32_t seed = 20261209u;
    for ( size_t i = 0; i < kSize; ++i )
    {
        seed = seed * 1664525u + 1013904223u;
        big[ i ] = static_cast<char>( seed >> 24 );
    }

    const auto t0 = std::chrono::steady_clock::now();
    const uint32_t r32 = yy::xxHash32( big.data(), big.size() );
    const auto t1 = std::chrono::steady_clock::now();
    const uint64_t r64 = yy::xxHash64( big.data(), big.size() );
    const auto t2 = std::chrono::steady_clock::now();
    const uint32_t m32 = yy::murmurHash3_x86_32( big.data(), big.size() );
    const auto t3 = std::chrono::steady_clock::now();

    const double mb = static_cast<double>( kSize ) / ( 1024.0 * 1024.0 );
    const auto ms   = []( std::chrono::steady_clock::time_point a,
                        std::chrono::steady_clock::time_point b ) {
        return std::chrono::duration<double, std::milli>( b - a ).count();
    };
    const double t32 = ms( t0, t1 );
    const double t64 = ms( t1, t2 );
    const double tm  = ms( t2, t3 );
    std::printf( "  xxHash32 = 0x%08X  %.1f ms  %.0f MB/s\n", r32, t32,
                 t32 > 0 ? mb / ( t32 / 1000.0 ) : 0.0 );
    std::printf( "  xxHash64 = 0x%016llX  %.1f ms  %.0f MB/s\n",
                 static_cast<unsigned long long>( r64 ), t64,
                 t64 > 0 ? mb / ( t64 / 1000.0 ) : 0.0 );
    std::printf( "  mm3_32   = 0x%08X  %.1f ms  %.0f MB/s\n", m32, tm,
                 tm > 0 ? mb / ( tm / 1000.0 ) : 0.0 );

    std::printf( "\n==== 非加密哈希演示完成 ====\n" );
    return 0;
}
