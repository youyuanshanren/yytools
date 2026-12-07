/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   写线程：模拟传感器数据采集，每 50ms 写入一次
 * @file    demo_triple_buffer.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <thread>

#include "yy/library_guard.h"
#include "yy/triple_buffer.h"

struct SensorData
{
    int id            = 0;
    double value      = 0.0;
    int64_t timestamp = 0;
};

/************************************************************************
 * @brief   普通类型 TripleBuffer 测试
 * **********************************************************************
 * @remarks
 * 演示 TripleBuffer<SensorData> 的使用方式，write 拷贝数据，read 返回
 * const T*
 ************************************************************************/
void demoPlainType()
{
    std::cout << "=== TripleBuffer Demo (Plain Type) ===\n" << std::endl;

    yy::TripleBuffer<SensorData> buffer;
    std::atomic<bool> running { true };

    // 写线程：模拟传感器数据采集，每 50ms 写入一次
    auto pf = [ & ]()
    {
        int id = 0;
        while ( running.load( std::memory_order_acquire ) )
        {
            SensorData data;
            data.id    = ++id;
            data.value = id * 1.5 + 0.1;
            data.timestamp =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch() )
                    .count();

            buffer.write( data );
            std::cout << "[Writer] wrote id=" << data.id
                      << " value=" << data.value << std::endl;

            std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
        }
    };

    std::thread writer( pf );

    // 读线程：模拟渲染/处理线程，每 80ms 读取一次
    auto pf2 = [ & ]()
    {
        int readCount = 0;
        int lastId    = 0;
        while ( running.load( std::memory_order_acquire ) )
        {
            const SensorData* pdata = buffer.read();
            if ( pdata != nullptr )
            {
                ++readCount;
                // 检测是否有数据丢失（跳帧）
                int skipped = pdata->id - lastId - 1;
                if ( skipped > 0 )
                {
                    std::cout << "  [Reader] skipped " << skipped
                              << " frame(s)!" << std::endl;
                }
                lastId = pdata->id;

                std::cout << "  [Reader] read  id=" << pdata->id
                          << " value=" << pdata->value
                          << " timestamp=" << pdata->timestamp << std::endl;
            }

            std::this_thread::sleep_for( std::chrono::milliseconds( 80 ) );
        }

        std::cout << "\n[Reader] total reads: " << readCount << std::endl;
    };

    std::thread reader( pf2 );

    // 运行 2 秒后停止
    std::this_thread::sleep_for( std::chrono::seconds( 2 ) );
    running.store( false, std::memory_order_release );

    writer.join();
    reader.join();

    std::cout << "\n=== Plain type demo completed! ===\n" << std::endl;
}

/************************************************************************
 * @brief   智能指针类型 TripleBuffer 测试
 * **********************************************************************
 * @remarks
 * 演示 TripleBuffer<std::shared_ptr<SensorData>> 的使用方式，
 *          write 仅存储指针（零拷贝），read 返回 shared_ptr
 ************************************************************************/
void demoSmartPtrType()
{
    std::cout << "=== TripleBuffer Demo (shared_ptr Type) ===\n" << std::endl;

    yy::TripleBuffer<std::shared_ptr<SensorData>> buffer;
    std::atomic<bool> running { true };

    // 写线程：每 50ms 创建一个新的 shared_ptr 写入
    std::thread writer(
        [ & ]()
        {
            int id = 0;
            while ( running.load( std::memory_order_acquire ) )
            {
                auto data   = std::make_shared<SensorData>();
                data->id    = ++id;
                data->value = id * 2.0 + 0.5;
                data->timestamp =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch() )
                        .count();

                buffer.write( data );
                std::cout << "[Writer] wrote id=" << data->id
                          << " value=" << data->value
                          << " useCount=" << data.use_count() << std::endl;

                std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
            }
        } );

    // 读线程：每 80ms 读取一次
    std::thread reader(
        [ & ]()
        {
            int readCount = 0;
            int lastId    = 0;
            while ( running.load( std::memory_order_acquire ) )
            {
                auto pdata = buffer.read();
                if ( pdata != nullptr )
                {
                    ++readCount;
                    int skipped = pdata->id - lastId - 1;
                    if ( skipped > 0 )
                    {
                        std::cout << "  [Reader] skipped " << skipped
                                  << " frame(s)!" << std::endl;
                    }
                    lastId = pdata->id;

                    std::cout << "  [Reader] read  id=" << pdata->id
                              << " value=" << pdata->value
                              << " useCount=" << pdata.use_count() << std::endl;
                }

                std::this_thread::sleep_for( std::chrono::milliseconds( 80 ) );
            }

            std::cout << "\n[Reader] total reads: " << readCount << std::endl;
        } );

    std::this_thread::sleep_for( std::chrono::seconds( 2 ) );
    running.store( false, std::memory_order_release );

    writer.join();
    reader.join();

    std::cout << "\n=== Smart pointer demo completed! ===\n" << std::endl;
}

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    demoPlainType();
    demoSmartPtrType();

    std::cout << "=== All TripleBuffer demos completed! ===" << std::endl;
    return 0;
}
