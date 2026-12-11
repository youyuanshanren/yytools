/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   启动参数 flag 宏的实现（注册表 + 解析 + 帮助文本）
 * @file    flag.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 注册表用函数内静态对象，避免跨编译单元的静态初始化顺序问题；
 * - 解析复用 yy::CmdLineParser（argv[0] 为程序名，支持 -k=v / -k v / -k）；
 * - 类型转换失败只返回 false + err，不抛异常、不退出进程。
 ************************************************************************/
#include "yy/flag.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace yy {
namespace flag {

namespace {

/// 单个参数的注册信息
struct FlagInfo
{
    std::string name;
    char        type;
    void*       addr;
    std::string def;
    std::string help;
};

/************************************************************************
 * @brief   全局参数注册表（函数内静态对象，规避静态初始化顺序问题）
 * @return  注册表引用
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::vector<FlagInfo>& registry()
{
    static std::vector<FlagInfo> reg;
    return reg;
}

/************************************************************************
 * @brief   最近一次解析得到的位置参数
 * @return  位置参数列表引用
 * **********************************************************************
 * @remarks
 ************************************************************************/
StringList& argList()
{
    static StringList list;
    return list;
}

/************************************************************************
 * @brief   按名字查找注册信息
 * @param   name 参数名（不含前导 '-'）
 * @return  命中返回指针，未命中返回 nullptr
 * **********************************************************************
 * @remarks
 ************************************************************************/
const FlagInfo* findFlag( const std::string& name )
{
    for ( const auto& flag : registry() )
    {
        if ( flag.name == name )
        {
            return &flag;
        }
    }
    return nullptr;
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
 * @brief   类型标记转可读名字（用于帮助文本与错误信息）
 * @param   type 类型标记
 * @return  类型名字符串
 * **********************************************************************
 * @remarks
 ************************************************************************/
const char* typeName( char type )
{
    switch ( type )
    {
        case 'b' :
            return "bool";
        case 'i' :
            return "int32";
        case 'I' :
            return "int64";
        case 'u' :
            return "uint32";
        case 'U' :
            return "uint64";
        case 'd' :
            return "double";
        case 's' :
            return "string";
        default :
            return "unknown";
    }
}

/************************************************************************
 * @brief   写入错误信息
 * @param   err 输出指针（可为 nullptr）
 * @param   msg 错误信息
 * **********************************************************************
 * @remarks
 ************************************************************************/
void setError( std::string* err, const std::string& msg )
{
    if ( err != nullptr )
    {
        *err = msg;
    }
}

/************************************************************************
 * @brief   解析布尔值（1/0/true/false/yes/no/on/off，忽略大小写）
 * @param   value 输入字符串
 * @param   out   解析结果
 * @return  true 解析成功
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool parseBool( const std::string& value, bool& out )
{
    std::string lower;
    lower.reserve( value.size() );
    for ( const char c : value )
    {
        lower.push_back( static_cast<char>(
            std::tolower( static_cast<unsigned char>( c ) ) ) );
    }

    if ( lower == "1" || lower == "true" || lower == "yes"
         || lower == "on" )
    {
        out = true;
        return true;
    }
    if ( lower == "0" || lower == "false" || lower == "no"
         || lower == "off" )
    {
        out = false;
        return true;
    }
    return false;
}

/************************************************************************
 * @brief   严格解析整数（必须整串都是数字）
 * @tparam  T 整数类型
 * @param   value 输入字符串
 * @param   out   解析结果
 * @return  true 解析成功
 * **********************************************************************
 * @remarks 用 std::from_chars，C++17 起整数支持完整，不依赖 locale
 ************************************************************************/
template <typename T>
bool parseInteger( const std::string& value, T& out )
{
    if ( value.empty() )
    {
        return false;
    }
    const char* begin = value.data();
    const char* end   = begin + value.size();
    const auto  ret   = std::from_chars( begin, end, out );
    return ret.ec == std::errc() && ret.ptr == end;
}

/************************************************************************
 * @brief   严格解析双精度浮点（必须整串都被消费）
 * @param   value 输入字符串
 * @param   out   解析结果
 * @return  true 解析成功
 * **********************************************************************
 * @remarks 用 strtod 而非 from_chars，兼容 QNX GCC 8.3 缺浮点重载
 ************************************************************************/
bool parseDouble( const std::string& value, double& out )
{
    if ( value.empty() )
    {
        return false;
    }
    char* end = nullptr;
    out       = std::strtod( value.c_str(), &end );
    return end == value.c_str() + value.size();
}

/************************************************************************
 * @brief   按注册类型把字符串写入参数变量
 * @param   flag  参数注册信息
 * @param   value 输入字符串
 * @param   err   失败原因输出
 * @return  true 赋值成功
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool assign( const FlagInfo& flag, const std::string& value, std::string* err )
{
    switch ( flag.type )
    {
        case 'b' :
        {
            bool v = false;
            if ( parseBool( value, v ) )
            {
                *static_cast<bool*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 'i' :
        {
            std::int32_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::int32_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 'I' :
        {
            std::int64_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::int64_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 'u' :
        {
            std::uint32_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint32_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 'U' :
        {
            std::uint64_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint64_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 'd' :
        {
            double v = 0.0;
            if ( parseDouble( value, v ) )
            {
                *static_cast<double*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case 's' :
            *static_cast<std::string*>( flag.addr ) = value;
            return true;
        default :
            break;
    }

    setError( err, "invalid value for --" + flag.name + ": '" + value
                       + "' (expect " + typeName( flag.type ) + ")" );
    return false;
}

}  // namespace

Registrar::Registrar( const char* name,
                      char        type,
                      void*       addr,
                      const char* def,
                      const char* help )
{
    registry().push_back( FlagInfo { name ? name : "",
                                     type,
                                     addr,
                                     def ? def : "",
                                     help ? help : "" } );
}

char typeOf( const std::string& name )
{
    const FlagInfo* flag = findFlag( name );
    return flag ? flag->type : 0;
}

bool parse( int argc, const char* const* argv, std::string* err )
{
    if ( err != nullptr )
    {
        err->clear();
    }
    argList().clear();

    if ( ( argc <= 0 ) || ( argv == nullptr ) )
    {
        return true;
    }

    const CmdLineParser parser( argc, argv, &typeOf );

    // 未知参数：只允许 DEF_xxx 注册过的名字
    for ( const auto& key : parser.flags() )
    {
        if ( findFlag( stripDashes( key ) ) == nullptr )
        {
            setError( err, "unknown flag: " + key );
            return false;
        }
    }

    // 逐项赋值：-name / --name 两种写法都接受
    for ( const auto& flag : registry() )
    {
        const std::string* value = parser.find( "--" + flag.name );
        if ( value == nullptr )
        {
            value = parser.find( "-" + flag.name );
        }
        if ( value == nullptr )
        {
            continue;
        }
        if ( !assign( flag, *value, err ) )
        {
            return false;
        }
    }

    argList() = parser.args();
    return true;
}

std::string helpText()
{
    const StringList  cmd = CmdLineParser::getSysCmdline();
    const std::string exe =
        cmd.empty() ? std::string( "program" ) : cmd.front();

    std::vector<const FlagInfo*> flags;
    flags.reserve( registry().size() );
    for ( const auto& flag : registry() )
    {
        flags.push_back( &flag );
    }
    std::sort( flags.begin(),
               flags.end(),
               []( const FlagInfo* a, const FlagInfo* b )
               { return a->name < b->name; } );

    std::ostringstream os;
    os << "Usage: " << exe << " [options] [args]\n";
    if ( !flags.empty() )
    {
        os << "Options:\n";
    }
    for ( const auto* flag : flags )
    {
        os << "  -" << flag->name << ", --" << flag->name << "  ["
           << typeName( flag->type ) << ", default=" << flag->def << "]\n"
           << "      " << flag->help << "\n";
    }
    return os.str();
}

const StringList& args()
{
    return argList();
}

}  // namespace flag
}  // namespace yy
