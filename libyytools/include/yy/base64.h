/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   Base64 编解码（RFC 4648 标准字母表：A-Z a-z 0-9 + /）
 *          纯头文件实现，无第三方依赖。
 * @file    base64.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * - 编码：base64Encode(data, len) 默认输出 '=' 填充（pad=true），
 *   pad=false 时输出不带填充的非规范紧凑形式；
 * - 解码：base64Decode 为严格模式，'=' 只允许出现在末尾且数量为 1 或 2；
 *   出现空白字符、字母表外字符、非法填充布局或非法长度一律返回 false；
 *   同时兼容带填充（总长为 4 的倍数）与不带填充（末组 2/3 字符）两种输入；
 * - 空字符串编解码均为合法（编码得 ""，解码得 ""）。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace yy {

/// RFC 4648 标准字母表
static const char kBase64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                      "abcdefghijklmnopqrstuvwxyz"
                                      "0123456789+/";

/************************************************************************
 * @brief   Base64 编码
 * @param   data 待编码数据指针（data 为 nullptr 或 len 为 0 时返回空串）
 * @param   len  数据字节长度
 * @param   pad  是否输出 '=' 填充，默认 true
 * @return  std::string 编码结果
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline std::string base64Encode( const void* data, size_t len, bool pad = true )
{
    if ( data == nullptr || len == 0 )
    {
        return std::string();
    }
    const uint8_t* p = static_cast<const uint8_t*>( data );
    std::string out;
    out.reserve( ( ( len + 2 ) / 3 ) * 4 );
    size_t i = 0;
    // 每 3 字节一组：24 bit 拆成 4 个 6 bit
    while ( i + 3 <= len )
    {
        uint32_t v = ( static_cast<uint32_t>( p[ i ] ) << 16 )
                     | ( static_cast<uint32_t>( p[ i + 1 ] ) << 8 )
                     | static_cast<uint32_t>( p[ i + 2 ] );
        out.push_back( kBase64Alphabet[ ( v >> 18 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ ( v >> 12 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ ( v >> 6 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ v & 0x3F ] );
        i += 3;
    }
    size_t remain = len - i;
    if ( remain == 1 )
    {
        // 剩 1 字节：12 有效 bit + 2 个 '='
        uint32_t v = static_cast<uint32_t>( p[ i ] ) << 16;
        out.push_back( kBase64Alphabet[ ( v >> 18 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ ( v >> 12 ) & 0x3F ] );
        if ( pad )
        {
            out.push_back( '=' );
            out.push_back( '=' );
        }
    }
    else if ( remain == 2 )
    {
        // 剩 2 字节：18 有效 bit + 1 个 '='
        uint32_t v = ( static_cast<uint32_t>( p[ i ] ) << 16 )
                     | ( static_cast<uint32_t>( p[ i + 1 ] ) << 8 );
        out.push_back( kBase64Alphabet[ ( v >> 18 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ ( v >> 12 ) & 0x3F ] );
        out.push_back( kBase64Alphabet[ ( v >> 6 ) & 0x3F ] );
        if ( pad )
        {
            out.push_back( '=' );
        }
    }
    return out;
}

/************************************************************************
 * @brief   Base64 解码（严格校验）
 * @param   in  输入字符串
 * @param   out 解码结果（成功时覆盖写入；失败时保证 out 为空）
 * @return  true 解码成功
 * @return  false 输入含非法字符 / 非法填充布局 / 非法长度
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 严格规则：
 * - 只接受标准字母表字符与末尾填充 '='，空白等其它字符一律非法；
 * - '=' 只能出现在末尾，数量最多 2 个；带填充时总长须为 4 的倍数；
 * - 不带填充时最后字符组长度不能为 1（长度 % 4 != 1）。
 ************************************************************************/
inline bool base64Decode( const std::string& in, std::string& out )
{
    out.clear();
    static const int8_t kIllegal = -1;
    // 解码表：字母表字符 -> 6 bit 值，其余一律非法
    static int8_t table[ 256 ];
    static bool table_ready = false;
    if ( !table_ready )
    {
        for ( int i = 0; i < 256; ++i )
        {
            table[ i ] = kIllegal;
        }
        for ( int i = 0; i < 64; ++i )
        {
            table[ static_cast<uint8_t>( kBase64Alphabet[ i ] ) ] =
                static_cast<int8_t>( i );
        }
        table_ready = true;
    }
    const size_t n = in.size();
    // 统计末尾 '=' 数量并做严格布局校验
    size_t pad = 0;
    while ( pad < n && in[ n - 1 - pad ] == '=' )
    {
        ++pad;
    }
    if ( pad > 2 )
    {
        return false;
    }
    if ( pad > 0 && n % 4 != 0 )
    {
        return false;  // 带填充时总长必须为 4 的倍数
    }
    if ( pad == 0 && n % 4 == 1 )
    {
        return false;  // 末组仅 1 个字符（6 bit）无法组成字节
    }
    const size_t body = n - pad;
    out.reserve( ( body / 4 ) * 3 + 2 );
    uint32_t acc = 0;
    int bits     = 0;
    for ( size_t i = 0; i < body; ++i )
    {
        const int8_t v = table[ static_cast<uint8_t>( in[ i ] ) ];
        if ( v < 0 )
        {
            out.clear();  // 非法字符（含 '=' 出现在中部）
            return false;
        }
        acc = ( acc << 6 ) | static_cast<uint32_t>( v );
        bits += 6;
        if ( bits >= 8 )
        {
            bits -= 8;
            out.push_back( static_cast<char>( ( acc >> bits ) & 0xFF ) );
        }
    }
    return true;
}

}  // namespace yy
