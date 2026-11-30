/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   内存分配模块演示
 * @file    demo_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 演示内容：
 * 1. yy::alloc/free/zalloc 对齐分配与零初始化；
 * 2. yy::realloc 数据保留语义；
 * 3. yy::stl_allocator 在各类 STL 容器中的使用。
 ************************************************************************/
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>

#include "yy/library_guard.h"
#include "yy/memory.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Memory Allocator Demo ===" << std::endl;

    // ---------------------------------------------------------------
    // 测试1: alloc/free 对齐分配
    // ---------------------------------------------------------------
    std::cout << "\n[Test 1] alloc/free with alignment" << std::endl;
    const size_t kAligns[] = { 16, 32, 64, 128, 256 };
    for ( size_t i = 0; i < sizeof( kAligns ) / sizeof( kAligns[ 0 ] ); ++i )
    {
        size_t align = kAligns[ i ];
        uint8_t* p   = static_cast<uint8_t*>( yy::alloc( 1000, align ) );
        bool aligned = ( p != nullptr )
                       && ( reinterpret_cast<uintptr_t>( p ) % align == 0 );
        if ( p != nullptr )
        {
            memset( p, 0xAB, 1000 );  // 可写性验证
        }
        yy::free( p, 1000 );
        std::cout << "  alloc(1000, " << align << ") -> "
                  << ( aligned ? "aligned OK" : "FAIL" ) << std::endl;
    }

    // 非法参数
    void* bad1 = yy::alloc( 100, 0 );    // 非法：0
    void* bad2 = yy::alloc( 100, 24 );   // 非法：非 2 的幂
    void* bad3 = yy::alloc( 100, 512 );  // 非法：超过 256
    void* bad4 = yy::alloc( 0, 16 );     // 非法：n == 0
    std::cout << "  invalid params -> "
              << ( ( bad1 == nullptr && bad2 == nullptr && bad3 == nullptr
                     && bad4 == nullptr )
                       ? "correctly rejected"
                       : "FAIL" )
              << std::endl;

    // ---------------------------------------------------------------
    // 测试2: zalloc 零初始化
    // ---------------------------------------------------------------
    std::cout << "\n[Test 2] zalloc zero-initialization" << std::endl;
    uint8_t* zp   = static_cast<uint8_t*>( yy::zalloc( 1024, 64 ) );
    bool all_zero = ( zp != nullptr );
    for ( size_t i = 0; i < 1024 && all_zero; ++i )
    {
        all_zero = ( zp[ i ] == 0 );
    }
    std::cout << "  zalloc(1024, 64) aligned: "
              << ( zp && reinterpret_cast<uintptr_t>( zp ) % 64 == 0 ? "OK"
                                                                     : "FAIL" )
              << ", all zero: " << ( all_zero ? "OK" : "FAIL" ) << std::endl;
    yy::free( zp, 1024 );

    // ---------------------------------------------------------------
    // 测试3: realloc 数据保留
    // ---------------------------------------------------------------
    std::cout << "\n[Test 3] realloc keeps old data" << std::endl;
    uint8_t* p = static_cast<uint8_t*>( yy::alloc( 100 ) );
    for ( int i = 0; i < 100; ++i )
    {
        p[ i ] = static_cast<uint8_t>( i );
    }
    uint8_t* q = static_cast<uint8_t*>( yy::realloc( p, 100, 4096 ) );
    bool keep  = ( q != nullptr );
    for ( int i = 0; i < 100 && keep; ++i )
    {
        keep = ( q[ i ] == static_cast<uint8_t>( i ) );
    }
    std::cout << "  expand 100 -> 4096, prefix kept: "
              << ( keep ? "OK" : "FAIL" ) << std::endl;
    q    = static_cast<uint8_t*>( yy::realloc( q, 4096, 50 ) );
    keep = ( q != nullptr );
    for ( int i = 0; i < 50 && keep; ++i )
    {
        keep = ( q[ i ] == static_cast<uint8_t>( i ) );
    }
    std::cout << "  shrink 4096 -> 50,  prefix kept: "
              << ( keep ? "OK" : "FAIL" ) << std::endl;
    yy::free( q, 50 );

    // ---------------------------------------------------------------
    // 测试4: stl_allocator 容器使用
    // ---------------------------------------------------------------
    std::cout << "\n[Test 4] stl_allocator with STL containers" << std::endl;

    // vector：批量插入 + 排序
    yy::yy_vector<int> vec;
    for ( int i = 0; i < 10000; ++i )
    {
        vec.push_back( ( i * 7919 ) % 10000 );
    }
    std::sort( vec.begin(), vec.end() );
    bool vec_ok =
        ( vec.size() == 10000 && vec[ 0 ] == 0 && vec[ 9999 ] == 9999 );
    std::cout << "  yy_vector<int> size=" << vec.size()
              << ", sorted: " << ( vec_ok ? "OK" : "FAIL" ) << std::endl;

    // map / set：有序容器
    yy::yy_map<int, std::string> m;
    m[ 1 ] = "one";
    m[ 2 ] = "two";
    m.emplace( 3, "three" );
    bool map_ok =
        ( m.size() == 3 && m[ 2 ] == "two" && m.find( 3 ) != m.end() );
    std::cout << "  yy_map<int,string> size=" << m.size() << ": "
              << ( map_ok ? "OK" : "FAIL" ) << std::endl;

    yy::yy_set<int> s;
    s.insert( 5 );
    s.insert( 1 );
    s.insert( 5 );  // 重复元素被忽略
    std::cout << "  yy_set<int> size=" << s.size() << ", first=" << *s.begin()
              << ": " << ( s.size() == 2 && *s.begin() == 1 ? "OK" : "FAIL" )
              << std::endl;

    // unordered_map / unordered_set：哈希容器
    yy::yy_unordered_map<std::string, int> um;
    um[ "alpha" ] = 1;
    um[ "beta" ]  = 2;
    um[ "gamma" ] = 3;
    std::cout << "  yy_unordered_map<string,int> size=" << um.size() << ": "
              << ( um.size() == 3 && um[ "beta" ] == 2 ? "OK" : "FAIL" )
              << std::endl;

    yy::yy_unordered_set<int> us;
    us.insert( 1 );
    us.insert( 2 );
    us.insert( 3 );
    std::cout << "  yy_unordered_set<int> size=" << us.size() << ": "
              << ( us.size() == 3 && us.count( 2 ) == 1 ? "OK" : "FAIL" )
              << std::endl;

    // list / deque
    yy::yy_list<int> lst;
    lst.push_back( 1 );
    lst.push_back( 2 );
    lst.push_front( 0 );
    std::cout << "  yy_list<int> front=" << lst.front()
              << ", back=" << lst.back() << ": "
              << ( lst.front() == 0 && lst.back() == 2 ? "OK" : "FAIL" )
              << std::endl;

    yy::yy_deque<int> dq;
    dq.push_back( 1 );
    dq.push_front( 0 );
    dq.push_back( 2 );
    std::cout << "  yy_deque<int> [0..2] = " << dq[ 0 ] << dq[ 1 ] << dq[ 2 ]
              << ": "
              << ( dq[ 0 ] == 0 && dq[ 1 ] == 1 && dq[ 2 ] == 2 ? "OK"
                                                                : "FAIL" )
              << std::endl;

    // 跨类型转换构造（rebind 兼容）
    yy::yy_vector<int> vec2( vec.begin(), vec.end() );  // 同类型拷贝
    yy::yy_vector<char> vc;
    vc.push_back( 'y' );
    std::cout << "  copy construct size=" << vec2.size()
              << ", rebind char: " << ( vc.size() == 1 ? "OK" : "FAIL" )
              << std::endl;

    std::cout << "\n=== Memory demo completed! ===" << std::endl;
    return 0;
}
