/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文本编码检测与转换（GBK / UTF-8 / UTF-16 / Latin-1 / ASCII）
 * @file    encoding.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 【为什么不使用标准库 std::codecvt / std::wstring_convert】
 * 1. std::wstring_convert 与 std::codecvt_utf8 / codecvt_utf8_utf16 等
 *    facet 自 C++17
 * 起已被官方废弃（deprecated），后续标准面临移除，不应再引入；
 * 2. 标准库只提供 UTF-8 / UTF-16 / UCS-2 / UCS-4 之间的转换，根本不支持
 *    GBK 等本地码页——这是标准 C++ 在编码转换上的能力缺口（即所谓"坑"），
 *    想转 GBK 就必须回落到 locale 相关 codecvt，而 locale 行为跨平台不一致、
 *    且 std::locale 在多线程下构造/切换代价高昂；
 * 3. 因此本模块完全规避标准库编码转换：
 *    - Linux / QNX      ：iconv（glibc/QNX 内置，#include <iconv.h>）；
 *    - Windows          ：MultiByteToWideChar / WideCharToMultiByte
 *                         （GBK=936，UTF-8=CP_UTF8，UTF-16LE=1200，UTF-16BE=12001）；
 *    - Android（bionic）: 无 iconv，convert() 返回 false 并在 err 注明
 *                         "Android 暂不支持"（Latin1↔UTF8 走纯手工实现，
 *                         全平台可用）；
 *    - Latin1↔UTF8      ：纯手工逐字节实现（Latin-1 与 Unicode 码点一一对应），
 *                         不依赖任何系统 API；
 *    - ASCII→单字节系   ：字节流恒等，直接拷贝。
 *
 * 【detect 检测策略（自顶向下短路）】
 * 1. BOM 嗅探：EF BB BF→UTF8_BOM；FF FE→UTF16LE；FE FF→UTF16BE；
 * 2. 纯 ASCII 字节（不含 NUL）→ASCII；
 * 3. 无 BOM 的 UTF-16 启发式：偶数长度且 0 字节集中在同一奇偶位置；
 * 4. 严格 UTF-8 校验（拒绝超长编码/代理区/越界码点），并解码码点做内容特征
 *    判断：命中 CJK 码点区，或非 ASCII 码点全部落在拉丁补充区（U+00A0~U+024F）
 *    →UTF8。优先于 GBK 是因为 GBK 字节流常伪装成"合法 UTF-8"（如 GBK 的
 *    "中文测试" 恰好是合法 UTF-8 序列，解码成希伯来字符）；
 * 5. GBK 双字节启发式：首字节 0x81~0xFE、尾字节 0x40~0x7E 或 0x80~0xFE
 *    严格成对→GBK；
 * 6. 仍是合法 UTF-8 →UTF8（兜底）；
 * 7. 含 ≥0x80 字节 →Latin1（Latin-1 与字节一一对应，恒可表示）；
 * 8. 空数据 →Unknown。
 *
 * 【convert 说明】
 * - from == to 或 UTF8_BOM 参与：UTF8_BOM 一律按 UTF-8 处理，不剥离/不写入
 * BOM；
 * - 失败时返回 false，err 非空（含原因），out 保持清空状态；
 * - 转换是严格模式：非法字节序列（EILSEQ）、多字节截断（EINVAL）均报错，
 *   不做容错替换（需要容错请先清洗数据）。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   文本编码类型
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
enum class YTextEncoding : unsigned char
{
    Unknown,   ///< 未知/无法判定
    ASCII,     ///< 纯 ASCII（0x00~0x7F）
    UTF8,      ///< UTF-8（无 BOM）
    UTF8_BOM,  ///< UTF-8（带 EF BB BF 前缀）
    UTF16LE,   ///< UTF-16 小端
    UTF16BE,   ///< UTF-16 大端
    GBK,       ///< GBK / GB2312 / CP936
    Latin1,    ///< ISO-8859-1
};

/************************************************************************
 * @brief   获取编码的可读名称
 * @param   enc
 * @return  const char* 如 "UTF-8"、"GBK"
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YEncoding
{
public:
    static YY_API const char* encodingName( YTextEncoding enc );

    /************************************************************************
     * @brief   检测内存数据的文本编码
     * @param   data 数据指针（可为 nullptr）
     * @param   len 数据长度
     * @return  YTextEncoding 检测结果；空数据返回 Unknown
     * **********************************************************************
     * @remarks
     * 纯启发式检测，无法 100% 准确（如短 GBK 文本与 UTF-8 存在字节级歧义），
     * 策略见文件头 remarks。
     ************************************************************************/
    static YY_API YTextEncoding detect( const char* data, size_t len );

    /************************************************************************
     * @brief   检测文件头部（前 64KB）的文本编码
     * @param   path 文件路径
     * @return  YTextEncoding 检测结果；文件不可读或为空返回 Unknown
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static YY_API YTextEncoding detectFile( const std::string& path );

    /************************************************************************
     * @brief   编码转换
     * @param   in 输入字节串
     * @param   out 输出字节串（成功时被覆盖，失败时为空）
     * @param   from 输入编码
     * @param   to 目标编码
     * @param   err 可选错误信息输出；为 nullptr 时忽略
     * @return  true 表示转换成功；false
     * 表示转换失败（编码组合不支持/数据非法/平台不支持）
     * **********************************************************************
     * @remarks
     * 支持组合：UTF8↔GBK、UTF8↔UTF16LE/BE、Latin1↔UTF8，以及各编码与
     * ASCII 的互转。Android 上仅支持 Latin1/ASCII↔UTF8 手工路径，其余返回
     * false。
     ************************************************************************/
    static YY_API bool convert( const std::string& in,
                                std::string& out,
                                YTextEncoding from,
                                YTextEncoding to,
                                std::string* err = nullptr );
};

}  // namespace yy
