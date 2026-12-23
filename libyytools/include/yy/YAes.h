/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   AES 分组加密算法（自研实现，依据 FIPS-197）
 *          支持 AES-128 / AES-192 / AES-256 三种密钥长度，
 *          并提供 CTR 与 CFB-128 两种流式工作模式。
 * @file    aes.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 完全自研实现，不依赖 mbedTLS / OpenSSL 等任何第三方库；
 * - 字节序严格按 FIPS-197 的大端定义处理（state 直接用 uint8_t[16] 映射），
 *   与主机字节序无关，跨平台结果一致；
 * - 正确性依据为 FIPS-197 附录 B/C 的官方测试向量，demo_aes.cpp 中逐条验证；
 * - 本模块只提供加密原语，不做密钥管理，也不把密钥写入任何日志。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @enum   YAesKeySize
 * @brief  AES 密钥长度（单位：字节）
 * @date   2026-12-09
 * **********************************************************************
 * @remarks
 * 枚举值即密钥的字节数：16 / 24 / 32。
 ************************************************************************/
enum class YAesKeySize
{
    Bits128 = 16,
    Bits192 = 24,
    Bits256 = 32
};

/************************************************************************
 * @brief   单块 AES 加密（等价于 ECB 单块运算）
 * @param   key    密钥数据指针（长度必须是 16 / 24 / 32 字节）
 * @param   keyLen 密钥字节长度
 * @param   in     输入块（16 字节）
 * @param   out    输出块（16 字节）
 * @return  true 表示成功；false 表示参数非法（密钥长度不支持或指针为空）
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * ECB 模式会泄漏数据结构，仅用于官方测试向量自测，
 * 实际数据加密请使用 aesCtrCrypt()。
 ************************************************************************/
class YAes
{
public:
    static YY_API bool aesEncryptBlock( const uint8_t* key,
                                        size_t keyLen,
                                        const uint8_t in[ 16 ],
                                        uint8_t out[ 16 ] );

    /************************************************************************
     * @brief   单块 AES 解密（等价于 ECB 单块运算）
     * @param   key    密钥数据指针（长度必须是 16 / 24 / 32 字节）
     * @param   keyLen 密钥字节长度
     * @param   in     输入块（16 字节）
     * @param   out    输出块（16 字节）
     * @return  true 表示成功；false 表示参数非法（密钥长度不支持或指针为空）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * 与 aesEncryptBlock() 互为逆运算。
     ************************************************************************/
    static YY_API bool aesDecryptBlock( const uint8_t* key,
                                        size_t keyLen,
                                        const uint8_t in[ 16 ],
                                        uint8_t out[ 16 ] );

    /************************************************************************
     * @brief   CTR 模式对称加解密（流式，推荐）
     * @param   key    密钥数据指针（长度必须是 16 / 24 / 32 字节）
     * @param   keyLen 密钥字节长度
     * @param   iv     16 字节初始向量 / 计数器初值
     * @param   in     输入数据指针
     * @param   inLen  输入数据字节长度
     * @param   out    输出缓冲区（长度需 >= inLen，可与 in 指向同一块内存）
     * @return  true 表示成功；false 表示参数非法
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * - 计数器为 128 位大端递增（从 iv 开始，每加密一块加 1）；
     * - 密文 = 明文 XOR AES(key, counter)，加解密为同一函数；
     * - 同一 key+iv 必须得到同一密文；同一 key 下 iv 绝不可重复使用。
     ************************************************************************/
    static YY_API bool aesCtrCrypt( const uint8_t* key,
                                    size_t keyLen,
                                    const uint8_t iv[ 16 ],
                                    const uint8_t* in,
                                    size_t inLen,
                                    uint8_t* out );

    /************************************************************************
     * @brief   CFB 模式加密（CFB-128，整块反馈）
     * @param   key    密钥数据指针（长度必须是 16 / 24 / 32 字节）
     * @param   keyLen 密钥字节长度
     * @param   iv     16 字节初始向量
     * @param   in     输入数据指针
     * @param   inLen  输入数据字节长度
     * @param   out    输出缓冲区（长度需 >= inLen，可与 in 指向同一块内存）
     * @return  true 表示成功；false 表示参数非法
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * - 分块宽度 128 位，反馈方式为整块反馈（full block feedback）；
     * - 加密：反馈寄存器依次装入**密文块**；
     * - 与密文等长，不做填充；最后不足 16 字节的尾巴按 CFB 规则处理。
     *
     * @note CFB 的反馈寄存器在加密侧装密文、解密侧也装密文，但密文是由
     *       密文块本身算出的，与 CTR 不同 —— 因此加解密**不是同一个函数**，
     *       必须成对使用 aesCfbEncrypt() / aesCfbDecrypt()。
     ************************************************************************/
    static YY_API bool aesCfbEncrypt( const uint8_t* key,
                                      size_t keyLen,
                                      const uint8_t iv[ 16 ],
                                      const uint8_t* in,
                                      size_t inLen,
                                      uint8_t* out );

    /************************************************************************
     * @brief   CFB 模式解密（CFB-128，整块反馈）
     * @param   key    密钥数据指针（长度必须是 16 / 24 / 32 字节）
     * @param   keyLen 密钥字节长度
     * @param   iv     16 字节初始向量
     * @param   in     密文数据指针
     * @param   inLen  密文字节长度
     * @param   out    输出缓冲区（长度需 >= inLen，可与 in 指向同一块内存）
     * @return  true 表示成功；false 表示参数非法
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * 与 aesCfbEncrypt() 互为逆运算；iv 必须与加密时一致。
     ************************************************************************/
    static YY_API bool aesCfbDecrypt( const uint8_t* key,
                                      size_t keyLen,
                                      const uint8_t iv[ 16 ],
                                      const uint8_t* in,
                                      size_t inLen,
                                      uint8_t* out );

    /************************************************************************
     * @brief   生成 16 字节随机 IV
     * @param   iv 输出缓冲区（16 字节）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * 使用 yy::random.h 提供的加密安全随机源（/dev/urandom 或 rand_s）生成，
     * 熵源不可用时退化为 std::random_device。
     ************************************************************************/
    static YY_API void aesRandomIv( uint8_t iv[ 16 ] );
};

}  // namespace yy
