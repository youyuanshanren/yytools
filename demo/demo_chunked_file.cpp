/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   分块录制文件 YChunkedFile 使用演示
 * @file    demo_chunked_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.1.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * 演示内容：
 * - 顺序编号策略录制：自动按 maxChunkSize 分块，对外用 write/size 操作
 * - 回放：像操作单个文件一样流式 read，无需关心跨块边界
 * - 随机回放：seek + read、readAt 读取指定片段
 * - 索引策略录制：块文件名为十进制不透明字符串，index.yyi 管理顺序
 * - Append 追加录制、exists/remove 清理
 ************************************************************************/
#include "yy/YChunkedFile.h"
#include "yy/YFs.h"

#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace yy;

int main()
{
    std::cout << "=== demo_chunked_file ===" << std::endl;

    YTempDir dir( "", "yytools_demo_chunked_" );
    if ( !dir.ok() )
    {
        std::cerr << "create temp dir failed" << std::endl;
        return 1;
    }

    // ------------------------------------------------------------------
    // 1) 顺序编号策略录制：每次写入一帧，类内部自动分块
    // ------------------------------------------------------------------
    const std::string seqPath = pathJoin( dir.path(), "record.raw" );
    const uint64_t chunkSize  = 1024;
    {
        YChunkedFile rec;
        if ( !rec.open( seqPath, ChunkFileMode::Write, chunkSize ) )
        {
            std::cerr << "open for write failed: " << rec.errorString()
                      << std::endl;
            return 1;
        }

        std::vector<std::string> frames;
        for ( int i = 0; i < 20; ++i )
        {
            std::string frame( 200, static_cast<char>( 'A' + ( i % 26 ) ) );
            const std::string tag =
                "frame-" + std::to_string( i ) + ":";
            frame.replace( 0, tag.size(), tag );
            frames.push_back( frame );
            rec.write( frame );  // 单次写入跨块由类内部处理
        }
        rec.flush();
        std::cout << "[write] logical size=" << rec.size()
                  << ", chunks=" << rec.chunkCount()
                  << ", chunkDir=" << rec.chunkDir() << std::endl;
        rec.close();
    }

    // ------------------------------------------------------------------
    // 2) 回放：对外就是一个连续文件，流式读取自动跨块
    // ------------------------------------------------------------------
    {
        YChunkedFile play;
        if ( !play.open( seqPath, ChunkFileMode::ReadOnly ) )
        {
            std::cerr << "open for read failed: " << play.errorString()
                      << std::endl;
            return 1;
        }
        std::cout << "[play] size=" << play.size()
                  << ", chunks=" << play.chunkCount() << std::endl;

        // 模拟播放器用固定大小缓冲区读取，不关心底层分块
        std::string all;
        char buf[ 256 ];
        for ( ;; )
        {
            const size_t n = play.read( buf, sizeof( buf ) );
            if ( n == 0 )
            {
                break;
            }
            all.append( buf, n );
        }
        std::cout << "[play] stream read bytes=" << all.size()
                  << ", atEnd=" << play.atEnd() << std::endl;

        // 随机定位回放：seek 到中间位置读取一段
        play.seek( 1500 );
        char seg[ 120 ];
        const size_t segRead = play.read( seg, sizeof( seg ) );
        std::cout << "[play] seek(1500) read=" << segRead
                  << " content=" << std::string( seg, segRead ).substr( 0, 40 )
                  << "..." << std::endl;

        // readAt：按偏移读取片段，不改变当前播放位置
        const int64_t before = play.pos();
        char at[ 80 ];
        const size_t atRead = play.readAt( 3333, at, sizeof( at ) );
        std::cout << "[play] readAt(3333) read=" << atRead
                  << ", pos before=" << before << ", pos after=" << play.pos()
                  << std::endl;
        play.close();
    }

    // ------------------------------------------------------------------
    // 3) 索引策略录制：十进制不透明块名 + index.yyi 管理顺序
    // ------------------------------------------------------------------
    const std::string idxPath = pathJoin( dir.path(), "record_indexed.raw" );
    {
        YChunkedFile rec;
        if ( !rec.open( idxPath,
                        ChunkFileMode::Write,
                        512,
                        ChunkNameStrategy::Indexed ) )
        {
            std::cerr << "open indexed write failed: " << rec.errorString()
                      << std::endl;
            return 1;
        }
        rec.write( std::string( 1500, 'X' ) );
        rec.write( std::string( 100, 'Y' ) );
        rec.flush();
        std::cout << "[indexed] size=" << rec.size()
                  << ", chunks=" << rec.chunkCount()
                  << ", strategy=Indexed" << std::endl;
        rec.close();
    }
    {
        YChunkedFile app;
        if ( !app.open( idxPath,
                        ChunkFileMode::Append,
                        512,
                        ChunkNameStrategy::Indexed ) )
        {
            std::cerr << "open indexed append failed: " << app.errorString()
                      << std::endl;
            return 1;
        }
        app.write( std::string( 300, 'Z' ) );
        app.flush();
        std::cout << "[indexed append] size=" << app.size()
                  << ", chunks=" << app.chunkCount() << std::endl;
        app.close();
    }
    {
        YChunkedFile play;
        if ( !play.open( idxPath,
                         ChunkFileMode::ReadOnly,
                         0,
                         ChunkNameStrategy::Indexed ) )
        {
            std::cerr << "open indexed read failed: " << play.errorString()
                      << std::endl;
            return 1;
        }
        std::cout << "[indexed play] size=" << play.size()
                  << ", chunks=" << play.chunkCount() << ", exists="
                  << YChunkedFile::exists( idxPath ) << std::endl;
        play.seek( 1490 );
        char tail[ 20 ];
        const size_t n = play.read( tail, sizeof( tail ) );
        std::cout << "[indexed play] seek(1490) read=" << n
                  << " bytes (cross chunk boundary)" << std::endl;
        play.close();
    }

    // ------------------------------------------------------------------
    // 4) 清理分块目录
    // ------------------------------------------------------------------
    std::cout << "[cleanup] remove seq=" << YChunkedFile::remove( seqPath )
              << ", exists=" << YChunkedFile::exists( seqPath )
              << std::endl;
    YChunkedFile::remove( idxPath );

    std::cout << "=== demo_chunked_file done ===" << std::endl;
    return 0;
}
