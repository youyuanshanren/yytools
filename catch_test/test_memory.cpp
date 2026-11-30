/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   memory 模块单测：对齐分配 / 配对释放 / realloc / stl_allocator
 * @file    test_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "yy/memory.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

TEST_CASE( "alloc returns properly aligned memory" )
{
    const size_t aligns[] = { 16, 32, 64, 128, 256 };
    for ( size_t align : aligns )
    {
        for ( size_t size :
              { size_t( 1 ), size_t( 64 ), size_t( 1000 ), size_t( 65536 ) } )
        {
            void* p = yy::alloc( size, align );
            REQUIRE( p != nullptr );
            INFO( "size=" << size << ", align=" << align );
            CHECK( reinterpret_cast<uintptr_t>( p ) % align == 0 );
            memset( p, 0xAB, size );  // 可写性
            yy::free( p, size );
        }
    }
}

TEST_CASE( "alloc default align works" )
{
    void* p = yy::alloc( 123 );  // 默认 16 对齐
    REQUIRE( p != nullptr );
    CHECK( reinterpret_cast<uintptr_t>( p ) % 16 == 0 );
    memset( p, 0, 123 );
    yy::free( p, 123 );

    // 显示传入 16 与默认值等价
    void* q = yy::alloc( 123, 16 );
    REQUIRE( q != nullptr );
    CHECK( reinterpret_cast<uintptr_t>( q ) % 16 == 0 );
    yy::free( q, 123 );
}

TEST_CASE( "alloc rejects invalid parameters" )
{
    CHECK( yy::alloc( 0, 16 ) == nullptr );     // n == 0
    CHECK( yy::alloc( 100, 0 ) == nullptr );    // align == 0
    CHECK( yy::alloc( 100, 24 ) == nullptr );   // 非 2 的幂
    CHECK( yy::alloc( 100, 512 ) == nullptr );  // 超过 256 上限
    CHECK( yy::alloc( 100, 3 ) == nullptr );    // 非 2 的幂

    // nullptr 释放安全
    yy::free( nullptr, 0 );
    yy::free( nullptr, 100 );
}

TEST_CASE( "zalloc returns zeroed memory" )
{
    uint8_t* p = static_cast<uint8_t*>( yy::zalloc( 4096, 64 ) );
    REQUIRE( p != nullptr );
    CHECK( reinterpret_cast<uintptr_t>( p ) % 64 == 0 );
    bool all_zero = true;
    for ( size_t i = 0; i < 4096; ++i )
    {
        all_zero = all_zero && ( p[ i ] == 0 );
    }
    CHECK( all_zero );
    yy::free( p, 4096 );

    CHECK( yy::zalloc( 0, 16 ) == nullptr );
    CHECK( yy::zalloc( 100, 24 ) == nullptr );
}

TEST_CASE( "realloc keeps old data" )
{
    uint8_t* p = static_cast<uint8_t*>( yy::alloc( 100 ) );
    REQUIRE( p != nullptr );
    for ( int i = 0; i < 100; ++i )
    {
        p[ i ] = static_cast<uint8_t>( i * 3 + 1 );
    }

    // 扩容：前 100 字节保持
    uint8_t* q = static_cast<uint8_t*>( yy::realloc( p, 100, 4096 ) );
    REQUIRE( q != nullptr );
    bool keep = true;
    for ( int i = 0; i < 100; ++i )
    {
        keep = keep && ( q[ i ] == static_cast<uint8_t>( i * 3 + 1 ) );
    }
    CHECK( keep );
    memset( q + 100, 0xCD, 4096 - 100 );  // 扩容区域可写

    // 缩容：前 50 字节保持
    q = static_cast<uint8_t*>( yy::realloc( q, 4096, 50 ) );
    REQUIRE( q != nullptr );
    keep = true;
    for ( int i = 0; i < 50; ++i )
    {
        keep = keep && ( q[ i ] == static_cast<uint8_t>( i * 3 + 1 ) );
    }
    CHECK( keep );
    yy::free( q, 50 );

    // realloc(nullptr, 0, n) 等价 alloc(n)
    void* r = yy::realloc( nullptr, 0, 128 );
    REQUIRE( r != nullptr );
    yy::free( r, 128 );

    // realloc(p, n, 0) 释放并返回 nullptr
    void* s = yy::alloc( 64 );
    REQUIRE( s != nullptr );
    CHECK( yy::realloc( s, 64, 0 ) == nullptr );
}

TEST_CASE( "alloc free stress pairing" )
{
    // 配对分配/释放 1000 次，验证无崩溃与复用正常
    std::vector<void*> ptrs;
    for ( int i = 0; i < 1000; ++i )
    {
        size_t size = static_cast<size_t>( 1 + ( i % 512 ) );
        void* p     = yy::alloc( size, 16 );
        REQUIRE( p != nullptr );
        memset( p, static_cast<int>( i & 0xFF ), size );
        ptrs.push_back( p );
    }
    for ( size_t i = 0; i < ptrs.size(); ++i )
    {
        yy::free( ptrs[ i ],
                  static_cast<size_t>( 1 + ( static_cast<int>( i ) % 512 ) ) );
    }
    SUCCEED( "alloc/free stress pairing OK" );
}

TEST_CASE( "stl_allocator with vector" )
{
    yy::yy_vector<int> vec;
    REQUIRE( vec.get_allocator() == yy::stl_allocator<int>() );

    for ( int i = 0; i < 10000; ++i )
    {
        vec.push_back( ( i * 7919 ) % 10000 );
    }
    CHECK( vec.size() == 10000 );
    std::sort( vec.begin(), vec.end() );
    CHECK( vec.front() == 0 );
    CHECK( vec.back() == 9999 );

    // 拷贝构造（同类型 allocator 转换）
    yy::yy_vector<int> vec2( vec );
    CHECK( vec2.size() == vec.size() );
    CHECK( vec2[ 500 ] == vec[ 500 ] );

    // erase / resize
    vec2.erase( vec2.begin(), vec2.begin() + 100 );
    CHECK( vec2.size() == 9900 );
    vec2.resize( 10 );
    CHECK( vec2.size() == 10 );
}

TEST_CASE( "stl_allocator with associative containers" )
{
    yy::yy_map<int, std::string> m;
    m[ 3 ] = "three";
    m[ 1 ] = "one";
    m.emplace( 2, "two" );
    REQUIRE( m.size() == 3 );
    CHECK( m.begin()->first == 1 );  // 有序
    auto it = m.find( 2 );
    REQUIRE( it != m.end() );
    CHECK( it->second == "two" );
    m.erase( 1 );
    CHECK( m.size() == 2 );

    yy::yy_set<std::string> s;
    s.insert( "b" );
    s.insert( "a" );
    s.insert( "c" );
    s.insert( "a" );  // 重复
    REQUIRE( s.size() == 3 );
    CHECK( *s.begin() == "a" );

    yy::yy_unordered_map<int, int> um;
    for ( int i = 0; i < 100; ++i )
    {
        um[ i ] = i * i;
    }
    CHECK( um.size() == 100 );
    CHECK( um[ 42 ] == 1764 );
    um.erase( 42 );
    CHECK( um.size() == 99 );
    CHECK( um.find( 42 ) == um.end() );

    yy::yy_unordered_set<int> us;
    us.insert( 1 );
    us.insert( 2 );
    us.insert( 3 );
    us.insert( 2 );
    CHECK( us.size() == 3 );
    CHECK( us.count( 3 ) == 1 );
}

TEST_CASE( "stl_allocator with list and deque" )
{
    yy::yy_list<int> lst;
    lst.push_back( 1 );
    lst.push_back( 2 );
    lst.push_front( 0 );
    REQUIRE( lst.size() == 3 );
    CHECK( lst.front() == 0 );
    CHECK( lst.back() == 2 );
    lst.pop_front();
    CHECK( lst.front() == 1 );

    yy::yy_deque<int> dq;
    dq.push_back( 1 );
    dq.push_front( 0 );
    dq.push_back( 2 );
    REQUIRE( dq.size() == 3 );
    CHECK( dq[ 0 ] == 0 );
    CHECK( dq[ 1 ] == 1 );
    CHECK( dq[ 2 ] == 2 );
    dq.pop_back();
    CHECK( dq.back() == 1 );
}

TEST_CASE( "stl_allocator rebind works" )
{
    // rebind 兼容：rebind 到 double 的分配器可正常分配释放
    yy::stl_allocator<int>::rebind<double>::other da;
    double* p = da.allocate( 4 );
    REQUIRE( p != nullptr );
    p[ 0 ] = 1.5;
    p[ 3 ] = 3.5;
    da.deallocate( p, 4 );

    // 跨类型转换构造：vector<int> 数据拷贝到 vector<double> 容器
    yy::yy_vector<int> vi;
    vi.push_back( 1 );
    yy::yy_vector<double> vd( vi.begin(), vi.end() );
    CHECK( vd.size() == 1 );
    CHECK( vd[ 0 ] == 1.0 );
}
