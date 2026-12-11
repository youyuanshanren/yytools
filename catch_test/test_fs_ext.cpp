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

#include "yy/fs.h"
#include "yy/fs_ext.h"

#include "catch.hpp"

namespace {

void writeFile( const std::string& path, const std::string& text )
{
    yy::fs::file f;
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
    yy::fs::TempDir dir( "", "yy_fsext_" );
    REQUIRE( dir.ok() );
    const std::string root = dir.path();

    REQUIRE( yy::fs::makeDirs( root + "/sub/deep" ) );
    writeFile( root + "/a.txt", "a" );
    writeFile( root + "/b.log", "b" );
    writeFile( root + "/.hidden.txt", "h" );
    writeFile( root + "/sub/c.txt", "c" );
    writeFile( root + "/sub/deep/d.txt", "d" );

    int total = 0;
    int files = 0;
    yy::fs::walkDir( root,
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
    yy::fs::WalkOptions skipHidden;
    skipHidden.skipHidden = true;
    yy::fs::walkDir( root,
                     [ &noHidden ]( const std::string&,
                                    const std::string&,
                                    bool,
                                    int ) { ++noHidden; },
                     skipHidden );
    CHECK( noHidden == 6 );

    // 只看直接子项
    int depth0 = 0;
    yy::fs::WalkOptions onlyTop;
    onlyTop.maxDepth = 0;
    yy::fs::walkDir( root,
                     [ &depth0 ]( const std::string&,
                                  const std::string&,
                                  bool,
                                  int ) { ++depth0; },
                     onlyTop );
    CHECK( depth0 == 4 );

    // 只回调文件，但返回值仍是访问到的条目数
    int fileCallbacks = 0;
    yy::fs::WalkOptions filesOnly;
    filesOnly.includeDirs = false;
    const int visited     = yy::fs::walkDir(
        root,
        [ &fileCallbacks ]( const std::string&,
                            const std::string&,
                            bool,
                            int ) { ++fileCallbacks; },
        filesOnly );
    CHECK( visited == 7 );
    CHECK( fileCallbacks == 5 );

    CHECK( yy::fs::walkDir( root + "/a.txt", []( const std::string&,
                                                 const std::string&,
                                                 bool,
                                                 int ) {} )
           == 0 );
}

TEST_CASE( "match pattern" )
{
    CHECK( yy::fs::matchPattern( "abc", "a*c" ) );
    CHECK( yy::fs::matchPattern( "abc", "a?c" ) );
    CHECK( yy::fs::matchPattern( "abc", "a[bd]c" ) );
    CHECK_FALSE( yy::fs::matchPattern( "abc", "a[!bd]c" ) );
    CHECK( yy::fs::matchPattern( "abc", "abc" ) );
    CHECK_FALSE( yy::fs::matchPattern( "abc", "*.txt" ) );
    CHECK( yy::fs::matchPattern( "", "" ) );
    CHECK( yy::fs::matchPattern( "anything", "*" ) );
}

TEST_CASE( "glob patterns" )
{
    yy::fs::TempDir dir( "", "yy_glob_" );
    REQUIRE( dir.ok() );
    const std::string root = dir.path();

    REQUIRE( yy::fs::makeDirs( root + "/sub/deep" ) );
    writeFile( root + "/a.txt", "a" );
    writeFile( root + "/b.log", "b" );
    writeFile( root + "/.hidden.txt", "h" );
    writeFile( root + "/sub/c.txt", "c" );
    writeFile( root + "/sub/deep/d.txt", "d" );

    const auto topTxt = yy::fs::glob( root + "/*.txt" );
    REQUIRE( topTxt.size() == 1 );
    CHECK( topTxt[ 0 ] == root + "/a.txt" );

    const auto allTxt = yy::fs::glob( root + "/**/*.txt" );
    REQUIRE( allTxt.size() == 3 );
    CHECK( hasPath( allTxt, root + "/a.txt" ) );
    CHECK( hasPath( allTxt, root + "/sub/c.txt" ) );
    CHECK( hasPath( allTxt, root + "/sub/deep/d.txt" ) );

    const auto subTxt = yy::fs::glob( root + "/sub/*.txt" );
    REQUIRE( subTxt.size() == 1 );
    CHECK( subTxt[ 0 ] == root + "/sub/c.txt" );

    const auto logs = yy::fs::glob( root + "/*.log" );
    REQUIRE( logs.size() == 1 );
    CHECK( logs[ 0 ] == root + "/b.log" );

    // 不含通配符：按字面路径处理
    const auto literal = yy::fs::glob( root + "/a.txt" );
    REQUIRE( literal.size() == 1 );
    CHECK( literal[ 0 ] == root + "/a.txt" );
    CHECK( yy::fs::glob( root + "/missing.txt" ).empty() );
}

TEST_CASE( "copy tree and permissions" )
{
    yy::fs::TempDir dir( "", "yy_copy_" );
    REQUIRE( dir.ok() );
    const std::string src = dir.path() + "/src";
    const std::string dst = dir.path() + "/dst";

    REQUIRE( yy::fs::makeDirs( src + "/sub" ) );
    writeFile( src + "/a.txt", "aaa" );
    writeFile( src + "/sub/b.txt", "bbb" );

    REQUIRE( yy::fs::copyTree( src, dst ) );
    CHECK( yy::fs::exists( dst + "/a.txt" ) );
    CHECK( yy::fs::exists( dst + "/sub/b.txt" ) );

    const yy::fs::StatInfo info = yy::fs::getInfo( dst + "/sub/b.txt" );
    REQUIRE( info.isFile );
    CHECK( info.size == 3 );

#ifndef _WIN32
    const std::string file = dst + "/a.txt";
    REQUIRE( yy::fs::chmod( file, 0400 ) );
    CHECK( yy::fs::access( file, yy::fs::AccessMode::Read ) );
    CHECK_FALSE( yy::fs::access( file, yy::fs::AccessMode::Write ) );

    REQUIRE( yy::fs::chmod( file, 0600 ) );
    CHECK( yy::fs::access( file, yy::fs::AccessMode::Write ) );

    CHECK_FALSE( yy::fs::access( dir.path() + "/missing",
                                 yy::fs::AccessMode::Read ) );
#endif
}
