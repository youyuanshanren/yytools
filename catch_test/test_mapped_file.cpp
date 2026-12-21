/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_mapped_file.cpp
 * @file    test_mapped_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/mapped_file.h：只读映射已有文件、读写映射创建并扩展文件、
 * 写入 + flush + 重读校验、open 失败路径（不存在 / 空文件 / 空 size）、
 * close 可重复调用、移动语义（移动后原对象失效）、重复 open 先关旧映射。
 * 用 yy::fs::TempDir 隔离临时目录。
 ************************************************************************/

#include <cstdint>
#include <cstring>
#include <string>

#include "yy/fs.h"
#include "yy/mapped_file.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "mapped file read only open" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string path = dir.path() + "/read_only.bin";

    // 先写一个已知内容的文件
    {
        FILE* f = fopen( path.c_str(), "wb" );
        REQUIRE( f != nullptr );
        const char data[] = { 1, 2, 3, 4, 5, 6, 7, 8 };
        REQUIRE( fwrite( data, 1, sizeof( data ), f ) == sizeof( data ) );
        fclose( f );
    }

    MappedFile file;
    CHECK( file.data() == nullptr );
    CHECK( file.size() == 0 );
    CHECK_FALSE( static_cast< bool >( file ) );

    REQUIRE( file.open( path ) );
    CHECK( static_cast< bool >( file ) );
    CHECK( file.data() != nullptr );
    CHECK( file.size() == 8 );

    const auto* bytes = static_cast< const uint8_t* >( file.data() );
    CHECK( bytes[ 0 ] == 1 );
    CHECK( bytes[ 7 ] == 8 );
}

TEST_CASE( "mapped file read write open creates and extends file" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string path = dir.path() + "/rw_created.bin";

    MappedFile file;
    // 文件不存在时写映射应创建并扩展到 size 长度
    REQUIRE( file.open( path, 64 ) );
    CHECK( static_cast< bool >( file ) );
    CHECK( file.data() != nullptr );
    CHECK( file.size() == 64 );

    // 映射内容应可写
    auto* bytes = static_cast< uint8_t* >( file.data() );
    for ( size_t i = 0; i < file.size(); ++i )
    {
        bytes[ i ] = static_cast< uint8_t >( i );
    }

    REQUIRE( file.flush() );
    file.close();
    CHECK_FALSE( static_cast< bool >( file ) );

    // 重读校验落盘内容
    MappedFile again;
    REQUIRE( again.open( path ) );
    CHECK( again.size() == 64 );
    const auto* readBack = static_cast< const uint8_t* >( again.data() );
    for ( size_t i = 0; i < again.size(); ++i )
    {
        if ( readBack[ i ] != static_cast< uint8_t >( i ) )
        {
            FAIL( "read back mismatch at offset " << i );
            break;
        }
    }
    CHECK( true );
}

TEST_CASE( "mapped file write flush and reread" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string path = dir.path() + "/flush.bin";
    const string payload( "hello mapped file" );

    {
        MappedFile file;
        REQUIRE( file.open( path, payload.size() ) );
        std::memcpy( file.data(), payload.data(), payload.size() );
        REQUIRE( file.flush() );
    }  // 析构自动 munmap + close

    FILE* f = fopen( path.c_str(), "rb" );
    REQUIRE( f != nullptr );
    char buf[ 64 ] = { 0 };
    const size_t n = fread( buf, 1, sizeof( buf ), f );
    fclose( f );

    CHECK( n == payload.size() );
    CHECK( std::string( buf, n ) == payload );
}

TEST_CASE( "mapped file open failure paths" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    MappedFile file;

    SECTION( "not exist" )
    {
        CHECK_FALSE( file.open( dir.path() + "/missing.bin" ) );
        CHECK_FALSE( static_cast< bool >( file ) );
        CHECK( file.data() == nullptr );
    }

    SECTION( "empty file" )
    {
        const string path = dir.path() + "/empty.bin";
        FILE*         f   = fopen( path.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fclose( f );
        CHECK_FALSE( file.open( path ) );
        CHECK_FALSE( static_cast< bool >( file ) );
    }

    SECTION( "empty path" )
    {
        CHECK_FALSE( file.open( string() ) );
    }

    SECTION( "zero size mapping" )
    {
        CHECK_FALSE( file.open( dir.path() + "/zero.bin", 0 ) );
        CHECK_FALSE( static_cast< bool >( file ) );
    }
}

TEST_CASE( "mapped file close is idempotent" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string path = dir.path() + "/close_twice.bin";
    {
        FILE* f = fopen( path.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fputs( "abc", f );
        fclose( f );
    }

    MappedFile file;
    REQUIRE( file.open( path ) );

    file.close();
    CHECK_FALSE( static_cast< bool >( file ) );
    CHECK( file.size() == 0 );

    // 重复 close 不应崩溃，也不应改变状态
    file.close();
    CHECK_FALSE( static_cast< bool >( file ) );

    // close 后仍可重新打开
    REQUIRE( file.open( path ) );
    CHECK( static_cast< bool >( file ) );
}

TEST_CASE( "mapped file move semantics invalidate source" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string path = dir.path() + "/move.bin";
    {
        FILE* f = fopen( path.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fputs( "abcdef", f );
        fclose( f );
    }

    MappedFile source;
    REQUIRE( source.open( path ) );
    void* const originalData = source.data();

    MappedFile target( std::move( source ) );
    CHECK( target.data() == originalData );
    CHECK( target.size() == 6 );
    CHECK( static_cast< bool >( target ) );

    // 移动后原对象失效
    CHECK( source.data() == nullptr );
    CHECK( source.size() == 0 );
    CHECK_FALSE( static_cast< bool >( source ) );

    // 移动赋值：target 旧映射被释放，接管新的映射
    const string path2 = dir.path() + "/move2.bin";
    {
        FILE* f = fopen( path2.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fputs( "xyz", f );
        fclose( f );
    }
    MappedFile other;
    REQUIRE( other.open( path2 ) );
    void* const otherData = other.data();

    target = std::move( other );
    CHECK( target.data() == otherData );
    CHECK( target.size() == 3 );
    CHECK( other.data() == nullptr );
    CHECK_FALSE( static_cast< bool >( other ) );
}

TEST_CASE( "mapped file reopen closes previous mapping" )
{
    yy::fs::TempDir dir( "/tmp", "yy_mapped_file_test_" );
    REQUIRE( dir.ok() );

    const string pathA = dir.path() + "/reopen_a.bin";
    const string pathB = dir.path() + "/reopen_b.bin";
    {
        FILE* f = fopen( pathA.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fputs( "AAAA", f );
        fclose( f );
        f = fopen( pathB.c_str(), "wb" );
        REQUIRE( f != nullptr );
        fputs( "BBBBBB", f );
        fclose( f );
    }

    MappedFile file;
    REQUIRE( file.open( pathA ) );
    CHECK( file.size() == 4 );

    // 重复 open 应先关闭旧映射再打开新映射
    REQUIRE( file.open( pathB ) );
    CHECK( static_cast< bool >( file ) );
    CHECK( file.size() == 6 );

    const auto* bytes = static_cast< const char* >( file.data() );
    CHECK( bytes[ 0 ] == 'B' );
}
