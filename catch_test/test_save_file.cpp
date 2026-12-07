/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   写中断 → 原文件完好
 * @file    test_save_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>

#include "yy/fs.h"
#include "yy/os.h"
#include "yy/save_file.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;

TEST_CASE( "save file commit" )
{
    fs::TempDir td( ".", "yy_test_save_" );
    REQUIRE( td.ok() );
    const std::string target = fs::pathJoin( td.path(), "data.txt" );

    SECTION( "open write commit" )
    {
        SaveFile sf;
        REQUIRE( sf.open( target ) == true );
        CHECK( sf.isOpen() == true );
        CHECK( sf.targetPath() == target );
        CHECK( sf.tempPath()
               == target + ".tmp." + std::to_string( os::pid() ) );
        CHECK( sf.write( "hello save" ) == true );
        CHECK( sf.write( std::string( " file" ) ) == true );
        CHECK( sf.commit() == true );

        CHECK( sf.isOpen() == false );
        CHECK( fs::file( target, 'r' ).readAll() == "hello save file" );
        // 临时文件已不存在
        CHECK( fs::exists( sf.tempPath() ) == false );
    }

    SECTION( "commit overwrite existing" )
    {
        fs::file( target, 'w' ).write( "v1-old-content" );
        SaveFile sf;
        REQUIRE( sf.open( target ) == true );
        sf.write( "v2-new" );
        CHECK( sf.commit() == true );
        CHECK( fs::file( target, 'r' ).readAll() == "v2-new" );
    }

    SECTION( "open twice replaces pending transaction" )
    {
        SaveFile sf;
        REQUIRE( sf.open( target ) == true );
        sf.write( "first" );
        REQUIRE( sf.open( target ) == true );  // 自动取消上一个事务
        sf.write( "second" );
        CHECK( sf.commit() == true );
        CHECK( fs::file( target, 'r' ).readAll() == "second" );
    }
}

TEST_CASE( "save file abort keeps target intact" )
{
    fs::TempDir td( ".", "yy_test_save_abort_" );
    REQUIRE( td.ok() );
    const std::string target = fs::pathJoin( td.path(), "data.txt" );
    fs::file( target, 'w' ).write( "original-data" );

    SECTION( "destroy without commit" )
    {
        {
            SaveFile sf;
            REQUIRE( sf.open( target ) == true );
            sf.write( "broken-half-write" );
        }  // 未 commit 析构：自动 cancel

        // 写中断 → 原文件完好
        CHECK( fs::file( target, 'r' ).readAll() == "original-data" );
        // 临时文件已被清理
        CHECK( fs::exists( target + ".tmp." + std::to_string( os::pid() ) )
               == false );
    }

    SECTION( "explicit cancel" )
    {
        SaveFile sf;
        REQUIRE( sf.open( target ) == true );
        sf.write( "cancelled-content" );
        sf.cancel();
        CHECK( sf.isOpen() == false );
        sf.cancel();  // 可重复调用
        CHECK( fs::file( target, 'r' ).readAll() == "original-data" );
        // cancel 后不能 commit
        CHECK( sf.commit() == false );
    }

    SECTION( "commit without open" )
    {
        SaveFile sf;
        CHECK( sf.commit() == false );
        CHECK( static_cast<bool>( sf ) == false );
    }

    SECTION( "write failure rejects commit" )
    {
        SaveFile sf;
        REQUIRE( sf.open( target ) == true );
        // 未 open 的写操作失败后事务损坏，commit 被拒绝且原文件完好
        // （这里通过 cancel 后再 write 模拟失败态）
        sf.cancel();
        CHECK( sf.write( "after-cancel" ) == false );
        CHECK( sf.commit() == false );
        CHECK( fs::file( target, 'r' ).readAll() == "original-data" );
    }
}

TEST_CASE( "save file error paths" )
{
    fs::TempDir td( ".", "yy_test_save_err_" );
    REQUIRE( td.ok() );

    SECTION( "open with missing directory" )
    {
        SaveFile sf;
        CHECK( sf.open( fs::pathJoin( td.path(), "no_dir", "f.txt" ) )
               == false );
        CHECK( sf.isOpen() == false );
    }

    SECTION( "open with empty path" )
    {
        SaveFile sf;
        CHECK( sf.open( "" ) == false );
    }
}
