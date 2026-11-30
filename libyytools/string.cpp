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
#include "yy/string.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdio.h>
#include <string.h>

namespace yy {

size_t stringSplit( StringList& tokens,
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

size_t stringSplitChar( StringList& tokens,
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

std::string_view getFileBaseName( const char* filename )
{
    std::string_view outstr( filename );
    auto index = outstr.find_last_of( "//" );
    auto name  = outstr.substr( index + 1 );
    return name;
}

std::string getSelfProcessName()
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

    return getFileBaseName( strProcessPath ).data();
    // return strProcessPath;  // strrchr(strProcessPath, '/');
}

bool contains( std::string_view str, std::string_view sub ) noexcept
{
    return str.find( sub ) != std::string_view::npos;
}

bool startsWith( std::string_view str, std::string_view prefix ) noexcept
{
    return str.size() >= prefix.size()
           && str.compare( 0, prefix.size(), prefix ) == 0;
}

bool endsWith( std::string_view str, std::string_view suffix ) noexcept
{
    return str.size() >= suffix.size()
           && str.compare( str.size() - suffix.size(), suffix.size(), suffix )
                  == 0;
}

size_t indexOf( std::string_view str,
                std::string_view sub,
                size_t pos ) noexcept
{
    return str.find( sub, pos );
}

size_t lastIndexOf( std::string_view str,
                    std::string_view sub,
                    size_t pos ) noexcept
{
    return str.rfind( sub, pos );
}

std::string replaceAll( std::string_view str,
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
 * @date    2026-11-26 16:19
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

StringList split( std::string_view str,
                  char delim,
                  size_t limit,
                  bool keep_empty )
{
    return splitImpl( str, std::string_view( &delim, 1 ), limit, keep_empty );
}

StringList split( std::string_view str,
                  std::string_view delim,
                  size_t limit,
                  bool keep_empty )
{
    return splitImpl( str, delim, limit, keep_empty );
}

std::string_view trim( std::string_view str, std::string_view chars ) noexcept
{
    const size_t begin = str.find_first_not_of( chars );
    if ( begin == std::string_view::npos )
    {
        return std::string_view();
    }
    const size_t end = str.find_last_not_of( chars );
    return str.substr( begin, end - begin + 1 );
}

std::string_view trimLeft( std::string_view str,
                           std::string_view chars ) noexcept
{
    const size_t begin = str.find_first_not_of( chars );
    return begin == std::string_view::npos ? std::string_view()
                                           : str.substr( begin );
}

std::string_view trimRight( std::string_view str,
                            std::string_view chars ) noexcept
{
    const size_t end = str.find_last_not_of( chars );
    return end == std::string_view::npos ? std::string_view()
                                         : str.substr( 0, end + 1 );
}

std::string padLeft( std::string_view str, size_t width, char pad )
{
    if ( str.size() >= width )
    {
        return std::string( str );
    }
    return std::string( width - str.size(), pad ) + std::string( str );
}

std::string padRight( std::string_view str, size_t width, char pad )
{
    if ( str.size() >= width )
    {
        return std::string( str );
    }
    return std::string( str ) + std::string( width - str.size(), pad );
}

std::string toLower( std::string_view str )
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

std::string toUpper( std::string_view str )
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

int toInt( std::string_view str, int default_val )
{
    const std::string_view s = trim( str );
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

double toDouble( std::string_view str, double default_val )
{
    const std::string_view s = trim( str );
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

}  // namespace yy
