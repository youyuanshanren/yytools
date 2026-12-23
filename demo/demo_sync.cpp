/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YReadWriteLock / yy::YSemaphore 使用演示
 * @file    demo_sync.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 读写锁：多读者并发进入（证明读锁可共享）、写者独占；
 *   2. 读写锁：带超时获取（tryLockReadFor / tryLockWriteFor）；
 *   3. 读写锁：RAII 守卫（readLock / writeLock）自动解锁；
 *   4. 信号量：计数令牌的生产/消费（固定 3 个资源，6 个消费者）；
 *   5. 信号量：带超时获取与 available() 统计。
 ************************************************************************/
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "yy/YSync.h"

int yyDemoSyncMain();

int main()
{
    return yyDemoSyncMain();
}

/************************************************************************
 * @brief   读写锁演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoSyncMain()
{
    std::printf( "=== Sync Demo ===\n" );

    bool ok = true;

    // -----------------------------------------------------------------
    // 1. 多读者并发
    // -----------------------------------------------------------------
    {
        yy::YReadWriteLock lock;
        std::atomic<int>    concurrent { 0 };
        std::atomic<int>    maxConcurrent { 0 };
        std::atomic<int>    readers { 0 };

        std::vector<std::thread> threads;
        for ( int i = 0; i < 4; ++i )
        {
            threads.emplace_back( [ & ] {
                auto guard = lock.readLock();
                int now = ++concurrent;
                int prev = maxConcurrent.load();
                while ( now > prev && !maxConcurrent.compare_exchange_weak( prev, now ) )
                {
                }
                std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
                --concurrent;
                ++readers;
            } );
        }
        for ( auto& t : threads )
        {
            t.join();
        }

        if ( maxConcurrent.load() < 2 )
        {
            std::printf( "[FAIL] 读锁未并发：最大并发读者 = %d\n", maxConcurrent.load() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 读锁可并发：最大并发读者 = %d（共 %d 个读者）\n",
                         maxConcurrent.load(), readers.load() );
        }
    }

    // -----------------------------------------------------------------
    // 2. 写者独占
    // -----------------------------------------------------------------
    {
        yy::YReadWriteLock lock;
        lock.lockWrite();

        // 写锁持有期间，读锁与写锁都应拿不到
        const bool readGot  = lock.tryLockRead();
        const bool writeGot = lock.tryLockWrite();
        lock.unlockWrite();

        if ( readGot || writeGot )
        {
            std::printf( "[FAIL] 写锁未独占：read=%d write=%d\n",
                         readGot ? 1 : 0, writeGot ? 1 : 0 );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 写锁独占：持写锁期间读写锁均获取失败\n" );
        }
    }

    // -----------------------------------------------------------------
    // 3. 带超时获取
    // -----------------------------------------------------------------
    // 注意：超时语义必须用**另一个线程**持写锁来验证。
    // POSIX 规定「持有写锁的线程再获取同一读写锁的读锁」是错误用法
    // （EDEADLK），会立即返回 false 而不是等待超时 —— 那是正确行为。
    {
        yy::YReadWriteLock lock;

        std::thread holder( [ & ] {
            lock.lockWrite();
            std::this_thread::sleep_for( std::chrono::milliseconds( 600 ) );
            lock.unlockWrite();
        } );
        std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );

        const auto t0 = std::chrono::steady_clock::now();
        const bool got = lock.tryLockReadFor( 120 );
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - t0 )
                            .count();

        holder.join();

        if ( got )
        {
            std::printf( "[FAIL] 他线程持写锁时读锁带超时获取竟然成功\n" );
            ok = false;
        }
        else if ( ms < 100 || ms > 400 )
        {
            std::printf( "[FAIL] 超时时间异常：%lld ms（期望 100~400）\n",
                         static_cast<long long>( ms ) );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 带超时获取生效：等待 %lld ms 后返回 false\n",
                         static_cast<long long>( ms ) );
        }
    }

    // -----------------------------------------------------------------
    // 4. 信号量：固定资源数
    // -----------------------------------------------------------------
    {
        yy::YSemaphore sem( 3 );  // 3 个令牌
        std::atomic<int> used { 0 };
        std::atomic<int> maxUsed { 0 };

        std::vector<std::thread> threads;
        for ( int i = 0; i < 6; ++i )
        {
            threads.emplace_back( [ & ] {
                sem.acquire();
                int now = ++used;
                int prev = maxUsed.load();
                while ( now > prev && !maxUsed.compare_exchange_weak( prev, now ) )
                {
                }
                std::this_thread::sleep_for( std::chrono::milliseconds( 30 ) );
                --used;
                sem.release();
            } );
        }
        for ( auto& t : threads )
        {
            t.join();
        }

        if ( maxUsed.load() > 3 )
        {
            std::printf( "[FAIL] 信号量超发：最大并发 %d > 3\n", maxUsed.load() );
            ok = false;
        }
        else if ( sem.available() != 3 )
        {
            std::printf( "[FAIL] 信号量未归还：available=%d（期望 3）\n",
                         sem.available() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 信号量限流生效：最大并发 %d ≤ 3，令牌已全部归还\n",
                         maxUsed.load() );
        }
    }

    // -----------------------------------------------------------------
    // 5. 信号量：非阻塞与超时获取
    // -----------------------------------------------------------------
    {
        yy::YSemaphore sem( 1 );
        if ( !sem.tryAcquire() )
        {
            std::printf( "[FAIL] 空信号量 tryAcquire 应失败\n" );
            ok = false;
        }
        sem.acquireFor( 0 );
        const bool got = sem.tryAcquire();
        if ( got )
        {
            std::printf( "[FAIL] 令牌耗尽后 tryAcquire 应失败\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 信号量 tryAcquire / acquireFor 语义正确\n" );
        }
        sem.release( 2 );
        if ( sem.available() != 2 )
        {
            std::printf( "[FAIL] release(2) 后 available=%d（期望 2）\n",
                         sem.available() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] release(n) 可批量归还令牌\n" );
        }
    }

    std::printf( "=== Sync Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
