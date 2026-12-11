/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_csv.cpp
 * @file    test_csv.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：单行解析（引号/转义/空字段/CRLF/未闭合）、整文件往返、
 *       表头、空白行跳过、字段内换行。
 ************************************************************************/

#include <string>
#include <vector>

#include "yy/csv.h"
#include "yy/fs.h"

#include "catch.hpp"

TEST_CASE( "csv parse line" )
{
    yy::CsvRow row;

    REQUIRE( yy::csvParseLine( "a,b,c", row ) );
    REQUIRE( row.size() == 3 );
    CHECK( row[ 0 ] == "a" );
    CHECK( row[ 1 ] == "b" );
    CHECK( row[ 2 ] == "c" );

    // 引号字段内的逗号
    REQUIRE( yy::csvParseLine( "\"a,b\",c", row ) );
    REQUIRE( row.size() == 2 );
    CHECK( row[ 0 ] == "a,b" );
    CHECK( row[ 1 ] == "c" );

    // "" 转义为一个双引号
    REQUIRE( yy::csvParseLine( "\"a\"\"b\",c", row ) );
    REQUIRE( row.size() == 2 );
    CHECK( row[ 0 ] == "a\"b" );
    CHECK( row[ 1 ] == "c" );

    // 行尾多余逗号产生空字段
    REQUIRE( yy::csvParseLine( "a,,b,", row ) );
    REQUIRE( row.size() == 4 );
    CHECK( row[ 0 ] == "a" );
    CHECK( row[ 1 ].empty() );
    CHECK( row[ 2 ] == "b" );
    CHECK( row[ 3 ].empty() );

    // CRLF 结束符被容忍
    REQUIRE( yy::csvParseLine( "x,y\r\n", row ) );
    REQUIRE( row.size() == 2 );
    CHECK( row[ 0 ] == "x" );
    CHECK( row[ 1 ] == "y" );

    // 未闭合引号：单行解析返回 false
    CHECK_FALSE( yy::csvParseLine( "\"abc", row ) );

    // 未加引号保护的行内换行不是合法单行
    CHECK_FALSE( yy::csvParseLine( "a\nb", row ) );
}

TEST_CASE( "csv file roundtrip" )
{
    yy::fs::TempDir dir( "", "yy_csv_" );
    REQUIRE( dir.ok() );
    const std::string path = dir.path() + "/data.csv";

    std::vector<yy::CsvRow> rows = {
        { "name", "note" },
        { "alice", "a,b" },
        { "bob", "say \"hi\"" },
        { "carol", "line1\nline2" },
    };
    const std::vector<std::string> header = { "col1", "col2" };

    REQUIRE( yy::csvWrite( path, rows, header ) );

    std::vector<yy::CsvRow> read;
    REQUIRE( yy::csvRead( path, read, true ) );

    // 表头 + 4 行数据
    REQUIRE( read.size() == 5 );
    CHECK( read[ 0 ] == header );
    CHECK( read[ 1 ] == rows[ 0 ] );
    CHECK( read[ 2 ] == rows[ 1 ] );
    CHECK( read[ 3 ] == rows[ 2 ] );
    CHECK( read[ 4 ] == rows[ 3 ] );
}

TEST_CASE( "csv blank lines and missing file" )
{
    yy::fs::TempDir dir( "", "yy_csv_blank_" );
    REQUIRE( dir.ok() );
    const std::string path = dir.path() + "/blank.csv";

    yy::fs::file f;
    REQUIRE( f.open( path, 'w' ) );
    const std::string text = "a,b\n\n\nc,d\n";
    REQUIRE( f.write( text.data(), text.size() ) == text.size() );
    f.close();

    std::vector<yy::CsvRow> rows;
    REQUIRE( yy::csvRead( path, rows ) );
    REQUIRE( rows.size() == 2 );
    CHECK( rows[ 0 ] == yy::CsvRow( { "a", "b" } ) );
    CHECK( rows[ 1 ] == yy::CsvRow( { "c", "d" } ) );

    CHECK_FALSE( yy::csvRead( dir.path() + "/not-exist.csv", rows ) );
    CHECK( rows.empty() );
}
