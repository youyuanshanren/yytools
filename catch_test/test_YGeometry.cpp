/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YGeometry.cpp
 * @file    test_YGeometry.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YGeometry.h：YPoint / YSize / YRect / YLine 的构造与运算、
 * contains / intersects / intersected / adjusted / translated、
 * 线段跨立实验、浮点实例化。
 ************************************************************************/

#include "yy/YGeometry.h"

#include "catch.hpp"

using namespace yy;

TEST_CASE( "YPoint basics" )
{
    YPoint<int> p( 3, 4 );
    CHECK( p.x() == 3 );
    CHECK( p.y() == 4 );
    p.setX( 5 );
    p.setY( 6 );
    CHECK( p.x() == 5 );
    CHECK( p.y() == 6 );

    p.rx() = 10;
    p.ry() = 20;
    CHECK( p.x() == 10 );
    CHECK( p.y() == 20 );

    CHECK( p.manhattanLength() == 30 );
    CHECK( p.transposed().x() == 20 );
    CHECK( p.transposed().y() == 10 );

    YPoint<int> origin;
    CHECK( origin.x() == 0 );
    CHECK( origin.y() == 0 );
}

TEST_CASE( "YPoint arithmetic and comparison" )
{
    YPoint<int> a( 1, 2 );
    YPoint<int> b( 3, 5 );
    CHECK( ( a + b ) == YPoint<int>( 4, 7 ) );
    CHECK( ( a - b ) == YPoint<int>( -2, -3 ) );
    CHECK( ( a * 2 ) == YPoint<int>( 2, 4 ) );

    YPoint<int> c( 1, 1 );
    c += b;
    CHECK( c == YPoint<int>( 4, 6 ) );
    c -= a;
    CHECK( c == YPoint<int>( 3, 4 ) );

    // Qt 风格：QPoint 只定义 ==/!=，不定义大小比较
    CHECK( a == YPoint<int>( 1, 2 ) );
    CHECK( a != b );

    const double dist = YPoint<int>( 0, 0 ).distanceToPoint( YPoint<int>( 3, 4 ) );
    CHECK( dist == Approx( 5.0 ) );
}

TEST_CASE( "YSize basics" )
{
    YSize<int> s( 100, 50 );
    CHECK( s.width() == 100 );
    CHECK( s.height() == 50 );
    s.setWidth( 200 );
    s.setHeight( 100 );
    CHECK( s == YSize<int>( 200, 100 ) );

    CHECK( s.transposed() == YSize<int>( 100, 200 ) );
    CHECK( s.contains( YSize<int>( 50, 50 ) ) );
    CHECK( !s.contains( YSize<int>( 300, 10 ) ) );

    const YSize<int> bigger = s.expandedTo( YSize<int>( 150, 200 ) );
    CHECK( bigger == YSize<int>( 200, 200 ) );
    const YSize<int> smaller = s.boundedTo( YSize<int>( 150, 200 ) );
    CHECK( smaller == YSize<int>( 150, 100 ) );
}

TEST_CASE( "YSize scaled keeps aspect ratio" )
{
    const YSize<int> s( 1000, 500 );
    const YSize<int> target( 100, 100 );
    const YSize<int> fitted = s.scaled( target );
    CHECK( fitted.width() == 100 );
    CHECK( fitted.height() == 50 );

    const YSize<int> stretched = s.scaled( target, false );
    CHECK( stretched == target );
}

TEST_CASE( "YRect basics" )
{
    const YRect<int> r( 10, 20, 100, 50 );
    CHECK( r.x() == 10 );
    CHECK( r.y() == 20 );
    CHECK( r.width() == 100 );
    CHECK( r.height() == 50 );
    CHECK( r.left() == 10 );
    CHECK( r.top() == 20 );
    CHECK( r.right() == 109 );
    CHECK( r.bottom() == 69 );
    CHECK( r.topLeft() == YPoint<int>( 10, 20 ) );
    CHECK( r.bottomRight() == YPoint<int>( 109, 69 ) );
    CHECK( r.center() == YPoint<int>( 60, 45 ) );
    CHECK( r.size() == YSize<int>( 100, 50 ) );
    CHECK( r.area() == 5000 );
    CHECK( !r.isEmpty() );

    const YRect<int> empty;
    CHECK( empty.isEmpty() );
}

TEST_CASE( "YRect contains and intersects" )
{
    const YRect<int> r( 0, 0, 10, 10 );
    // 闭区间边界
    CHECK( r.contains( YPoint<int>( 0, 0 ) ) );
    CHECK( r.contains( YPoint<int>( 9, 9 ) ) );
    CHECK( !r.contains( YPoint<int>( 10, 0 ) ) );
    CHECK( !r.contains( YPoint<int>( 0, 10 ) ) );

    CHECK( r.contains( YRect<int>( 2, 2, 3, 3 ) ) );
    CHECK( !r.contains( YRect<int>( 2, 2, 20, 3 ) ) );
    CHECK( r.contains( r ) );

    const YRect<int> a( 0, 0, 10, 10 );
    const YRect<int> b( 5, 5, 10, 10 );
    CHECK( a.intersects( b ) );
    CHECK( a.contains( b ) == false );  // b 超出 a
    CHECK( a.intersected( b ) == YRect<int>( 5, 5, 5, 5 ) );

    const YRect<int> c( 20, 20, 5, 5 );
    CHECK( !a.intersects( c ) );
    CHECK( a.intersected( c ).isEmpty() );
}

TEST_CASE( "YRect adjusted and translated" )
{
    const YRect<int> r( 10, 10, 100, 50 );
    const YRect<int> shrunk = r.adjusted( 5, 5 );
    CHECK( shrunk == YRect<int>( 15, 15, 90, 40 ) );
    const YRect<int> grown = r.adjusted( -5, -5 );
    CHECK( grown == YRect<int>( 5, 5, 110, 60 ) );

    CHECK( r.translated( 10, 20 ) == YRect<int>( 20, 30, 100, 50 ) );
    CHECK( r.movedTo( YPoint<int>( 0, 0 ) ) == YRect<int>( 0, 0, 100, 50 ) );
    CHECK( r.transposed() == YRect<int>( 10, 10, 50, 100 ) );
}

TEST_CASE( "YLine basics and intersection" )
{
    const YLine<int> l( YPoint<int>( 0, 0 ), YPoint<int>( 10, 10 ) );
    CHECK( l.dx() == 10 );
    CHECK( l.dy() == 10 );
    CHECK( l.pointAt( 0 ) == YPoint<int>( 0, 0 ) );
    CHECK( l.pointAt( 1 ) == YPoint<int>( 10, 10 ) );
    CHECK( l.pointAt( 0.5 ) == YPoint<int>( 5, 5 ) );

    // 整数实例化的 length() 返回 T（截断），浮点实例化才精确
    const YLineF lf( YPointF( 0, 0 ), YPointF( 10, 10 ) );
    CHECK( lf.length() == Approx( 14.1421356 ) );

    // 跨立实验：X 形相交
    const YLine<int> l2( YPoint<int>( 0, 10 ), YPoint<int>( 10, 0 ) );
    CHECK( l.intersects( l2 ) );

    // 平行不相交
    const YLine<int> l3( YPoint<int>( 0, 20 ), YPoint<int>( 10, 20 ) );
    CHECK( !l.intersects( l3 ) );

    // 端点接触算相交
    const YLine<int> l4( YPoint<int>( 10, 10 ), YPoint<int>( 20, 10 ) );
    CHECK( l.intersects( l4 ) );

    // 共线重叠算相交
    const YLine<int> l5( YPoint<int>( 2, 2 ), YPoint<int>( 8, 8 ) );
    CHECK( l.intersects( l5 ) );

    // 完全分离
    const YLine<int> l6( YPoint<int>( 20, 20 ), YPoint<int>( 30, 30 ) );
    CHECK( !l.intersects( l6 ) );
}

TEST_CASE( "floating point instantiations" )
{
    const YPointF p( 1.5, 2.5 );
    CHECK( p.x() == Approx( 1.5 ) );
    CHECK( p.y() == Approx( 2.5 ) );

    const YRectF r( 0.5, 0.5, 10.5, 20.5 );
    CHECK( r.contains( YPointF( 5.0, 10.0 ) ) );
    // right()/bottom() 统一闭区间语义：x + width - 1
    CHECK( r.right() == Approx( 10.0 ) );
    CHECK( r.bottom() == Approx( 20.0 ) );
}
