/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   跳过 "." ".."，两个文件 + 一个子目录
 * @file    test_fs.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <algorithm>
#include <string>
#include <vector>

#include "catch.hpp"

#include "yy/YDateTime.h"
#include "yy/YFs.h"
#include "yy/YOs.h"

using namespace yy;

TEST_CASE( "fs path tools" )
{
    SECTION( "pathJoin" )
    {
        CHECK( yy::pathJoin( "a", "b" ) == "a/b" );
        CHECK( yy::pathJoin( "/x/", "y" ) == "/x/y" );
        CHECK( yy::pathJoin( "", "a" ) == "a" );
        CHECK( yy::pathJoin( "a" ) == "a" );
        CHECK( yy::pathJoin( std::string( "/tmp" ), "sub", "f.txt" )
               == "/tmp/sub/f.txt" );
    }

    SECTION( "norm" )
    {
        CHECK( yy::norm( "" ) == "." );
        CHECK( yy::norm( "." ) == "." );
        CHECK( yy::norm( "/" ) == "/" );
        CHECK( yy::norm( "a/./b" ) == "a/b" );
        CHECK( yy::norm( "a/b/../c" ) == "a/c" );
        CHECK( yy::norm( "a/b/.." ) == "a" );
        CHECK( yy::norm( "a/../../b" ) == "../b" );
        CHECK( yy::norm( "/a/.." ) == "/" );
        CHECK( yy::norm( "/../a" ) == "/a" );
        CHECK( yy::norm( "a//b" ) == "a/b" );
    }

    SECTION( "basename" )
    {
        CHECK( yy::basename( "/a/b.txt" ) == "b.txt" );
        CHECK( yy::basename( "a/" ) == "a" );
        CHECK( yy::basename( "/" ) == "/" );
        CHECK( yy::basename( "plain" ) == "plain" );
        CHECK( yy::basename( yy::pathJoin( "/data", "log", "app.log" ) )
               == "app.log" );
    }

    SECTION( "dirname" )
    {
        CHECK( yy::dirname( "/a/b.txt" ) == "/a" );
        CHECK( yy::dirname( "b.txt" ) == "." );
        CHECK( yy::dirname( "/" ) == "/" );
        CHECK( yy::dirname( "/a/" ) == "/" );
        CHECK( yy::dirname( "dir/f" ) == "dir" );
    }

    SECTION( "extname" )
    {
        CHECK( yy::extname( "a.txt" ) == "txt" );
        CHECK( yy::extname( "a.tar.gz" ) == "gz" );
        CHECK( yy::extname( ".gitignore" ) == "" );
        CHECK( yy::extname( "noext" ) == "" );
        CHECK( yy::extname( "/d/a.TXT" ) == "TXT" );  // 不做大小写转换
    }
}

TEST_CASE( "fs file five modes" )
{
    yy::YTempDir td( ".", "yy_test_fs_file_" );
    REQUIRE( td.ok() );
    const std::string p = yy::pathJoin( td.path(), "f.txt" );

    SECTION( "w create and r readAll" )
    {
        YFile fw;
        CHECK( fw.open( p, 'w' ) == true );
        CHECK( fw.write( "hello" ) == 5 );
        CHECK( fw.write( std::string( " world" ) ) == 6 );
        fw.close();
        CHECK( static_cast<bool>( fw ) == false );

        YFile fr;
        REQUIRE( fr.open( p, 'r' ) == true );
        CHECK( fr.readAll() == "hello world" );
        CHECK( fr.size() == 11 );
    }

    SECTION( "a append" )
    {
        YFile( p, 'w' ).write( "line1\n" );
        {
            YFile fa;
            REQUIRE( fa.open( p, 'a' ) == true );
            fa.write( "line2\n" );
        }
        CHECK( YFile( p, 'r' ).readAll() == "line1\nline2\n" );
    }

    SECTION( "m modify without create" )
    {
        YFile( p, 'w' ).write( "abcdef" );
        {
            YFile fm;
            REQUIRE( fm.open( p, 'm' ) == true );  // 保留内容
            fm.seek( 2, 'b' );
            fm.write( "XY" );
        }
        CHECK( YFile( p, 'r' ).readAll() == "abXYef" );

        YFile fm2;
        CHECK( fm2.open( yy::pathJoin( td.path(), "missing.bin" ), 'm' )
               == false );
        CHECK( yy::exists( yy::pathJoin( td.path(), "missing.bin" ) )
               == false );
    }

    SECTION( "+ read write truncate create" )
    {
        YFile( p, 'w' ).write( "old-content" );
        {
            YFile fp;
            REQUIRE( fp.open( p, '+' ) == true );  // 截断重建
            fp.write( "new" );
            fp.seek( 0, 'b' );
            char buf[ 16 ] = { 0 };
            CHECK( fp.read( buf, sizeof( buf ) - 1 ) == 3 );
            CHECK( std::string( buf ) == "new" );
        }
        CHECK( YFile( p, 'r' ).readAll() == "new" );
    }

    SECTION( "seek from end" )
    {
        YFile fw;
        REQUIRE( fw.open( p, '+' )
                 == true );  // 'w' 是只写流，写后读需 '+' 模式
        fw.write( "0123456789" );
        CHECK( fw.size() == 10 );
        CHECK( fw.seek( -4, 'e' ) == true );
        char buf[ 8 ] = { 0 };
        CHECK( fw.read( buf, 4 ) == 4 );
        CHECK( std::string( buf ) == "6789" );
    }

    SECTION( "invalid mode and empty path" )
    {
        YFile f;
        CHECK( f.open( p, 'x' ) == false );
        CHECK( f.open( "", 'w' ) == false );
        CHECK( f.readAll().empty() );
        CHECK( f.write( "x" ) == 0 );
    }
}

TEST_CASE( "fs dir iteration" )
{
    yy::YTempDir td( ".", "yy_test_fs_dir_" );
    REQUIRE( td.ok() );

    const std::string sub = yy::pathJoin( td.path(), "sub" );
    REQUIRE( yy::mkdir( sub ) == true );
    YFile( yy::pathJoin( sub, "a.txt" ), 'w' ).write( "a" );
    YFile( yy::pathJoin( sub, "b.log" ), 'w' ).write( "b" );
    REQUIRE( yy::mkdir( yy::pathJoin( sub, "inner" ) ) == true );

    YDir d;
    REQUIRE( d.open( sub ) == true );

    std::vector<std::string> names;
    size_t dir_count = 0;
    for ( const auto& e : d )
    {
        names.push_back( e.name );
        if ( e.isDir )
        {
            ++dir_count;
        }
    }
    // 跳过 "." ".."，两个文件 + 一个子目录
    REQUIRE( names.size() == 3 );
    CHECK( dir_count == 1 );
    CHECK( std::find( names.begin(), names.end(), "." ) == names.end() );
    CHECK( std::find( names.begin(), names.end(), ".." ) == names.end() );

    // 重新 begin 可再次遍历
    size_t again = 0;
    for ( auto it = d.begin(); it != d.end(); ++it )
    {
        ++again;
    }
    CHECK( again == 3 );

    // 迭代器解引用操作符
    auto it = d.begin();
    CHECK( it->name.empty() == false );
    CHECK( ( ++it ) != d.end() );

    YDir bad;
    CHECK( bad.open( yy::pathJoin( sub, "a.txt" ) )
           == false );  // 是文件不是目录
}

TEST_CASE( "fs stat functions" )
{
    yy::YTempDir td( ".", "yy_test_fs_stat_" );
    REQUIRE( td.ok() );

    const std::string f = yy::pathJoin( td.path(), "x.bin" );
    const std::string d = yy::pathJoin( td.path(), "d" );
    REQUIRE( yy::mkdir( d ) == true );
    {
        YFile fw;
        REQUIRE( fw.open( f, 'w' ) == true );
        fw.write( std::string( 128, 'z' ) );
    }

    CHECK( yy::exists( f ) == true );
    CHECK( yy::isFile( f ) == true );
    CHECK( yy::isDir( f ) == false );
    CHECK( yy::isDir( d ) == true );
    CHECK( yy::isFile( d ) == false );
    CHECK( yy::fsize( f ) == 128 );
    CHECK( yy::mtime( f ) > 0 );

    const fs::StatInfo info = yy::getInfo( f );
    CHECK( info.exist == true );
    CHECK( info.isFile == true );
    CHECK( info.isDir == false );
    CHECK( info.size == 128 );
    CHECK( info.mtime_sec == yy::mtime( f ) );

    const std::string missing = yy::pathJoin( td.path(), "none.xyz" );
    CHECK( yy::exists( missing ) == false );
    CHECK( yy::isFile( missing ) == false );
    CHECK( yy::fsize( missing ) == -1 );
    CHECK( yy::mtime( missing ) == 0 );
    const fs::StatInfo mi = yy::getInfo( missing );
    CHECK( mi.exist == false );
    CHECK( mi.size == 0 );
}

TEST_CASE( "fs mkdir rmdir removeFile" )
{
    yy::YTempDir td( ".", "yy_test_fs_mkdir_" );
    REQUIRE( td.ok() );

    const std::string d = yy::pathJoin( td.path(), "d1" );
    CHECK( yy::mkdir( d ) == true );
    CHECK( yy::mkdir( d ) == true );  // 已存在视为成功
    CHECK( yy::isDir( d ) == true );

    CHECK( yy::rmdir( d ) == true );
    CHECK( yy::exists( d ) == false );

    // 非空目录 rmdir 失败
    const std::string d2 = yy::pathJoin( td.path(), "d2" );
    yy::mkdir( d2 );
    YFile( yy::pathJoin( d2, "x" ), 'w' ).write( "x" );
    CHECK( yy::rmdir( d2 ) == false );

    CHECK( yy::removeFile( yy::pathJoin( d2, "x" ) ) == true );
    CHECK( yy::exists( yy::pathJoin( d2, "x" ) ) == false );
}

TEST_CASE( "fs makeDirs and removeTree" )
{
    yy::YTempDir td( ".", "yy_test_fs_tree_" );
    REQUIRE( td.ok() );

    const std::string deep = yy::pathJoin( td.path(), "l1", "l2", "l3" );
    CHECK( yy::makeDirs( deep ) == true );
    CHECK( yy::isDir( deep ) == true );
    CHECK( yy::makeDirs( deep ) == true );  // 幂等

    // 嵌套文件与目录
    YFile( yy::pathJoin( deep, "f1" ), 'w' ).write( "1" );
    const std::string sub = yy::pathJoin( td.path(), "l1", "l2", "other" );
    CHECK( yy::makeDirs( sub ) == true );
    YFile( yy::pathJoin( sub, "f2" ), 'w' ).write( "2" );

    CHECK( yy::removeTree( yy::pathJoin( td.path(), "l1" ) ) == true );
    CHECK( yy::exists( yy::pathJoin( td.path(), "l1" ) ) == false );
    CHECK( yy::removeTree( yy::pathJoin( td.path(), "nothing" ) ) == false );
}

TEST_CASE( "fs mv and copyFile" )
{
    yy::YTempDir td( ".", "yy_test_fs_mv_" );
    REQUIRE( td.ok() );

    SECTION( "mv file rename and overwrite" )
    {
        const std::string a = yy::pathJoin( td.path(), "a.txt" );
        const std::string b = yy::pathJoin( td.path(), "b.txt" );
        YFile( a, 'w' ).write( "AAA" );
        YFile( b, 'w' ).write( "BBB" );

        CHECK( yy::mv( a, b ) == true );  // rename 覆盖已有目标
        CHECK( yy::exists( a ) == false );
        CHECK( YFile( b, 'r' ).readAll() == "AAA" );
    }

    SECTION( "mv dir" )
    {
        const std::string d1 = yy::pathJoin( td.path(), "d1" );
        const std::string d2 = yy::pathJoin( td.path(), "d2" );
        REQUIRE( yy::makeDirs( yy::pathJoin( d1, "inner" ) ) == true );
        YFile( yy::pathJoin( d1, "inner", "x" ), 'w' ).write( "x" );
        CHECK( yy::mv( d1, d2 ) == true );
        CHECK( YFile( yy::pathJoin( d2, "inner", "x" ), 'r' ).readAll()
               == "x" );
    }

    SECTION( "copyFile" )
    {
        const std::string s = yy::pathJoin( td.path(), "s.bin" );
        const std::string t = yy::pathJoin( td.path(), "t.bin" );
        std::string big( 300 * 1024, 'k' );  // 大于缓冲区，测多轮拷贝
        {
            YFile fw;
            REQUIRE( fw.open( s, 'w' ) == true );
            fw.write( big );
        }
        CHECK( yy::copyFile( s, t ) == true );
        CHECK( yy::fsize( t ) == TO_LLONG( big.size() ) );
        CHECK( yy::copyFile( yy::pathJoin( td.path(), "no_src" ), t )
               == false );
    }
}

TEST_CASE( "fs symlink" )
{
    yy::YTempDir td( ".", "yy_test_fs_link_" );
    REQUIRE( td.ok() );

    // 相对 target 以链接所在目录为基准解析（POSIX 语义），
    // 测试与 YTempDir 同目录，需用绝对路径避免悬空链接
    const std::string base   = yy::pathJoin( YOs::cwd(), td.path() );
    const std::string target = yy::pathJoin( base, "real.txt" );
    const std::string link   = yy::pathJoin( base, "link.txt" );
    YFile( target, 'w' ).write( "target-content" );

    // Windows 无管理员/开发者模式权限时创建失败，动态跳过断言
    if ( yy::symlink( target, link ) )
    {
        CHECK( yy::exists( link ) == true );
        CHECK( YFile( link, 'r' ).readAll() == "target-content" );
        // 删除链接不影响目标
        CHECK( yy::removeFile( link ) == true );
        CHECK( yy::exists( link ) == false );
        CHECK( yy::exists( target ) == true );
    }
    else
    {
        WARN( "symlink not permitted on this platform, skipped" );
    }
}

TEST_CASE( "fs temp file and dir" )
{
    yy::YTempDir base( ".", "yy_test_fs_tmp_" );
    REQUIRE( base.ok() );

    SECTION( "tempFile unique" )
    {
        const std::string t1 = yy::tempFile( base.path(), "tf_" );
        const std::string t2 = yy::tempFile( base.path(), "tf_" );
        CHECK( t1.empty() == false );
        CHECK( t2.empty() == false );
        CHECK( t1 != t2 );
        CHECK( yy::isFile( t1 ) == true );  // 已创建且句柄已关闭
        CHECK( yy::isFile( t2 ) == true );
        CHECK( yy::basename( t1 ).find( "tf_" ) == 0 );
        yy::removeFile( t1 );
        yy::removeFile( t2 );
    }

    SECTION( "tempDir unique" )
    {
        const std::string d1 = yy::tempDir( base.path(), "td_" );
        const std::string d2 = yy::tempDir( base.path(), "td_" );
        CHECK( d1.empty() == false );
        CHECK( d2.empty() == false );
        CHECK( d1 != d2 );
        CHECK( yy::isDir( d1 ) == true );
        CHECK( yy::isDir( d2 ) == true );
        yy::removeTree( d1 );
        yy::removeTree( d2 );
    }

    SECTION( "YTempDir RAII recursive cleanup" )
    {
        std::string inner;
        {
            yy::YTempDir td( base.path(), "raii_" );
            REQUIRE( td.ok() );
            inner = td.path();
            REQUIRE( yy::makeDirs( yy::pathJoin( inner, "a", "b" ) ) == true );
            YFile( yy::pathJoin( inner, "a", "b", "keep" ), 'w' ).write( "k" );
        }  // 析构 removeTree
        CHECK( yy::exists( inner ) == false );
    }

    SECTION( "YTempFile RAII cleanup" )
    {
        std::string f;
        {
            yy::YTempFile tf( base.path(), "raii_" );
            REQUIRE( tf.ok() );
            f = tf.path();
            CHECK( yy::isFile( f ) == true );
        }  // 析构删除
        CHECK( yy::exists( f ) == false );
    }
}

TEST_CASE( "os module" )
{
    CHECK( YOs::pid() > 0 );
    CHECK( YOs::cpunum() > 0 );
    CHECK( YOs::pagesize() > 0 );
    CHECK( YOs::cwd().empty() == false );
    CHECK( YOs::homedir().empty() == false );
    CHECK( YOs::exename().empty() == false );
    CHECK( YOs::exepath().find( YOs::exename() ) != std::string::npos );
    CHECK( YOs::exedir().empty() == false );

    SECTION( "env" )
    {
        CHECK( YOs::envSet( "YY_TEST_ENV", "hello42" ) == true );
        CHECK( YOs::envGet( "YY_TEST_ENV" ) == "hello42" );
        CHECK( YOs::envDel( "YY_TEST_ENV" ) == true );
        CHECK( YOs::envGet( "YY_TEST_ENV" ).empty() == true );
        CHECK( YOs::envGet( "" ).empty() == true );

        std::string val;
        CHECK( YOs::envFind( "YY_TEST_ENV", &val ) == false );
        CHECK( YOs::envFind( "", &val ) == false );
        CHECK( YOs::envSet( "YY_TEST_ENV", "long_value" ) == true );
        CHECK( YOs::envFind( "YY_TEST_ENV", &val ) == true );
        CHECK( val == "long_value" );
        CHECK( YOs::envFind( "YY_TEST_ENV", nullptr ) == true );
        CHECK( YOs::envDel( "YY_TEST_ENV" ) == true );
    }

    SECTION( "sleepMs" )
    {
        const int64_t t0 = YDateTime::getMilliSecondsCount();
        YOs::sleepMs( 30 );
        CHECK( YDateTime::getMilliSecondsCount() - t0 >= 25 );
        YOs::sleepMs( 0 );
        YOs::sleepMs( -1 );  // 无副作用
    }
}
