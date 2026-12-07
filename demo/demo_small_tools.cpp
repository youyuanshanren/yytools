/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: ScopeGuard / defer - RAII 作用域退出执行
 * @file    demo_small_tools.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "yy/bit_array.h"
#include "yy/library_guard.h"
#include "yy/random.h"
#include "yy/scope_guard.h"
#include "yy/uuid.h"
#include "yy/version.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Small Tools Demo ===" << std::endl << std::endl;

    // 测试1: ScopeGuard / defer - RAII 作用域退出执行
    std::cout << "[Test 1] ScopeGuard / defer" << std::endl;
    {
        int order = 0;
        {
            yy::ScopeGuard g1(
                [ &order ]
                {
                    std::cout << "  g1 run at scope exit, order=" << ++order
                              << std::endl;
                } );
            auto g2 = yy::defer(
                [ &order ]
                { std::cout << "  g2 run, order=" << ++order << std::endl; } );
            std::cout << "  both guards registered" << std::endl;
            g2.dismiss();
            std::cout << "  g2 dismissed (will not run)" << std::endl;
        }  // g1 在此处执行
        std::cout << "  order=" << order << std::endl;
    }
    std::cout << std::endl;

    // 测试2: Random - 可复现与区间
    std::cout << "[Test 2] Random (mt19937_64, thread_local)" << std::endl;
    {
        yy::Random rng;
        rng.seed( 42 );
        const uint64_t first = rng.nextU64();
        rng.seed( 42 );
        std::cout << "  seed(42) reproducible: "
                  << ( rng.nextU64() == first ? "yes" : "no" ) << std::endl;
        std::cout << "  randU32() = " << yy::randU32() << std::endl;
        std::cout << "  randRange(1, 6) x8:";
        for ( int i = 0; i < 8; ++i )
        {
            std::cout << " " << yy::randRange( 1, 6 );
        }
        std::cout << std::endl;
        std::cout << "  randDouble(0.0, 1.0) = " << yy::randDouble( 0.0, 1.0 )
                  << std::endl;
        std::cout << "  randBool() = " << ( yy::randBool() ? "true" : "false" )
                  << std::endl;
    }
    std::cout << std::endl;

    // 测试3: UUID v4 生成与校验
    std::cout << "[Test 3] UUID v4" << std::endl;
    {
        std::set<std::string> uniq;
        for ( int i = 0; i < 3; ++i )
        {
            const std::string u = yy::uuidGenerate();
            uniq.insert( u );
            std::cout << "  uuid = " << u
                      << " (valid: " << ( yy::isUuid( u ) ? "yes" : "no" )
                      << ")" << std::endl;
        }
        std::cout << "  uniqueness: " << uniq.size() << "/3" << std::endl;
        std::cout << "  isUuid(\"not-a-uuid\") = "
                  << ( yy::isUuid( "not-a-uuid" ) ? "yes" : "no" ) << std::endl;
    }
    std::cout << std::endl;

    // 测试4: BitArray 位图
    std::cout << "[Test 4] BitArray" << std::endl;
    {
        yy::BitArray bits( 70 );
        bits.set( 0 );
        bits.set( 3 );
        bits.set( 69 );
        std::cout << "  size=" << bits.size() << " count=" << bits.count()
                  << " test(3)=" << ( bits.test( 3 ) ? "1" : "0" )
                  << " [64]=" << ( bits[ 64 ] ? "1" : "0" ) << std::endl;
        bits.set( 3, false );
        std::cout << "  after clear bit3: count=" << bits.count() << std::endl;
        bits.setAll();
        std::cout << "  setAll: count=" << bits.count() << std::endl;
        bits.clearAll();
        std::cout << "  clearAll: count=" << bits.count() << std::endl;
    }
    std::cout << std::endl;

    // 测试5: Version 比较
    std::cout << "[Test 5] Version compare" << std::endl;
    {
        std::cout << "  compare(\"1.2.3\", \"1.10.0\") = "
                  << yy::Version::compare( "1.2.3", "1.10.0" )
                  << "  (缺段/逐段数值比较)" << std::endl;
        std::cout << "  compare(\"1.2\", \"1.2.0\") = "
                  << yy::Version::compare( "1.2", "1.2.0" ) << std::endl;
        std::cout << "  compare(\"2.0\", \"1.9.9\") = "
                  << yy::Version::compare( "2.0", "1.9.9" ) << std::endl;
        std::cout << "  compare(\"5\", \"0.9\") = "
                  << yy::Version::compare( "5", "0.9" ) << std::endl;
    }
    std::cout << std::endl;

    std::cout << "=== Small Tools demo completed! ===" << std::endl;
    return 0;
}
