/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   命令行参数解析器
 *          支持 "-k=v" / "-k v" / "-k" 三种写法（"-" 与 "--" 等价），
 *          提供按名查值、取位置参数、列出全部 flag、按类型取默认值
 *          等接口；另提供 as<T>() 泛型转换辅助。
 * @file cmd_line.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.1.1
 * @date    2023-04-21 15:59
 * **********************************************************************
 * @remarks
 * 用法示例：
 * @code
 *   int main( int argc, const char** argv )
 *   {
 *       YCmdLineParser args( argc, argv );
 *
 *       if ( args.has("-v") || args.has("--version") )
 *       {
 *           std::cout << args["0"] << "1.0.0" << __DATE__ << std::endl;
 *       }
 *
 *       if ( args.has("--depth") )
 *       {
 *           int depth = atoi( args["--depth"].c_str() );
 *           std::cout << "depth set to " << depth << std::endl;
 *       }
 *
 *       bool help        = args.getArg( false, "-h", "--help", "-?" );
 *       int version      = args.getArg( 0, "-v", "--version", "--show-version"
 * ); std::string file = args.getArg( "", "-f", "--file" );
 *
 *       int depth = YCmdLineParser::getSysDefaultCmdLine().getArg(
 *                        1, "-d", "--depth", "--max-depth" );
 *   }
 * @endcode
 *
 * 约定与注意事项：
 * - argv[0] 视为程序名，不参与参数解析；"--" 之后的 token 全部作为
 *   位置参数（args()），不参与 flag 解析。
 * - getArg( defaults, ... ) 依次尝试多个候选名，命中第一个即返回；
 *   全部未命中时返回 defaults。模板版会按 T 做类型转换，
 *   转换失败同样回落到 defaults。
 * - ArgTypeHint 回调用于告诉解析器哪些 flag 是布尔开关（不吞值），
 *   flag.h 的宏注册表即通过它接入；不传时按"下一个 token 不是 flag
 *   就视为该 flag 的值"处理。
 * - operator[] 查询不存在的键时返回**空字符串引用**，但不像
 *   std::map::operator[] 那样插入新项，查询无副作用；
 *   需要区分"存在但为空"与"不存在"时请用 find()。
 * - getSysDefaultCmdLine() 返回进程级共享的默认解析器（解析 main 的
 *   原始 argv），适合在无法传递参数的深层调用栈中读取启动参数。
 * - 本类非线程安全；多个线程共享同一个解析器实例需自行加锁。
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

/************************************************************************
 * @brief   参数类型提示回调
 * 入参为去掉前导 '-' 的 flag 名，返回类型标记：
 *   'b' 布尔开关（不吞下一个 token，除非下一个 token 是 0/1/true/false）；
 *   其它非 0 值 需要值（下一个 token 不以 '-' 开头时作为其值）；
 *   0   未知类型，按“下一个 token 不是 flag 即视为值”处理。
 * @remarks flag.h 的宏注册表通过该回调告诉解析器哪些参数是开关。
 ************************************************************************/
using ArgTypeHint = char ( * )( const std::string& name );

/**
 * @brief
 * @author yongliang.wang (youyuanshanren@163.com)
 * @date 2023-04-21 10:22
 * @remarks
 */
class YY_API YCmdLineParser
{
    DELETE_COPY_MOVE( YCmdLineParser )
    DATA_STRUCT_UNIQUE( YCmdLineParser )

public:
    ~YCmdLineParser();

    /************************************************************************
     * @brief   构造新的 YCmdLineParser 对象
     * @param   argc 输入参数数量
     * @param   argv 输入参数列表
     * @param   hint 参数类型提示（可为 nullptr），用于判定参数是否为布尔开关
     * **********************************************************************
     * @remarks argv[0] 视为程序名；支持 -k=v / -k v / -k 三种写法
     ************************************************************************/
    YCmdLineParser( int argc,
                    const char* const* argv,
                    ArgTypeHint hint = nullptr );

    /************************************************************************
     * @brief   构造新的 YCmdLineParser 对象
     * @param   cmd_list 输入参数列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit YCmdLineParser( const StringList& cmd_list );

    /************************************************************************
     * @brief   构造新的 YCmdLineParser 对象
     * @param   cmdline 输入参数列表
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit YCmdLineParser( const char* cmdline );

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
     * @param   key 参数名（含前导 '-'，如 "--depth"）
     * @return  const std::string&
     * **********************************************************************
     * @remarks 如果 key 不存在则返回空字符串；本接口不像 std::map::operator[]
     *          那样插入空项，查询无副作用
     ************************************************************************/
    const std::string& operator[]( const std::string& key ) const;

    /************************************************************************
     * @brief   查找参数值
     * @param   key 参数名（含前导 '-'）
     * @return  命中返回内部字符串指针，未命中返回 nullptr
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] const std::string* find( const std::string& key ) const;

    /************************************************************************
     * @brief   获取位置参数
     * @return  位置参数列表（不含程序名、不含 flag 及其值）
     * **********************************************************************
     * @remarks "--" 之后的 token 全部视为位置参数
     ************************************************************************/
    [[nodiscard]] const StringList& args() const;

    /************************************************************************
     * @brief   获取全部 flag 名
     * @return  以 '-' 开头的参数名列表（含前导 '-'）
     * **********************************************************************
     * @remarks 供上层校验未知参数；"--" 之后的 token 不计入
     ************************************************************************/
    [[nodiscard]] StringList flags() const;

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
        const std::string* value = find( argv );
        return value ? as<T>( *value ) : defaults;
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
     * @return  返回 const YCmdLineParser& 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static const YCmdLineParser& getSysDefaultCmdLine()
    {
        static YCmdLineParser const cmd( getSysCmdline() );
        return cmd;
    }

protected:
    /************************************************************************
     * @brief   从 argc/argv 形式的命令行参数中拆分键值对并存入内部映射
     * @param   argc 参数个数
     * @param   argv 参数指针数组
     * @param   hint 参数类型提示（可为 nullptr）
     * **********************************************************************
     * @remarks argv[0] 视为程序名；"-" 开头的数值（如 -8）按位置参数处理
     ************************************************************************/
    void _splitKeyValue( int argc, const char* const* argv, ArgTypeHint hint );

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
    // _cmdMap / _args 已下沉到 YCmdLineParserData（见 YCmdLine.cpp），
    // 本头只保留唯一指针 _pdata，隐藏实现细节并保持二进制兼容。
};
}  // namespace yy