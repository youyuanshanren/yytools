/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   CSV 读写/解析单测
 * @file    test_csv.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>
#include <vector>

#include "yy/YCsv.h"
#include "yy/YFs.h"

#include "catch.hpp"

using namespace yy;

namespace {

// 创建临时 CSV 文件
std::string makeTempPath()
{
    return "/tmp/test_csv_" + std::to_string( reinterpret_cast<uintptr_t>( &makeTempPath ) ) + ".csv";
}

}  // namespace

TEST_CASE( "csv parse line simple" )
{
    CsvRow row;
    bool ok = YCsv::csvParseLine( "a,b,c", row );
    CHECK( ok );
    CHECK( row.size() == 3 );
    CHECK( row[ 0 ] == "a" );
    CHECK( row[ 1 ] == "b" );
    CHECK( row[ 2 ] == "c" );
}

TEST_CASE( "csv parse line quoted" )
{
    CsvRow row;
    bool ok = YCsv::csvParseLine( "\"hello,world\",\"with \"\"quote\"\"\"", row );
    CHECK( ok );
    CHECK( row.size() == 2 );
    CHECK( row[ 0 ] == "hello,world" );
    CHECK( row[ 1 ] == "with \"quote\"" );
}

TEST_CASE( "csv parse line empty fields" )
{
    CsvRow row;
    bool ok = YCsv::csvParseLine( "a,,b,", row );
    CHECK( ok );
    CHECK( row.size() == 4 );
    CHECK( row[ 0 ] == "a" );
    CHECK( row[ 1 ] == "" );
    CHECK( row[ 2 ] == "b" );
    CHECK( row[ 3 ] == "" );
}

TEST_CASE( "csv write and read round-trip" )
{
    std::string path = makeTempPath();

    std::vector<CsvRow> rows;
    rows.push_back( { "name", "age", "city" } );
    rows.push_back( { "Alice", "30", "Beijing" } );
    rows.push_back( { "Bob", "25", "Shanghai" } );

    bool ok = YCsv::csvWrite( path, rows );
    CHECK( ok );

    std::vector<CsvRow> readBack;
    bool ok2 = YCsv::csvRead( path, readBack, true );
    CHECK( ok2 );
    CHECK( readBack.size() == 3 );  // 1 header + 2 data rows
    CHECK( readBack[ 0 ][ 0 ] == "name" );  // header row
    CHECK( readBack[ 1 ][ 0 ] == "Alice" );  // first data row
    CHECK( readBack[ 2 ][ 1 ] == "25" );  // second data row
}

TEST_CASE( "csv read nonexistent file fails" )
{
    std::vector<CsvRow> rows;
    bool ok = YCsv::csvRead( "/nonexistent/path/file.csv", rows );
    CHECK_FALSE( ok );
}
