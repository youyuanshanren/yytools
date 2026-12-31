/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   CBOR（RFC 8949）非抛式适配层：yy::json <-> 二进制字节串
 * @file    cbor.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * - 底层复用 nlohmann/json v3.11.3 内置的 `to_cbor()` / `from_cbor()`
 *   （libyytools/include/yy/3rd/nlohmann/），本头只做"异常 -> bool+err"封装，
 *   不自研 CborItem 树。
 * - 与 Python `cbor2` 可互通（同一 RFC 8949 子集）。
 * - **JSON 载体下的精度策略（明确写出）**：
 *   · 半精度浮点（float16）：CBOR 解码侧会还原为 double，往返无损失；
 *     编码侧 nlohmann 仅对 float32/float64 输出，float16 由调用方自行
 *     转 float 再编码（本库不额外做 float16 编解码）。
 *   · 超 2^53 大整数：JSON 数字本身即 double，超过 2^53 的整数无法
 *     无损存入 `yy::json` 的 number 类型；CBOR 解码遇到 bignum
 *     （tag 0/1）时 nlohmann 会按 double 解析（丢精度）——**本适配层
 *     不做字符串化**，调用方若需精确传输超大整数，应把整数放进
 *     `yy::json` 的字符串节点（如 `"18446744073709551616"`）后
 *     再编码，接收侧按字符串取回。
 * - 二进制载体用 `std::string`（与本库 DataStream / YSaveFile 风格一致）。
 ************************************************************************/
#pragma once

#include <string>
#include <vector>

#include "yy/YJson.h"

namespace yy {

/************************************************************************
 * @brief   将 yy::json 编码为 CBOR 字节串（非抛式）
 * @param   v 待编码 JSON
 * @param   out 成功时写入 CBOR 字节串；失败时保持原值不变
 * @param   err 可选，失败时写入错误描述
 * @return  bool 编码成功返回 true
 * **********************************************************************
 * @remarks
 * 仅 null / 对象 / 数组 / 数字 / 字符串 / 布尔可编码；二进制节点
 * （json::binary_t）亦可编码为 CBOR byte string。
 ************************************************************************/
inline bool cborEncode( const json& v,
                        std::string& out,
                        std::string* err = nullptr )
{
    try
    {
        const std::vector<std::uint8_t> bytes = json::to_cbor( v );
        out.assign( reinterpret_cast<const char*>( bytes.data() ),
                    bytes.size() );
        if ( err != nullptr )
        {
            err->clear();
        }
        return true;
    }
    catch ( const json::exception& e )
    {
        if ( err != nullptr )
        {
            *err = e.what();
        }
        return false;
    }
    catch ( ... )
    {
        if ( err != nullptr )
        {
            *err = "unknown exception while encoding cbor";
        }
        return false;
    }
}

/************************************************************************
 * @brief   将 CBOR 字节串解码为 yy::json（非抛式，严格模式）
 * @param   data 待解码 CBOR 字节串
 * @param   out 成功时写入 JSON；失败时保持原值不变
 * @param   err 可选，失败时写入错误描述（含截断位置）
 * @return  bool 解码成功返回 true；截断 / 非法输入返回 false
 * **********************************************************************
 * @remarks
 * 严格模式（strict=true）：尾随多余字节直接判失败，避免"看似成功
 * 但实际只解了前半段"的静默错误。
 ************************************************************************/
inline bool cborDecode( const std::string& data,
                        json& out,
                        std::string* err = nullptr )
{
    try
    {
        const auto* bytes =
            reinterpret_cast<const std::uint8_t*>( data.data() );
        // 迭代器重载（ptr, len 重载自 3.8.0 起弃用）
        out = json::from_cbor( bytes,
                               bytes + data.size(),
                               /* strict = */ true );
        if ( err != nullptr )
        {
            err->clear();
        }
        return true;
    }
    catch ( const json::exception& e )
    {
        if ( err != nullptr )
        {
            *err = e.what();
        }
        return false;
    }
    catch ( ... )
    {
        if ( err != nullptr )
        {
            *err = "unknown exception while decoding cbor";
        }
        return false;
    }
}

}  // namespace yy
