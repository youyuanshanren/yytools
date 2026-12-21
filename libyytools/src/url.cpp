/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   URL 解析/重组/百分号编解码实现（见 yy/url.h）
 * @file    url.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/url.h"

#include <cctype>
#include <cstdlib>

namespace yy {

namespace {

/// 单个十六进制字符 -> 数值（非法返回 -1）
int hexVal( char c )
{
    if ( c >= '0' && c <= '9' )
    {
        return c - '0';
    }
    if ( c >= 'a' && c <= 'f' )
    {
        return c - 'a' + 10;
    }
    if ( c >= 'A' && c <= 'F' )
    {
        return c - 'A' + 10;
    }
    return -1;
}

/// 字符是否为 RFC 3986 unreserved（无需编码）
bool isUnreserved( char c )
{
    return std::isalnum( static_cast<unsigned char>( c ) ) || c == '-'
           || c == '_' || c == '.' || c == '~';
}

std::string toLower( std::string s )
{
    for ( char& c : s )
    {
        c = static_cast<char>(
            std::tolower( static_cast<unsigned char>( c ) ) );
    }
    return s;
}

/// 把串按第一个分隔符切成两段
void splitFirst( const std::string& s,
                 char sep,
                 std::string& left,
                 std::string& right )
{
    size_t pos = s.find( sep );
    if ( pos == std::string::npos )
    {
        left = s;
        right.clear();
    }
    else
    {
        left  = s.substr( 0, pos );
        right = s.substr( pos + 1 );
    }
}

}  // namespace

std::string urlEncode( const std::string& s, bool encodeSlash )
{
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve( s.size() );
    for ( unsigned char c : s )
    {
        if ( isUnreserved( static_cast<char>( c ) )
             || ( !encodeSlash && c == '/' ) )
        {
            out.push_back( static_cast<char>( c ) );
        }
        else
        {
            out.push_back( '%' );
            out.push_back( kHex[ c >> 4 ] );
            out.push_back( kHex[ c & 0x0F ] );
        }
    }
    return out;
}

std::string urlDecode( const std::string& s, bool plusToSpace )
{
    std::string out;
    out.reserve( s.size() );
    for ( size_t i = 0; i < s.size(); ++i )
    {
        char c = s[ i ];
        if ( c == '%' && i + 2 < s.size() )
        {
            int hi = hexVal( s[ i + 1 ] );
            int lo = hexVal( s[ i + 2 ] );
            if ( hi >= 0 && lo >= 0 )
            {
                out.push_back( static_cast<char>( ( hi << 4 ) | lo ) );
                i += 2;
                continue;
            }
        }
        if ( plusToSpace && c == '+' )
        {
            out.push_back( ' ' );
        }
        else
        {
            out.push_back( c );
        }
    }
    return out;
}

std::string buildQuery( const std::map<std::string, std::string>& params )
{
    std::string out;
    bool first = true;
    for ( const auto& kv : params )
    {
        if ( !first )
        {
            out.push_back( '&' );
        }
        first = false;
        out += urlEncode( kv.first, true );
        out.push_back( '=' );
        out += urlEncode( kv.second, true );
    }
    return out;
}

std::map<std::string, std::string> parseQuery( const std::string& query )
{
    std::map<std::string, std::string> out;
    size_t start = 0;
    while ( start <= query.size() )
    {
        size_t amp       = query.find( '&', start );
        std::string pair = ( amp == std::string::npos )
                               ? query.substr( start )
                               : query.substr( start, amp - start );
        start = ( amp == std::string::npos ) ? query.size() + 1 : amp + 1;
        if ( pair.empty() )
        {
            continue;
        }
        // 去掉前导 '?'（允许整串以 '?' 开头）
        if ( pair[ 0 ] == '?' && pair.size() > 1 )
        {
            pair = pair.substr( 1 );
        }
        size_t eq     = pair.find( '=' );
        std::string k = ( eq == std::string::npos ) ? pair
                                                    : pair.substr( 0, eq );
        std::string v = ( eq == std::string::npos ) ? std::string()
                                                    : pair.substr( eq + 1 );
        out[ urlDecode( k, true ) ] = urlDecode( v, true );
    }
    return out;
}

Url parseUrl( const std::string& url )
{
    Url u;
    if ( url.empty() )
    {
        return u;
    }
    std::string s = url;

    // 1) fragment
    size_t hash = s.find( '#' );
    if ( hash != std::string::npos )
    {
        u.fragment = urlDecode( s.substr( hash + 1 ), false );
        s.erase( hash );
    }

    // 2) query
    size_t qmark = s.find( '?' );
    if ( qmark != std::string::npos )
    {
        u.query = s.substr( qmark + 1 );
        s.erase( qmark );
    }

    // 3) scheme + authority + path
    std::string authority;
    size_t scheme_sep = s.find( "://" );
    if ( scheme_sep != std::string::npos )
    {
        u.scheme         = toLower( s.substr( 0, scheme_sep ) );
        std::string rest = s.substr( scheme_sep + 3 );
        size_t slash     = rest.find( '/' );
        if ( slash == std::string::npos )
        {
            authority = rest;
            u.path.clear();
        }
        else
        {
            authority = rest.substr( 0, slash );
            u.path    = rest.substr( slash );
        }
    }
    else if ( s.size() >= 2 && s[ 0 ] == '/' && s[ 1 ] == '/' )
    {
        // 无 scheme 的 authority 形式：//host/path
        std::string rest = s.substr( 2 );
        size_t slash     = rest.find( '/' );
        if ( slash == std::string::npos )
        {
            authority = rest;
            u.path.clear();
        }
        else
        {
            authority = rest.substr( 0, slash );
            u.path    = rest.substr( slash );
        }
    }
    else
    {
        // 纯路径（相对或绝对）
        u.path = s;
    }

    // 4) 解析 authority：[userinfo@]host[:port]
    if ( !authority.empty() )
    {
        std::string userinfo;
        std::string hostport;
        size_t at = authority.rfind( '@' );  // 密码里可能含 '@'，取最后一个
        if ( at != std::string::npos )
        {
            userinfo = authority.substr( 0, at );
            hostport = authority.substr( at + 1 );
        }
        else
        {
            hostport = authority;
        }

        if ( !userinfo.empty() )
        {
            std::string u_part, p_part;
            splitFirst( userinfo, ':', u_part, p_part );
            u.user     = urlDecode( u_part, false );
            u.password = urlDecode( p_part, false );
        }

        if ( !hostport.empty() )
        {
            if ( hostport[ 0 ] == '[' )
            {
                // IPv6：[::1]:8080
                size_t br = hostport.find( ']' );
                if ( br != std::string::npos )
                {
                    u.host = hostport.substr( 1, br - 1 );
                    if ( br + 1 < hostport.size() && hostport[ br + 1 ] == ':' )
                    {
                        u.port = static_cast<uint16_t>( std::strtol(
                            hostport.c_str() + br + 2, nullptr, 10 ) );
                    }
                }
                else
                {
                    u.valid = false;
                    return u;
                }
            }
            else
            {
                // host[:port]，取最后一个冒号（兼容 IPv4/主机名）
                size_t colon = hostport.rfind( ':' );
                if ( colon != std::string::npos )
                {
                    u.host = hostport.substr( 0, colon );
                    u.port = static_cast<uint16_t>( std::strtol(
                        hostport.c_str() + colon + 1, nullptr, 10 ) );
                }
                else
                {
                    u.host = hostport;
                }
            }
        }
    }

    // 5) 解码 path（'+' 在 path 中为字面量）
    if ( !u.path.empty() )
    {
        u.path = urlDecode( u.path, false );
    }

    u.valid = !u.scheme.empty() || !u.host.empty() || !u.path.empty();
    return u;
}

std::string urlToString( const Url& u )
{
    std::string out;

    bool has_authority = !u.host.empty();
    if ( has_authority )
    {
        if ( !u.scheme.empty() )
        {
            out += u.scheme;
            out += "://";
        }
        else
        {
            out += "//";
        }
        if ( !u.user.empty() )
        {
            out += urlEncode( u.user, true );
            if ( !u.password.empty() )
            {
                out.push_back( ':' );
                out += urlEncode( u.password, true );
            }
            out.push_back( '@' );
        }
        // IPv6 主机加方括号
        if ( u.host.find( ':' ) != std::string::npos )
        {
            out.push_back( '[' );
            out += u.host;
            out.push_back( ']' );
        }
        else
        {
            out += u.host;
        }
        if ( u.port != 0 )
        {
            out.push_back( ':' );
            out += std::to_string( u.port );
        }
        out += urlEncode( u.path, false );
    }
    else
    {
        out += urlEncode( u.path, false );
    }

    if ( !u.query.empty() )
    {
        out.push_back( '?' );
        out += u.query;
    }
    if ( !u.fragment.empty() )
    {
        out.push_back( '#' );
        out += urlEncode( u.fragment, false );
    }
    return out;
}

}  // namespace yy
