/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_fs_watcher.cpp
 * @file    test_fs_watcher.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖（P-02 / P-01 验收）：本分支实现（Linux= inotify；QNX / Windows =
 * 轮询 / ReadDirectoryChangesW，用例不区分平台只验证行为）下：
 * 文件创建 / 修改 / 删除、子目录内文件变化（递归捕获）、重命名事件、
 * removePath 停止上报、start 前后的基线不误报既有文件。
 * 用 yy::YTempDir 隔离，事件在限时轮询内收集，断言"事件出现过"。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "yy/YFs.h"
#include "yy/YFileSystemWatcher.h"

#include "catch.hpp"

namespace {

/// 事件收集器（线程安全：fs_watcher 回调在 poll 线程同步触发，仅本线程访问）
struct EventCollector
{
    std::vector<std::pair<yy::YFsEvent, std::string>> events;

    void onEvent( yy::YFsEvent e, const std::string& p )
    {
        events.emplace_back( e, p );
    }

    bool hasEvent( yy::YFsEvent e, const std::string& sub ) const
    {
        for ( const auto& ev : events )
        {
            if ( ev.first == e
                 && ev.second.find( sub ) != std::string::npos )
            {
                return true;
            }
        }
        return false;
    }
};

/// 在时限内持续 poll 直到谓词满足；返回是否满足
bool waitFor( yy::YFileSystemWatcher& w,
              EventCollector& c,
              int timeoutMs,
              const std::function<bool( const EventCollector& )>& pred )
{
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
    while ( std::chrono::steady_clock::now() < deadline )
    {
        w.poll( 50 );
        if ( pred( c ) )
        {
            return true;
        }
    }
    w.poll( 0 );
    return pred( c );
}

void writeFile( const std::string& path, const std::string& content )
{
    std::ofstream f( path, std::ios::binary | std::ios::trunc );
    f << content;
}

}  // namespace

TEST_CASE( "fs watcher start without path" )
{
    yy::YFileSystemWatcher w;
    CHECK( w.start() );
    CHECK( static_cast<bool>( w ) );
    CHECK( w.poll( 10 ) == 0 );  // 无监听路径：不产生事件
    w.stop();
    CHECK( !static_cast<bool>( w ) );
}

TEST_CASE( "fs watcher create modify delete file" )
{
    yy::YTempDir td( ".", "yy_test_fswatch_" );
    yy::YFileSystemWatcher w;
    EventCollector c;

    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    // 创建
    const std::string f = td.path() + "/file_a.txt";
    writeFile( f, "v1" );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Created, "file_a.txt" ); } ) );

    // 修改（轮询实现按 mtime/size 判定；写入不同长度内容）
    std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    writeFile( f, "changed-content-longer" );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Modified, "file_a.txt" ); } ) );

    // 删除
    std::remove( f.c_str() );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Deleted, "file_a.txt" ); } ) );

    w.stop();
}

TEST_CASE( "fs watcher baseline not reporting existing files" )
{
    yy::YTempDir td( ".", "yy_test_fswatch_base_" );
    const std::string pre = td.path() + "/preexisting.txt";
    writeFile( pre, "old" );

    yy::YFileSystemWatcher w;
    EventCollector c;
    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    // 轮询若干次：既有文件不应被误报为 Created
    bool reported = false;
    for ( int i = 0; i < 5 && !reported; ++i )
    {
        w.poll( 50 );
        reported = c.hasEvent( yy::YFsEvent::Created, "preexisting.txt" );
    }
    CHECK( !reported );
    w.stop();
}

TEST_CASE( "fs watcher recursive subdirectory" )
{
    yy::YTempDir td( ".", "yy_test_fswatch_sub_" );

    yy::YFileSystemWatcher w;
    EventCollector c;
    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    // 新建子目录：等它的 Created 事件被处理（inotify 此时才完成补注册）
    const std::string sub = td.path() + "/subdir";
    REQUIRE( yy::makeDirs( sub ) );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Created, "subdir" ); } ) );

    // 子目录内文件：均可捕获
    const std::string f = sub + "/inner.txt";
    writeFile( f, "inner" );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Created, "inner.txt" ); } ) );

    w.stop();
}

TEST_CASE( "fs watcher rename" )
{
    yy::YTempDir td( ".", "yy_test_fswatch_mv_" );
    const std::string f = td.path() + "/old_name.txt";
    writeFile( f, "x" );

    yy::YFileSystemWatcher w;
    EventCollector c;
    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    // 等基线建好（轮询实现需要一次 rescan 才能看到后续变化）
    w.poll( 100 );

    const std::string g = td.path() + "/new_name.txt";
    std::rename( f.c_str(), g.c_str() );

    // rename 合并为 delete+create（轮询语义）或 Renamed（inotify / RDCW）
    CHECK( waitFor(
        w, c, 3000,
        []( const EventCollector& cc )
        {
            return cc.hasEvent( yy::YFsEvent::Renamed, "name.txt" )
                   || ( cc.hasEvent( yy::YFsEvent::Deleted, "old_name.txt" )
                        && cc.hasEvent( yy::YFsEvent::Created,
                                        "new_name.txt" ) );
        } ) );

    w.stop();
}

TEST_CASE( "fs watcher remove path stops events" )
{
    yy::YTempDir td( ".", "yy_test_fswatch_rm_" );

    yy::YFileSystemWatcher w;
    EventCollector c;
    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    const std::string f = td.path() + "/after_rm.txt";

    // 未移除前能收到事件
    writeFile( f, "1" );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Created, "after_rm.txt" ); } ) );

    REQUIRE( w.removePath( td.path() ) );

    // 移除后：清空收集器，后续变化不再上报
    c.events.clear();
    std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    writeFile( f, "2" );
    bool reported = false;
    for ( int i = 0; i < 5 && !reported; ++i )
    {
        w.poll( 50 );
        reported = c.hasEvent( yy::YFsEvent::Created, "after_rm.txt" )
                   || c.hasEvent( yy::YFsEvent::Modified, "after_rm.txt" );
    }
    CHECK( !reported );

    w.stop();
}

TEST_CASE( "fs watcher add path before start" )
{
    // 先 addPath 再 start（两段式配置）
    yy::YTempDir td( ".", "yy_test_fswatch_order_" );

    yy::YFileSystemWatcher w;
    EventCollector c;
    w.setCallback(
        [ &c ]( yy::YFsEvent e, const std::string& p ) { c.onEvent( e, p ); } );
    REQUIRE( w.addPath( td.path() ) );
    REQUIRE( w.start() );

    const std::string f = td.path() + "/late.txt";
    writeFile( f, "v" );
    CHECK( waitFor(
        w, c, 3000, []( const EventCollector& cc )
        { return cc.hasEvent( yy::YFsEvent::Created, "late.txt" ); } ) );
    w.stop();
}
