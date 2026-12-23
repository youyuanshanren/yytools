/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_cache.cpp
 * @file    test_cache.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：LRU 淘汰顺序 / 命中提升 / 缩容 / 遍历顺序；TTL 过期、
 *       惰性删除、主动清扫、size/expiredCount。
 ************************************************************************/

#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "yy/YCache.h"

#include "catch.hpp"

TEST_CASE( "lru cache eviction and promotion" )
{
    yy::YLruCache<std::string, int> cache( 2 );
    CHECK( cache.capacity() == 2 );
    CHECK( cache.empty() );

    cache.put( "a", 1 );
    cache.put( "b", 2 );
    CHECK( cache.size() == 2 );

    // 命中 a 后，a 变为最近使用；再插入 c 应淘汰 b
    REQUIRE( cache.get( "a" ) != nullptr );
    CHECK( *cache.get( "a" ) == 1 );
    cache.put( "c", 3 );

    CHECK( cache.size() == 2 );
    CHECK( cache.contains( "a" ) );
    CHECK_FALSE( cache.contains( "b" ) );
    CHECK( cache.contains( "c" ) );

    // 覆盖已有键不增加元素数，并提升为最近使用
    cache.put( "a", 10 );
    CHECK( cache.size() == 2 );
    CHECK( *cache.get( "a" ) == 10 );

    // 缩容按最久未使用顺序淘汰
    cache.setCapacity( 1 );
    CHECK( cache.size() == 1 );
    CHECK( cache.contains( "a" ) );
    CHECK_FALSE( cache.contains( "c" ) );

    CHECK( cache.erase( "a" ) );
    CHECK_FALSE( cache.erase( "a" ) );
    CHECK( cache.empty() );

    cache.put( "x", 1 );
    cache.clear();
    CHECK( cache.empty() );
}

TEST_CASE( "lru cache forEach order" )
{
    yy::YLruCache<int, int> cache( 3 );
    cache.put( 1, 1 );
    cache.put( 2, 2 );
    cache.put( 3, 3 );

    // 访问 1 后顺序应为 1,3,2（最近 → 最久）
    REQUIRE( cache.get( 1 ) != nullptr );

    std::vector<int> keys;
    cache.forEach( [ &keys ]( int key, int /*value*/ ) { keys.push_back( key ); } );

    REQUIRE( keys.size() == 3 );
    CHECK( keys[ 0 ] == 1 );
    CHECK( keys[ 1 ] == 3 );
    CHECK( keys[ 2 ] == 2 );
}

TEST_CASE( "lru cache zero capacity" )
{
    yy::YLruCache<int, int> cache( 0 );
    cache.put( 1, 1 );
    CHECK( cache.empty() );
    CHECK_FALSE( cache.contains( 1 ) );
}

TEST_CASE( "ttl cache expiry" )
{
    yy::YTtlCache<std::string, int> cache( std::chrono::milliseconds( 30 ) );
    CHECK( cache.ttl().count() == 30 );

    cache.put( "k", 7 );
    CHECK( cache.contains( "k" ) );
    REQUIRE( cache.get( "k" ) != nullptr );
    CHECK( *cache.get( "k" ) == 7 );
    CHECK( cache.size() == 1 );
    CHECK( cache.expiredCount() == 0 );

    std::this_thread::sleep_for( std::chrono::milliseconds( 80 ) );

    // 过期条目：contains 为 false，但不会主动删除
    CHECK_FALSE( cache.contains( "k" ) );
    CHECK( cache.expiredCount() == 1 );
    CHECK( cache.size() == 0 );

    // get 触发惰性删除
    CHECK( cache.get( "k" ) == nullptr );
    CHECK( cache.expiredCount() == 0 );

    // purgeExpired 主动清扫
    cache.put( "a", 1 );
    cache.put( "b", 2 );
    std::this_thread::sleep_for( std::chrono::milliseconds( 80 ) );
    CHECK( cache.expiredCount() == 2 );
    cache.purgeExpired();
    CHECK( cache.expiredCount() == 0 );
    CHECK( cache.size() == 0 );
}

TEST_CASE( "ttl cache overwrite refreshes expiry" )
{
    yy::YTtlCache<int, int> cache( std::chrono::milliseconds( 60 ) );
    cache.put( 1, 1 );
    std::this_thread::sleep_for( std::chrono::milliseconds( 40 ) );
    cache.put( 1, 2 );  // 刷新过期时间
    std::this_thread::sleep_for( std::chrono::milliseconds( 40 ) );

    CHECK( cache.contains( 1 ) );
    REQUIRE( cache.get( 1 ) != nullptr );
    CHECK( *cache.get( 1 ) == 2 );
    CHECK( cache.erase( 1 ) );
    CHECK_FALSE( cache.erase( 1 ) );
}
