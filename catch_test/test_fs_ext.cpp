/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_fs_ext.cpp
 * @file    test_fs_ext.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：walkDir（深度/隐藏/过滤）、matchPattern、glob（星号与双星号
 *       模式）、copyTree、chmod/access（POSIX 语义）。
 ************************************************************************/

#include <algorithm>
#include <string>
#include <vector>

#include "yy/YFs.h"
#include "yy/YFsExt.h"

#include "catch.hpp"

namespace {

void writeFile( const std::string& path, const std::string& text )
{
    yy::YFile f;
    REQUIRE( f.open( path, 'w' ) );
    REQUIRE( f.write( text.data(), text.size() ) == text.size() );
}

bool hasPath( const std::vector<std::string>& list, const std::string& path )
{
    return std::find( list.begin(), list.end(), path ) != list.end();
}

}  // namespace

TEST_CASE( "walk dir depth and filters" )
{
    yy::YTempDir dir( "", "yy_fsext_" );
    REQUIRE( dir.ok() );
    const std::string root = dir.path();

    REQUIRE( yy::makeDirs( root + "/sub/deep" ) );
    writeFile( root + "/a.txt", "a" );
    writeFile( root + "/b.log", "b" );
    writeFile( root + "/.hidden.txt", "h" );
    writeFile( root + "/sub/c.txt", "c" );
    writeFile( root + "/sub/deep/d.txt", "d" );

    int total = 0;
    int files = 0;
    yy::walkDir( root,
                     [ &total, &files ]( const std::string&,
                                         const std::string&,
                                         bool isDir,
                                         int )
                     {
                         ++total;
                         if ( !isDir )
                         {
                             ++files;
                         }
                     } );
    CHECK( total == 7 );  // 5 文件 + sub + deep
    CHECK( files == 5 );

    // 跳过隐藏项
    int noHidden = 0;
    yy::WalkOptions skipHidden;
    skipHidden.skipHidden = true;
    yy::walkDir( root,
                     [ &noHidden ]( const std::string&,
                                    const std::string&,
                                    bool,
                                    int ) { ++noHidden; },
                     skipHidden );
    CHECK( noHidden == 6 );

    // 只看直接子项
    int depth0 = 0;
    yy::WalkOptions onlyTop;
    onlyTop.maxDepth = 0;
    yy::walkDir( root,
                     [ &depth0 ]( const std::string&,
                                  const std::string&,
                                  bool,
                                  int ) { ++depth0; },
                     onlyTop );
    CHECK( depth0 == 4 );

    // 只回调文件，但返回值仍是访问到的条目数
    int fileCallbacks = 0;
    yy::WalkOptions filesOnly;
    filesOnly.includeDirs = false;
    const int visited     = yy::walkDir(
        root,
        [ &fileCallbacks ]( const std::string&,
                            const std::string&,
                            bool,
                            int ) { ++fileCallbacks; },
        filesOnly );
    CHECK( visited == 7 );
    CHECK( fileCallbacks == 5 );

    CHECK( yy::walkDir( root + "/a.txt", []( const std::string&,
                                                 const std::string&,
                                                 bool,
                                                 int ) {} )
           == 0 );
}

TEST_CASE( "match pattern" )
{
    CHECK( yy::matchPattern( "abc", "a*c" ) );
    CHECK( yy::matchPattern( "abc", "a?c" ) );
    CHECK( yy::matchPattern( "abc", "a[bd]c" ) );
    CHECK_FALSE( yy::matchPattern( "abc", "a[!bd]c" ) );
    CHECK( yy::matchPattern( "abc", "abc" ) );
    CHECK_FALSE( yy::matchPattern( "abc", "*.txt" ) );
    CHECK( yy::matchPattern( "", "" ) );
    CHECK( yy::matchPattern( "anything", "*" ) );
}

TEST_CASE( "glob patterns" )
{
    yy::YTempDir dir( "", "yy_glob_" );
    REQUIRE( dir.ok() );
    const std::string root = dir.path();

    REQUIRE( yy::makeDirs( root + "/sub/deep" ) );
    writeFile( root + "/a.txt", "a" );
    writeFile( root + "/b.log", "b" );
    writeFile( root + "/.hidden.txt", "h" );
    writeFile( root + "/sub/c.txt", "c" );
    writeFile( root + "/sub/deep/d.txt", "d" );

    const auto topTxt = yy::glob( root + "/*.txt" );
    REQUIRE( topTxt.size() == 1 );
    CHECK( topTxt[ 0 ] == root + "/a.txt" );

    const auto allTxt = yy::glob( root + "/**/*.txt" );
    REQUIRE( allTxt.size() == 3 );
    CHECK( hasPath( allTxt, root + "/a.txt" ) );
    CHECK( hasPath( allTxt, root + "/sub/c.txt" ) );
    CHECK( hasPath( allTxt, root + "/sub/deep/d.txt" ) );

    const auto subTxt = yy::glob( root + "/sub/*.txt" );
    REQUIRE( subTxt.size() == 1 );
    CHECK( subTxt[ 0 ] == root + "/sub/c.txt" );

    const auto logs = yy::glob( root + "/*.log" );
    REQUIRE( logs.size() == 1 );
    CHECK( logs[ 0 ] == root + "/b.log" );

    // 不含通配符：按字面路径处理
    const auto literal = yy::glob( root + "/a.txt" );
    REQUIRE( literal.size() == 1 );
    CHECK( literal[ 0 ] == root + "/a.txt" );
    CHECK( yy::glob( root + "/missing.txt" ).empty() );
}

TEST_CASE( "copy tree and permissions" )
{
    yy::YTempDir dir( "", "yy_copy_" );
    REQUIRE( dir.ok() );
    const std::string src = dir.path() + "/src";
    const std::string dst = dir.path() + "/dst";

    REQUIRE( yy::makeDirs( src + "/sub" ) );
    writeFile( src + "/a.txt", "aaa" );
    writeFile( src + "/sub/b.txt", "bbb" );

    REQUIRE( yy::copyTree( src, dst ) );
    CHECK( yy::exists( dst + "/a.txt" ) );
    CHECK( yy::exists( dst + "/sub/b.txt" ) );

    const yy::StatInfo info = yy::getInfo( dst + "/sub/b.txt" );
    REQUIRE( info.isFile );
    CHECK( info.size == 3 );

#if !defined( _WIN32 ) && !defined( __ANDROID__ )
    // Android：adb shell 进程通常带 CAP_DAC_OVERRIDE，chmod 0400 后
    // access(W_OK) 仍返回成功，权限检查语义不可靠，跳过该段
    const std::string file = dst + "/a.txt";
    REQUIRE( yy::chmod( file, 0400 ) );
    CHECK( yy::access( file, yy::YAccessMode::Read ) );
    CHECK_FALSE( yy::access( file, yy::YAccessMode::Write ) );

    REQUIRE( yy::chmod( file, 0600 ) );
    CHECK( yy::access( file, yy::YAccessMode::Write ) );

    CHECK_FALSE( yy::access( dir.path() + "/missing",
                                 yy::YAccessMode::Read ) );
#endif
}
