/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief 解析命令行参数
 * 例如:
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
 * @file cmd_line.h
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

/************************************************************************
 * @brief   将字符串按目标类型 T 解析转换
 * @tparam T 目标类型
 * @param   self 待转换的字符串
 * @return  转换后的目标类型值；解析失败时按 self 是否非空且不为 0/false 转换
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline T as( const std::string& self )
{
    T temp;
    return ( std::istringstream( self ) >> temp )
               ? temp
               : static_cast<T>( !self.empty() && ( self != "0" )
                                 && ( self != "false" ) );
}

template <>

/************************************************************************
 * @brief   将字符串转换为 char（单字符直接取首字符，否则按整数转换）
 * @param   self 待转换的字符串
 * @return  转换后的 char 值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<char>( self.at( 0 ) )
                            : static_cast<char>( as<int>( self ) );
}

template <>

/************************************************************************
 * @brief   将字符串转换为 signed char（单字符直接取首字符，否则按整数转换）
 * @param   self 待转换的字符串
 * @return  转换后的 signed char 值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline signed char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<signed char>( self.at( 0 ) )
                            : static_cast<signed char>( as<int>( self ) );
}

template <>

/************************************************************************
 * @brief   将字符串转换为 unsigned char（单字符直接取首字符，否则按整数转换）
 * @param   self 待转换的字符串
 * @return  转换后的 unsigned char 值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline unsigned char as( const std::string& self )
{
    return self.size() == 1 ? static_cast<unsigned char>( self.at( 0 ) )
                            : static_cast<unsigned char>( as<int>( self ) );
}

template <>

/************************************************************************
 * @brief   返回字符串内部的 C 风格指针
 * @param   self 待转换的字符串
 * @return  指向 self 内部缓冲的 const char*，生命周期随 self
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline const char* as( const std::string& self )
{
    return self.c_str();
}

template <>

/************************************************************************
 * @brief   将字符串转换为 std::string（直接返回自身）
 * @param   self 待转换的字符串
 * @return  self 的 std::string 副本
 * **********************************************************************
 * @remarks
 ************************************************************************/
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
     * @brief   构造新的 CmdLineParser 对象
     * @param   argc 输入参数数量
     * @param   argv 输入参数列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    CmdLineParser( int argc, const char** argv );

    /************************************************************************
     * @brief   构造新的 CmdLineParser 对象
     * @param   cmd_list 输入参数列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit CmdLineParser( const StringList& cmd_list );

    /************************************************************************
     * @brief   构造新的 CmdLineParser 对象
     * @param   cmdline 输入参数列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit CmdLineParser( const char* cmdline );

    /************************************************************************
     * @brief   判断是否包含指定
     * @param   opt 指定的参数名称
     * @return  true 包含 false 不包含
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool has( const std::string& opt ) const;

    /************************************************************************
     * @brief   获取参数数量
     * @return  返回 size_t 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] size_t size() const;

    /************************************************************************
     * @brief   获取命令行字符串
     * @return  返回 std::string 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::string str() const;

    /************************************************************************
     * @brief   获取完整的命令行字符串
     * @return  返回 std::string 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::string cmdLine() const;

    /************************************************************************
     * @brief   获取参数值
     * @param   key
     * @return  std::string&
     * **********************************************************************
     * @remarks 如果key不存在则返回空字符串
     ************************************************************************/
    std::string& operator[]( const std::string& key ) { return _cmdMap[ key ]; }

    /************************************************************************
     * @brief   获取参数值
     * @param   defaults
     * @param   argv
     * @return  返回 const char* 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    inline const char* getArg( const char* defaults, const char* argv );

    template <typename T>

    /************************************************************************
     * @brief   按参数名取值并转换为目标类型，不存在时取默认值
     * @tparam T 参数值类型
     * @param   defaults 参数不存在时的默认值
     * @param   argv 参数名
     * @return  命中参数按 T 转换后的值，否则返回 defaults
     * **********************************************************************
     * @remarks
     ************************************************************************/
    T getArg( const T& defaults, const char* argv )
    {
        return has( argv ) ? as<T>( _cmdMap[ argv ] ) : defaults;
    }

    template <typename T, typename... Args>

    /************************************************************************
     * @brief   依次尝试多个参数名，返回首个命中并转换为目标类型的值
     * @tparam T 参数值类型
     * @tparam Args 其余候选参数名类型
     * @param   defaults 全部未命中时的默认值
     * @param   arg0 首个候选参数名
     * @param   argv 其余候选参数名
     * @return  首个命中且不等于 defaults 的参数值，全部未命中返回 defaults
     * **********************************************************************
     * @remarks
     ************************************************************************/
    T getArg( const T& defaults, const char* arg0, Args... argv )
    {
        T temp = getArg<T>( defaults, arg0 );
        return temp == defaults ? getArg<T>( defaults, argv... ) : temp;
    }

    template <typename... Args>

    /************************************************************************
     * @brief   依次尝试多个参数名，返回首个命中的 C 字符串值
     * @tparam Args 其余候选参数名类型
     * @param   defaults 全部未命中时的默认值
     * @param   arg0 首个候选参数名
     * @param   argv 其余候选参数名
     * @return  首个命中且不等于 defaults 的参数值，全部未命中返回 defaults
     * **********************************************************************
     * @remarks
     ************************************************************************/
    const char* getArg( const char* defaults, const char* arg0, Args... argv )
    {
        const char* temp = getArg( defaults, arg0 );
        return temp == defaults ? getArg( defaults, argv... ) : temp;
    }

    /************************************************************************
     * @brief   获取当前进程的命令行参数
     * @return  返回 std::vector<std::string> 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static std::vector<std::string> getSysCmdline();

    /************************************************************************
     * @brief   获取以当前进程命令行参数为基础的命令行解析
     * @return  返回 const CmdLineParser& 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static const CmdLineParser& getSysDefaultCmdLine()
    {
        static CmdLineParser const cmd( getSysCmdline() );
        return cmd;
    }

protected:
    /************************************************************************
     * @brief   从 argc/argv 形式的命令行参数中拆分键值对并存入内部映射
     * @param   argc 参数个数
     * @param   argv 参数指针数组
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void _splitKeyValue( int argc, const char** argv );

    /************************************************************************
     * @brief   从命令行字符串中拆分键值对并存入内部映射
     * @param   cmdline 命令行字符串
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void _splitKeyValue( const char* cmdline );

    /************************************************************************
     * @brief   从字符串列表中拆分键值对并存入内部映射
     * @param   cmd_list 参数字符串列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void _splitKeyValue( const StringList& cmd_list );

private:
    using CmdGroup = std::map<std::string, std::string>;
    CmdGroup _cmdMap;
};
}  // namespace yy