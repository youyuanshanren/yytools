/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_double_buffer.cpp
 * @file    test_double_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "yy/double_buffer.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "double buffer basic exchange" )
{
    DoubleBuffer<int> buf;

    SECTION( "empty buffer has no pending frame" )
    {
        CHECK( buf.hasPending() == false );
        const int* frame = nullptr;
        CHECK( buf.tryAcquireForRead( &frame ) == false );
        CHECK( frame == nullptr );
    }

    SECTION( "write then read returns the same value" )
    {
        int* slot = buf.acquireForWrite();
        *slot    = 42;
        buf.commit();

        CHECK( buf.hasPending() == true );
        const int* frame = buf.acquireForRead();
        REQUIRE( frame != nullptr );
        CHECK( *frame == 42 );
        buf.release();
    }

    SECTION( "write convenience overload" )
    {
        CHECK( buf.write( 7 ) == true );
        const int* frame = buf.acquireForRead();
        REQUIRE( frame != nullptr );
        CHECK( *frame == 7 );
    }
}

TEST_CASE( "double buffer does not drop frames" )
{
    const int        kFrames = 500;
    DoubleBuffer<int> buf;

    vector<int> received;
    mutex      mtx;

    thread reader( [ & ] {
        while ( received.size() < static_cast<size_t>( kFrames ) )
        {
            const int* frame = buf.acquireForRead();
            {
                lock_guard<mutex> lock( mtx );
                received.push_back( *frame );
            }
            buf.release();
        }
    } );

    for ( int i = 0; i < kFrames; ++i )
    {
        int* slot = buf.acquireForWrite();
        *slot    = i;
        buf.commit();
    }

    reader.join();

    REQUIRE( received.size() == static_cast<size_t>( kFrames ) );
    // 顺序也必须一致
    for ( int i = 0; i < kFrames; ++i )
    {
        CHECK( received[ static_cast<size_t>( i ) ] == i );
    }
}

TEST_CASE( "double buffer try variants" )
{
    DoubleBuffer<std::string> buf;

    SECTION( "try acquire for write on free buffer succeeds" )
    {
        std::string* slot = nullptr;
        REQUIRE( buf.tryAcquireForWrite( &slot ) == true );
        REQUIRE( slot != nullptr );
        *slot = "hello";
        buf.commit();
    }

    SECTION( "second try acquire for write fails while writer holds slot" )
    {
        std::string* slot = nullptr;
        REQUIRE( buf.tryAcquireForWrite( &slot ) == true );
        // 写者尚未 commit，再取一次应当失败
        std::string* second = nullptr;
        CHECK( buf.tryAcquireForWrite( &second ) == false );
        CHECK( second == nullptr );
        *slot = "x";
        buf.commit();
    }

    SECTION( "try acquire for read on empty buffer fails" )
    {
        const std::string* frame = nullptr;
        CHECK( buf.tryAcquireForRead( &frame ) == false );
        CHECK( frame == nullptr );
    }
}

TEST_CASE( "double buffer reader releases view" )
{
    DoubleBuffer<int> buf;

    int* slot = buf.acquireForWrite();
    *slot    = 1;
    buf.commit();

    const int* frame = buf.acquireForRead();
    REQUIRE( frame != nullptr );
    CHECK( buf.hasReader() == true );

    buf.release();
    CHECK( buf.hasReader() == false );
}

TEST_CASE( "double buffer pipelines writer and reader" )
{
    // 写线程写第 N+1 帧时，读线程应正在消费第 N 帧
    DoubleBuffer<int> buf;
    atomic<bool>      overlapped { false };
    atomic<int>       readCount { 0 };

    thread reader( [ & ] {
        for ( int i = 0; i < 30; ++i )
        {
            const int* frame = buf.acquireForRead();
            if ( *frame == 5 && readCount.load() == 5 )
            {
                overlapped = true;
            }
            ++readCount;
            buf.release();
        }
    } );

    for ( int i = 0; i < 30; ++i )
    {
        int* slot = buf.acquireForWrite();
        *slot    = i;
        buf.commit();
    }

    reader.join();

    CHECK( readCount.load() == 30 );
    CHECK( overlapped.load() == true );
}
