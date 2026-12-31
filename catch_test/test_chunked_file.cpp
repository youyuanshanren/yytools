/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   分块录制文件测试：自动分块、透明跨块读取、seek、追加、
 *          清空重写、空文件、块连续性校验、错误处理
 * @file    test_chunked_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.1.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "yy/YChunkedFile.h"
#include "yy/YFs.h"

#include "catch.hpp"

using namespace yy;

namespace {

std::vector<int64_t> chunkSizes( const std::string& chunkDir )
{
    std::vector<int64_t> sizes;
    YDir dir;
    if ( !dir.open( chunkDir ) )
    {
        return sizes;
    }
    for ( const auto& e : dir )
    {
        if ( e.isDir )
        {
            continue;
        }
        if ( e.name.rfind( "chunk_", 0 ) == 0
             && e.name.size() > 4
             && e.name.compare( e.name.size() - 4, 4, ".bin" ) == 0 )
        {
            sizes.push_back( fsize( pathJoin( chunkDir, e.name ) ) );
        }
    }
    return sizes;
}

std::string makeData( size_t size )
{
    std::string s;
    s.resize( size );
    for ( size_t i = 0; i < size; ++i )
    {
        s[ i ] = static_cast<char>( 'A' + ( i % 26 ) );
    }
    return s;
}

}  // namespace

TEST_CASE( "chunked file writes chunks and reads transparently" )
{
    YTempDir dir( "", "yytools_test_chunkfile_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "record.raw" );
    const std::string data = makeData( 100 );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 16 ) );
        CHECK( rec.isOpen() );
        CHECK( rec.size() == 0 );
        CHECK( rec.pos() == 0 );
        CHECK( rec.chunkCount() == 1 );
        CHECK( rec.maxChunkSize() == 16 );
        CHECK_FALSE( rec.seek( 0 ) );  // 写模式不支持 seek

        CHECK( rec.write( data ) );
        CHECK( rec.size() == 100 );
        CHECK( rec.pos() == 100 );
        CHECK( rec.flush() );
        CHECK( rec.chunkCount() == 7 );  // 100 / 16 ceil = 7
        rec.close();
        CHECK_FALSE( rec.isOpen() );
        CHECK( rec.size() == -1 );

        const auto sizes = chunkSizes( rec.chunkDir() );
        REQUIRE( sizes.size() == 7 );
        int64_t sum     = 0;
        int fullChunks  = 0;
        for ( int64_t sz : sizes )
        {
            CHECK( sz <= 16 );
            if ( sz == 16 )
            {
                ++fullChunks;
            }
            sum += sz;
        }
        CHECK( fullChunks == 6 );
        CHECK( sum == 100 );
    }

    CHECK( YChunkedFile::exists( path ) );

    {
        YChunkedFile play;
        REQUIRE( play.open( path ) );
        CHECK( play.size() == 100 );
        CHECK( play.pos() == 0 );
        CHECK( play.chunkCount() == 7 );
        CHECK_FALSE( play.atEnd() );
        CHECK( play.readAll() == data );
        CHECK( play.atEnd() );
        char tmp = 0;
        CHECK( play.read( &tmp, 1 ) == 0 );

        // 跨块随机读取
        REQUIRE( play.seek( 13 ) );
        CHECK( play.pos() == 13 );
        char buf[ 20 ];
        CHECK( play.read( buf, sizeof( buf ) ) == 20 );
        CHECK( std::string( buf, 20 ) == data.substr( 13, 20 ) );

        REQUIRE( play.seek( 99 ) );
        char last = 0;
        CHECK( play.read( &last, 1 ) == 1 );
        CHECK( last == data[ 99 ] );
        CHECK( play.atEnd() );

        REQUIRE( play.seek( 100 ) );
        CHECK( play.pos() == 100 );
        CHECK( play.read( &last, 1 ) == 0 );

        CHECK_FALSE( play.seek( -1 ) );
        CHECK_FALSE( play.seek( 101 ) );
        CHECK_FALSE( play.write( "x" ) );
    }
}

TEST_CASE( "chunked file small writes spanning chunks and empty recording" )
{
    YTempDir dir( "", "yytools_test_chunkfile2_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "small.raw" );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 7 ) );
        CHECK( rec.write( "abc" ) );
        CHECK( rec.write( std::string( "defgh" ) ) );
        CHECK( rec.write( "ijklmnopq" ) );
        CHECK( rec.write( "rstuvwxyz" ) );
        CHECK( rec.size() == 3 + 5 + 9 + 9 );
        CHECK( rec.chunkCount() == 4 );  // 26 / 7 ceil = 4
        rec.close();

        const auto sizes = chunkSizes( rec.chunkDir() );
        REQUIRE( sizes.size() == 4 );
        for ( int64_t sz : sizes )
        {
            CHECK( sz <= 7 );
        }
    }

    {
        YChunkedFile play;
        REQUIRE( play.open( path ) );
        const std::string expect = "abcdefghijklmnopqrstuvwxyz";
        CHECK( play.size() == static_cast<int64_t>( expect.size() ) );
        // 用小缓冲逐段读取，验证跨块拼接
        std::string got;
        char buf[ 3 ];
        for ( ;; )
        {
            const size_t n = play.read( buf, sizeof( buf ) );
            if ( n == 0 )
            {
                break;
            }
            got.append( buf, n );
        }
        CHECK( got == expect );
    }

    // 空文件
    const std::string emptyPath = pathJoin( dir.path(), "empty.raw" );
    {
        YChunkedFile rec;
        REQUIRE( rec.open( emptyPath, ChunkFileMode::Write, 8 ) );
        CHECK( rec.size() == 0 );
        CHECK( rec.chunkCount() == 1 );
        rec.close();
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( emptyPath ) );
        CHECK( play.size() == 0 );
        CHECK( play.chunkCount() == 1 );
        CHECK( play.atEnd() );
        char c = 0;
        CHECK( play.read( &c, 1 ) == 0 );
        CHECK( play.readAll().empty() );
        CHECK( play.seek( 0 ) );
        CHECK( play.seek( 1 ) == false );
    }
}

TEST_CASE( "chunked file append, truncate and error cases" )
{
    YTempDir dir( "", "yytools_test_chunkfile3_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "append.raw" );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 4 ) );
        CHECK( rec.write( "0123456789" ) );
        rec.close();
    }
    {
        YChunkedFile app;
        REQUIRE( app.open( path, ChunkFileMode::Append, 4 ) );
        CHECK( app.size() == 10 );
        CHECK( app.pos() == 10 );
        CHECK( app.write( "abcdef" ) );
        CHECK( app.size() == 16 );
        app.close();
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( path ) );
        CHECK( play.readAll() == "0123456789abcdef" );
        play.close();
    }

    // Write 模式清空重写
    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 4 ) );
        CHECK( rec.write( "new" ) );
        rec.close();
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( path ) );
        CHECK( play.size() == 3 );
        CHECK( play.readAll() == "new" );
    }

    // Append 不存在的路径等同新建
    const std::string newPath = pathJoin( dir.path(), "new_append.raw" );
    {
        YChunkedFile app;
        REQUIRE( app.open( newPath, ChunkFileMode::Append, 0 ) );
        CHECK( app.maxChunkSize() == YChunkedFile::kDefaultChunkSize );
        CHECK( app.write( "xyz" ) );
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( newPath ) );
        CHECK( play.readAll() == "xyz" );
    }

    // 不存在的路径读取失败且错误信息非空
    {
        YChunkedFile play;
        CHECK_FALSE( play.open( pathJoin( dir.path(), "missing.raw" ) ) );
        CHECK_FALSE( play.isOpen() );
        CHECK_FALSE( play.errorString().empty() );
    }

    // 删除中间块后读取失败（块序号不连续）
    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 4 ) );
        CHECK( rec.write( "0123456789" ) );
        rec.close();
        REQUIRE( removeFile( pathJoin( rec.chunkDir(), "chunk_00000001.bin" ) ) );
        YChunkedFile play;
        CHECK_FALSE( play.open( path ) );
        CHECK_FALSE( play.errorString().empty() );
    }

    // exists / remove
    CHECK( YChunkedFile::exists( path ) );
    CHECK( YChunkedFile::remove( path ) );
    CHECK_FALSE( YChunkedFile::exists( path ) );
    CHECK( YChunkedFile::remove( path ) );  // 不存在时返回 true
}

TEST_CASE( "indexed chunk strategy uses opaque names and index order" )
{
    YTempDir dir( "", "yytools_test_chunkfile5_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "indexed.raw" );
    const std::string data = makeData( 100 );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path,
                           ChunkFileMode::Write,
                           16,
                           ChunkNameStrategy::Indexed ) );
        CHECK( rec.strategy() == ChunkNameStrategy::Indexed );
        CHECK( rec.size() == 0 );
        CHECK( rec.chunkCount() == 0 );
        CHECK( rec.write( data.substr( 0, 37 ) ) );
        CHECK( rec.write( data.substr( 37 ) ) );
        CHECK( rec.chunkCount() == 7 );
        CHECK( rec.flush() );
        CHECK( rec.chunkCount() == 7 );
        rec.close();

        YDir ydir;
        REQUIRE( ydir.open( rec.chunkDir() ) );
        int numericChunks = 0;
        bool hasIndex     = false;
        for ( const auto& e : ydir )
        {
            if ( e.isDir )
            {
                continue;
            }
            if ( e.name == "index.yyi" )
            {
                hasIndex = true;
                continue;
            }
            bool allDigits = !e.name.empty();
            for ( char c : e.name )
            {
                if ( c < '0' || c > '9' )
                {
                    allDigits = false;
                    break;
                }
            }
            if ( allDigits )
            {
                ++numericChunks;
            }
        }
        CHECK( hasIndex );
        CHECK( numericChunks == 7 );
        CHECK( fsize( pathJoin( rec.chunkDir(), "index.yyi" ) )
               == static_cast<int64_t>( 16 + 7 * 24 ) );
    }

    CHECK( YChunkedFile::exists( path ) );

    {
        YChunkedFile play;
        REQUIRE( play.open( path,
                            ChunkFileMode::ReadOnly,
                            YChunkedFile::kDefaultChunkSize,
                            ChunkNameStrategy::Indexed ) );
        CHECK( play.size() == 100 );
        CHECK( play.chunkCount() == 7 );

        // 小缓冲跨块流式读取
        std::string got;
        char buf[ 7 ];
        for ( ;; )
        {
            const size_t n = play.read( buf, sizeof( buf ) );
            if ( n == 0 )
            {
                break;
            }
            got.append( buf, n );
        }
        CHECK( got == data );

        // 跨块随机 seek 读取
        REQUIRE( play.seek( 13 ) );
        char mid[ 20 ];
        CHECK( play.read( mid, sizeof( mid ) ) == 20 );
        CHECK( std::string( mid, 20 ) == data.substr( 13, 20 ) );

        // readAt 不改变当前位置
        REQUIRE( play.seek( 17 ) );
        char part[ 30 ];
        CHECK( play.readAt( 53, part, sizeof( part ) ) == 30 );
        CHECK( std::string( part, 30 ) == data.substr( 53, 30 ) );
        CHECK( play.pos() == 17 );
        char after[ 10 ];
        CHECK( play.read( after, sizeof( after ) ) == 10 );
        CHECK( std::string( after, 10 ) == data.substr( 17, 10 ) );
    }

    // Indexed 追加：新建块并追加索引记录
    {
        YChunkedFile app;
        REQUIRE( app.open( path,
                           ChunkFileMode::Append,
                           16,
                           ChunkNameStrategy::Indexed ) );
        CHECK( app.size() == 100 );
        CHECK( app.chunkCount() == 7 );
        CHECK( app.write( "EXTRA" ) );
        CHECK( app.flush() );
        CHECK( app.chunkCount() == 8 );
        app.close();
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( path,
                            ChunkFileMode::ReadOnly,
                            YChunkedFile::kDefaultChunkSize,
                            ChunkNameStrategy::Indexed ) );
        CHECK( play.size() == 105 );
        CHECK( play.chunkCount() == 8 );
        CHECK( play.readAll() == data + "EXTRA" );
    }

    // 空录制
    const std::string emptyPath = pathJoin( dir.path(), "indexed_empty.raw" );
    {
        YChunkedFile rec;
        REQUIRE( rec.open( emptyPath,
                           ChunkFileMode::Write,
                           8,
                           ChunkNameStrategy::Indexed ) );
        rec.close();
    }
    {
        YChunkedFile play;
        REQUIRE( play.open( emptyPath,
                            ChunkFileMode::ReadOnly,
                            0,
                            ChunkNameStrategy::Indexed ) );
        CHECK( play.size() == 0 );
        CHECK( play.chunkCount() == 0 );
        CHECK( play.atEnd() );
        CHECK( play.seek( 0 ) );
        CHECK_FALSE( play.seek( 1 ) );
        char c = 0;
        CHECK( play.read( &c, 1 ) == 0 );
    }

    // 索引损坏读取失败
    const std::string badPath = pathJoin( dir.path(), "indexed_bad.raw" );
    {
        YChunkedFile rec;
        REQUIRE( rec.open( badPath,
                           ChunkFileMode::Write,
                           8,
                           ChunkNameStrategy::Indexed ) );
        CHECK( rec.write( "abc" ) );
        rec.close();
        FILE* f = std::fopen(
            pathJoin( rec.chunkDir(), "index.yyi" ).c_str(), "r+b" );
        REQUIRE( f != nullptr );
        const char bad = 'X';
        std::fwrite( &bad, 1, 1, f );
        std::fclose( f );
    }
    {
        YChunkedFile play;
        CHECK_FALSE( play.open( badPath,
                                ChunkFileMode::ReadOnly,
                                0,
                                ChunkNameStrategy::Indexed ) );
        CHECK_FALSE( play.errorString().empty() );
    }
}

TEST_CASE( "chunked file streaming read avoids readAll for large data" )
{
    YTempDir dir( "", "yytools_test_chunkfile6_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "large.raw" );
    const std::string data = makeData( 1024 * 1024 );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 4096 ) );
        // 分段写入，模拟录制数据流
        size_t off = 0;
        while ( off < data.size() )
        {
            const size_t n = std::min<size_t>( 7777, data.size() - off );
            REQUIRE( rec.write( data.data() + off, n ) );
            off += n;
        }
        CHECK( rec.chunkCount() == 256 );
        rec.close();
    }

    {
        YChunkedFile play;
        REQUIRE( play.open( path ) );
        CHECK( play.size() == static_cast<int64_t>( data.size() ) );
        // 固定小块流式读取校验，不调用 readAll
        std::string got;
        got.reserve( data.size() );
        char buf[ 1000 ];
        for ( ;; )
        {
            const size_t n = play.read( buf, sizeof( buf ) );
            if ( n == 0 )
            {
                break;
            }
            got.append( buf, n );
        }
        CHECK( got == data );

        // 任意偏移读取
        char part[ 512 ];
        CHECK( play.readAt( 500000, part, sizeof( part ) ) == 512 );
        CHECK( std::string( part, 512 ) == data.substr( 500000, 512 ) );
    }
}

TEST_CASE( "chunked file move semantics" )
{
    YTempDir dir( "", "yytools_test_chunkfile4_" );
    REQUIRE( dir.ok() );
    const std::string path = pathJoin( dir.path(), "move.raw" );

    {
        YChunkedFile rec;
        REQUIRE( rec.open( path, ChunkFileMode::Write, 5 ) );
        CHECK( rec.write( "hello world" ) );
        rec.close();
    }

    YChunkedFile play;
    REQUIRE( play.open( path ) );
    YChunkedFile moved( std::move( play ) );
    CHECK( moved.isOpen() );
    CHECK( moved.size() == 11 );
    CHECK( moved.readAll() == "hello world" );

    YChunkedFile assigned;
    assigned = std::move( moved );
    CHECK( assigned.isOpen() );
    CHECK( assigned.fileName() == path );
    CHECK( assigned.chunkDir() == path + ".chunks" );
}
