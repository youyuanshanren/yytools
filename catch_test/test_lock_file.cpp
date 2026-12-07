/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   Windows 的 <windows.h> 也有全局函数 ::LockFile（文件加锁 API），与
 * @file    test_lock_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <chrono>
#include <string>
#include <thread>

#include "yy/fs.h"
#include "yy/lock_file.h"
#include "yy/os.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;
// Windows 的 <windows.h> 也有全局函数 ::LockFile（文件加锁 API），与
// yy::LockFile 同名，故本文件统一写全限定名 yy::LockFile 规避二义。

// 一个几乎不可能存在的进程号（Linux pid_max 最大 4194304，Windows pid 亦远小）
static const int64_t kDeadPid = 999999999;

TEST_CASE( "lock file basic" )
{
    fs::TempDir td( ".", "yy_test_lock_" );
    REQUIRE( td.ok() );
    const std::string path = fs::pathJoin( td.path(), "app.lock" );

    SECTION( "try lock unlock" )
    {
        yy::LockFile lock( path );
        CHECK( lock.isLocked() == false );
        CHECK( lock.tryLock() == true );
        CHECK( lock.isLocked() == true );
        CHECK( fs::exists( path ) == true );  // 锁文件已创建

        lock.unlock();
        CHECK( lock.isLocked() == false );
        CHECK( fs::exists( path ) == false );  // 锁文件已删除
        lock.unlock();                         // 可重复调用
    }

    SECTION( "second instance fails" )
    {
        yy::LockFile lock1( path );
        REQUIRE( lock1.tryLock() == true );

        yy::LockFile lock2( path );
        CHECK( lock2.tryLock() == false );  // timeout 0 立即失败
        CHECK( lock2.isLocked() == false );
        CHECK( lock2.tryLock( 100 ) == false );  // 带超时仍失败
    }

    SECTION( "retry after unlock" )
    {
        yy::LockFile lock1( path );
        REQUIRE( lock1.tryLock() == true );

        yy::LockFile lock2( path );
        CHECK( lock2.tryLock( 300 ) == false );
        lock1.unlock();
        CHECK( lock2.tryLock( 300 ) == true );  // 释放后可获取
        lock2.unlock();
    }

    SECTION( "same instance re-tryLock" )
    {
        yy::LockFile lock( path );
        REQUIRE( lock.tryLock() == true );
        CHECK( lock.tryLock() == true );  // 已持有直接成功
        CHECK( lock.tryLock( 100 ) == true );
    }

    SECTION( "destructor auto unlock" )
    {
        std::string tmp_path;
        {
            yy::LockFile lock( path );
            REQUIRE( lock.tryLock() == true );
            tmp_path = lock.path();
            CHECK( fs::exists( tmp_path ) == true );
        }  // 析构自动解锁
        CHECK( fs::exists( path ) == false );
    }

    SECTION( "lock file records our pid" )
    {
        yy::LockFile lock( path );
        REQUIRE( lock.tryLock() == true );
        const std::string content = fs::file( path, 'r' ).readAll();
        CHECK( content.find( std::to_string( os::pid() ) ) == 0 );
    }

    SECTION( "empty path rejected" )
    {
        yy::LockFile lock( "" );
        CHECK( lock.tryLock() == false );
    }
}

TEST_CASE( "lock file stale takeover" )
{
    fs::TempDir td( ".", "yy_test_lock_stale_" );
    REQUIRE( td.ok() );
    const std::string path = fs::pathJoin( td.path(), "app.lock" );

    SECTION( "dead holder process" )
    {
        // 伪造持有者：不存在的 pid
        {
            fs::file f( path, 'w' );
            f.write( std::to_string( kDeadPid ) + " 1000000000\n" );
        }
        yy::LockFile lock( path );
        CHECK( lock.tryLock() == true );  // 陈旧锁被抢占
        CHECK( lock.isLocked() == true );
        // 抢占后锁文件归属本进程
        const std::string content = fs::file( path, 'r' ).readAll();
        CHECK( content.find( std::to_string( os::pid() ) ) == 0 );
        lock.unlock();
    }

    SECTION( "corrupted lock file content" )
    {
        {
            fs::file f( path, 'w' );
            f.write( "garbage-not-a-pid" );
        }
        yy::LockFile lock( path );
        CHECK( lock.tryLock() == true );  // 内容无法解析视为陈旧
        lock.unlock();
    }

    SECTION( "empty lock file" )
    {
        fs::file( path, 'w' );
        yy::LockFile lock( path );
        CHECK( lock.tryLock() == true );
        lock.unlock();
    }

    SECTION( "heartbeat timeout takeover" )
    {
        // 持有者为本进程（存活），但 mtime 心跳超过 1s 未刷新 → 可抢占
        {
            fs::file f( path, 'w' );
            f.write( std::to_string( os::pid() ) + " 1000000000\n" );
        }
        yy::LockFile thief( path );
        thief.setStaleTimeout( 1000 );      // 1 秒心跳超时
        CHECK( thief.tryLock() == false );  // 心跳未过期且进程存活
        std::this_thread::sleep_for( std::chrono::milliseconds( 1100 ) );
        CHECK( thief.tryLock() == true );  // 心跳超时后抢占成功
        thief.unlock();
    }

    SECTION( "alive holder with touch keeps lock" )
    {
        yy::LockFile holder( path );
        REQUIRE( holder.tryLock() == true );
        holder.setStaleTimeout( 300 );  // 故意设得很短
        std::this_thread::sleep_for( std::chrono::milliseconds( 400 ) );
        CHECK( holder.touch() == true );  // 刷新心跳

        yy::LockFile thief( fs::pathJoin( td.path(), "app.lock" ) );
        thief.setStaleTimeout( 300 );
        CHECK( thief.tryLock() == false );  // 心跳已刷新，不能抢占
        holder.unlock();
    }

    SECTION( "stale timeout disabled" )
    {
        {
            fs::file f( path, 'w' );
            f.write( std::to_string( os::pid() ) + " 1000000000\n" );
        }
        yy::LockFile thief( path );
        thief.setStaleTimeout( 0 );  // 关闭 mtime 检查
        std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
        CHECK( thief.tryLock() == false );  // 持有进程存活即不抢占
    }
}

TEST_CASE( "lock file unlock safety" )
{
    fs::TempDir td( ".", "yy_test_lock_safe_" );
    REQUIRE( td.ok() );
    const std::string path = fs::pathJoin( td.path(), "app.lock" );

    // 手工伪造他人锁后，本进程实例未持锁，析构不应破坏该文件
    {
        fs::file f( path, 'w' );
        f.write( std::to_string( os::pid() ) + " 1000000000\n" );
    }
    {
        yy::LockFile lock( path );
        CHECK( lock.isLocked() == false );
    }  // 析构：未持有 → 不删文件
    CHECK( fs::exists( path ) == true );
}
