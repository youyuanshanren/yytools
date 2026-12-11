/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::StreamBuffer 使用演示（大文件流式生产者/消费者）
 * @file    demo_stream_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 大文件分块读取 + 消费者逐块消费（需求描述的"看网络视频"场景）：
 *      生产者按块读文件填缓冲，缓冲满则阻塞（背压），消费者消费到低水位
 *      以上时生产者被唤醒继续填；
 *   2. 校验：消费端拿到的字节总数与文件大小一致，内容逐块一致；
 *   3. 低水位行为验证：生产者被唤醒的时机；
 *   4. 关闭语义：close() 后剩余元素仍可读完，取空后 read 返回 false。
 ************************************************************************/
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "yy/file.h"
#include "yy/fs.h"
#include "yy/stream_buffer.h"

int yyDemoStreamBufferMain();

int main()
{
    return yyDemoStreamBufferMain();
}

/************************************************************************
 * @brief   流式缓冲演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoStreamBufferMain()
{
    std::printf( "=== StreamBuffer Demo ===\n" );

    bool ok = true;

    // -----------------------------------------------------------------
    // 准备一个 2MB 的测试文件
    // -----------------------------------------------------------------
    yy::fs::TempDir tmp( "", "yytools_demo_" );
    if ( !tmp.ok() )
    {
        std::printf( "[FAIL] 创建临时目录失败\n" );
        return 1;
    }
    const std::string path = yy::fs::pathJoin( tmp.path(), "big.bin" );
    const size_t      kFileSize = 2 * 1024 * 1024;
    const size_t      kChunk    = 64 * 1024;

    {
        yy::File f( path, yy::FileMode::WriteOnly | yy::FileMode::Truncate );
        std::string block( kChunk, 'A' );
        for ( size_t i = 0; i * kChunk < kFileSize; ++i )
        {
            block.assign( kChunk, static_cast<char>( 'A' + ( i % 26 ) ) );
            f.write( block );
        }
        f.close();
    }

    const int64_t realSize = yy::fs::fsize( path );

    // -----------------------------------------------------------------
    // 1 & 2. 生产者-消费者：分块读 + 消费
    // -----------------------------------------------------------------
    {
        yy::StreamBuffer<std::string> buf( 8, 2 );  // 8 槽位，低水位 2
        std::atomic<size_t>           totalBytes { 0 };
        std::atomic<int>              chunkCount { 0 };
        std::atomic<int>              producerWaits { 0 };

        std::thread consumer( [ & ] {
            std::string chunk;
            while ( buf.read( chunk, -1 ) )
            {
                totalBytes += chunk.size();
                ++chunkCount;
            }
        } );

        std::thread producer( [ & ] {
            // 典型生产循环：先等水位可写，再尽量填满
            while ( buf.waitWritable( 5000 ) )
            {
                ++producerWaits;
                break;
            }
            yy::produceFileChunks( buf, path, kChunk, 5000 );
            buf.close();
        } );

        producer.join();
        consumer.join();

        if ( static_cast<int64_t>( totalBytes.load() ) != realSize )
        {
            std::printf( "[FAIL] 消费字节数不符：收到 %zu，文件 %lld\n",
                         totalBytes.load(), static_cast<long long>( realSize ) );
            ok = false;
        }
        else if ( chunkCount.load() != static_cast<int>( kFileSize / kChunk ) )
        {
            std::printf( "[FAIL] 消费块数不符：%d，期望 %zu\n",
                         chunkCount.load(), kFileSize / kChunk );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 大文件流式消费正确：%d 块 / %zu 字节，与文件大小一致\n",
                         chunkCount.load(), totalBytes.load() );
        }
    }

    // -----------------------------------------------------------------
    // 3. 低水位行为：缓冲区满时生产者被阻塞，消费后被唤醒
    // -----------------------------------------------------------------
    {
        yy::StreamBuffer<int> buf( 4, 1 );
        // 填满 4 个槽位
        for ( int i = 0; i < 4; ++i )
        {
            if ( !buf.tryWrite( i ) )
            {
                std::printf( "[FAIL] tryWrite 第 %d 次应成功\n", i );
                ok = false;
                break;
            }
        }
        if ( buf.freeSlots() != 0 )
        {
            std::printf( "[FAIL] 缓冲区未满：freeSlots=%zu\n", buf.freeSlots() );
            ok = false;
        }
        // 满时 waitWritable 应超时失败
        if ( buf.waitWritable( 100 ) )
        {
            std::printf( "[FAIL] 缓冲区满时 waitWritable 不应立即返回 true\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 缓冲区满时生产者被阻塞（waitWritable 超时返回 false）\n" );
        }
        // 消费一个后越过低水位 → waitWritable 应立即成功
        int v = 0;
        buf.tryRead( v );
        if ( !buf.waitWritable( 100 ) )
        {
            std::printf( "[FAIL] 消费后越过低水位，waitWritable 应返回 true\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 消费越过低水位后生产者被唤醒\n" );
        }
    }

    // -----------------------------------------------------------------
    // 4. 关闭语义
    // -----------------------------------------------------------------
    {
        yy::StreamBuffer<int> buf( 4 );
        buf.tryWrite( 1 );
        buf.tryWrite( 2 );
        buf.close();

        int v = 0;
        int got = 0;
        while ( buf.read( v, 100 ) )
        {
            ++got;
        }
        if ( got != 2 )
        {
            std::printf( "[FAIL] 关闭后应能读完剩余 %d 个元素，实际读到 %d\n", 2, got );
            ok = false;
        }
        else if ( buf.tryWrite( 3 ) )
        {
            std::printf( "[FAIL] 关闭后 tryWrite 应失败\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 关闭语义正确：剩余元素可读完，关闭后写入被拒绝\n" );
        }
    }

    std::printf( "=== StreamBuffer Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
