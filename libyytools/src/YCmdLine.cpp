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
#include "yy/YCmdLine.h"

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
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include "yy/YString.h"

namespace yy {

/************************************************************************
 * @brief   YCmdLineParser 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 成员从 YCmdLine.h 下沉至此，头文件只见 unique_ptr<_pdata>，
 *          后续增删字段不再影响调用方二进制布局。
 ************************************************************************/
struct YCmdLineParserData
{
    DELETE_COPY_MOVE( YCmdLineParserData )

    YCmdLineParserData() = default;

    using CmdGroup = std::map<std::string, std::string>;

    CmdGroup _cmdMap;  ///< flag 名 -> 值（含位置参数 0..n-1）
    StringList _args;  ///< 位置参数（不含程序名与 flag）
};

YCmdLineParser::~YCmdLineParser() = default;

namespace {

/************************************************************************
 * @brief   判断 token 是否为 flag（"-" 开头的非数值、非单独的 "-"）
 * @param   tok 待判定的 token
 * @return  true 是 flag
 * **********************************************************************
 * @remarks -8 / -0.5 这类负数按位置参数处理，避免与短参数混淆
 ************************************************************************/
bool isFlagToken( const std::string& tok )
{
    if ( tok.size() < 2 || tok[ 0 ] != '-' )
    {
        return false;
    }
    const char c = tok[ 1 ];
    return !( c == '.' || ( c >= '0' && c <= '9' ) );
}

/************************************************************************
 * @brief   去掉 token 的前导 '-'
 * @param   tok 输入 token
 * @return  去掉前导 '-' 后的名字
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::string stripDashes( const std::string& tok )
{
    size_t i = 0;
    while ( i < tok.size() && tok[ i ] == '-' )
    {
        ++i;
    }
    return tok.substr( i );
}

/************************************************************************
 * @brief   判断 token 是否为布尔字面量（0/1/true/false，忽略大小写）
 * @param   tok 待判定的 token
 * @return  true 是布尔字面量
 * **********************************************************************
 * @remarks 用于 "bool 开关 + 显式值" 的写法：-v 0 / --verbose false
 ************************************************************************/
bool isBoolLiteral( const std::string& tok )
{
    std::string lower;
    lower.reserve( tok.size() );
    for ( const char c : tok )
    {
        lower.push_back( static_cast<char>(
            std::tolower( static_cast<unsigned char>( c ) ) ) );
    }
    return lower == "0" || lower == "1" || lower == "true" || lower == "false";
}

}  // namespace

YCmdLineParser::YCmdLineParser( int argc,
                                const char* const* argv,
                                ArgTypeHint hint )
    : DATA_NEW_UNIQUE( YCmdLineParser )
{
    _splitKeyValue( argc, argv, hint );
}

YCmdLineParser::YCmdLineParser( const StringList& cmd_list )
    : DATA_NEW_UNIQUE( YCmdLineParser )
{
    _splitKeyValue( cmd_list );
}

YCmdLineParser::YCmdLineParser( const char* cmdline )
    : DATA_NEW_UNIQUE( YCmdLineParser )
{
    _splitKeyValue( cmdline );
}

bool YCmdLineParser::has( const std::string& opt ) const
{
    return find( opt ) != nullptr;
}

const std::string& YCmdLineParser::operator[]( const std::string& key ) const
{
    static const std::string empty;
    const std::string* value = find( key );
    return value ? *value : empty;
}

const std::string* YCmdLineParser::find( const std::string& key ) const
{
    const auto it = _pdata->_cmdMap.find( key );
    return it == _pdata->_cmdMap.end() ? nullptr : &it->second;
}

const StringList& YCmdLineParser::args() const
{
    return _pdata->_args;
}

StringList YCmdLineParser::flags() const
{
    StringList out;
    for ( const auto& it : _pdata->_cmdMap )
    {
        if ( it.first.size() > 1 && it.first[ 0 ] == '-' )
        {
            out.push_back( it.first );
        }
    }
    return out;
}

size_t YCmdLineParser::size() const
{
    auto i = 0;
    while ( has( std::to_string( i ) ) )
    {
        ++i;
    }
    return i;
}

std::string YCmdLineParser::str() const
{
    std::stringstream ss;
    std::string sep;
    for ( const auto& it : _pdata->_cmdMap )
    {
        ss << sep << it.first << "=" << it.second;
        sep = ',';
    }
    return ss.str();
}

std::string YCmdLineParser::cmdLine() const
{
    std::stringstream cmd;
    std::string sep;
    // 拼接命令行参数
    // auto end = size();
    for ( size_t arg = 0, end = size(); arg < end; ++arg )
    {
        cmd << sep << _pdata->_cmdMap.find( std::to_string( arg ) )->second;
        sep = ' ';
    }
    return cmd.str();
}

const uint32_t NAME_LEN = 32;

std::vector<std::string> YCmdLineParser::getSysCmdline()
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

const char* YCmdLineParser::getArg( const char* defaults, const char* argv )
{
    const std::string* value = find( argv );
    return value ? as<const char*>( *value ) : defaults;
}

void YCmdLineParser::_splitKeyValue( const char* cmdline )
{
    if ( ( cmdline == nullptr ) || strlen( cmdline ) < 1 )
    {
        return;
    }

    StringList strList;
    // 用 stringSplitChar 而非 stringSplit：后者会把分隔符本身也塞进结果
    // （"a b" → ["a"," ","b"]），空格会被当成参数值
    YString::stringSplitChar( strList, cmdline, ' ' );
    _splitKeyValue( strList );
}

void YCmdLineParser::_splitKeyValue( const StringList& cmd_list )
{
    std::vector<const char*> argv;
    argv.reserve( cmd_list.size() );

    for ( const auto& it : cmd_list )
    {
        argv.push_back( it.c_str() );
    }
    _splitKeyValue( TO_INT( cmd_list.size() ), argv.data(), nullptr );
}

void YCmdLineParser::_splitKeyValue( int argc,
                                     const char* const* argv,
                                     ArgTypeHint hint )
{
    if ( ( argc <= 0 ) || ( argv == nullptr ) )
    {
        return;
    }

    // 完整命令行仍按位置存入 0..argc-1，保持 size() / cmdLine() 原有语义
    for ( int i = 0; i < argc; ++i )
    {
        _pdata->_cmdMap[ std::to_string( i ) ] = argv[ i ] ? argv[ i ] : "";
    }

    bool positionalOnly = false;
    for ( int i = 1; i < argc; ++i )
    {
        const std::string tok = argv[ i ] ? argv[ i ] : "";

        if ( positionalOnly )
        {
            _pdata->_args.push_back( tok );
            continue;
        }

        // "--" 之后的 token 全部视为位置参数
        if ( tok == "--" )
        {
            positionalOnly = true;
            continue;
        }

        if ( !isFlagToken( tok ) )
        {
            _pdata->_args.push_back( tok );
            continue;
        }

        // 只按第一个 '=' 切分，值里允许再出现 '='（--expr=a=b）
        const size_t eq = tok.find( '=' );
        const std::string name =
            ( eq == std::string::npos ) ? tok : tok.substr( 0, eq );
        std::string value;

        if ( eq != std::string::npos )
        {
            value = tok.substr( eq + 1 );  // 允许空值：--key=
        }
        else
        {
            const char type = hint ? hint( stripDashes( name ) ) : 0;
            const std::string next =
                ( i + 1 < argc && argv[ i + 1 ] ) ? argv[ i + 1 ] : "";
            const bool nextIsValue =
                ( i + 1 < argc )
                && ( ( type == 'b' ) ? isBoolLiteral( next )
                                     : !isFlagToken( next ) );

            if ( nextIsValue )
            {
                value = next;
                ++i;
            }
            else if ( ( type != 0 ) && ( type != 'b' ) )
            {
                value.clear();  // 需要值却没给：留给上层报“缺少/非法值”
            }
            else
            {
                value = "1";  // 裸开关：--debug
            }
        }

        _pdata->_cmdMap[ name ] = value;
    }
}
}  // namespace yy
