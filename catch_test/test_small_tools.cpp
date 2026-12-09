/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   移动构造：接管所有权，原守卫失效
 * @file    test_small_tools.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "yy/bit_array.h"
#include "yy/random.h"
#include "yy/scope_guard.h"
#include "yy/uuid.h"
#include "yy/version.h"

#include "catch.hpp"

TEST_CASE( "scope guard test" )
{
    int order = 0;
    {
        yy::ScopeGuard g1( [ &order ] { order += 1; } );
        auto g2 = yy::defer( [ &order ] { order *= 10; } );
        g2.dismiss();
    }
    CHECK( order == 1 );

    // 移动构造：接管所有权，原守卫失效
    int moved_runs = 0;
    {
        auto g1 = yy::defer( [ &moved_runs ] { ++moved_runs; } );
        auto g2 = std::move( g1 );
    }
    CHECK( moved_runs == 1 );

    // 移动赋值：旧回调先执行
    int assign_runs = 0;
    {
        yy::ScopeGuard<std::function<void()>> ga(
            std::function<void()>( [ &assign_runs ] { assign_runs += 100; } ) );
        ga = yy::ScopeGuard<std::function<void()>>(
            std::function<void()>( [ &assign_runs ] { assign_runs += 1; } ) );
    }
    CHECK( assign_runs == 101 );

    // 可拷贝可调用对象（函数指针）
    int fp_runs = 0;
    {
        auto g = yy::defer( [ &fp_runs ] { ++fp_runs; } );
        (void)g;
    }
    CHECK( fp_runs == 1 );
}

TEST_CASE( "random test" )
{
    yy::Random rng;

    // 同一种子序列可复现
    rng.seed( 42 );
    const uint32_t a1 = rng.nextU32();
    const uint64_t a2 = rng.nextU64();
    rng.seed( 42 );
    CHECK( rng.nextU32() == a1 );
    CHECK( rng.nextU64() == a2 );

    // 区间含两端、min>max 自动交换
    bool hit_min = false;
    bool hit_max = false;
    for ( int i = 0; i < 1000; ++i )
    {
        CHECK( rng.uniform( 3, 3 ) == 3 );
        const int64_t w = rng.uniform( 1, 6 );
        CHECK( w >= 1 );
        CHECK( w <= 6 );
        if ( w == 1 )
        {
            hit_min = true;
        }
        if ( w == 6 )
        {
            hit_max = true;
        }
        const int64_t swapped = rng.uniform( 9, 2 );
        CHECK( swapped >= 2 );
        CHECK( swapped <= 9 );
        const double d = rng.uniform( 0.5, 1.5 );
        CHECK( d >= 0.5 );
        CHECK( d < 1.5 );
    }
    CHECK( hit_min );
    CHECK( hit_max );

    // 布尔大致均匀
    int true_cnt = 0;
    for ( int i = 0; i < 1000; ++i )
    {
        if ( rng.boolean() )
        {
            ++true_cnt;
        }
    }
    CHECK( true_cnt > 300 );
    CHECK( true_cnt < 700 );

    // 全局便捷函数
    (void)yy::randU32();
    (void)yy::randU64();
    CHECK( yy::randRange( 5, 5 ) == 5 );
    const double d = yy::randDouble( -1.0, 1.0 );
    CHECK( d >= -1.0 );
    CHECK( d < 1.0 );
}

TEST_CASE( "random thread test" )
{
    // thread_local 实例：多线程并发调用不崩溃（每线程独立序列）
    std::thread t1(
        []
        {
            for ( int i = 0; i < 500; ++i )
            {
                (void)yy::randU32();
            }
        } );
    std::thread t2(
        []
        {
            for ( int i = 0; i < 500; ++i )
            {
                (void)yy::randU64();
            }
        } );
    t1.join();
    t2.join();
    CHECK( true );
}

TEST_CASE( "uuid test" )
{
    const std::string u = yy::uuidGenerate();
    CHECK( u.size() == 36 );
    CHECK( u[ 8 ] == '-' );
    CHECK( u[ 13 ] == '-' );
    CHECK( u[ 18 ] == '-' );
    CHECK( u[ 23 ] == '-' );
    CHECK( u[ 14 ] == '4' );  // v4 版本位
    // variant 位 ∈ 8/9/a/b
    CHECK( ( u[ 19 ] == '8' || u[ 19 ] == '9' || u[ 19 ] == 'a'
             || u[ 19 ] == 'b' ) );

    // 全部为小写 hex
    bool lower_hex = true;
    for ( const char c : u )
    {
        if ( c == '-' )
        {
            continue;
        }
        if ( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) ) )
        {
            lower_hex = false;
        }
    }
    CHECK( lower_hex );

    CHECK( yy::isUuid( u ) );
    CHECK( yy::isUuid( "F47AC10B-58CC-4372-A567-0E02B2C3D479" ) );  // 大写
    CHECK_FALSE( yy::isUuid( "" ) );
    CHECK_FALSE( yy::isUuid( "f47ac10b-58cc-4372-a567-0e02b2c3d47" ) );    // 35
    CHECK_FALSE( yy::isUuid( "f47ac10b-58cc-4372-a567-0e02b2c3d4799" ) );  // 37
    CHECK_FALSE(
        yy::isUuid( "f47ac10b-58cc-4372-g567-0e02b2c3d479" ) );  // 非 hex
    CHECK_FALSE(
        yy::isUuid( "f47ac10bx58cc-4372-a567-0e02b2c3d479" ) );  // 错位

    // 样本互异
    std::set<std::string> uniq;
    for ( int i = 0; i < 100; ++i )
    {
        const std::string s = yy::uuidGenerate();
        CHECK( yy::isUuid( s ) );
        uniq.insert( s );
    }
    CHECK( uniq.size() == 100 );
}

TEST_CASE( "bit array test" )
{
    yy::BitArray bits;
    CHECK( bits.size() == 0 );
    CHECK( bits.count() == 0 );

    bits.resize( 70 );
    CHECK( bits.size() == 70 );
    CHECK( bits.count() == 0 );
    CHECK_FALSE( bits.test( 0 ) );

    bits.set( 0 );
    bits.set( 3 );
    bits.set( 63 );
    bits.set( 69 );
    CHECK( bits.test( 0 ) );
    CHECK( bits[ 3 ] );
    CHECK( bits.test( 63 ) );
    CHECK( bits.test( 69 ) );
    CHECK( bits.count() == 4 );

    bits.set( 3, false );
    CHECK_FALSE( bits.test( 3 ) );
    CHECK( bits.count() == 3 );

    // 越界安全：set 忽略，test 返回 false
    bits.set( 1000 );
    bits.set( 1000, false );
    CHECK_FALSE( bits.test( 1000 ) );
    CHECK_FALSE( bits.test( 70 ) );
    CHECK( bits.count() == 3 );

    // setAll 含尾部掩码
    yy::BitArray all1( 70, true );
    CHECK( all1.count() == 70 );
    all1.setAll();
    CHECK( all1.count() == 70 );
    all1.clearAll();
    CHECK( all1.count() == 0 );

    // 扩容：已有位保留，新增位按 value
    yy::BitArray grow;
    grow.resize( 5, true );
    CHECK( grow.count() == 5 );
    grow.resize( 65, true );
    CHECK( grow.count() == 65 );
    grow.set( 10, false );
    grow.resize( 70, false );
    CHECK( grow.count() == 64 );
    // 缩容：丢弃多余位（bit10 已超出新位数）
    grow.resize( 10 );
    CHECK( grow.size() == 10 );
    CHECK( grow.count() == 10 );
}

TEST_CASE( "version compare test" )
{
    // 任务关键用例：逐段数值比较，非字典序
    CHECK( yy::Version::compare( "1.2.3", "1.10.0" ) < 0 );
    CHECK( yy::Version::compare( "1.10.0", "1.2.3" ) > 0 );
    CHECK( yy::Version::compare( "1.2.3", "1.2.3" ) == 0 );

    // 缺段按 0 处理
    CHECK( yy::Version::compare( "1.2", "1.2.0" ) == 0 );
    CHECK( yy::Version::compare( "1.2.3.4", "1.2.3" ) > 0 );
    CHECK( yy::Version::compare( "1.0", "1" ) == 0 );

    CHECK( yy::Version::compare( "2.0", "1.9.9" ) > 0 );
    CHECK( yy::Version::compare( "0.9", "2.0" ) < 0 );

    // 单段版本字符串（缺段修复后可用）
    CHECK( yy::Version::compare( "5", "0.9" ) > 0 );
    CHECK( yy::Version::compare( "5", "5.0" ) == 0 );

    // 非法字符串按 0.0 处理
    CHECK( yy::Version::compare( "abc", "0" ) == 0 );
    CHECK( yy::Version::compare( "abc", "1.0" ) < 0 );

    // 对象版本
    yy::Version a( 1, 2, 3 );
    yy::Version b( 1, 10, 0 );
    yy::Version c( 1, 2, 3, 0 );
    CHECK( yy::Version::compare( a, b ) < 0 );
    CHECK( yy::Version::compare( b, a ) > 0 );
    CHECK( yy::Version::compare( a, c ) == 0 );
}

TEST_CASE( "secure random bytes" )
{
    // 能成功填满缓冲区
    unsigned char buf[ 64 ] = { 0 };
    CHECK( yy::secureRandomBytes( buf, sizeof( buf ) ) );

    // 不为全零（极小概率全零，忽略），且两次生成不同
    unsigned char buf2[ 64 ] = { 0 };
    CHECK( yy::secureRandomBytes( buf2, sizeof( buf2 ) ) );
    bool all_zero = true;
    for ( unsigned char v : buf )
    {
        if ( v != 0 )
        {
            all_zero = false;
            break;
        }
    }
    CHECK_FALSE( all_zero );
    CHECK( std::memcmp( buf, buf2, sizeof( buf ) ) != 0 );

    // 边界：0 长度返回 true，nullptr 返回 false
    CHECK( yy::secureRandomBytes( nullptr, 0 ) );
    CHECK_FALSE( yy::secureRandomBytes( nullptr, 16 ) );

    // 非 4 对齐长度也能正确填满（验证剩余字节拷贝）
    unsigned char odd[ 13 ] = { 0 };
    CHECK( yy::secureRandomBytes( odd, sizeof( odd ) ) );
    bool odd_zero = true;
    for ( unsigned char v : odd )
    {
        if ( v != 0 )
        {
            odd_zero = false;
            break;
        }
    }
    CHECK_FALSE( odd_zero );
}
