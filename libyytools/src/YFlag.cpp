/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   启动参数 flag 宏的实现（注册表 + 解析 + 帮助文本）
 * @file    flag.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.2
 * @date    2026-12-16
 * **********************************************************************
 * @remarks
 * - 注册表用函数内静态对象，避免跨编译单元的静态初始化顺序问题；
 * - 解析复用 yy::YCmdLineParser（argv[0] 为程序名，支持 -k=v / -k v / -k）；
 * - DEF_xxx 用字符类型标记（b/i/I/u/U/d/s），DEF_FIELD 用 FieldKind 推导，
 *   两套注册信息合并进同一张 FlagInfo 表，parse/helpText 共用；
 * - 类型转换失败只返回 false + err，不抛异常、不退出进程。
 ************************************************************************/
#include "yy/YFlag.h"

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
    std::string name;                  ///< 参数名（不含前导 '-'）
    std::vector<std::string> aliases;  ///< 别名列表（不含前导 '-'）
    unsigned char type;                ///< 类型标记：b/i/I/u/U/d/s（DEF_xxx）
                         ///< 或 detail::FieldKind 数值（DEF_FIELD）
                         ///< 用 unsigned char：x86-64 上 char 为
                         ///< signed，kUInt64/kDouble/kString 等
                         ///< 128~131 会溢出被 GCC 丢弃 case 标签
    void* addr;        ///< 参数变量地址
    std::string def;   ///< 默认值的字符串形式（帮助文本用，可空）
    std::string help;  ///< 参数说明
};

/// 最近一次解析得到的位置参数
StringList& argList()
{
    static StringList list;
    return list;
}

/// 全局参数注册表（函数内静态对象，规避静态初始化顺序问题）
std::vector<FlagInfo>& registry()
{
    static std::vector<FlagInfo> reg;
    return reg;
}

/// 把单个名字（主名）登记到全局注册表
void pushFlag( const std::string& name,
               unsigned char type,
               void* addr,
               const std::string& def,
               const std::string& help )
{
    registry().push_back( FlagInfo { name, {}, type, addr, def, help } );
}

/// 按名字查找注册信息（主名或别名都命中同一条目）
const FlagInfo* findFlag( const std::string& name )
{
    for ( const auto& flag : registry() )
    {
        if ( flag.name == name )
        {
            return &flag;
        }
        for ( const auto& alias : flag.aliases )
        {
            if ( alias == name )
            {
                return &flag;
            }
        }
    }
    return nullptr;
}

/// 去掉 token 的前导 '-'
std::string stripDashes( const std::string& tok )
{
    size_t i = 0;
    while ( i < tok.size() && tok[ i ] == '-' )
    {
        ++i;
    }
    return tok.substr( i );
}

/// 类型标记转可读名字（用于帮助文本与错误信息）
const char* typeName( unsigned char type )
{
    switch ( type )
    {
        case 'b' :
        case detail::kBool :
            return "bool";
        case 'i' :
        case detail::kInt8 :
        case detail::kInt16 :
        case detail::kInt32 :
        case detail::kInt64 :
        case detail::kUInt8 :
        case detail::kUInt16 :
        case detail::kUInt32 :
        case detail::kUInt64 :
            return "int";
        case 'd' :
        case detail::kDouble :
            return "double";
        case detail::kFloat :
            return "float";
        case 's' :
        case detail::kString :
            return "string";
        default :
            return "unknown";
    }
}

/// 写入错误信息
void setError( std::string* err, const std::string& msg )
{
    if ( err != nullptr )
    {
        *err = msg;
    }
}

/// 解析布尔值（1/0/true/false/yes/no/on/off，忽略大小写）
bool parseBool( const std::string& value, bool& out )
{
    std::string lower;
    lower.reserve( value.size() );
    for ( const char c : value )
    {
        lower.push_back( static_cast<char>(
            std::tolower( static_cast<unsigned char>( c ) ) ) );
    }

    if ( lower == "1" || lower == "true" || lower == "yes" || lower == "on" )
    {
        out = true;
        return true;
    }
    if ( lower == "0" || lower == "false" || lower == "no" || lower == "off" )
    {
        out = false;
        return true;
    }
    return false;
}

/// 严格解析整数（必须整串都是数字）
/// 用 std::from_chars，C++17 起整数支持完整，不依赖 locale
template <typename T>
bool parseInteger( const std::string& value, T& out )
{
    if ( value.empty() )
    {
        return false;
    }
    const char* begin = value.data();
    const char* end   = begin + value.size();
    const auto ret    = std::from_chars( begin, end, out );
    return ret.ec == std::errc() && ret.ptr == end;
}

/// 严格解析双精度浮点（必须整串都被消费）
/// 用 strtod 而非 from_chars，兼容 QNX GCC 8.3 缺浮点重载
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

/// 严格解析单精度浮点（必须整串都被消费）
bool parseFloat( const std::string& value, float& out )
{
    if ( value.empty() )
    {
        return false;
    }
    char* end = nullptr;
    out       = std::strtof( value.c_str(), &end );
    return end == value.c_str() + value.size();
}

}  // namespace

YRegistrar::YRegistrar( const char* name,
                        char type,
                        void* addr,
                        const char* def,
                        const char* help )
{
    pushFlag( name ? name : "", type, addr, def ? def : "", help ? help : "" );
}

template <typename T>
YFieldRegistrar<T>::YFieldRegistrar( const char* name,
                                     const std::vector<std::string>& aliases,
                                     T* addr,
                                     const char* help )
{
    static_assert( detail::fieldKindOf<T>() != detail::kUnknown,
                   "DEF_FIELD: unsupported member type" );
    // std::string 大小不限，其余类型（bool/整数/浮点）限 8 字节
    static_assert( std::is_same_v<T, std::string> || sizeof( T ) <= 8,
                   "DEF_FIELD: member type wider than 8 bytes" );

    const unsigned char type =
        static_cast<unsigned char>( detail::fieldKindOf<T>() );

    // 默认值快照：构造时把成员当前值拷贝成字符串，供帮助文本展示
    // （DEF_FIELD 的默认值来自结构体声明处的初始化，注册时已生效）
    std::string def;
    {
        std::ostringstream os;
        if constexpr ( std::is_same_v<T, bool> )
        {
            os << ( *addr ? "true" : "false" );
        }
        else if constexpr ( std::is_same_v<T, std::string> )
        {
            os << *addr;
        }
        else if constexpr ( std::is_floating_point_v<T> )
        {
            os << *addr;
        }
        else
        {
            os << static_cast<long long>( *addr );
        }
        def = os.str();
    }

    pushFlag( name ? name : "", type, addr, def, help ? help : "" );
    // 别名记录在主名条目的 aliases 列表上（不再单独注册条目），
    // findFlag 同时查主名与别名，helpText 也按主名去重展示
    if ( !registry().empty() )
    {
        registry().back().aliases = aliases;
    }
}

template class YFieldRegistrar<bool>;
template class YFieldRegistrar<char>;
template class YFieldRegistrar<signed char>;
template class YFieldRegistrar<unsigned char>;
template class YFieldRegistrar<std::int16_t>;
template class YFieldRegistrar<std::uint16_t>;
template class YFieldRegistrar<std::int32_t>;
template class YFieldRegistrar<std::uint32_t>;
template class YFieldRegistrar<std::int64_t>;
template class YFieldRegistrar<std::uint64_t>;
template class YFieldRegistrar<float>;
template class YFieldRegistrar<double>;
template class YFieldRegistrar<std::string>;

char typeOf( const std::string& name )
{
    const FlagInfo* flag = findFlag( name );
    if ( flag == nullptr )
    {
        return 0;
    }
    // 布尔开关（DEF_xxx 的 'b' 与 DEF_FIELD 的 kBool）需要按开关处理
    // （不吞下一个 token，除非下一个 token 是 0/1/true/false）；
    // 其余已注册类型（DEF_xxx 的 i/I/u/U/d/s 与 DEF_FIELD 的 kInt/
    // kDouble/kString）一律按"需要值"处理
    // 注意：kBool=120 超出 signed char 范围，比较前提升为 int
    return ( flag->type == 'b'
             || flag->type == static_cast<unsigned char>( detail::kBool ) )
               ? 'b'
               : 'v';
}

bool assign( const FlagInfo& flag, const std::string& value, std::string* err )
{
    switch ( flag.type )
    {
        case 'b' :
        case detail::kBool :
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
        case detail::kString :
            *static_cast<std::string*>( flag.addr ) = value;
            return true;
        case detail::kInt8 :
        {
            int v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<signed char*>( flag.addr ) =
                    static_cast<signed char>( v );
                return true;
            }
            break;
        }
        case detail::kInt16 :
        {
            std::int16_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::int16_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kInt32 :
        {
            std::int32_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::int32_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kInt64 :
        {
            std::int64_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::int64_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kUInt8 :
        {
            std::uint8_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint8_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kUInt16 :
        {
            std::uint16_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint16_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kUInt32 :
        {
            std::uint32_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint32_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kUInt64 :
        {
            std::uint64_t v = 0;
            if ( parseInteger( value, v ) )
            {
                *static_cast<std::uint64_t*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kDouble :
        {
            double v = 0.0;
            if ( parseDouble( value, v ) )
            {
                *static_cast<double*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        case detail::kFloat :
        {
            float v = 0.0f;
            if ( parseFloat( value, v ) )
            {
                *static_cast<float*>( flag.addr ) = v;
                return true;
            }
            break;
        }
        default :
            break;
    }

    setError( err,
              "invalid value for --" + flag.name + ": '" + value + "' (expect "
                  + typeName( flag.type ) + ")" );
    return false;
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

    const YCmdLineParser parser( argc, argv, &typeOf );

    // 未知参数：只允许 DEF_xxx / DEF_FIELD 注册过的名字
    for ( const auto& key : parser.flags() )
    {
        if ( findFlag( stripDashes( key ) ) == nullptr )
        {
            setError( err, "unknown flag: " + key );
            return false;
        }
    }

    // 逐项赋值：同一参数的多个名字（主名 + 别名）指向同一地址，
    // 命令行只按第一个命中的名字赋值，避免重复覆盖
    std::vector<void*> assigned;
    for ( const auto& flag : registry() )
    {
        if ( std::find( assigned.begin(), assigned.end(), flag.addr )
             != assigned.end() )
        {
            continue;
        }

        const std::string* value = parser.find( "--" + flag.name );
        if ( value == nullptr )
        {
            value = parser.find( "-" + flag.name );
        }
        // 主名未命中时依次尝试别名
        for ( const auto& alias : flag.aliases )
        {
            if ( value != nullptr )
            {
                break;
            }
            value = parser.find( "--" + alias );
            if ( value == nullptr )
            {
                value = parser.find( "-" + alias );
            }
        }
        if ( value == nullptr )
        {
            continue;
        }
        if ( !assign( flag, *value, err ) )
        {
            return false;
        }
        assigned.push_back( flag.addr );
    }

    argList() = parser.args();
    return true;
}

std::string helpText()
{
    const StringList cmd  = YCmdLineParser::getSysCmdline();
    const std::string exe = cmd.empty() ? std::string( "program" )
                                        : cmd.front();

    // 按主参数名去重（别名不单独占一行），同名参数取注册顺序靠前的条目
    std::vector<const FlagInfo*> flags;
    std::vector<std::string> seen;
    for ( const auto& flag : registry() )
    {
        if ( std::find( seen.begin(), seen.end(), flag.name ) != seen.end() )
        {
            continue;
        }
        seen.push_back( flag.name );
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
        // 主名 + 别名（coost 风格：-port,-p；-- 等价写法不重复展示）
        os << "  -" << flag->name;
        for ( const auto& alias : flag->aliases )
        {
            os << ",-" << alias;
        }
        os << "  [" << typeName( flag->type ) << ", default=" << flag->def
           << "]\n"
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