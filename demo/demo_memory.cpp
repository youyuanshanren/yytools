/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YMemory 分配器演示：alloc/zalloc/realloc 对齐与清零
 * @file    demo_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstring>
#include <iostream>

#include "yy/YMemory.h"

using namespace yy;

int main()
{
    std::cout << "=== YMemory demo ===" << std::endl;

    // alloc + free
    {
        void* p = YMemory::alloc( 100 );
        std::cout << "  alloc(100) -> " << p << std::endl;
        YMemory::free( p, 100 );
        std::cout << "  free done" << std::endl;
    }

    // zalloc 清零
    {
        void* p = YMemory::zalloc( 64 );
        bool allZero = true;
        for ( int i = 0; i < 64; ++i )
        {
            if ( static_cast<uint8_t*>( p )[ i ] != 0 )
            {
                allZero = false;
                break;
            }
        }
        std::cout << "  zalloc(64) all zero: " << ( allZero ? "yes" : "no" )
                  << std::endl;
        YMemory::free( p, 64 );
    }

    // realloc 数据保留
    {
        void* p = YMemory::alloc( 32 );
        std::memset( p, 0xAB, 32 );
        void* q = YMemory::realloc( p, 32, 64 );
        bool preserved = true;
        for ( int i = 0; i < 32; ++i )
        {
            if ( static_cast<uint8_t*>( q )[ i ] != 0xAB )
            {
                preserved = false;
                break;
            }
        }
        std::cout << "  realloc(32->64) preserved: "
                  << ( preserved ? "yes" : "no" ) << std::endl;
        YMemory::free( q, 64 );
    }

    // 对齐检查
    {
        void* p = YMemory::alloc( 16, 64 );
        std::cout << "  alloc(16, 64) aligned to 64: "
                  << ( ( reinterpret_cast<uintptr_t>( p ) & 0x3F ) == 0
                          ? "yes"
                          : "no" )
                  << std::endl;
        YMemory::free( p, 16 );
    }

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
