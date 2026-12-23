/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YFileSystemWatcher 使用演示
 *          在临时目录中监听文件的创建 / 修改 / 删除事件
 * @file    demo_fs_watcher.cpp
 * @author  yongliang.wang (yououanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "yy/YFs.h"
#include "yy/YFileSystemWatcher.h"

namespace {

const char* eventName( yy::YFsEvent e )
{
    switch ( e )
    {
    case yy::YFsEvent::Created: return "Created";
    case yy::YFsEvent::Deleted: return "Deleted";
    case yy::YFsEvent::Modified: return "Modified";
    case yy::YFsEvent::Renamed: return "Renamed";
    case yy::YFsEvent::AttributeChanged: return "AttributeChanged";
    }
    return "Unknown";
}

}  // namespace

int main()
{
    std::printf( "=== YFileSystemWatcher Demo ===\n\n" );

    // 准备一个临时目录作为被监听对象
    yy::YTempDir tmp( "", "yy_demo_watch_" );
    const std::string dir = tmp.path();
    if ( dir.empty() )
    {
        std::printf( "创建临时目录失败\n" );
        return 1;
    }
    std::printf( "监听目录: %s\n\n", dir.c_str() );

    int       eventCount = 0;
    yy::YFileSystemWatcher watcher;
    watcher.setCallback(
        [ &eventCount ]( yy::YFsEvent e, const std::string& path )
        {
            ++eventCount;
            std::printf( "  [事件] %-16s %s\n", eventName( e ), path.c_str() );
        } );

    if ( !watcher.addPath( dir ) )
    {
        std::printf( "添加监听路径失败（当前平台可能不支持）\n" );
        return 1;
    }
    if ( !watcher.start() )
    {
        std::printf( "启动监听失败（当前平台可能不支持）\n" );
        return 1;
    }
    std::printf( "监听已启动\n\n" );

    // ---- 触发若干事件 ----
    const std::string fileA = dir + "/watch_a.txt";
    const std::string fileB = dir + "/watch_b.txt";

    std::printf( "-- 触发创建 / 修改 / 删除 --\n" );
    {
        FILE* fp = fopen( fileA.c_str(), "wb" );
        if ( fp )
        {
            fputs( "hello watcher", fp );
            fclose( fp );
        }
    }
    watcher.poll( 300 );

    {
        FILE* fp = fopen( fileA.c_str(), "ab" );
        if ( fp )
        {
            fputs( " more", fp );
            fclose( fp );
        }
    }
    watcher.poll( 300 );

    {
        FILE* fp = fopen( fileB.c_str(), "wb" );
        if ( fp )
        {
            fputs( "another", fp );
            fclose( fp );
        }
    }
    watcher.poll( 300 );

    std::remove( fileA.c_str() );
    watcher.poll( 300 );

    // ---- 验证递归监听：子目录内的变化也应被捕获 ----
    std::printf( "\n-- 验证子目录递归监听 --\n" );
    const std::string sub = dir + "/sub";
    yy::makeDirs( sub );
    watcher.poll( 300 );

    const std::string subFile = sub + "/nested.txt";
    {
        FILE* fp = fopen( subFile.c_str(), "wb" );
        if ( fp )
        {
            fputs( "nested", fp );
            fclose( fp );
        }
    }
    const int nestedEvents = watcher.poll( 500 );
    std::printf( "  子目录内捕获事件数: %d\n", nestedEvents );

    watcher.stop();

    std::printf( "\n共捕获事件: %d\n", eventCount );
    std::printf( "=== YFileSystemWatcher demo completed! ===\n" );
    return eventCount > 0 ? 0 : 1;
}
