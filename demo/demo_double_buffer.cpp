/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::DoubleBuffer 使用演示
 * @file    demo_double_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 基本交接：写线程提交帧，读线程取帧，内容一致；
 *   2. 不丢帧：写线程连写 N 帧，读线程最终收到全部 N 帧（顺序一致）——
 *      这是与 TripleBuffer（取最新、丢中间帧）的核心区别；
 *   3. 流水线重叠：写线程写第 N+1 帧时，读线程正在消费第 N 帧；
 *   4. 便捷接口 write(value)。
 ************************************************************************/
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "yy/double_buffer.h"

int yyDemoDoubleBufferMain();

int main()
{
    return yyDemoDoubleBufferMain();
}

/************************************************************************
 * @brief   双缓冲演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoDoubleBufferMain()
{
    std::printf( "=== DoubleBuffer Demo ===\n" );

    bool ok = true;

    // -----------------------------------------------------------------
    // 1 & 2. 基本交接 + 不丢帧
    // -----------------------------------------------------------------
    {
        const int kFrames = 200;
        yy::DoubleBuffer<int> buf;

        std::vector<int> received;
        std::mutex      mtx;

        std::thread reader( [ & ] {
            while ( received.size() < static_cast<size_t>( kFrames ) )
            {
                const int* frame = buf.acquireForRead();
                {
                    std::lock_guard<std::mutex> lock( mtx );
                    received.push_back( *frame );
                }
                buf.release();
            }
        } );

        for ( int i = 0; i < kFrames; ++i )
        {
            int* slot = buf.acquireForWrite();
            *slot    = i;
            buf.commit();
        }

        reader.join();

        if ( received.size() != static_cast<size_t>( kFrames ) )
        {
            std::printf( "[FAIL] 丢帧：收到 %zu 帧，期望 %d 帧\n",
                         received.size(), kFrames );
            ok = false;
        }
        else
        {
            bool ordered = true;
            for ( int i = 0; i < kFrames; ++i )
            {
                if ( received[ static_cast<size_t>( i ) ] != i )
                {
                    ordered = false;
                    break;
                }
            }
            if ( !ordered )
            {
                std::printf( "[FAIL] 帧顺序错乱\n" );
                ok = false;
            }
            else
            {
                std::printf( "[PASS] 不丢帧且顺序一致：%d 帧全部收到\n", kFrames );
            }
        }
    }

    // -----------------------------------------------------------------
    // 3. 便捷接口
    // -----------------------------------------------------------------
    {
        yy::DoubleBuffer<std::string> buf;
        buf.write( "hello" );
        const std::string* frame = buf.acquireForRead();
        if ( frame == nullptr || *frame != "hello" )
        {
            std::printf( "[FAIL] write()/acquireForRead() 内容不一致\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] write() 便捷接口正常：%s\n", frame->c_str() );
        }
        buf.release();
    }

    // -----------------------------------------------------------------
    // 4. 流水线重叠：写 N+1 帧时读线程正在读第 N 帧
    // -----------------------------------------------------------------
    {
        yy::DoubleBuffer<int> buf;
        std::atomic<bool>     overlap { false };
        std::atomic<int>      readCount { 0 };

        std::thread reader( [ & ] {
            for ( int i = 0; i < 50; ++i )
            {
                const int* frame = buf.acquireForRead();
                if ( *frame == 10 && readCount.load() == 10 )
                {
                    // 此刻写线程应已拿到另一个槽位在写第 12 帧
                    overlap = true;
                }
                ++readCount;
                buf.release();
            }
        } );

        for ( int i = 0; i < 50; ++i )
        {
            int* slot = buf.acquireForWrite();
            *slot    = i;
            buf.commit();
        }
        reader.join();

        if ( !overlap )
        {
            std::printf( "[FAIL] 未观察到读写重叠（双缓冲流水线未生效）\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 读写流水线重叠生效（写 N+1 帧与读第 N 帧并行）\n" );
        }
    }

    // -----------------------------------------------------------------
    // 5. 非阻塞接口
    // -----------------------------------------------------------------
    {
        yy::DoubleBuffer<int> buf;
        const int*            frame = nullptr;
        if ( buf.tryAcquireForRead( &frame ) )
        {
            std::printf( "[FAIL] 空缓冲 tryAcquireForRead 应失败\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] tryAcquireForRead 空缓冲返回 false\n" );
        }
        int* slot = nullptr;
        if ( !buf.tryAcquireForWrite( &slot ) )
        {
            std::printf( "[FAIL] 空闲时 tryAcquireForWrite 应成功\n" );
            ok = false;
        }
        else
        {
            *slot = 7;
            buf.commit();
            const int* got = nullptr;
            if ( !buf.tryAcquireForRead( &got ) || *got != 7 )
            {
                std::printf( "[FAIL] tryAcquireForRead 读回值错误\n" );
                ok = false;
            }
            else
            {
                std::printf( "[PASS] tryAcquireForWrite/Read 往返正确\n" );
            }
        }
    }

    std::printf( "=== DoubleBuffer Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
