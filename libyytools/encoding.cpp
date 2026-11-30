/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文本编码检测与转换实现（iconv / WinAPI / 纯手工路径，规避
 * std::codecvt）
 * @file    encoding.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 平台分工见 encoding.h 头部说明。注意：该文件需加入 libyytools/CMakeLists.txt
 * （由主线程统一添加，此处不改动构建脚本）。
 ************************************************************************/
#include "yy/encoding.h"

#include <cerrno>
#include <cstdint>
#include <fstream>
#include <vector>

#if defined( _WIN32 )
#include <windows.h>
#elif defined( __ANDROID__ )
// Android bionic 无 iconv.h，Latin1/ASCII↔UTF8 走纯手工路径，其余返回 false
#else
#include <iconv.h>

// GNU libiconv 的 iconv.h 会把 ICONV_CONST 定义为 const（首参为 const
// char**）， glibc/QNX 无此宏（首参为
// char**）。统一用该宏书写可移植的实参类型。
#ifndef ICONV_CONST
#define ICONV_CONST
#endif
#endif

namespace yy {

namespace {

// 文件编码探测读取长度
constexpr size_t k_probe_size = 64U * 1024U;

/************************************************************************
 * @brief   严格校验 UTF-8 并做内容特征统计
 * @param   data
 * @param   len
 * @param   has_cjk  输出：是否解码出 CJK 系码点
 * @param   all_latin 输出：非 ASCII 码点是否全部位于 U+00A0~U+024F 拉丁区
 * @return  true  字节流是严格合法的 UTF-8（拒绝超长编码/代理区/越界码点）
 * @return  false 存在非法或截断的 UTF-8 序列
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool utf8Scan( const char* data, size_t len, bool& has_cjk, bool& all_latin )
{
    has_cjk   = false;
    all_latin = true;
    size_t i  = 0;
    while ( i < len )
    {
        const uint8_t b0 = static_cast<uint8_t>( data[ i ] );
        uint32_t cp      = 0;
        size_t cont      = 0;  // 后续续字节数
        uint8_t lo       = 0x80;
        uint8_t hi       = 0xBF;
        if ( b0 < 0x80 )
        {
            ++i;
            continue;
        }
        else if ( b0 >= 0xC2 && b0 <= 0xDF )
        {  // 拒绝 C0/C1 超长编码
            cp   = b0 & 0x1FU;
            cont = 1;
        }
        else if ( b0 == 0xE0 )
        {  // 拒绝 E0 80~9F 超长编码
            cp   = 0;
            cont = 2;
            lo   = 0xA0;
        }
        else if ( ( b0 >= 0xE1 && b0 <= 0xEC ) || b0 == 0xEE || b0 == 0xEF )
        {
            cp   = b0 & 0x0FU;
            cont = 2;
        }
        else if ( b0 == 0xED )
        {  // 拒绝 ED A0~BF 代理区
            cp   = 0x0D;
            cont = 2;
            hi   = 0x9F;
        }
        else if ( b0 == 0xF0 )
        {  // 拒绝 F0 80~8F 超长编码
            cp   = 0;
            cont = 3;
            lo   = 0x90;
        }
        else if ( b0 >= 0xF1 && b0 <= 0xF3 )
        {
            cp   = b0 & 0x07U;
            cont = 3;
        }
        else if ( b0 == 0xF4 )
        {  // 拒绝 U+10FFFF 以上的码点
            cp   = 0x04;
            cont = 3;
            hi   = 0x8F;
        }
        else
        {  // 0x80~0xBF 续字节孤行 / C0 C1 / F5~FF
            return false;
        }

        if ( i + cont >= len )
        {
            return false;  // 序列被截断
        }
        for ( size_t k = 1; k <= cont; ++k )
        {
            const uint8_t cb  = static_cast<uint8_t>( data[ i + k ] );
            const uint8_t clo = ( k == 1 ) ? lo : 0x80;
            const uint8_t chi = ( k == 1 ) ? hi : 0xBF;
            if ( cb < clo || cb > chi )
            {
                return false;
            }
            cp = ( cp << 6 ) | ( cb & 0x3FU );
        }
        i += cont + 1;

        if ( cp >= 0x80 )
        {
            all_latin = all_latin && ( cp >= 0xA0 && cp <= 0x24F );
        }
        if ( ( cp >= 0x2E80 && cp <= 0x9FFF )       // CJK 部首/符号/统一表意
             || ( cp >= 0xF900 && cp <= 0xFAFF )    // CJK 兼容表意
             || ( cp >= 0xFF00 && cp <= 0xFFEF )    // 全角/半角
             || ( cp >= 0xAC00 && cp <= 0xD7AF ) )  // 谚文
        {
            has_cjk = true;
        }
    }
    return true;
}

/************************************************************************
 * @brief   GBK 双字节配对启发式校验
 * @param   data
 * @param   len
 * @return  true  所有 ≥0x80 字节均构成合法 GBK 双字节对
 * @return  false 存在无法配对的字节
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * GBK 首字节 0x81~0xFE，尾字节 0x40~0x7E 或 0x80~0xFE。
 ************************************************************************/
bool isValidGbk( const char* data, size_t len )
{
    size_t i = 0;
    while ( i < len )
    {
        const uint8_t b = static_cast<uint8_t>( data[ i ] );
        if ( b < 0x80 )
        {
            ++i;
            continue;
        }
        if ( b < 0x81 || b > 0xFE )
        {
            return false;
        }
        if ( i + 1 >= len )
        {
            return false;  // 尾字节缺失
        }
        const uint8_t t = static_cast<uint8_t>( data[ i + 1 ] );
        if ( !( ( t >= 0x40 && t <= 0x7E ) || ( t >= 0x80 && t <= 0xFE ) ) )
        {
            return false;
        }
        i += 2;
    }
    return true;
}

/************************************************************************
 * @brief   无 BOM UTF-16 启发式：0 字节是否集中在同一奇偶位置
 * @param   data
 * @param   len
 * @param   is_le 输出：true=UTF-16LE，false=UTF-16BE
 * @return  true  判定为 UTF-16
 * @return  false 无法判定
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 仅对 ASCII 范围内容有效；CJK 的 UTF-16 字节流不含 0 字节，无法据此判定。
 ************************************************************************/
bool utf16Scan( const char* data, size_t len, bool& is_le )
{
    if ( len < 4 || ( len % 2 ) != 0 )
    {
        return false;
    }
    size_t zeros_even = 0;
    size_t zeros_odd  = 0;
    for ( size_t i = 0; i < len; ++i )
    {
        if ( data[ i ] == '\0' )
        {
            if ( ( i % 2 ) == 0 )
            {
                ++zeros_even;
            }
            else
            {
                ++zeros_odd;
            }
        }
    }
    const size_t half = len / 2;
    // UTF-16LE 低字节在前：ASCII 内容的高位 0 字节落在奇数下标
    if ( zeros_even == 0 && zeros_odd >= half / 2 )
    {
        is_le = true;
        return true;
    }
    // UTF-16BE 高字节在前：0 字节落在偶数下标
    if ( zeros_odd == 0 && zeros_even >= half / 2 )
    {
        is_le = false;
        return true;
    }
    return false;
}

/************************************************************************
 * @brief   Latin-1 → UTF-8（纯手工，全平台可用）
 * @param   in
 * @param   out
 * @param   err
 * @return  bool 恒为 true（Latin-1 任何字节均可表示为 UTF-8）
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool latin1ToUtf8( const std::string& in, std::string& out, std::string* err )
{
    (void)err;
    out.reserve( in.size() * 2 );
    for ( const char ch : in )
    {
        const uint8_t b = static_cast<uint8_t>( ch );
        if ( b < 0x80 )
        {
            out.push_back( static_cast<char>( b ) );
        }
        else
        {
            out.push_back( static_cast<char>( 0xC0 | ( b >> 6 ) ) );
            out.push_back( static_cast<char>( 0x80 | ( b & 0x3F ) ) );
        }
    }
    return true;
}

/************************************************************************
 * @brief   UTF-8 → Latin-1（纯手工，全平台可用）
 * @param   in
 * @param   out
 * @param   err
 * @return  bool
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 3/4 字节序列在 Latin-1 中均无法表示，按失败处理。
 ************************************************************************/
bool utf8ToLatin1( const std::string& in, std::string& out, std::string* err )
{
    out.reserve( in.size() );
    size_t i       = 0;
    const size_t n = in.size();
    while ( i < n )
    {
        const uint8_t b = static_cast<uint8_t>( in[ i ] );
        if ( b < 0x80 )
        {
            out.push_back( static_cast<char>( b ) );
            ++i;
            continue;
        }
        if ( b >= 0xC2 && b <= 0xDF && i + 1 < n
             && ( static_cast<uint8_t>( in[ i + 1 ] ) & 0xC0 ) == 0x80 )
        {
            out.push_back( static_cast<char>(
                ( ( b & 0x1F ) << 6 )
                | ( static_cast<uint8_t>( in[ i + 1 ] ) & 0x3F ) ) );
            i += 2;
            continue;
        }
        // 3/4 字节序列或非法序列：Latin-1 无法表示
        out.clear();
        if ( err != nullptr )
        {
            *err = "UTF-8 数据包含 Latin-1 无法表示的字符或非法序列";
        }
        return false;
    }
    return true;
}

#if !defined( _WIN32 ) && !defined( __ANDROID__ )

/************************************************************************
 * @brief   iconv 使用的编码字符集名称
 * @param   enc
 * @return  const char* 不参与 iconv 的编码返回 nullptr
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
const char* iconvName( TextEncoding enc )
{
    switch ( enc )
    {
        case TextEncoding::ASCII :
            return "US-ASCII";
        case TextEncoding::UTF8 :
            return "UTF-8";
        case TextEncoding::UTF16LE :
            return "UTF-16LE";
        case TextEncoding::UTF16BE :
            return "UTF-16BE";
        case TextEncoding::GBK :
            return "GBK";
        case TextEncoding::Latin1 :
            return "ISO-8859-1";
        default :
            return nullptr;
    }
}

/************************************************************************
 * @brief   iconv 转换实现（Linux / QNX）
 * @param   in
 * @param   out
 * @param   from
 * @param   to
 * @param   err
 * @return  bool
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool convertIconv( const std::string& in,
                   std::string& out,
                   TextEncoding from,
                   TextEncoding to,
                   std::string* err )
{
    const char* from_cs = iconvName( from );
    const char* to_cs   = iconvName( to );
    if ( from_cs == nullptr || to_cs == nullptr )
    {
        if ( err != nullptr )
        {
            *err = "不支持的编码组合";
        }
        return false;
    }

    const iconv_t cd = iconv_open( to_cs, from_cs );
    if ( cd == reinterpret_cast<iconv_t>( -1 ) )
    {
        if ( err != nullptr )
        {
            *err = std::string( "iconv_open 失败：当前平台不支持 " ) + from_cs
                   + " -> " + to_cs;
        }
        return false;
    }

    struct Closer
    {
        iconv_t cd;

        ~Closer() { iconv_close( cd ); }
    } closer { cd };

    (void)iconv( cd, nullptr, nullptr, nullptr, nullptr );  // 重置转换状态

    std::vector<char> buf( in.size() * 4 + 16 );
    ICONV_CONST char* in_ptr = const_cast<ICONV_CONST char*>( in.data() );
    size_t in_left           = in.size();
    char* out_ptr            = buf.data();
    size_t out_left          = buf.size();

    while ( true )
    {
        const size_t r = iconv( cd, &in_ptr, &in_left, &out_ptr, &out_left );
        if ( r != static_cast<size_t>( -1 ) )
        {
            out.assign( buf.data(), buf.size() - out_left );
            return true;
        }
        if ( errno == E2BIG )
        {  // 输出缓冲不足：扩容续转
            const size_t used = buf.size() - out_left;
            buf.resize( buf.size() * 2 );
            out_ptr  = buf.data() + used;
            out_left = buf.size() - used;
            continue;
        }
        out.clear();
        if ( errno == EINVAL )
        {
            if ( err != nullptr )
            {
                *err = "输入数据不完整：多字节序列被截断";
            }
        }
        else if ( errno == EILSEQ )
        {
            if ( err != nullptr )
            {
                *err = "输入数据存在非法字节序列";
            }
        }
        else
        {
            if ( err != nullptr )
            {
                *err = "iconv 转换失败";
            }
        }
        return false;
    }
}

#elif defined( _WIN32 )

/************************************************************************
 * @brief   Windows 代码页
 * @param   enc
 * @return  UINT 0 表示不支持
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
UINT winCodepage( TextEncoding enc )
{
    switch ( enc )
    {
        case TextEncoding::ASCII :
            return 20127;  // us-ascii
        case TextEncoding::UTF8 :
            return CP_UTF8;
        case TextEncoding::UTF16LE :
            return 1200;
        case TextEncoding::UTF16BE :
            return 12001;
        case TextEncoding::GBK :
            return 936;
        case TextEncoding::Latin1 :
            return 28591;  // ISO-8859-1
        default :
            return 0;
    }
}

/************************************************************************
 * @brief   是否为 UTF-16 系列编码（宽字符目标）
 * @param   enc
 * @return  bool
 * @date    2026-11-27
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline bool isUtf16Enc( TextEncoding enc )
{
    return enc == TextEncoding::UTF16LE || enc == TextEncoding::UTF16BE;
}

/************************************************************************
 * @brief   UTF-16 字节流 → std::wstring（Windows wchar_t 为 16 bit）
 * @param   in          UTF-16 原始字节
 * @param   big_endian  输入是否为大端
 * @param   wide        输出宽字符序列
 * @date    2026-11-27
 * **********************************************************************
 * @remarks 只按 UTF-16 码元拷贝，不做代理对校验（与 iconv 段行为一致）；
 *          奇数字节尾部被忽略。
 ************************************************************************/
void wideFromBytes( const std::string& in, bool big_endian, std::wstring& wide )
{
    const size_t units = in.size() / 2;
    wide.resize( units );
    const unsigned char* p =
        reinterpret_cast<const unsigned char*>( in.data() );
    for ( size_t i = 0; i < units; ++i )
    {
        const unsigned short b0 = p[ 2 * i ];
        const unsigned short b1 = p[ 2 * i + 1 ];
        const unsigned short u =
            big_endian ? static_cast<unsigned short>( ( b0 << 8 ) | b1 )
                       : static_cast<unsigned short>( ( b1 << 8 ) | b0 );
        wide[ i ] = static_cast<wchar_t>( u );
    }
}

/************************************************************************
 * @brief   std::wstring → UTF-16 字节流
 * @param   wide        宽字符序列
 * @param   big_endian  输出是否为大端
 * @param   out         输出字节
 * @date    2026-11-27
 * **********************************************************************
 * @remarks
 ************************************************************************/
void bytesFromWide( const std::wstring& wide,
                    bool big_endian,
                    std::string& out )
{
    out.resize( wide.size() * 2 );
    unsigned char* p = reinterpret_cast<unsigned char*>( out.data() );
    for ( size_t i = 0; i < wide.size(); ++i )
    {
        const unsigned short u = static_cast<unsigned short>( wide[ i ] );
        p[ 2 * i ] = static_cast<unsigned char>( big_endian ? ( u >> 8 )
                                                            : ( u & 0xFF ) );
        p[ 2 * i + 1 ] = static_cast<unsigned char>( big_endian ? ( u & 0xFF )
                                                                : ( u >> 8 ) );
    }
}

/************************************************************************
 * @brief   WinAPI 转换实现（ANSI 代码页统一经 UTF-16 中转）
 * @param   in
 * @param   out
 * @param   from
 * @param   to
 * @param   err
 * @return  bool
 * @date    2026-11-26
 * **********************************************************************
 * @remarks UTF-16LE/BE 不是「代码页」：MultiByteToWideChar 不能处理 1200/12001
 *          作为源，WideCharToMultiByte 也不能以它们为目标（恒返回 0）。所以
 *          UTF-16 两端必须自己按码元拼装/拆解字节，只有 ANSI 代码页之间
 *          才交给 WinAPI。
 ************************************************************************/
bool convertWindows( const std::string& in,
                     std::string& out,
                     TextEncoding from,
                     TextEncoding to,
                     std::string* err )
{
    const UINT cp_from = winCodepage( from );
    const UINT cp_to   = winCodepage( to );
    if ( cp_from == 0 || cp_to == 0 )
    {
        if ( err != nullptr )
        {
            *err = "不支持的编码组合";
        }
        return false;
    }

    // 第一步：from → UTF-16（wstring）
    std::wstring wide;
    if ( isUtf16Enc( from ) )
    {
        wideFromBytes( in, from == TextEncoding::UTF16BE, wide );
    }
    else
    {
        const int in_size = static_cast<int>( in.size() );
        const int wlen    = MultiByteToWideChar(
            cp_from, MB_ERR_INVALID_CHARS, in.data(), in_size, nullptr, 0 );
        if ( wlen <= 0 && !in.empty() )
        {
            if ( err != nullptr )
            {
                *err = std::string( "输入数据不是合法的 " )
                       + encodingName( from ) + " 编码";
            }
            return false;
        }
        wide.resize( static_cast<size_t>( wlen ), L'\0' );
        if ( wlen > 0 )
        {
            MultiByteToWideChar( cp_from,
                                 MB_ERR_INVALID_CHARS,
                                 in.data(),
                                 in_size,
                                 &wide[ 0 ],
                                 wlen );
        }
    }

    // 第二步：UTF-16 → to
    if ( isUtf16Enc( to ) )
    {
        bytesFromWide( wide, to == TextEncoding::UTF16BE, out );
        return true;
    }

    const int wsize    = static_cast<int>( wide.size() );
    const DWORD wflags = ( cp_to == CP_UTF8 ) ? WC_ERR_INVALID_CHARS : 0;
    const int olen     = WideCharToMultiByte(
        cp_to, wflags, wide.data(), wsize, nullptr, 0, nullptr, nullptr );
    // WideCharToMultiByte 失败返回 0（不是负数），wsize > 0 时 0 即失败
    if ( wsize > 0 && olen == 0 )
    {
        out.clear();
        if ( err != nullptr )
        {
            *err = std::string( "无法转换为 " ) + encodingName( to );
        }
        return false;
    }
    std::string tmp( static_cast<size_t>( olen > 0 ? olen : 0 ), '\0' );
    if ( olen > 0 )
    {
        WideCharToMultiByte( cp_to,
                             wflags,
                             wide.data(),
                             wsize,
                             &tmp[ 0 ],
                             olen,
                             nullptr,
                             nullptr );
    }
    out = std::move( tmp );
    return true;
}

#endif  // 平台分支

}  // namespace

const char* encodingName( TextEncoding enc )
{
    switch ( enc )
    {
        case TextEncoding::ASCII :
            return "ASCII";
        case TextEncoding::UTF8 :
            return "UTF-8";
        case TextEncoding::UTF8_BOM :
            return "UTF-8(BOM)";
        case TextEncoding::UTF16LE :
            return "UTF-16LE";
        case TextEncoding::UTF16BE :
            return "UTF-16BE";
        case TextEncoding::GBK :
            return "GBK";
        case TextEncoding::Latin1 :
            return "ISO-8859-1";
        case TextEncoding::Unknown :
        default :
            return "Unknown";
    }
}

TextEncoding detect( const char* data, size_t len )
{
    if ( data == nullptr || len == 0 )
    {
        return TextEncoding::Unknown;
    }

    // 1) BOM 嗅探
    const uint8_t b0 = static_cast<uint8_t>( data[ 0 ] );
    if ( len >= 3 && b0 == 0xEF && static_cast<uint8_t>( data[ 1 ] ) == 0xBB
         && static_cast<uint8_t>( data[ 2 ] ) == 0xBF )
    {
        return TextEncoding::UTF8_BOM;
    }
    if ( len >= 2 && b0 == 0xFF && static_cast<uint8_t>( data[ 1 ] ) == 0xFE )
    {
        return TextEncoding::UTF16LE;
    }
    if ( len >= 2 && b0 == 0xFE && static_cast<uint8_t>( data[ 1 ] ) == 0xFF )
    {
        return TextEncoding::UTF16BE;
    }

    // 2) 纯 ASCII（NUL 字节不属于文本，交由后续 UTF-16 启发式处理）
    bool all_ascii = true;
    for ( size_t i = 0; i < len; ++i )
    {
        const uint8_t b = static_cast<uint8_t>( data[ i ] );
        if ( b == 0 || b >= 0x80 )
        {
            all_ascii = false;
            break;
        }
    }
    if ( all_ascii )
    {
        return TextEncoding::ASCII;
    }

    // 3) 无 BOM UTF-16 启发式
    bool is_le = false;
    if ( utf16Scan( data, len, is_le ) )
    {
        return is_le ? TextEncoding::UTF16LE : TextEncoding::UTF16BE;
    }

    // 4) 严格 UTF-8 校验 + 内容特征（CJK / 拉丁区直接判 UTF-8）
    bool has_cjk          = false;
    bool all_latin        = false;
    const bool valid_utf8 = utf8Scan( data, len, has_cjk, all_latin );
    if ( valid_utf8 && ( has_cjk || all_latin ) )
    {
        return TextEncoding::UTF8;
    }

    // 5) GBK 双字节配对启发式
    if ( isValidGbk( data, len ) )
    {
        return TextEncoding::GBK;
    }

    // 6) 合法 UTF-8 兜底（内容特征不明显，如俄文/阿拉伯文等）
    if ( valid_utf8 )
    {
        return TextEncoding::UTF8;
    }

    // 7) 含 ≥0x80 字节 → Latin-1（Latin-1 与字节一一对应，恒可表示）
    return TextEncoding::Latin1;
}

TextEncoding detectFile( const std::string& path )
{
    std::ifstream ifs( path, std::ios::binary );
    if ( !ifs.is_open() )
    {
        return TextEncoding::Unknown;
    }
    std::vector<char> buf( k_probe_size );
    ifs.read( buf.data(), static_cast<std::streamsize>( buf.size() ) );
    const size_t got = static_cast<size_t>( ifs.gcount() );
    return detect( got > 0 ? buf.data() : nullptr, got );
}

bool convert( const std::string& in,
              std::string& out,
              TextEncoding from,
              TextEncoding to,
              std::string* err )
{
    out.clear();
    if ( err != nullptr )
    {
        err->clear();
    }

    if ( from == TextEncoding::Unknown || to == TextEncoding::Unknown )
    {
        if ( err != nullptr )
        {
            *err = "未知编码，无法转换";
        }
        return false;
    }

    // UTF8_BOM 一律按 UTF-8 处理（不剥离/不写入 BOM）
    if ( from == TextEncoding::UTF8_BOM )
    {
        from = TextEncoding::UTF8;
    }
    if ( to == TextEncoding::UTF8_BOM )
    {
        to = TextEncoding::UTF8;
    }

    if ( from == to )
    {
        out = in;
        return true;
    }

    // ASCII → 单字节系编码：字节流恒等
    if ( from == TextEncoding::ASCII
         && ( to == TextEncoding::UTF8 || to == TextEncoding::GBK
              || to == TextEncoding::Latin1 ) )
    {
        out = in;
        return true;
    }

    // Latin1 ↔ UTF8：纯手工实现，全平台可用（含 Android）
    if ( from == TextEncoding::Latin1 && to == TextEncoding::UTF8 )
    {
        return latin1ToUtf8( in, out, err );
    }
    if ( from == TextEncoding::UTF8 && to == TextEncoding::Latin1 )
    {
        return utf8ToLatin1( in, out, err );
    }

#if defined( _WIN32 )
    return convertWindows( in, out, from, to, err );
#elif defined( __ANDROID__ )
    (void)in;
    if ( err != nullptr )
    {
        *err = "Android 暂不支持该编码转换（bionic 无 iconv，仅支持 "
               "Latin1/ASCII 与 UTF-8 互转）";
    }
    return false;
#else
    return convertIconv( in, out, from, to, err );
#endif
}

}  // namespace yy
