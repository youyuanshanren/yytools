/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YSharedDataPointer.cpp
 * @file    test_YSharedDataPointer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YSharedDataPointer.h：共享 / 写时复制 / detach / useCount /
 * 空指针 / 裸指针访问。
 ************************************************************************/

#include "yy/YSharedDataPointer.h"

#include "catch.hpp"

using namespace yy;

namespace {

struct Payload
{
    int v = 0;
    int tag() const { return v + 1; }
};

}  // namespace

TEST_CASE( "YSharedDataPointer null and basic access" )
{
    YSharedDataPointer<Payload> p;
    CHECK( p.isNull() );
    CHECK( p.data() == nullptr );
    CHECK( p.useCount() == 0 );

    p->v = 10;  // 写时复制：空 → 创建默认实例再写
    CHECK( !p.isNull() );
    CHECK( p->v == 10 );
    CHECK( p->tag() == 11 );
    CHECK( p.data()->v == 10 );
}

TEST_CASE( "YSharedDataPointer copy shares data" )
{
    YSharedDataPointer<Payload> a;
    a->v = 5;
    const YSharedDataPointer<Payload> b = a;  // 共享
    CHECK( b->v == 5 );
    CHECK( a.useCount() == 2 );
    CHECK( b.useCount() == 2 );
    CHECK( !a.isDetached() );
    CHECK( !b.isDetached() );
}

TEST_CASE( "YSharedDataPointer write copies on detach" )
{
    YSharedDataPointer<Payload> a;
    a->v = 5;
    YSharedDataPointer<Payload> b = a;

    b->v = 99;  // 写时复制：b 独占新数据
    CHECK( a->v == 5 );   // a 不变
    CHECK( b->v == 99 );
    CHECK( a.useCount() == 1 );
    CHECK( b.useCount() == 1 );
    CHECK( a.isDetached() );
    CHECK( b.isDetached() );
}

TEST_CASE( "YSharedDataPointer explicit detach" )
{
    YSharedDataPointer<Payload> a;
    a->v = 1;
    YSharedDataPointer<Payload> b = a;
    CHECK( !a.isDetached() );

    a.detach();  // 显式复制
    CHECK( a.isDetached() );
    CHECK( b.useCount() == 1 );
    a->v = 2;
    CHECK( b->v == 1 );  // b 不受影响
}

TEST_CASE( "YSharedDataPointer from raw pointer" )
{
    // 裸指针构造接管所有权：必须堆分配，栈对象会被 shared_ptr 释放
    auto* raw = new Payload{ 3 };
    YSharedDataPointer<Payload> p( raw );
    CHECK( p->v == 3 );
    CHECK( p.useCount() == 1 );
}

TEST_CASE( "YSharedDataPointer const access does not copy" )
{
    YSharedDataPointer<Payload> a;
    a->v = 8;
    const YSharedDataPointer<Payload> b = a;
    // const 访问不触发写时复制
    CHECK( b->v == 8 );
    CHECK( b.useCount() == 2 );
    CHECK( b.data()->v == 8 );
}

TEST_CASE( "YSharedDataPointer reset and swap" )
{
    YSharedDataPointer<Payload> a;
    a->v = 1;
    YSharedDataPointer<Payload> b;
    b->v = 2;

    a.swap( b );
    CHECK( a->v == 2 );
    CHECK( b->v == 1 );

    a.reset();
    CHECK( a.isNull() );
    CHECK( !b.isNull() );
}
