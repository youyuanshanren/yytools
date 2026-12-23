/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YLruCache / yy::YTtlCache 使用演示
 * @file    demo_cache.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks 演示内容：
 *   1. LRU 淘汰顺序：put A,B,C → get A → put D，结果 B 被淘汰；
 *   2. forEach 遍历顺序为"最近使用 → 最久未使用"；
 *   3. setCapacity 缩容淘汰；
 *   4. TTL 过期生效（短 TTL + sleep 后 get 返回 nullptr）与 purgeExpired 清扫。
 ************************************************************************/
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "yy/YCache.h"

int yyDemoCacheMain();

#if defined( __GNUC__ ) || defined( __clang__ )
__attribute__( ( weak ) ) int yyDemoCsvMain();
__attribute__( ( weak ) ) int yyDemoRateLimitMain();
#endif

// _WIN32 下不能用 weak main：MinGW 的 CRT 启动项不认弱定义的 main，
// 会退化成找 WinMain 而链接失败
#if ( defined( __GNUC__ ) || defined( __clang__ ) ) && !defined( _WIN32 )
__attribute__( ( weak ) ) int main()
#else
int main()
#endif
{
    int rc = yyDemoCacheMain();
#if defined( __GNUC__ ) || defined( __clang__ )
    // 多个 demo 一起链接时（命令行手工编译场景）顺带跑另外两个 demo，
    // 弱符号不存在时自动跳过；CMake 单独构建每个 demo 时同样成立。
    if ( yyDemoCsvMain )
    {
        rc += yyDemoCsvMain();
    }
    if ( yyDemoRateLimitMain )
    {
        rc += yyDemoRateLimitMain();
    }
#endif
    return rc;
}

int yyDemoCacheMain()
{
    std::printf( "=== Cache Demo ===\n" );

    bool ok = true;

    // ---------------- LRU ----------------
    yy::YLruCache<std::string, int> cache( 3 );
    cache.put( "A", 1 );
    cache.put( "B", 2 );
    cache.put( "C", 3 );

    int* a = cache.get( "A" );  // A 提升为最近使用
    if ( a == nullptr || *a != 1 )
    {
        std::printf( "[FAIL] LRU get(A) 失败\n" );
        ok = false;
    }

    std::printf( "get(A) 之后遍历顺序（最近使用 → 最久未使用）:\n" );
    cache.forEach(
        []( const std::string& key, const int& value ) {
            std::printf( "  %s = %d\n", key.c_str(), value );
        } );

    cache.put( "D", 4 );  // 容量已满，淘汰最久未使用的 B

    const bool bGone = !cache.contains( "B" );
    const bool dHere = cache.contains( "D" );
    if ( !bGone || !dHere || cache.size() != 3 )
    {
        std::printf( "[FAIL] LRU 淘汰异常：B存在=%d D存在=%d size=%zu\n",
                     bGone ? 0 : 1, dHere ? 1 : 0, cache.size() );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] LRU 淘汰正确：put A,B,C → get A → put D，"
                     "B 被淘汰\n" );
    }

    // 缩容淘汰
    cache.setCapacity( 1 );
    if ( cache.size() != 1 || cache.contains( "A" ) )
    {
        std::printf( "[FAIL] setCapacity 缩容淘汰异常：size=%zu\n",
                     cache.size() );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] setCapacity 缩容淘汰正确"
                     "（仅保留最近使用的 D）\n" );
    }

    // ---------------- TTL ----------------
    yy::YTtlCache<std::string, int> ttl( std::chrono::milliseconds( 150 ) );
    ttl.put( "k1", 10 );
    ttl.put( "k2", 20 );

    int* v = ttl.get( "k1" );
    if ( v == nullptr || *v != 10 )
    {
        std::printf( "[FAIL] TTL 未过期时 get 失败\n" );
        ok = false;
    }

    std::this_thread::sleep_for( std::chrono::milliseconds( 250 ) );

    int* expired = ttl.get( "k1" );
    const bool containsExpired = ttl.contains( "k1" );
    if ( expired != nullptr || containsExpired )
    {
        std::printf( "[FAIL] TTL 过期条目仍可访问：get=%p contains=%d\n",
                     static_cast<void*>( expired ), containsExpired ? 1 : 0 );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] TTL 过期生效：150ms 后 get 返回 nullptr\n" );
    }
    std::printf( "  过期后 size=%zu expiredCount=%zu\n", ttl.size(),
                 ttl.expiredCount() );

    ttl.purgeExpired();
    if ( ttl.expiredCount() != 0 )
    {
        std::printf( "[FAIL] purgeExpired 未清空过期条目\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] purgeExpired 主动清扫生效\n" );
    }

    std::printf( "=== Cache Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
