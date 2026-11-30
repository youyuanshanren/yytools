/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   整文件流式加解密
 *          以固定分段（默认 64KB）读入 -> 变换 -> 写出，全程内存占用
 *          不随文件大小增长；文件内置 SHA256 完整性校验，解密后校验
 *          不一致即失败。
 * @file    file_cipher.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 文件格式（小端字节序，头共 50 字节）：
 *   offset 0..5   magic "YYFC1\0"（6 字节）
 *   offset 6..9   segment_size（u32 LE，加密时的分段大小）
 *   offset 10..17 原始长度（u64 LE）
 *   offset 18..49 原始内容 SHA256（32 字节）
 *   其后为分段加密后的密文体（流式加密密文与明文等长）。
 *
 * 加密算法占位：预留 StreamCipher 抽象接口，当前内建实现为
 * "基于密钥的流式 XOR"（keystream 由 Sha256(key || 段序号) 迭代生成），
 * 后续可通过 FileCipherOptions::cipher 注入 AES 等标准算法实现，
 * 文件格式无需变更。
 *
 * 用法示例：
 *   yy::FileCipherOptions opt;
 *   opt.key = "my-key";
 *   std::string err;
 *   if (!yy::FileCipher::encrypt(in, out, opt, &err)) { ... }
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   流式加解密抽象接口（算法占位，预留抽象，后续可接 AES 等）
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 实现方须保证 transform 为原址变换且输出与输入等长（流式语义），
 * 同一 (key, seq) 输入在加密与解密两侧须产生互逆且确定的效果。
 ************************************************************************/
class StreamCipher
{
public:
    virtual ~StreamCipher() = default;

    /************************************************************************
     * @brief   原址变换一段数据
     * @param   buf 数据缓冲（变换在原址进行，输出等长）
     * @param   len 数据长度
     * @param   seq 段序号（从 0 开始，按文件顺序递增）
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    virtual void transform( uint8_t* buf, size_t len, uint64_t seq ) = 0;
};

/************************************************************************
 * @brief   FileCipher 选项
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * - segment_size 仅加密时生效（解密按文件头中记录的分段大小读取）；
 * - cipher 可注入自定义流式加密器，为空时使用内建 XOR 实现；
 *   其生命周期由调用方保证，须覆盖 encrypt/decrypt 全程；
 * - progress 进度回调（done/total 为明文字节数），返回 false 可中止，
 *   中止视为失败并删除已生成的输出文件。
 ************************************************************************/
struct FileCipherOptions
{
    /// 分段大小（字节），须满足 0 < segment_size <= 64MB
    size_t segment_size = 64 * 1024;
    /// 密钥（可为空串，此时内建 XOR 退化为固定 keystream，不建议）
    std::string key;
    /// 进度回调，返回 false 中止
    std::function<bool( size_t done, size_t total )> progress;
    /// 自定义流式加密器（可选），为空时使用内建实现
    StreamCipher* cipher = nullptr;
};

/************************************************************************
 * @brief   整文件流式加解密
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YY_API FileCipher
{
public:
    /// 文件头长度：magic(6) + segment_size(4) + 原始长度(8) + sha256(32)
    static constexpr size_t kHeaderSize = 50;
    /// 分段大小上限（64MB），防止异常文件头导致超大内存分配
    static constexpr size_t kMaxSegmentSize = 64 * 1024 * 1024;
    /// 文件 magic（含结尾 '\0' 共 6 字节）
    static constexpr const char* kMagic = "YYFC1";

    /************************************************************************
     * @brief   加密整个文件（流式分段）
     * @param   in_path  输入明文文件路径
     * @param   out_path 输出密文文件路径（失败时会删除已生成的半成品）
     * @param   options  选项
     * @param   err      失败原因输出（可为 nullptr）
     * @return  true 成功
     * @return  false 失败（文件打开失败 / 分段大小非法 / 中途写失败 /
     *                进度回调中止等）
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     * 进度回调 total 为输入明文文件总字节数
     ************************************************************************/
    static bool encrypt( const std::string& in_path,
                         const std::string& out_path,
                         const FileCipherOptions& options,
                         std::string* err = nullptr );

    /************************************************************************
     * @brief   解密整个文件（流式分段），完成后校验 SHA256
     * @param   in_path  输入密文文件路径
     * @param   out_path 输出明文文件路径（失败时会删除已生成的半成品）
     * @param   options  选项（segment_size 被忽略，按文件头读取）
     * @param   err      失败原因输出（可为 nullptr）
     * @return  true 成功
     * @return  false 失败（magic 不匹配 / 密钥错误 / 数据损坏 /
     *                文件长度与头不符 / 进度回调中止等）
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     * 进度回调 total 为文件头中记录的原始明文字节数
     ************************************************************************/
    static bool decrypt( const std::string& in_path,
                         const std::string& out_path,
                         const FileCipherOptions& options,
                         std::string* err = nullptr );
};

}  // namespace yy
