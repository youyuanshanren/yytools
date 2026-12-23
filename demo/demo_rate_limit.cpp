/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YTokenBucket 使用演示
 * @file    demo_rate_limit.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks 演示内容：
 *   1. 初始可取到 capacity 个令牌，取空后 tryAcquire 返回 false；
 *   2. 低速率下统计一段时间内通过次数是否符合预期；
 *   3. acquire() 阻塞等待直到拿到令牌；
 *   4. rate <= 0 时拒绝一切请求。
 ************************************************************************/
#include <chrono>
#include <cstdio>
#include <thread>

#include "yy/YRateLimit.h"

int yyDemoRateLimitMain();

#if defined( __GNUC__ ) || defined( __clang__ )
__attribute__( ( weak ) ) int yyDemoCsvMain();
__attribute__( ( weak ) ) int yyDemoCacheMain();
#endif

// _WIN32 下不能用 weak main：MinGW 的 CRT 启动项不认弱定义的 main，
// 会退化成找 WinMain 而链接失败
#if ( defined( __GNUC__ ) || defined( __clang__ ) ) && !defined( _WIN32 )
__attribute__( ( weak ) ) int main()
#else
int main()
#endif
{
    int rc = yyDemoRateLimitMain();
#if defined( __GNUC__ ) || defined( __clang__ )
    // 多个 demo 一起链接时（命令行手工编译场景）顺带跑另外两个 demo，
    // 弱符号不存在时自动跳过；CMake 单独构建每个 demo 时同样成立。
    if ( yyDemoCsvMain )
    {
        rc += yyDemoCsvMain();
    }
    if ( yyDemoCacheMain )
    {
        rc += yyDemoCacheMain();
    }
#endif
    return rc;
}

int yyDemoRateLimitMain()
{
    std::printf( "=== RateLimit Demo ===\n" );

    bool ok = true;

    // ---------------- 容量令牌 ----------------
    {
        yy::YTokenBucket bucket( 1000.0, 5.0 );
        int got = 0;
        for ( int i = 0; i < 5; ++i )
        {
            if ( bucket.tryAcquire() )
            {
                ++got;
            }
        }
        const bool empty = !bucket.tryAcquire();
        if ( got != 5 || !empty )
        {
            std::printf( "[FAIL] 初始令牌数不符：取到 %d，"
                         "取空后 tryAcquire=%d\n",
                         got, empty ? 0 : 1 );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 初始可取 %d 个令牌，"
                         "取空后 tryAcquire 返回 false\n",
                         got );
        }
        std::printf( "  available=%.3f rate=%.1f capacity=%.1f\n",
                     bucket.available(), bucket.rate(), bucket.capacity() );
    }

    // ---------------- 低速率统计 ----------------
    {
        // 每秒 20 个令牌，桶容量 1（初始只有 1 个令牌）：
        // 1 秒窗口内通过次数应在 [15, 25]
        yy::YTokenBucket bucket( 20.0, 1.0 );
        const auto start = std::chrono::steady_clock::now();
        int passed = 0;
        while ( std::chrono::steady_clock::now() - start
                < std::chrono::milliseconds( 1000 ) )
        {
            if ( bucket.tryAcquire() )
            {
                ++passed;
            }
            else
            {
                std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
            }
        }
        if ( passed < 15 || passed > 25 )
        {
            std::printf( "[FAIL] 1 秒内通过次数 %d 超出预期区间 [15,25]\n",
                         passed );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] rate=20/s：1 秒内通过 %d 次（预期 15~25）\n",
                         passed );
        }
    }

    // ---------------- 阻塞等待 ----------------
    {
        yy::YTokenBucket bucket( 100.0, 1.0 );
        bucket.tryAcquire();  // 取走唯一的令牌
        const auto start = std::chrono::steady_clock::now();
        const bool got   = bucket.acquire( 1 );
        const auto cost  =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start );
        if ( !got || cost.count() < 5 || cost.count() > 500 )
        {
            std::printf( "[FAIL] acquire 阻塞等待异常：got=%d 耗时 %lldms\n",
                         got ? 1 : 0, static_cast<long long>( cost.count() ) );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] acquire 阻塞 %lldms 后取得令牌\n",
                         static_cast<long long>( cost.count() ) );
        }
    }

    // ---------------- rate <= 0 ----------------
    {
        yy::YTokenBucket bucket( 0.0 );
        const bool tryOk = bucket.tryAcquire();
        const bool acqOk = bucket.acquire( 1 );
        if ( tryOk || acqOk )
        {
            std::printf( "[FAIL] rate<=0 未拒绝请求："
                         "tryAcquire=%d acquire=%d\n",
                         tryOk ? 1 : 0, acqOk ? 1 : 0 );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] rate<=0 时 tryAcquire/acquire "
                         "均返回 false\n" );
        }
    }

    std::printf( "=== RateLimit Demo %s ===\n",
                 ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
