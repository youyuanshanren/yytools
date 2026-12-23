/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_sync.cpp
 * @file    test_sync.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "yy/YSync.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "read write lock basic" )
{
    SECTION( "read lock is shareable" )
    {
        YReadWriteLock lock;
        lock.lockRead();
        // 同一线程可重入读锁
        CHECK( lock.tryLockRead() == true );
        lock.unlockRead();
        lock.unlockRead();
    }

    SECTION( "write lock is exclusive" )
    {
        YReadWriteLock lock;
        lock.lockWrite();
        CHECK( lock.tryLockRead() == false );
        CHECK( lock.tryLockWrite() == false );
        lock.unlockWrite();

        CHECK( lock.tryLockRead() == true );
        lock.unlockRead();
    }
}

TEST_CASE( "read write lock concurrent readers" )
{
    YReadWriteLock          lock;
    atomic<int>            concurrent { 0 };
    atomic<int>            maxConcurrent { 0 };
    atomic<int>            completed { 0 };

    vector<thread> threads;
    for ( int i = 0; i < 8; ++i )
    {
        threads.emplace_back( [ & ] {
            auto guard = lock.readLock();
            int now = ++concurrent;
            int prev = maxConcurrent.load();
            while ( now > prev && !maxConcurrent.compare_exchange_weak( prev, now ) )
            {
            }
            this_thread::sleep_for( chrono::milliseconds( 30 ) );
            --concurrent;
            ++completed;
        } );
    }
    for ( auto& t : threads )
    {
        t.join();
    }

    CHECK( completed.load() == 8 );
    // 读锁必须真的并发：并发数应大于 1
    CHECK( maxConcurrent.load() > 1 );
}

TEST_CASE( "read write lock timeout" )
{
    SECTION( "read lock timeout when other thread holds write lock" )
    {
        YReadWriteLock lock;

        thread holder( [ & ] {
            lock.lockWrite();
            this_thread::sleep_for( chrono::milliseconds( 500 ) );
            lock.unlockWrite();
        } );
        this_thread::sleep_for( chrono::milliseconds( 30 ) );

        const auto t0 = chrono::steady_clock::now();
        const bool got = lock.tryLockReadFor( 100 );
        const auto ms = chrono::duration_cast<chrono::milliseconds>(
                            chrono::steady_clock::now() - t0 )
                            .count();

        holder.join();

        CHECK( got == false );
        // 超时时长应当接近设定值（允许调度误差）
        CHECK( ms >= 80 );
        CHECK( ms < 400 );
    }

    SECTION( "write lock timeout when other thread holds read lock" )
    {
        YReadWriteLock lock;

        thread holder( [ & ] {
            lock.lockRead();
            this_thread::sleep_for( chrono::milliseconds( 500 ) );
            lock.unlockRead();
        } );
        this_thread::sleep_for( chrono::milliseconds( 30 ) );

        const auto t0 = chrono::steady_clock::now();
        const bool got = lock.tryLockWriteFor( 100 );
        const auto ms = chrono::duration_cast<chrono::milliseconds>(
                            chrono::steady_clock::now() - t0 )
                            .count();

        holder.join();

        CHECK( got == false );
        CHECK( ms >= 80 );
        CHECK( ms < 400 );
    }

    SECTION( "timeout with no contention succeeds immediately" )
    {
        YReadWriteLock lock;
        CHECK( lock.tryLockReadFor( 1000 ) == true );
        lock.unlockRead();
        CHECK( lock.tryLockWriteFor( 1000 ) == true );
        lock.unlockWrite();
    }

    SECTION( "negative timeout means wait forever" )
    {
        YReadWriteLock lock;
        CHECK( lock.tryLockReadFor( -1 ) == true );
        lock.unlockRead();
    }
}

TEST_CASE( "read write lock guards" )
{
    SECTION( "read guard releases on scope exit" )
    {
        YReadWriteLock lock;
        {
            auto guard = lock.readLock();
            CHECK( lock.tryLockWrite() == false );
        }
        // guard 析构后应能拿到写锁
        CHECK( lock.tryLockWrite() == true );
        lock.unlockWrite();
    }

    SECTION( "write guard releases on scope exit" )
    {
        YReadWriteLock lock;
        {
            auto guard = lock.writeLock();
            CHECK( lock.tryLockRead() == false );
        }
        CHECK( lock.tryLockRead() == true );
        lock.unlockRead();
    }
}

TEST_CASE( "semaphore basic" )
{
    SECTION( "acquire and release" )
    {
        YSemaphore sem( 2 );
        CHECK( sem.available() == 2 );
        sem.acquire();
        CHECK( sem.available() == 1 );
        sem.release();
        CHECK( sem.available() == 2 );
    }

    SECTION( "try acquire on empty semaphore fails" )
    {
        YSemaphore sem( 0 );
        CHECK( sem.tryAcquire() == false );
        CHECK( sem.available() == 0 );
    }

    SECTION( "release multiple tokens" )
    {
        YSemaphore sem( 0 );
        sem.release( 3 );
        CHECK( sem.available() == 3 );
        CHECK( sem.tryAcquire() == true );
        CHECK( sem.tryAcquire() == true );
        CHECK( sem.tryAcquire() == true );
        CHECK( sem.tryAcquire() == false );
    }

    SECTION( "negative initial count is clamped to zero" )
    {
        YSemaphore sem( -5 );
        CHECK( sem.available() == 0 );
    }
}

TEST_CASE( "semaphore timeout" )
{
    SECTION( "acquireFor times out when empty" )
    {
        YSemaphore sem( 0 );
        const auto t0 = chrono::steady_clock::now();
        const bool got = sem.acquireFor( 100 );
        const auto ms = chrono::duration_cast<chrono::milliseconds>(
                            chrono::steady_clock::now() - t0 )
                            .count();
        CHECK( got == false );
        CHECK( ms >= 80 );
        CHECK( ms < 400 );
    }

    SECTION( "acquireFor succeeds when a token is released" )
    {
        YSemaphore sem( 0 );
        thread releaser( [ & ] {
            this_thread::sleep_for( chrono::milliseconds( 50 ) );
            sem.release();
        } );
        CHECK( sem.acquireFor( 2000 ) == true );
        releaser.join();
        CHECK( sem.available() == 0 );
    }
}

TEST_CASE( "semaphore limits concurrency" )
{
    YSemaphore       sem( 3 );
    atomic<int>     inUse { 0 };
    atomic<int>     maxInUse { 0 };
    atomic<int>     done { 0 };

    vector<thread> threads;
    for ( int i = 0; i < 10; ++i )
    {
        threads.emplace_back( [ & ] {
            sem.acquire();
            int now = ++inUse;
            int prev = maxInUse.load();
            while ( now > prev && !maxInUse.compare_exchange_weak( prev, now ) )
            {
            }
            this_thread::sleep_for( chrono::milliseconds( 10 ) );
            --inUse;
            ++done;
            sem.release();
        } );
    }
    for ( auto& t : threads )
    {
        t.join();
    }

    CHECK( done.load() == 10 );
    // 并发数不得超过信号量初始值
    CHECK( maxInUse.load() <= 3 );
    CHECK( sem.available() == 3 );
}
