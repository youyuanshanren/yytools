/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_triple_buffer.cpp
 * @file    test_triple_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：普通类型「取最新」、中间帧丢弃、智能指针类型、跨线程读写
 *       不读到回退值（依赖 _middleIndex 原子交换）。
 ************************************************************************/

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include "yy/triple_buffer.h"

#include "catch.hpp"

TEST_CASE( "triple buffer latest wins" )
{
    yy::TripleBuffer<int> buffer;

    buffer.write( 42 );
    const int* p = buffer.read();
    REQUIRE( p != nullptr );
    CHECK( *p == 42 );

    // 连写两帧，读到的应是最新一帧（中间帧被丢弃）
    buffer.write( 1 );
    buffer.write( 2 );
    p = buffer.read();
    REQUIRE( p != nullptr );
    CHECK( *p == 2 );

    // 没有新写入时重复读取返回同一帧，不会在两帧之间来回跳
    p = buffer.read();
    REQUIRE( p != nullptr );
    CHECK( *p == 2 );
}

TEST_CASE( "triple buffer smart pointer" )
{
    yy::TripleBuffer<std::shared_ptr<std::string>> buffer;

    auto first = std::make_shared<std::string>( "first" );
    buffer.write( first );
    auto got = buffer.read();
    REQUIRE( got != nullptr );
    CHECK( *got == "first" );
    CHECK( got.get() == first.get() );

    auto second = std::make_shared<std::string>( "second" );
    buffer.write( second );
    got = buffer.read();
    REQUIRE( got != nullptr );
    CHECK( *got == "second" );
    CHECK( got.get() == second.get() );
}

TEST_CASE( "triple buffer cross thread monotonic" )
{
    yy::TripleBuffer<uint64_t> buffer;
    std::atomic<bool>          done { false };
    std::atomic<bool>          monotonic { true };
    std::atomic<uint64_t>      reads { 0 };

    std::thread writer(
        [ &buffer, &done ]
        {
            for ( uint64_t i = 1; i <= 20000; ++i )
            {
                buffer.write( i );
            }
            done.store( true );
        } );

    std::thread reader(
        [ &buffer, &done, &monotonic, &reads ]
        {
            uint64_t prev = 0;
            do
            {
                const uint64_t* p = buffer.read();
                if ( p == nullptr || *p < prev )
                {
                    monotonic.store( false );
                    return;
                }
                prev = *p;
                reads.fetch_add( 1 );
            } while ( !done.load() );
        } );

    writer.join();
    reader.join();

    CHECK( monotonic.load() );
    CHECK( reads.load() > 0 );
}
