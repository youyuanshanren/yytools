/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    string.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:16
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/YString.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string_view>

namespace yy {

size_t YString::stringSplit( StringList& tokens,
                             const std::string& self,
                             const std::string& delimiters )
{
    std::string str;
    tokens.clear();
    for ( const auto& ch : self )
    {
        if ( delimiters.find_first_of( ch ) != std::string::npos )
        {
            if ( !str.empty() )
            {
                tokens.emplace_back( std::move( str ) );
                str = "";
            }
            tokens.emplace_back( std::string() + ch );
        }
        else
        {
            str += ch;
        }
    }
    return str.empty() ? tokens.size()
                       : ( tokens.push_back( str ), tokens.size() );
}

size_t YString::stringSplitChar( StringList& tokens,
                                 const std::string& self,
                                 char delim )
{
    tokens.clear();
    std::istringstream iss( self );
    std::string tmp;
    while ( getline( iss, tmp, delim ) )
    {
        if ( !tmp.empty() )
        {
            tokens.emplace_back( std::move( tmp ) );
        }
    }
    return tokens.size();
}

std::string_view YString::getFileBaseName( const char* filename )
{
    std::string_view outstr( filename );
    auto index = outstr.find_last_of( "//" );
    auto name  = outstr.substr( index + 1 );
    return name;
}

std::string YString::getSelfProcessName()
{
    const uint32_t size         = 1024;
    char strProcessPath[ size ] = { 0 };

#ifdef _WIN32
    // Windows：使用 GetModuleFileName 获取可执行文件路径
    DWORD len = GetModuleFileNameA( nullptr, strProcessPath, size );
    if ( len == 0 || len == size )
    {
        return {};
    }
#else
    // Linux：使用 /proc/self/exe 获取可执行文件路径
    if ( readlink( "/proc/self/exe", strProcessPath, size ) <= 0 )
    {
        return {};
    }
#endif

    return YString::getFileBaseName( strProcessPath ).data();
    // return strProcessPath;  // strrchr(strProcessPath, '/');
}

bool YString::contains( std::string_view str, std::string_view sub ) noexcept
{
    return str.find( sub ) != std::string_view::npos;
}

bool YString::startsWith( std::string_view str,
                          std::string_view prefix ) noexcept
{
    return str.size() >= prefix.size()
           && str.compare( 0, prefix.size(), prefix ) == 0;
}

bool YString::endsWith( std::string_view str, std::string_view suffix ) noexcept
{
    return str.size() >= suffix.size()
           && str.compare( str.size() - suffix.size(), suffix.size(), suffix )
                  == 0;
}

size_t YString::indexOf( std::string_view str,
                         std::string_view sub,
                         size_t pos ) noexcept
{
    return str.find( sub, pos );
}

size_t YString::lastIndexOf( std::string_view str,
                             std::string_view sub,
                             size_t pos ) noexcept
{
    return str.rfind( sub, pos );
}

std::string YString::replaceAll( std::string_view str,
                                 std::string_view from,
                                 std::string_view to )
{
    if ( from.empty() || from == to )
    {
        return std::string( str );
    }

    std::string out;
    out.reserve( str.size() );
    size_t pos = 0;
    while ( true )
    {
        const size_t hit = str.find( from, pos );
        if ( hit == std::string_view::npos )
        {
            const std::string_view rest = str.substr( pos );
            out.append( rest.data(), rest.size() );
            break;
        }
        const std::string_view seg = str.substr( pos, hit - pos );
        out.append( seg.data(), seg.size() );
        out.append( to.data(), to.size() );
        pos = hit + from.size();
    }
    return out;
}

namespace {

/************************************************************************
 * @brief   split 内部实现（单字符/多字符分隔符统一处理）
 * @param   str
 * @param   delim      完整匹配的分隔符
 * @param   limit      最大段数；0 表示不限
 * @param   keep_empty 是否保留空段
 * @return  StringList
 * **********************************************************************
 * @remarks
 ************************************************************************/
StringList splitImpl( std::string_view str,
                      std::string_view delim,
                      size_t limit,
                      bool keep_empty )
{
    StringList out;
    if ( delim.empty() )
    {
        out.emplace_back( str.data(), str.size() );
        return out;
    }

    // 允许的切割次数 = limit - 1（limit=0 表示不限）
    size_t cuts_left = ( limit > 0 ) ? limit - 1 : std::string_view::npos;
    size_t start     = 0;
    while ( true )
    {
        if ( cuts_left == 0 )
        {
            const std::string_view rest = str.substr( start );
            if ( keep_empty || !rest.empty() )
            {
                out.emplace_back( rest.data(), rest.size() );
            }
            break;
        }

        const size_t pos = str.find( delim, start );
        if ( pos == std::string_view::npos )
        {
            const std::string_view rest = str.substr( start );
            if ( keep_empty || !rest.empty() )
            {
                out.emplace_back( rest.data(), rest.size() );
            }
            break;
        }

        const std::string_view seg = str.substr( start, pos - start );
        if ( keep_empty || !seg.empty() )
        {
            out.emplace_back( seg.data(), seg.size() );
        }
        if ( cuts_left != std::string_view::npos )
        {
            --cuts_left;
        }
        start = pos + delim.size();
    }
    return out;
}

}  // namespace

StringList YString::split( std::string_view str,
                           char delim,
                           size_t limit,
                           bool keep_empty )
{
    return splitImpl( str, std::string_view( &delim, 1 ), limit, keep_empty );
}

StringList YString::split( std::string_view str,
                           std::string_view delim,
                           size_t limit,
                           bool keep_empty )
{
    return splitImpl( str, delim, limit, keep_empty );
}

std::string_view YString::trim( std::string_view str,
                                std::string_view chars ) noexcept
{
    const size_t begin = str.find_first_not_of( chars );
    if ( begin == std::string_view::npos )
    {
        return std::string_view();
    }
    const size_t end = str.find_last_not_of( chars );
    return str.substr( begin, end - begin + 1 );
}

std::string_view YString::trimLeft( std::string_view str,
                                    std::string_view chars ) noexcept
{
    const size_t begin = str.find_first_not_of( chars );
    return begin == std::string_view::npos ? std::string_view()
                                           : str.substr( begin );
}

std::string_view YString::trimRight( std::string_view str,
                                     std::string_view chars ) noexcept
{
    const size_t end = str.find_last_not_of( chars );
    return end == std::string_view::npos ? std::string_view()
                                         : str.substr( 0, end + 1 );
}

std::string YString::padLeft( std::string_view str, size_t width, char pad )
{
    if ( str.size() >= width )
    {
        return std::string( str );
    }
    return std::string( width - str.size(), pad ) + std::string( str );
}

std::string YString::padRight( std::string_view str, size_t width, char pad )
{
    if ( str.size() >= width )
    {
        return std::string( str );
    }
    return std::string( str ) + std::string( width - str.size(), pad );
}

std::string YString::toLower( std::string_view str )
{
    std::string out( str );
    for ( auto& c : out )
    {
        const unsigned char u = static_cast<unsigned char>( c );
        if ( u >= 'A' && u <= 'Z' )
        {
            c = static_cast<char>( u - 'A' + 'a' );
        }
    }
    return out;
}

std::string YString::toUpper( std::string_view str )
{
    std::string out( str );
    for ( auto& c : out )
    {
        const unsigned char u = static_cast<unsigned char>( c );
        if ( u >= 'a' && u <= 'z' )
        {
            c = static_cast<char>( u - 'a' + 'A' );
        }
    }
    return out;
}

int YString::toInt( std::string_view str, int default_val )
{
    const std::string_view s = YString::trim( str );
    if ( s.empty() )
    {
        return default_val;
    }
    const std::string buf( s );
    char* end    = nullptr;
    errno        = 0;
    const long v = std::strtol( buf.c_str(), &end, 10 );
    if ( end != buf.c_str() + buf.size() || errno == ERANGE
         || v < static_cast<long>( std::numeric_limits<int>::min() )
         || v > static_cast<long>( std::numeric_limits<int>::max() ) )
    {
        return default_val;
    }
    return static_cast<int>( v );
}

double YString::toDouble( std::string_view str, double default_val )
{
    const std::string_view s = YString::trim( str );
    if ( s.empty() )
    {
        return default_val;
    }
    const std::string buf( s );
    char* end      = nullptr;
    errno          = 0;
    const double v = std::strtod( buf.c_str(), &end );
    if ( end != buf.c_str() + buf.size() || errno == ERANGE )
    {
        return default_val;
    }
    return v;
}

namespace {

/// 按 UTF-8 追加一个码点；非法码点（代理区 / 超范围）返回 false 且不写入
bool appendUtf8( std::string& out, uint32_t cp )
{
    if ( cp > 0x10FFFFu || ( cp >= 0xD800u && cp <= 0xDFFFu ) )
    {
        return false;
    }
    if ( cp < 0x80u )
    {
        out.push_back( static_cast<char>( cp ) );
    }
    else if ( cp < 0x800u )
    {
        out.push_back( static_cast<char>( 0xC0u | ( cp >> 6 ) ) );
        out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
    }
    else if ( cp < 0x10000u )
    {
        out.push_back( static_cast<char>( 0xE0u | ( cp >> 12 ) ) );
        out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
        out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
    }
    else
    {
        out.push_back( static_cast<char>( 0xF0u | ( cp >> 18 ) ) );
        out.push_back( static_cast<char>( 0x80u | ( ( cp >> 12 ) & 0x3Fu ) ) );
        out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
        out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
    }
    return true;
}

/// XML 1.0 允许的字符（不含代理区与 0xFFFE/0xFFFF）
bool isXmlChar( uint32_t cp )
{
    return cp == 0x09u || cp == 0x0Au || cp == 0x0Du
           || ( cp >= 0x20u && cp <= 0xD7FFu )
           || ( cp >= 0xE000u && cp <= 0xFFFDu )
           || ( cp >= 0x10000u && cp <= 0x10FFFFu );
}

/// 尝试从 s[pos]（'&'）开始解析一个实体，成功时 pos 移到 ';' 之后
bool decodeEntity( std::string_view s, size_t& pos, uint32_t& cp )
{
    const size_t semi = s.find( ';', pos + 1 );
    if ( semi == std::string_view::npos || semi - pos > 12 )
    {
        return false;
    }
    const std::string_view name = s.substr( pos + 1, semi - pos - 1 );
    if ( name.empty() )
    {
        return false;
    }
    if ( name == "amp" )
    {
        cp = static_cast<uint32_t>( '&' );
    }
    else if ( name == "lt" )
    {
        cp = static_cast<uint32_t>( '<' );
    }
    else if ( name == "gt" )
    {
        cp = static_cast<uint32_t>( '>' );
    }
    else if ( name == "quot" )
    {
        cp = static_cast<uint32_t>( '"' );
    }
    else if ( name == "apos" )
    {
        cp = static_cast<uint32_t>( '\'' );
    }
    else if ( name[ 0 ] == '#' )
    {
        bool hex = false;
        size_t i = 1;
        if ( name.size() > 1 && ( name[ 1 ] == 'x' || name[ 1 ] == 'X' ) )
        {
            hex = true;
            i   = 2;
        }
        if ( i >= name.size() )
        {
            return false;
        }
        uint32_t v = 0;
        for ( ; i < name.size(); ++i )
        {
            const char c = name[ i ];
            int d        = -1;
            if ( c >= '0' && c <= '9' )
            {
                d = c - '0';
            }
            else if ( hex && c >= 'a' && c <= 'f' )
            {
                d = c - 'a' + 10;
            }
            else if ( hex && c >= 'A' && c <= 'F' )
            {
                d = c - 'A' + 10;
            }
            else
            {
                return false;
            }
            v = v * ( hex ? 16u : 10u ) + static_cast<uint32_t>( d );
            if ( v > 0x10FFFFu )
            {
                return false;
            }
        }
        cp = v;
    }
    else
    {
        return false;
    }
    pos = semi + 1;
    return true;
}

}  // namespace

std::string YString::htmlEscape( std::string_view str )
{
    std::string out;
    out.reserve( str.size() );
    for ( const char c : str )
    {
        switch ( c )
        {
            case '&' :
                out += "&amp;";
                break;
            case '<' :
                out += "&lt;";
                break;
            case '>' :
                out += "&gt;";
                break;
            case '"' :
                out += "&quot;";
                break;
            case '\'' :
                out += "&#39;";
                break;
            default :
                out.push_back( c );
                break;
        }
    }
    return out;
}

std::string YString::htmlUnescape( std::string_view str )
{
    std::string out;
    out.reserve( str.size() );
    for ( size_t i = 0; i < str.size(); )
    {
        if ( str[ i ] == '&' )
        {
            size_t pos  = i;
            uint32_t cp = 0;
            // &#0; 之类不可写出的码点保持原样，不做替换
            if ( decodeEntity( str, pos, cp ) && cp != 0
                 && appendUtf8( out, cp ) )
            {
                i = pos;
                continue;
            }
        }
        out.push_back( str[ i ] );
        ++i;
    }
    return out;
}

std::string YString::xmlEscape( std::string_view str )
{
    std::string out;
    out.reserve( str.size() );
    for ( const char c : str )
    {
        const uint32_t u = static_cast<uint8_t>( c );
        if ( u < 0x20u && u != 0x09u && u != 0x0Au && u != 0x0Du )
        {
            continue;  // XML 1.0 非法控制字符，直接丢弃
        }
        switch ( c )
        {
            case '&' :
                out += "&amp;";
                break;
            case '<' :
                out += "&lt;";
                break;
            case '>' :
                out += "&gt;";
                break;
            case '"' :
                out += "&quot;";
                break;
            case '\'' :
                out += "&apos;";
                break;
            default :
                out.push_back( c );
                break;
        }
    }
    return out;
}

std::string YString::xmlUnescape( std::string_view str )
{
    std::string out;
    out.reserve( str.size() );
    for ( size_t i = 0; i < str.size(); )
    {
        if ( str[ i ] == '&' )
        {
            size_t pos  = i;
            uint32_t cp = 0;
            if ( decodeEntity( str, pos, cp ) )
            {
                i = pos;
                if ( cp != 0 && isXmlChar( cp ) )
                {
                    appendUtf8( out, cp );
                }
                continue;  // 非法字符的实体整体丢弃（含分号）
            }
        }
        const uint32_t u = static_cast<uint8_t>( str[ i ] );
        if ( u >= 0x20u || u == 0x09u || u == 0x0Au || u == 0x0Du )
        {
            out.push_back( str[ i ] );
        }
        ++i;
    }
    return out;
}

std::string shellQuote( std::string_view str )
{
    std::string out;
    out.reserve( str.size() + 2 );
    out.push_back( '\'' );
    for ( const char c : str )
    {
        if ( c == '\'' )
        {
            out += "'\\''";  // 闭合 -> 转义单引号 -> 重新开启
        }
        else
        {
            out.push_back( c );
        }
    }
    out.push_back( '\'' );
    return out;
}

std::string shellEscape( std::string_view str, YShellFlavor flavor )
{
    if ( flavor == YShellFlavor::Posix )
    {
        return shellQuote( str );
    }
    std::string out;
    out.reserve( str.size() + 2 );
    out.push_back( '"' );
    for ( const char c : str )
    {
        if ( c == '"' )
        {
            out += "\\\"";
        }
        else if ( c == '%' )
        {
            out += "%%";  // cmd.exe 即使加引号也会展开 %VAR%
        }
        else
        {
            out.push_back( c );
        }
    }
    out.push_back( '"' );
    return out;
}

/************************************************************************
 * @brief   YStringMatcher 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 模式串与 BMH 跳表下沉至此，头文件只见 unique_ptr<_pdata>。
 ************************************************************************/
struct YStringMatcherData
{
    YStringMatcherData() = default;

    explicit YStringMatcherData( std::string_view pattern )
        : _pattern( pattern )
    {
        buildSkip();
    }

    explicit YStringMatcherData( const YStringMatcherData& other )
        : _pattern( other._pattern )
    {
        buildSkipFrom( other );
    }

    explicit YStringMatcherData( YStringMatcherData&& other ) noexcept
        : _pattern( std::move( other._pattern ) )
    {
        std::copy( std::begin( other._skip ),
                   std::end( other._skip ),
                   std::begin( _skip ) );
        std::fill( std::begin( other._skip ),
                   std::end( other._skip ),
                   static_cast<size_t>( 0 ) );
    }

    void buildSkip()
    {
        const size_t m = _pattern.size();
        // 默认位移 = 模式长度（坏字符不在模式中时整段后移）
        for ( size_t c = 0; c < 256; ++c )
        {
            _skip[ c ] = m;
        }
        // 逐字节记录最后一次出现的下标：位移 = m - 1 - last_idx
        // 末位不参与（Horspool 约定）
        for ( size_t i = 0; i + 1 < m; ++i )
        {
            const auto c = static_cast<uint8_t>( _pattern[ i ] );
            _skip[ c ]   = m - 1 - i;
        }
    }

    void buildSkipFrom( const YStringMatcherData& other )
    {
        std::copy( std::begin( other._skip ),
                   std::end( other._skip ),
                   std::begin( _skip ) );
    }

    std::string _pattern;
    size_t _skip[ 256 ] {};
};

YStringMatcher::YStringMatcher( std::string_view pattern ) noexcept
    : DATA_INIT_UNIQUE( YStringMatcher, pattern )
{
}

YStringMatcher::YStringMatcher( const YStringMatcher& other )
    : _pdata( std::make_unique<YStringMatcherData>( *other._pdata ) )
{
}

YStringMatcher& YStringMatcher::operator=( const YStringMatcher& other )
{
    if ( this != &other )
    {
        _pdata = std::make_unique<YStringMatcherData>( *other._pdata );
    }
    return *this;
}

YStringMatcher::YStringMatcher( YStringMatcher&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YStringMatcherData>();
}

YStringMatcher& YStringMatcher::operator=( YStringMatcher&& other ) noexcept
{
    if ( this != &other )
    {
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YStringMatcherData>();
    }
    return *this;
}

YStringMatcher::~YStringMatcher() = default;

size_t YStringMatcher::indexIn( std::string_view text,
                                size_t from ) const noexcept
{
    const size_t m = _pdata->_pattern.size();
    if ( m == 0 )
    {
        return from <= text.size() ? from : std::string_view::npos;
    }
    if ( from > text.size() || m > text.size() - from )
    {
        return std::string_view::npos;
    }

    // Horspool：窗口右端 i 从 from + m - 1 开始，逐字节比对窗口 [i-m+1, i]
    size_t i = from + m - 1;
    while ( i < text.size() )
    {
        size_t j = 0;
        while ( j < m && text[ i - ( m - 1 ) + j ] == _pdata->_pattern[ j ] )
        {
            ++j;
        }
        if ( j == m )
        {
            return i - m + 1;
        }
        const auto bad = static_cast<uint8_t>( text[ i ] );
        i += _pdata->_skip[ bad ];
    }
    return std::string_view::npos;
}

std::string_view YStringMatcher::pattern() const noexcept
{
    return _pdata->_pattern;
}

}  // namespace yy
