/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief 解析命令行参数
 * etc:
 * int main( int argc, const char **argv ) {
 *     CmdLineParser args( argc, argv );
 *
 *     if( args.has("-v") || args.has("--version") ) {
 *         std::cout << args["0"] << "1.0.0" << __DATE__ << std::endl;
 *     }
 *
 *     if( args.has("--depth") ) {
 *         int depth = atoi( args["--depth"].c_str() );
 *         std::cout << "depth set to " << depth << std::endl;
 *     }
 *
 *     bool help = args.getArg( false, "-h", "--help", "-?" );
 *     int version = args.getArg( 0, "-v", "--version", "--show-version" );
 *     std::string file = args.getArg( "", "-f", "--file" );
 *
 *     int depth = CmdLineParser::getSysDefaultCmdLine().getArg( 1, "-d",
 *                      "--depth", "--max-depth");
 * @file    cmd_line.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.1.1
 * @date    2023-04-21 15:59
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once

#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

template <typename T>
inline T as( const std::string& self )
{
    T temp;
    return ( std::istringstream( self ) >> temp )
               ? temp
               : static_cast<T>( !self.empty() && ( self != "0" )
                                 && ( self != "false" ) );
}

template <>
inline char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<char>( self[ 0 ] )
                            : static_cast<char>( as<int>( self ) );
}

template <>
inline signed char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<signed char>( self[ 0 ] )
                            : static_cast<signed char>( as<int>( self ) );
}

template <>
inline unsigned char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<unsigned char>( self[ 0 ] )
                            : static_cast<unsigned char>( as<int>( self ) );
}

template <>
inline const char* as( const std::string& self )
{
    return self.c_str();
}

template <>
inline std::string as( const std::string& self )
{
    return self;
}

using StringList = std::vector<std::string>;

/**
 * @brief
 * @author yongliang.wang (youyuanshanren@163.com)
 * @date 2023-04-21 10:22
 * @remarks
 */
class YY_API CmdLineParser
{
    DELETE_COPY_MOVE( CmdLineParser )

public:
    ~CmdLineParser() = default;

    /************************************************************************
     * @brief   Construct a new Cmd Line Parser object
     * @param   argc 输入参数数量
     * @param   argv 输入参数列表
     * @date    2023-05-04 15:08
     * **********************************************************************
     * @remarks
     ************************************************************************/
    CmdLineParser( int argc, const char** argv );

    /************************************************************************
     * @brief   Construct a new Cmd Line Parser object
     * @param   cmd_list 输入参数列表
     * @date    2023-05-04 15:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit CmdLineParser( const StringList& cmd_list );

    /************************************************************************
     * @brief   Construct a new Cmd Line Parser object
     * @param   cmdline 输入参数列表
     * @date    2023-05-04 15:11
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit CmdLineParser( const char* cmdline );

    /************************************************************************
     * @brief   判断是否包含指定
     * @param   opt 指定的参数名称
     * @return  true 包含 false 不包含
     * @date    2023-05-04 15:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool has( const std::string& opt ) const;

    /************************************************************************
     * @brief   get size
     * @return  size_t
     * @date    2023-05-04 15:11
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] size_t size() const;

    /************************************************************************
     * @brief   获取命令行字符串
     * @return  std::string
     * @date    2023-05-04 15:13
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::string str() const;

    /************************************************************************
     * @brief
     * @return  std::string
     * @date    2023-05-04 15:13
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::string cmdLine() const;

    /************************************************************************
     * @brief   获取参数值
     * @param   key
     * @return  std::string&
     * @date    2023-05-04 15:13
     * **********************************************************************
     * @remarks 如果key不存在则返回空字符串
     ************************************************************************/
    std::string& operator[]( const std::string& key ) { return _cmdMap[ key ]; }

    /************************************************************************
     * @brief   获取参数值
     * @param   key
     * @return  std::string&
     * @date    2023-05-04 15:13
     * **********************************************************************
     * @remarks 如果key不存在则返回空字符串
     ************************************************************************/
    std::string& operator[]( std::string&& key ) { return _cmdMap[ key ]; }

    /************************************************************************
     * @brief   Get the Arg object
     * @param   defaults
     * @param   argv
     * @return  const char*
     * @date    2023-05-04 15:13
     * **********************************************************************
     * @remarks
     ************************************************************************/
    inline const char* getArg( const char* defaults, const char* argv );

    template <typename T>
    T getArg( const T& defaults, const char* argv )
    {
        return has( argv ) ? as<T>( _cmdMap[ argv ] ) : defaults;
    }

    template <typename T, typename... Args>
    T getArg( const T& defaults, const char* arg0, Args... argv )
    {
        T temp = getArg<T>( defaults, arg0 );
        return temp == defaults ? getArg<T>( defaults, argv... ) : temp;
    }

    template <typename... Args>
    const char* getArg( const char* defaults, const char* arg0, Args... argv )
    {
        const char* temp = getArg( defaults, arg0 );
        return temp == defaults ? getArg( defaults, argv... ) : temp;
    }

    /************************************************************************
     * @brief   获取当前进程的命令行参数
     * @return  std::vector<std::string>
     * @date    2023-05-04 15:09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static std::vector<std::string> getSysCmdline();

    /************************************************************************
     * @brief   获取以当前进程命令行参数为基础的命令行解析
     * @return  const CmdLineParser&
     * @date    2023-05-04 15:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static const CmdLineParser& getSysDefaultCmdLine()
    {
        static CmdLineParser const cmd( getSysCmdline() );
        return cmd;
    }

protected:
    void _splitKeyValue( int argc, const char** argv );

    void _splitKeyValue( const char* cmdline );

    void _splitKeyValue( const StringList& cmd_list );

private:
    using CmdGroup = std::map<std::string, std::string>;
    CmdGroup _cmdMap;
};
}  // namespace yy
