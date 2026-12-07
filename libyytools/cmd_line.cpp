/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   #include <algorithm>
 * @file    cmd_line.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/cmd_line.h"

#ifdef _WIN32
#include <io.h>
//
#include <winsock2.h>
//
#include <shellapi.h>
#pragma comment( lib, "Shell32.lib" )
#endif

#ifndef _WIN32
#include <unistd.h>
#endif

// #include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include "yy/string.h"

namespace yy {

CmdLineParser::CmdLineParser( int argc, const char** argv )
{
    _splitKeyValue( argc, argv );
}

CmdLineParser::CmdLineParser( const StringList& cmd_list )
{
    _splitKeyValue( cmd_list );
}

CmdLineParser::CmdLineParser( const char* cmdline )
{
    _splitKeyValue( cmdline );
}

bool CmdLineParser::has( const std::string& opt ) const
{
    return _cmdMap.find( opt ) != _cmdMap.end();
}

size_t CmdLineParser::size() const
{
    auto i = 0;
    while ( has( std::to_string( i ) ) )
    {
        ++i;
    }
    return i;
}

std::string CmdLineParser::str() const
{
    std::stringstream ss;
    std::string sep;
    for ( const auto& it : _cmdMap )
    {
        ss << sep << it.first << "=" << it.second;
        sep = ',';
    }
    return ss.str();
}

std::string CmdLineParser::cmdLine() const
{
    std::stringstream cmd;
    std::string sep;
    // 拼接命令行参数
    // auto end = size();
    for ( size_t arg = 0, end = size(); arg < end; ++arg )
    {
        cmd << sep << _cmdMap.find( std::to_string( arg ) )->second;
        sep = ' ';
    }
    return cmd.str();
}

const uint32_t NAME_LEN = 32;

std::vector<std::string> CmdLineParser::getSysCmdline()
{
    std::vector<std::string> args;
    std::string arg;
#ifdef _WIN32
    int argc;
    auto* list = CommandLineToArgvW( GetCommandLineW(), &argc );
    if ( list )
    {
        for ( int i = 0; i < argc; ++i )
        {
            const wchar_t* wstr = list[ i ];
            int len             = WideCharToMultiByte(
                CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr );
            std::string str( len - 1, 0 );
            WideCharToMultiByte(
                CP_UTF8, 0, wstr, -1, &str[ 0 ], len, nullptr, nullptr );
            args.push_back( str );
        }
        LocalFree( list );
    }
#else
    const pid_t pid = getpid();

    char fname[ NAME_LEN ] = { 0 };
    auto size              = sprintf( fname, "/proc/%d/cmdline", pid );
    NO_USED( size );

    std::ifstream ifs( fname );
    if ( ifs.good() )
    {
        const std::stringstream ss;
        ifs >> ss.rdbuf();
        arg = ss.str();
    }

    auto end = arg.size();
    for ( uint32_t i = 0; i < end; ++i )
    {
        auto st = i;
        while ( i < arg.size() && arg[ i ] != '\0' )
        {
            ++i;
        }
        args.push_back( arg.substr( st, i - st ) );
    }
#endif
    return args;
}

const char* CmdLineParser::getArg( const char* defaults, const char* argv )
{
    return has( argv ) ? as<const char*>( _cmdMap[ argv ] ) : defaults;
}

void CmdLineParser::_splitKeyValue( const char* cmdline )
{
    if ( ( cmdline == nullptr ) || strlen( cmdline ) < 1 )
    {
        return;
    }

    StringList strList;
    stringSplit( strList, cmdline, " " );
    _splitKeyValue( strList );
}

void CmdLineParser::_splitKeyValue( const StringList& cmd_list )
{
    std::vector<const char*> argv;
    argv.reserve( cmd_list.size() );

    for ( const auto& it : cmd_list )
    {
        argv.push_back( it.c_str() );
    }
    _splitKeyValue( TO_INT( cmd_list.size() ), argv.data() );
}

void CmdLineParser::_splitKeyValue( int argc, const char** argv )
{
    // 重建参数向量
    std::vector<std::string> args( argc, std::string() );
    for ( int i = 0; i < argc; ++i )
    {
        args[ i ] = argv[ i ];
    }

    // 生成 key=value 与 key= 形式的参数
    for ( auto& it : args )
    {
        std::vector<std::string> tokens;
        auto size = stringSplit( tokens, it, "=" );

        if ( size == 3 && tokens[ 1 ] == "=" )
        {
            _cmdMap[ tokens[ 0 ] ] = tokens[ 2 ];
        }
        else if ( size == 2 && tokens[ 1 ] == "=" )
        {
            _cmdMap[ tokens[ 0 ] ] = "1";  // TODO(wyl): !
        }
        else if ( size == 1 && tokens[ 0 ] != argv[ 0 ] )
        {
            _cmdMap[ tokens[ 0 ] ] = "1";
        }
    }

    // 重新生成位置参数
    while ( ( argc-- ) != 0 )
    {
        _cmdMap[ std::to_string( argc ) ] = std::string( argv[ argc ] );
    }
}
}  // namespace yy
