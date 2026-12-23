/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YByteArray.cpp
 * @file    test_YByteArray.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YByteArray.h：构造、append/prepend、COW 写时复制、
 * indexOf/contains/startsWith/endsWith、left/right/mid、remove/insert/
 * replace/truncate/chop、compare、operator[]。
 ************************************************************************/

#include "yy/YByteArray.h"

#include "catch.hpp"

#include <cstring>

using namespace yy;

TEST_CASE( "YByteArray construction" )
{
    const YByteArray empty;
    CHECK( empty.isEmpty() );
    CHECK( empty.size() == 0 );
    CHECK( std::strcmp( empty.constData(), "" ) == 0 );

    const YByteArray a = "hello";
    CHECK( a.size() == 5 );
    CHECK( a == YByteArray( "hello" ) );
    CHECK( a.toStdString() == "hello" );

    const YByteArray b( "hello", 3 );
    CHECK( b == YByteArray( "hel" ) );

    const YByteArray c = std::string( "world" );
    CHECK( c.size() == 5 );
    CHECK( YByteArray::fromStdString( "abc" ) == YByteArray( "abc" ) );
}

TEST_CASE( "YByteArray append and prepend" )
{
    YByteArray a = "hello";
    a.append( " world" );
    CHECK( a == "hello world" );
    a.append( '!' );
    CHECK( a == "hello world!" );
    a.append( YByteArray( "!!" ) );
    CHECK( a == "hello world!!!" );

    YByteArray b = "end";
    b.prepend( "start-" );
    CHECK( b == "start-end" );

    // append nullptr / 空串无副作用
    YByteArray c = "x";
    c.append( nullptr );
    c.append( "", 0 );
    CHECK( c == "x" );
}

TEST_CASE( "YByteArray copy on write" )
{
    YByteArray a = "data";
    YByteArray b = a;  // 共享
    b.append( "-2" );
    CHECK( a == "data" );      // a 不变
    CHECK( b == "data-2" );

    // 通过 operator[] 修改也触发写时复制
    YByteArray c = "abc";
    YByteArray d = c;
    d[ 0 ] = 'X';
    CHECK( c == "abc" );
    CHECK( d == "Xbc" );

    // clear 也写时复制
    YByteArray e = "keep";
    YByteArray f = e;
    f.clear();
    CHECK( e == "keep" );
    CHECK( f.isEmpty() );
}

TEST_CASE( "YByteArray at and operator bracket" )
{
    const YByteArray a = "abcdef";
    CHECK( a.at( 0 ) == 'a' );
    CHECK( a.at( 5 ) == 'f' );
    CHECK( a.at( 6 ) == '\0' );  // 越界返回空字符
    CHECK( a[ 0 ] == 'a' );
    CHECK( a[ 5 ] == 'f' );
    CHECK( a[ 100 ] == '\0' );

    YByteArray b = "abc";
    b[ 1 ] = 'Z';
    CHECK( b == "aZc" );
}

TEST_CASE( "YByteArray indexOf and contains" )
{
    const YByteArray a = "hello world";
    CHECK( a.indexOf( "world" ) == 6 );
    CHECK( a.indexOf( "o" ) == 4 );
    CHECK( a.indexOf( "o", 5 ) == 7 );
    CHECK( a.indexOf( "missing" ) == size_t( -1 ) );
    CHECK( a.indexOf( 'x' ) == size_t( -1 ) );

    CHECK( a.contains( "world" ) );
    CHECK( a.contains( 'o' ) );
    CHECK( !a.contains( "zzz" ) );
    CHECK( !a.contains( 'z' ) );

    // 空串：YString::indexOf("") 返回 from
    CHECK( a.indexOf( "" ) == 0 );
    CHECK( a.indexOf( "", 3 ) == 3 );
}

TEST_CASE( "YByteArray startsWith endsWith" )
{
    const YByteArray a = "hello world";
    CHECK( a.startsWith( "hello" ) );
    CHECK( a.startsWith( "hello world" ) );
    CHECK( !a.startsWith( "world" ) );
    CHECK( a.endsWith( "world" ) );
    CHECK( a.endsWith( "o world" ) );
    CHECK( !a.endsWith( "hello" ) );
    CHECK( a.startsWith( nullptr ) );  // nullptr 视为真
}

TEST_CASE( "YByteArray left right mid" )
{
    const YByteArray a = "abcdefgh";
    CHECK( a.left( 3 ) == "abc" );
    CHECK( a.left( 100 ) == a );
    CHECK( a.right( 3 ) == "fgh" );
    CHECK( a.right( 100 ) == a );
    CHECK( a.mid( 2 ) == "cdefgh" );
    CHECK( a.mid( 2, 3 ) == "cde" );
    CHECK( a.mid( 100 ).isEmpty() );
    CHECK( a.mid( 2, 100 ) == "cdefgh" );
}

TEST_CASE( "YByteArray remove insert replace" )
{
    YByteArray a = "hello world";
    a.remove( 5, 1 );  // 删空格
    CHECK( a == "helloworld" );
    a.remove( 0, 5 );  // 删头部
    CHECK( a == "world" );
    a.remove( 100 );   // 越界无副作用
    CHECK( a == "world" );

    YByteArray b = "hello";
    b.insert( 5, " world" );
    CHECK( b == "hello world" );
    b.insert( 0, "say " );
    CHECK( b == "say hello world" );

    YByteArray c = "hello world";
    c.replace( 0, 5, "HELLO" );
    CHECK( c == "HELLO world" );
}

TEST_CASE( "YByteArray truncate chop fill resize" )
{
    YByteArray a = "hello world";
    a.truncate( 5 );
    CHECK( a == "hello" );
    a.truncate( 2 );
    CHECK( a == "he" );

    YByteArray b = "abc";
    b.chop();
    CHECK( b == "ab" );

    YByteArray c;
    c.resize( 5 );
    CHECK( c.size() == 5 );
    c.fill( 'x' );
    CHECK( c == "xxxxx" );
    c.fill( 'y', 3 );
    CHECK( c == "yyy" );
}

TEST_CASE( "YByteArray compare" )
{
    CHECK( YByteArray( "abc" ).compare( YByteArray( "abc" ) ) == 0 );
    CHECK( YByteArray( "abc" ).compare( YByteArray( "abd" ) ) < 0 );
    CHECK( YByteArray( "abd" ).compare( YByteArray( "abc" ) ) > 0 );
    CHECK( YByteArray( "abc" ).compare( YByteArray( "abcd" ) ) < 0 );
    CHECK( YByteArray( "abcd" ).compare( YByteArray( "abc" ) ) > 0 );

    CHECK( YByteArray( "abc" ) == YByteArray( "abc" ) );
    CHECK( YByteArray( "abc" ) != YByteArray( "abd" ) );
}

TEST_CASE( "YByteArray data lifetime" )
{
    YByteArray a = "hello";
    char* p = a.data();
    std::strcpy( p, "HELLO" );
    CHECK( a == "HELLO" );

    const char* cp = a.constData();
    CHECK( std::strcmp( cp, "HELLO" ) == 0 );
}
