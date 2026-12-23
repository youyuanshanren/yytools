/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_file.cpp
 * @file    test_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>

#include "yy/YFile.h"
#include "yy/YFs.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

namespace {

/**
 * @brief 构造一个只含指定内容的临时文件路径
 */
struct TempFileFixture
{
    yy::YTempDir dir { "", "yytools_test_file_" };
    string       path;

    TempFileFixture() : path( yy::pathJoin( dir.path(), "sample.txt" ) ) {}

    bool ok() const { return dir.ok(); }
};

}  // namespace

TEST_CASE( "file write and read" )
{
    TempFileFixture fx;
    REQUIRE( fx.ok() );

    SECTION( "write then read all" )
    {
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
            CHECK( f.write( "hello world" ) );
            CHECK( f.flush() );
            f.close();
        }
        {
            File f;
            REQUIRE( f.open( fx.path ) );
            CHECK( f.readAll() == "hello world" );
            f.close();
        }
    }

    SECTION( "read line" )
    {
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
            CHECK( f.writeLine( "line1" ) );
            CHECK( f.writeLine( "line2" ) );
            CHECK( f.write( "line3-no-newline" ) );
            f.close();
        }
        {
            File f;
            REQUIRE( f.open( fx.path ) );
            CHECK( f.readLine() == "line1" );
            CHECK( f.readLine() == "line2" );
            CHECK( f.readLine() == "line3-no-newline" );
            // 到达文件尾后返回空串
            CHECK( f.readLine().empty() );
            f.close();
        }
    }

    SECTION( "append mode" )
    {
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
            CHECK( f.write( "A" ) );
            f.close();
        }
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Append ) );
            CHECK( f.write( "B" ) );
            f.close();
        }
        {
            File f;
            REQUIRE( f.open( fx.path ) );
            CHECK( f.readAll() == "AB" );
            f.close();
        }
    }

    SECTION( "seek and read from position" )
    {
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
            CHECK( f.write( "0123456789" ) );
            f.close();
        }
        {
            File f;
            REQUIRE( f.open( fx.path ) );
            CHECK( f.seek( 5 ) );
            CHECK( f.pos() == 5 );
            char buf[ 6 ] = { 0 };  // +1 留 NUL 终止符，string(buf) 才不越界
            CHECK( f.read( buf, 5 ) == 5 );
            CHECK( string( buf ) == "56789" );
            CHECK( f.atEnd() == true );
            f.close();
        }
    }

    SECTION( "size" )
    {
        {
            File f;
            REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
            CHECK( f.write( "12345" ) );
            CHECK( f.size() == 5 );
            f.close();
        }
    }
}

TEST_CASE( "file error paths" )
{
    SECTION( "opening a nonexistent file fails" )
    {
        File f;
        CHECK( f.open( "/definitely/not/exist/file.bin" ) == false );
        CHECK( f.isOpen() == false );
        CHECK( f.errorString().empty() == false );
    }

    SECTION( "read on unopened file fails" )
    {
        File f;
        char buf[ 4 ] = { 0 };
        CHECK( f.read( buf, 4 ) == 0 );
        CHECK( f.write( "x" ) == false );
        CHECK( f.readAll().empty() );
    }

    SECTION( "opening an empty path fails" )
    {
        File f;
        CHECK( f.open( "" ) == false );
    }
}

TEST_CASE( "file info" )
{
    TempFileFixture fx;
    REQUIRE( fx.ok() );

    {
        File f;
        REQUIRE( f.open( fx.path, FileMode::WriteOnly | FileMode::Truncate ) );
        CHECK( f.write( "12345" ) );
        f.close();
    }

    SECTION( "existence and type" )
    {
        YFileInfo info( fx.path );
        CHECK( info.exists() == true );
        CHECK( info.isFile() == true );
        CHECK( info.isDir() == false );
        CHECK( info.size() == 5 );
        CHECK( info.lastModified() > 0 );
    }

    SECTION( "name derivation" )
    {
        YFileInfo info( fx.path );
        CHECK( info.fileName() == "sample.txt" );
        CHECK( info.baseName() == "sample" );
        CHECK( info.completeBaseName() == "sample" );
        CHECK( info.suffix() == "txt" );
        CHECK( info.completeSuffix() == "txt" );
    }

    SECTION( "multi suffix derivation" )
    {
        YFileInfo info( "/tmp/archive.tar.gz" );
        CHECK( info.fileName() == "archive.tar.gz" );
        CHECK( info.baseName() == "archive" );
        CHECK( info.completeBaseName() == "archive.tar" );
        CHECK( info.suffix() == "gz" );
        CHECK( info.completeSuffix() == "tar.gz" );
    }

    SECTION( "hidden file has no suffix" )
    {
        YFileInfo info( "/tmp/.gitignore" );
        CHECK( info.fileName() == ".gitignore" );
        CHECK( info.baseName() == ".gitignore" );
        CHECK( info.suffix().empty() );
        CHECK( info.completeSuffix().empty() );
    }

    SECTION( "absolute path" )
    {
        YFileInfo info( fx.path );
        CHECK( info.absolutePath().empty() == false );
        CHECK( info.absoluteFilePath().empty() == false );
        CHECK( info.canonicalPath().empty() == false );
    }

    SECTION( "nonexistent path" )
    {
        YFileInfo info( "/definitely/not/exist" );
        CHECK( info.exists() == false );
        CHECK( info.isFile() == false );
        CHECK( info.size() == -1 );
        CHECK( info.lastModified() == -1 );
    }

    SECTION( "set file rebinds" )
    {
        YFileInfo info;
        CHECK( info.exists() == false );
        info.setFile( fx.path );
        CHECK( info.exists() == true );
        CHECK( info.filePath() == fx.path );
    }
}
