/************************************************************************
 * @copyright Copyright (c) 2023 Chengdu BTS
 *            All rights reserved.
 * **********************************************************************
 * @brief   匿名管道
 * @file fifo.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-05-04 15:40
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "yy/global_macro.h"

namespace yy {

class CFifoWrite
{
    DELETE_COPY_MOVE( CFifoWrite )

public:
    CFifoWrite() = default;

    ~CFifoWrite();

    /************************************************************************
     * @brief   初始化一个写入管道
     * @param   name 管道名称
     * @return  true 初始化成功
     * @return  false 初始化失败
     * @date    2023-05-04 15:42
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool init( const char* name );

    /************************************************************************
     * @brief   发送数据到管道中
     * @param   buff 要发送的数据
     * @param   len  要发送的数据长度
     * @return  true 发送成功
     * @return  false 发送失败
     * @date    2023-05-04 15:43
     * **********************************************************************
     * @remarks 该函数为同步模式
     ************************************************************************/
    [[nodiscard]] bool send( const void* buff, uint32_t len ) const;

    [[nodiscard]] bool send( const std::string& buff ) const;

private:
    int _fd = 0;
};

using pfReadCallback   = std::function<void( const void*, uint32_t )>;
const uint32_t MAX_LEN = 1024;

class CFifoRead
{
    DELETE_COPY_MOVE( CFifoRead )
    DATA_STRUCT_UNIQUE( CFifoRead )

public:
    CFifoRead();

    ~CFifoRead();

    /************************************************************************
     * @brief   初始化一个读管道
     * @param   name 管道名称
     * @param   pf 回调函数
     * @param   maxLen 最大数据长度
     * @return  true 初始化成功
     * @return  false 初始化失败
     * @date    2023-05-04 15:43
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool init( const char* name,
                             const pfReadCallback& pf,
                             uint32_t maxLen = MAX_LEN );

    [[nodiscard]] bool isConnected();

    [[nodiscard]] bool waitForConnect();

    /************************************************************************
     * @brief 终止一个读管道的线程
     * @date  2023-05-04 15:43
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void stopReadThread();
};
}  // namespace yy
