/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief   鍖垮悕绠￠亾
 * @file    fifo.h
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
    DELETE_COPY_MOVE(CFifoWrite)

public:
    CFifoWrite() = default;

    ~CFifoWrite();

    /************************************************************************
     * @brief   鍒濆鍖栦竴涓啓鍏ョ閬?     * @param   name 绠￠亾鍚嶇О
     * @return  true 鍒濆鍖栨垚鍔?     * @return  false 鍒濆鍖栧け璐?     * @date    2023-05-04 15:42
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool init(const char* name);

    /************************************************************************
     * @brief   鍙戦€佹暟鎹埌绠￠亾涓?     * @param   buff 瑕佸彂閫佺殑鏁版嵁
     * @param   len  瑕佸彂閫佺殑鏁版嵁闀垮害
     * @return  true 鍙戦€佹垚鍔?     * @return  false 鍙戦€佸け璐?     * @date    2023-05-04 15:43
     * **********************************************************************
     * @remarks 璇ュ嚱鏁颁负鍚屾妯″紡
     ************************************************************************/
    [[nodiscard]] bool send(const void* buff, uint32_t len) const;

    [[nodiscard]] bool send(const std::string& buff) const;

private:
    int _fd = 0;
};

using pfReadCallback = std::function<void(const void*, uint32_t)>;
const uint32_t MAX_LEN = 1024;

class CFifoRead
{
    DELETE_COPY_MOVE(CFifoRead)
    DATA_STRUCT_UNIQUE(CFifoRead)
public:
    CFifoRead();

    ~CFifoRead();

    /************************************************************************
     * @brief   鍒濆鍖栦竴涓绠￠亾
     * @param   name 绠￠亾鍚嶇О
     * @param   pf 鍥炶皟鍑芥暟
     * @param   maxLen 鏈€澶ф暟鎹暱搴?     * @return  true 鍒濆鍖栨垚鍔?     * @return  false 鍒濆鍖栧け璐?     * @date    2023-05-04 15:43
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool init(const char* name, const pfReadCallback& pf,
                            uint32_t maxLen = MAX_LEN);

    [[nodiscard]] bool isConnected();

    [[nodiscard]] bool waitForConnect();

    /************************************************************************
     * @brief 缁堟涓€涓绠￠亾鐨勭嚎绋?     * @date  2023-05-04 15:43
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void stopReadThread();
};
}  // namespace yy
