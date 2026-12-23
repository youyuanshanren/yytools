/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   内存分配单测：alloc/zalloc/realloc/free 基本功能与对齐
 * @file    test_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdint>
#include <cstring>

#include "yy/YMemory.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "alloc returns non-null for valid size" )
{
    void* p = YMemory::alloc( 100 );
    CHECK( p != nullptr );
    YMemory::free( p, 100 );
}

TEST_CASE( "alloc zero size returns null" )
{
    void* p = YMemory::alloc( 0 );
    CHECK( p == nullptr );
}

TEST_CASE( "zalloc returns zeroed memory" )
{
    void* p = YMemory::zalloc( 64 );
    CHECK( p != nullptr );
    // 验证全零
    bool allZero = true;
    for ( int i = 0; i < 64; ++i )
    {
        if ( static_cast<uint8_t*>( p )[ i ] != 0 )
        {
            allZero = false;
            break;
        }
    }
    CHECK( allZero );
    YMemory::free( p, 64 );
}

TEST_CASE( "realloc preserves data" )
{
    void* p = YMemory::alloc( 32 );
    std::memset( p, 0xAB, 32 );
    void* q = YMemory::realloc( p, 32, 64 );
    CHECK( q != nullptr );
    // 验证前 32 字节保留
    bool preserved = true;
    for ( int i = 0; i < 32; ++i )
    {
        if ( static_cast<uint8_t*>( q )[ i ] != 0xAB )
        {
            preserved = false;
            break;
        }
    }
    CHECK( preserved );
    YMemory::free( q, 64 );
}

TEST_CASE( "realloc null is equivalent to alloc" )
{
    void* p = YMemory::realloc( nullptr, 0, 48 );
    CHECK( p != nullptr );
    YMemory::free( p, 48 );
}

TEST_CASE( "free null is safe" )
{
    YMemory::free( nullptr, 0 );
    SUCCEED( "free(nullptr) completed safely" );
}

TEST_CASE( "alloc alignment" )
{
    void* p = YMemory::alloc( 16, 16 );
    CHECK( p != nullptr );
    // 16 字节对齐
    CHECK( ( reinterpret_cast<uintptr_t>( p ) & 0xF ) == 0 );
    YMemory::free( p, 16 );

    void* q = YMemory::alloc( 16, 64 );
    CHECK( q != nullptr );
    CHECK( ( reinterpret_cast<uintptr_t>( q ) & 0x3F ) == 0 );
    YMemory::free( q, 16 );
}
