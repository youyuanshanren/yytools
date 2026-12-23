/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YBuffer.cpp
 * @file    test_YBuffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YBuffer.h：打开模式、读写、seek/pos/atEnd、readAll/readLine、
 * 未打开时调用失败、写模式扩容。
 ************************************************************************/

#include "yy/YBuffer.h"

#include "catch.hpp"

#include <cstring>

using namespace yy;

TEST_CASE( "YBuffer open modes" )
{
    YBuffer buf;
    CHECK( !buf.isOpen() );
    CHECK( buf.pos() == -1 );
    CHECK( buf.open( YBuffer::ReadOnly ) );
    CHECK( buf.isOpen() );
    CHECK( buf.openMode() == YBuffer::ReadOnly );
    // 重复打开失败
    CHECK( !buf.open( YBuffer::ReadOnly ) );
    buf.close();
    CHECK( !buf.isOpen() );
}

TEST_CASE( "YBuffer read" )
{
    const YByteArray arr = "hello world";
    YBuffer buf( arr );
    REQUIRE( buf.open( YBuffer::ReadOnly ) );

    char tmp[ 16 ] = { 0 };
    CHECK( buf.read( tmp, 5 ) == 5 );
    CHECK( std::strcmp( tmp, "hello" ) == 0 );
    CHECK( buf.pos() == 5 );

    CHECK( buf.read( tmp, 100 ) == 6 );  // 读到 EOF
    CHECK( std::strcmp( tmp, " world" ) == 0 );
    CHECK( buf.atEnd() );

    CHECK( buf.read( tmp, 1 ) == 0 );  // EOF
}

TEST_CASE( "YBuffer readAll and readLine" )
{
    const YByteArray arr = "line1\nline2\r\nline3";
    YBuffer buf( arr );
    REQUIRE( buf.open( YBuffer::ReadOnly ) );

    const YByteArray all = buf.readAll();
    CHECK( all == arr );
    CHECK( buf.atEnd() );

    // 重新构造再测 readLine
    YBuffer buf2( arr );
    REQUIRE( buf2.open( YBuffer::ReadOnly ) );
    CHECK( buf2.readLine() == "line1" );
    CHECK( buf2.readLine() == "line2" );  // \r\n 行尾去掉
    CHECK( buf2.readLine() == "line3" );
    CHECK( buf2.readLine().isEmpty() );   // EOF
}

TEST_CASE( "YBuffer write" )
{
    YByteArray arr;
    YBuffer buf( arr );
    REQUIRE( buf.open( YBuffer::WriteOnly ) );

    CHECK( buf.write( "hello" ) );
    CHECK( buf.write( " world", 6 ) );
    CHECK( buf.buffer() == "hello world" );
    CHECK( buf.pos() == 11 );

    YByteArray arr2 = "seed";
    YBuffer buf2( arr2 );
    REQUIRE( buf2.open( YBuffer::ReadWrite ) );
    CHECK( buf2.write( "XY" ) );
    // ReadWrite 从当前位置覆写（QBuffer 语义）："seed" 前两位被覆盖
    CHECK( buf2.buffer() == "XYed" );
    CHECK( buf2.pos() == 2 );

    // writeLine 自动补 \n
    YBuffer buf3;
    REQUIRE( buf3.open( YBuffer::WriteOnly ) );
    REQUIRE( buf3.writeLine( "abc" ) );
    CHECK( buf3.buffer() == "abc\n" );
}

TEST_CASE( "YBuffer seek" )
{
    const YByteArray arr = "abcdefgh";
    YBuffer buf( arr );
    REQUIRE( buf.open( YBuffer::ReadOnly ) );

    CHECK( buf.seek( 2 ) );
    CHECK( buf.pos() == 2 );
    char c = 0;
    buf.read( &c, 1 );
    CHECK( c == 'c' );

    CHECK( buf.seek( 0, 1 ) );  // 从当前回退
    CHECK( buf.pos() == 3 );
    CHECK( buf.seek( -1, 2 ) );  // 从末尾倒数
    CHECK( buf.pos() == 7 );
    CHECK( !buf.seek( -100 ) );  // 负偏移失败
    CHECK( !buf.seek( 0, 9 ) );  // 非法 whence
}

TEST_CASE( "YBuffer operations before open fail" )
{
    const YByteArray arr = "data";
    YBuffer buf( arr );
    char tmp[ 8 ] = { 0 };
    CHECK( buf.read( tmp, 4 ) == 0 );
    CHECK( buf.readAll().isEmpty() );
    CHECK( buf.readLine().isEmpty() );
    CHECK( !buf.write( "x" ) );
    CHECK( !buf.seek( 0 ) );
    CHECK( buf.atEnd() );
}

TEST_CASE( "YBuffer read only mode write fails" )
{
    const YByteArray arr = "data";
    YBuffer buf( arr );
    REQUIRE( buf.open( YBuffer::ReadOnly ) );
    CHECK( !buf.write( "x" ) );
}
