/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   Base64 / Base64url / Base32 编解码（RFC 4648）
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
 * - base64url（RFC 4648 §5）使用 '-' / '_' 替换 '+' / '/'，默认不带填充，
 *   便于放进 URL / 文件名 / JWT；解码同时接受标准字母表与 url 字母表。
 * - base32（RFC 4648 §6）字母表 A-Z2-7，默认带 '=' 填充；解码忽略大小写，
 *   并校验尾部填充位必须为 0（严格模式）。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace yy {

/// RFC 4648 标准字母表
static constexpr char kBase64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                      "abcdefghijklmnopqrstuvwxyz"
                                      "0123456789+/";

namespace base64_detail {

/************************************************************************
 * @brief   256 项解码表：字母表字符 -> 6/5 bit 值，其余为 -1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 用 constexpr 在编译期生成，避免"函数内静态表 + 运行时懒初始化"的
 * 数据竞争（多线程首次调用解码时并不安全）。
 ************************************************************************/
struct DecodeTable
{
    int8_t value[ 256 ];

    constexpr DecodeTable() : value()
    {
        for ( int i = 0; i < 256; ++i )
        {
            value[ i ] = -1;
        }
    }
};

/// 用字母表前 n 个字符填充解码表
constexpr DecodeTable makeTable( const char* alphabet, int n )
{
    DecodeTable t;
    for ( int i = 0; i < n; ++i )
    {
        t.value[ static_cast<uint8_t>( alphabet[ i ] ) ] =
            static_cast<int8_t>( i );
    }
    return t;
}

/// base64 解码表（A-Z a-z 0-9 + /）
static constexpr DecodeTable kBase64Table = makeTable( kBase64Alphabet, 64 );

}  // namespace base64_detail

/************************************************************************
 * @brief   Base64 编码
 * @param   data 待编码数据指针（data 为 nullptr 或 len 为 0 时返回空串）
 * @param   len 数据字节长度
 * @param   pad 是否输出 '=' 填充，默认 true
 * @return  std::string 编码结果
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
 * @param   in 输入字符串
 * @param   out 解码结果（成功时覆盖写入；失败时保证 out 为空）
 * @return  true 表示解码成功；false 表示输入含非法字符 / 非法填充布局 /
 * 非法长度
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
    // 解码表：字母表字符 -> 6 bit 值，其余一律非法（编译期生成）
    const int8_t* table = base64_detail::kBase64Table.value;
    const size_t n      = in.size();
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

/// RFC 4648 §5 URL 安全字母表（'-' / '_' 替换 '+' / '/'）
static constexpr char kBase64UrlAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                         "abcdefghijklmnopqrstuvwxyz"
                                         "0123456789-_";

/// RFC 4648 §6 base32 字母表（A-Z2-7）
static constexpr char kBase32Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

namespace base64_detail {

/// base32 解码表：字母表字符（含小写）-> 5 bit 值，编译期生成
constexpr DecodeTable makeBase32Table()
{
    DecodeTable t;
    for ( int i = 0; i < 32; ++i )
    {
        const char c                           = kBase32Alphabet[ i ];
        t.value[ static_cast<uint8_t>( c ) ]   = static_cast<int8_t>( i );
        const char lower = ( c >= 'A' && c <= 'Z' )
                               ? static_cast<char>( c - 'A' + 'a' )
                               : c;
        t.value[ static_cast<uint8_t>( lower ) ] = static_cast<int8_t>( i );
    }
    return t;
}

static constexpr DecodeTable kBase32Table = makeBase32Table();

}  // namespace base64_detail

/************************************************************************
 * @brief   Base64url 编码（RFC 4648 §5，'-' / '_' 字母表）
 * @param   data 待编码数据指针（nullptr 或 len 为 0 时返回空串）
 * @param   len 数据字节长度
 * @param   padding 是否输出 '=' 填充，默认 false（URL 场景通常省略）
 * @return  std::string 编码结果
 * **********************************************************************
 * @remarks
 * 输出与 base64Encode 等长，仅把 '+' / '/' 换成 '-' / '_'。
 ************************************************************************/
inline std::string base64UrlEncode( const void* data,
                                    size_t len,
                                    bool padding = false )
{
    std::string out = base64Encode( data, len, padding );
    for ( auto& c : out )
    {
        if ( c == '+' )
        {
            c = '-';
        }
        else if ( c == '/' )
        {
            c = '_';
        }
    }
    return out;
}

/************************************************************************
 * @brief   Base64url 编码（std::string_view 便捷重载）
 * @param   data 待编码数据
 * @param   padding 是否输出 '=' 填充，默认 false
 * @return  std::string 编码结果
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline std::string base64UrlEncode( std::string_view data,
                                    bool padding = false )
{
    return base64UrlEncode( data.data(), data.size(), padding );
}

/************************************************************************
 * @brief   Base64url 解码（同时接受 url 字母表与标准字母表）
 * @param   in 输入字符串（可带填充，也可省略填充）
 * @param   out 解码结果（成功时覆盖写入；失败时保证 out 为空）
 * @return  true 成功；false 表示含非法字符 / 非法填充 / 非法长度
 * **********************************************************************
 * @remarks
 * 先做字母表归一化（'-' -> '+'、'_' -> '/'），再复用 base64Decode 的
 * 严格校验，因此空白字符、中部 '='、长度 %4 == 1 等一律失败。
 ************************************************************************/
inline bool base64UrlDecode( std::string_view in, std::string& out )
{
    std::string tmp( in );
    for ( auto& c : tmp )
    {
        if ( c == '-' )
        {
            c = '+';
        }
        else if ( c == '_' )
        {
            c = '/';
        }
    }
    return base64Decode( tmp, out );
}

/************************************************************************
 * @brief   Base32 编码（RFC 4648 §6，字母表 A-Z2-7）
 * @param   data 待编码数据指针（nullptr 或 len 为 0 时返回空串）
 * @param   len 数据字节长度
 * @param   padding 是否输出 '=' 填充（5 字节一组 → 8 字符），默认 true
 * @return  std::string 编码结果
 * **********************************************************************
 * @remarks
 * 每 5 字节（40 bit）编码为 8 个 5 bit 字符；尾部余 1/2/3/4 字节分别
 * 输出 2/4/5/7 个字符，padding 时补齐 '=' 使总长为 8 的倍数。
 ************************************************************************/
inline std::string base32Encode( const void* data,
                                 size_t len,
                                 bool padding = true )
{
    if ( data == nullptr || len == 0 )
    {
        return std::string();
    }
    const uint8_t* p = static_cast<const uint8_t*>( data );
    std::string out;
    out.reserve( ( ( len + 4 ) / 5 ) * 8 );
    size_t i = 0;
    while ( i + 5 <= len )
    {
        const uint64_t v = ( static_cast<uint64_t>( p[ i ] ) << 32 )
                           | ( static_cast<uint64_t>( p[ i + 1 ] ) << 24 )
                           | ( static_cast<uint64_t>( p[ i + 2 ] ) << 16 )
                           | ( static_cast<uint64_t>( p[ i + 3 ] ) << 8 )
                           | static_cast<uint64_t>( p[ i + 4 ] );
        for ( int k = 0; k < 8; ++k )
        {
            out.push_back( kBase32Alphabet[ ( v >> ( 35 - 5 * k ) ) & 0x1F ] );
        }
        i += 5;
    }
    const size_t remain = len - i;
    if ( remain > 0 )
    {
        uint64_t v = 0;
        for ( size_t k = 0; k < remain; ++k )
        {
            v |= static_cast<uint64_t>( p[ i + k ] ) << ( 32 - 8 * k );
        }
        // 余 1/2/3/4 字节 → 2/4/5/7 个有效字符
        static const int kChars[ 5 ] = { 0, 2, 4, 5, 7 };
        const int n                  = kChars[ remain ];
        for ( int k = 0; k < n; ++k )
        {
            out.push_back( kBase32Alphabet[ ( v >> ( 35 - 5 * k ) ) & 0x1F ] );
        }
        if ( padding )
        {
            for ( int k = n; k < 8; ++k )
            {
                out.push_back( '=' );
            }
        }
    }
    return out;
}

/************************************************************************
 * @brief   Base32 编码（std::string_view 便捷重载）
 * @param   data 待编码数据
 * @param   padding 是否输出 '=' 填充，默认 true
 * @return  std::string 编码结果
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline std::string base32Encode( std::string_view data, bool padding = true )
{
    return base32Encode( data.data(), data.size(), padding );
}

/************************************************************************
 * @brief   Base32 解码（RFC 4648 §6，严格校验）
 * @param   in 输入字符串（可带填充，也可省略填充；字母不区分大小写）
 * @param   out 解码结果（成功时覆盖写入；失败时保证 out 为空）
 * @return  true 成功；false 表示含非法字符 / 非法填充 / 非法长度
 * **********************************************************************
 * @remarks
 * 严格规则：
 * - 只接受字母表字符（大小写均可）与末尾填充 '='；
 * - 填充数量只允许 0/1/3/4/6，带填充时总长须为 8 的倍数；
 * - 不带填充时末组长度只允许 0/2/4/5/7（1/3/6 无法组成完整字节）；
 * - 尾部填充位必须为 0（RFC 4648 要求），否则视为非法输入。
 ************************************************************************/
inline bool base32Decode( std::string_view in, std::string& out )
{
    out.clear();
    // 解码表：A-Z2-7（含小写）-> 5 bit 值，其余一律非法（编译期生成）
    const int8_t* table = base64_detail::kBase32Table.value;

    const size_t n = in.size();
    size_t pad     = 0;
    while ( pad < n && in[ n - 1 - pad ] == '=' )
    {
        ++pad;
    }
    // 合法的填充数量：0（无填充）、1、3、4、6
    if ( pad != 0 && pad != 1 && pad != 3 && pad != 4 && pad != 6 )
    {
        return false;
    }
    if ( pad > 0 && n % 8 != 0 )
    {
        return false;
    }
    const size_t body = n - pad;
    // 无填充时末组长度不能是 1/3/6
    const size_t rem = body % 8;
    if ( pad == 0 && ( rem == 1 || rem == 3 || rem == 6 ) )
    {
        return false;
    }

    out.reserve( ( body / 8 ) * 5 + 4 );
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
        acc = ( acc << 5 ) | static_cast<uint32_t>( v );
        bits += 5;
        if ( bits >= 8 )
        {
            bits -= 8;
            out.push_back( static_cast<char>( ( acc >> bits ) & 0xFF ) );
        }
    }
    // 尾部填充位必须为 0
    if ( bits > 0 && ( acc & ( ( 1u << bits ) - 1u ) ) != 0 )
    {
        out.clear();
        return false;
    }
    return true;
}

}  // namespace yy
