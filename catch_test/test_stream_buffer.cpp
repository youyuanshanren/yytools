/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_stream_buffer.cpp
 * @file    test_stream_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "yy/YFile.h"
#include "yy/YFs.h"
#include "yy/YStreamBuffer.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "stream buffer basic" )
{
    StreamBuffer<int> buf( 4, 1 );

    SECTION( "initial state" )
    {
        CHECK( buf.capacity() == 4 );
        CHECK( buf.size() == 0 );
        CHECK( buf.freeSlots() == 4 );
        CHECK( buf.lowWatermark() == 1 );
        CHECK( buf.isClosed() == false );
    }

    SECTION( "write and read" )
    {
        CHECK( buf.write( 42, 100 ) == true );
        CHECK( buf.size() == 1 );
        CHECK( buf.produced() == 1 );

        int v = 0;
        CHECK( buf.read( v, 100 ) == true );
        CHECK( v == 42 );
        CHECK( buf.size() == 0 );
        CHECK( buf.consumed() == 1 );
    }

    SECTION( "try read on empty buffer fails" )
    {
        int v = 0;
        CHECK( buf.tryRead( v ) == false );
    }

    SECTION( "capacity is clamped to at least one" )
    {
        StreamBuffer<int> tiny( 0, 0 );
        CHECK( tiny.capacity() == 1 );
        CHECK( tiny.lowWatermark() == 1 );
    }
}

TEST_CASE( "stream buffer backpressure" )
{
    StreamBuffer<int> buf( 4, 1 );

    SECTION( "buffer becomes full and try write fails" )
    {
        for ( int i = 0; i < 4; ++i )
        {
            CHECK( buf.tryWrite( i ) == true );
        }
        CHECK( buf.size() == 4 );
        CHECK( buf.freeSlots() == 0 );
        CHECK( buf.tryWrite( 99 ) == false );
    }

    SECTION( "waitWritable times out when full" )
    {
        for ( int i = 0; i < 4; ++i )
        {
            buf.tryWrite( i );
        }
        const auto t0 = chrono::steady_clock::now();
        CHECK( buf.waitWritable( 100 ) == false );
        const auto ms = chrono::duration_cast<chrono::milliseconds>(
                            chrono::steady_clock::now() - t0 )
                            .count();
        CHECK( ms >= 80 );
        CHECK( ms < 400 );
    }

    SECTION( "producer wakes after consumer drains past low watermark" )
    {
        for ( int i = 0; i < 4; ++i )
        {
            buf.tryWrite( i );
        }
        CHECK( buf.waitWritable( 50 ) == false );

        int v = 0;
        CHECK( buf.tryRead( v ) == true );
        // 空闲槽数已越过低水位
        CHECK( buf.waitWritable( 100 ) == true );
    }

    SECTION( "raising the low watermark delays the producer" )
    {
        buf.setLowWatermark( 3 );
        CHECK( buf.lowWatermark() == 3 );
        for ( int i = 0; i < 4; ++i )
        {
            buf.tryWrite( i );
        }
        // 消费 1 个后空闲 1 < 低水位 3 → 仍不可写
        int v = 0;
        buf.tryRead( v );
        CHECK( buf.waitWritable( 50 ) == false );
        // 再消费 2 个后空闲 3 >= 3 → 可写
        buf.tryRead( v );
        buf.tryRead( v );
        CHECK( buf.waitWritable( 100 ) == true );
    }
}

TEST_CASE( "stream buffer close semantics" )
{
    SECTION( "remaining elements are readable after close" )
    {
        StreamBuffer<int> buf( 4 );
        buf.tryWrite( 1 );
        buf.tryWrite( 2 );
        buf.close();

        CHECK( buf.isClosed() == true );
        CHECK( buf.tryWrite( 3 ) == false );
        CHECK( buf.write( 4, 10 ) == false );

        int v   = 0;
        int got = 0;
        while ( buf.read( v, 100 ) )
        {
            ++got;
        }
        CHECK( got == 2 );
    }

    SECTION( "read on closed and empty buffer returns false" )
    {
        StreamBuffer<int> buf( 4 );
        buf.close();
        int v = 0;
        CHECK( buf.read( v, 100 ) == false );
    }
}

TEST_CASE( "stream buffer producer consumer" )
{
    StreamBuffer<int> buf( 8, 2 );
    atomic<int>       sum { 0 };
    atomic<int>       count { 0 };

    thread consumer( [ & ] {
        int v = 0;
        while ( buf.read( v, -1 ) )
        {
            sum += v;
            ++count;
        }
    } );

    for ( int i = 1; i <= 1000; ++i )
    {
        CHECK( buf.write( i, 5000 ) == true );
    }
    buf.close();

    consumer.join();

    CHECK( count.load() == 1000 );
    CHECK( sum.load() == 1000 * 1001 / 2 );
}

TEST_CASE( "stream buffer file chunk producer" )
{
    yy::YTempDir tmp( "", "yytools_test_sb_" );
    REQUIRE( tmp.ok() );
    const string path = yy::pathJoin( tmp.path(), "big.bin" );
    const size_t kChunk = 16 * 1024;
    const size_t kTotal = 512 * 1024;

    {
        File f( path, FileMode::WriteOnly | FileMode::Truncate );
        REQUIRE( f.isOpen() );
        const string block( kChunk, 'Z' );
        for ( size_t written = 0; written < kTotal; written += kChunk )
        {
            REQUIRE( f.write( block ) );
        }
        f.close();
    }

    StreamBuffer<string> buf( 4, 1 );
    atomic<size_t>       total { 0 };
    atomic<int>          chunks { 0 };

    thread consumer( [ & ] {
        string chunk;
        while ( buf.read( chunk, -1 ) )
        {
            total += chunk.size();
            ++chunks;
        }
    } );

    const bool produced = produceFileChunks( buf, path, kChunk, 5000 );
    buf.close();
    consumer.join();

    CHECK( produced == true );
    CHECK( total.load() == kTotal );
    CHECK( chunks.load() == static_cast<int>( kTotal / kChunk ) );
}

TEST_CASE( "stream buffer produce from missing file" )
{
    StreamBuffer<string> buf( 4, 1 );
    CHECK( produceFileChunks( buf, "/definitely/not/exist.bin", 1024, 100 ) == false );
}
