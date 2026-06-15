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

#include <iostream>
#include <sstream>
#include <stdio.h>
#include <string.h>

namespace yy {

size_t StringSplit( StringList& tokens,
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

size_t StringSplitChar( StringList& tokens,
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

std::string_view GetFileBaseName( const char* filename )
{
    std::string_view outstr( filename );
    auto index = outstr.find_last_of( "//" );
    auto name  = outstr.substr( index + 1 );
    return name;
}

std::string GetSelfProcessName()
{
    const uint32_t size         = 1024;
    char strProcessPath[ size ] = { 0 };

#ifdef _WIN32
    // Windows: use GetModuleFileName to get the executable path
    DWORD len = GetModuleFileNameA( nullptr, strProcessPath, size );
    if ( len == 0 || len == size )
    {
        return {};
    }
#else
    // Linux: use /proc/self/exe to get the executable path
    if ( readlink( "/proc/self/exe", strProcessPath, size ) <= 0 )
    {
        return {};
    }
#endif

    return GetFileBaseName( strProcessPath ).data();
    // return strProcessPath;  // strrchr(strProcessPath, '/');
}

}  // namespace yy
