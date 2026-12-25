/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   程序启动参数（声明式 flag 宏）
 * @file    flag.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.2
 * @date    2026-12-16
 * **********************************************************************
 * @remarks
 * 用法一（独立变量）：在 .cpp 的全局作用域用 DEF_xxx 声明
 * 参数（默认值 + 说明写在一处），然后在 main 里调用 yy::flag::parse()，
 * 直接读 FLG_xxx 即可：
 * @code
 *   DEF_bool( verbose, false, "输出调试日志" );
 *   DEF_int32( port, 8080, "监听端口" );
 *   DEF_string( cfg, "app.conf", "配置文件路径" );
 *
 *   int main( int argc, const char** argv )
 *   {
 *       std::string err;
 *       if ( !yy::flag::parse( argc, argv, &err ) )
 *       {
 *           std::cerr << err << std::endl;
 *           return 1;
 *       }
 *       std::cout << FLG_port << FLG_cfg << FLG_verbose << std::endl;
 *       for ( const auto& a : yy::flag::args() ) { ... }  // 位置参数
 *   }
 * @endcode
 *
 * 用法二（模板版 DEF_FIELD，绑定配置结构体成员）：类型由成员自动推导，
 * 默认值取自结构体声明处的初始化，并支持别名（不限个数）：
 * @code
 *   struct AppConfig { bool verbose = false; int port = 8080; };
 *   AppConfig g_cfg;
 *   DEF_FIELD( port, g_cfg.port, "监听端口", "p" );
 *   DEF_FIELD( verbose, g_cfg.verbose, "输出调试日志", "v", "debug" );
 *
 *   int main( int argc, const char** argv )
 *   {
 *       yy::flag::parse( argc, argv );
 *       std::cout << g_cfg.port << g_cfg.verbose << std::endl;
 *   }
 * @endcode
 *
 * 支持的写法（"-" 与 "--" 等价）：
 *   -port=9000   --port=9000   -port 9000   --port 9000
 *   -verbose     --verbose=false   -verbose 0
 *   --           之后的 token 全部作为位置参数
 *
 * 用法三（环境变量绑定，与命令行解析相互独立）：用 DEF_ENV_xxx 一次声明
 * 变量 + 环境变量名（或 BIND_ENV 给已有变量追加环境变量来源），在 main 中
 * 分别调用 parseEnv / parse；后调用者覆盖先调用者，顺序由调用方决定：
 * @code
 *   DEF_ENV_int32( port, "APP_PORT", 8080, "监听端口" );
 *
 *   int main( int argc, const char** argv )
 *   {
 *       std::string err;
 *       yy::flag::parseEnv( &err );            // 先读环境变量
 *       yy::flag::parse( argc, argv, &err );   //
 *       再读命令行（命令行覆盖环境变量）
 *   }
 * @endcode
 *
 * 解析失败（未知参数 / 值类型不匹配）返回 false 并写 err，**不退出进程**，
 * 便于单测；帮助文本由 yy::flag::helpText() 返回，打印时机交给调用方。
 * - DEF_xxx / DEF_FIELD / DEF_ENV_xxx / BIND_ENV 只能在 .cpp 中使用
 *   （会定义全局变量或静态注册对象），不要放进头文件；
 * - DEF_xxx / DEF_ENV_xxx 类型仅覆盖 bool / int32 / int64 / uint32 / uint64 /
 *   double / string；DEF_FIELD / BIND_ENV 由成员类型推导，覆盖 bool /
 *   8~64 位整数（含 char）/ float / double / std::string，但不支持 128 位
 *   整数与自定义枚举；
 * - 刻意不做：配置文件覆盖、子命令、单位后缀（配置文件用 YIniSettings /
 *   json.h）。环境变量只做显式宏绑定，parseEnv 与 parse 互不隐式调用。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "yy/YCmdLine.h"
#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {
namespace flag {

namespace detail {

/// 参数支持的类型集合（DEF_FIELD 用成员类型推导，不再手写类型标记）。
/// 整数按宽度+符号细分（kInt8/16/32/64、kUInt8/16/32/64），
/// 数值刻意避开 DEF_xxx 的字符标记 b/i/I/u/U/d/s（98~117），
/// 保证两套注册信息合并进同一张 FlagInfo 表后仍可按字符区分。
enum FieldKind : unsigned char
{
    kUnknown = 0,    ///< 不支持的类型（static_assert 拦截）
    kBool    = 120,  ///< 布尔开关
    kInt8    = 121,  ///< 8 位有符号整数（含 char / signed char）
    kInt16   = 122,  ///< 16 位有符号整数
    kInt32   = 123,  ///< 32 位有符号整数（含 int / long）
    kInt64   = 124,  ///< 64 位有符号整数（含 long long）
    kUInt8   = 125,  ///< 8 位无符号整数（unsigned char）
    kUInt16  = 126,  ///< 16 位无符号整数
    kUInt32  = 127,  ///< 32 位无符号整数
    kUInt64  = 128,  ///< 64 位无符号整数
    kDouble  = 129,  ///< 双精度浮点
    kFloat   = 130,  ///< 单精度浮点
    kString  = 131   ///< std::string
};

/// 推导成员类型对应的参数种类（编译期）
template <typename T>
constexpr FieldKind fieldKindOf()
{
    using U = std::decay_t<T>;
    if constexpr ( std::is_same_v<U, bool> )
    {
        return kBool;
    }
    else if constexpr ( std::is_integral_v<U> )
    {
        if constexpr ( std::is_signed_v<U> )
        {
            return sizeof( U ) == 1   ? kInt8
                   : sizeof( U ) == 2 ? kInt16
                   : sizeof( U ) == 4 ? kInt32
                                      : kInt64;
        }
        else
        {
            return sizeof( U ) == 1   ? kUInt8
                   : sizeof( U ) == 2 ? kUInt16
                   : sizeof( U ) == 4 ? kUInt32
                                      : kUInt64;
        }
    }
    else if constexpr ( std::is_same_v<U, std::string> )
    {
        return kString;
    }
    else if constexpr ( std::is_same_v<U, float> )
    {
        return kFloat;
    }
    else if constexpr ( std::is_floating_point_v<U> )
    {
        return kDouble;
    }
    else
    {
        return kUnknown;
    }
}

/// 供 BIND_ENV 宏调用的非模板入口（按 addr 挂接已有参数或登记仅 env 参数）
YY_API bool bindEnvVar( unsigned char type,
                        void* addr,
                        const std::string& def,
                        const char* envName );

/// 生成默认值快照字符串（与 DEF_FIELD 帮助文本中的默认值格式一致）
template <typename T>
std::string defaultTextOf( const T& v )
{
    std::ostringstream os;
    if constexpr ( std::is_same_v<T, bool> )
    {
        os << ( v ? "true" : "false" );
    }
    else if constexpr ( std::is_same_v<T, std::string> )
    {
        os << v;
    }
    else if constexpr ( std::is_floating_point_v<T> )
    {
        os << v;
    }
    else
    {
        os << static_cast<long long>( v );
    }
    return os.str();
}

/// 静态绑定器：宏展开产生的临时对象，构造时完成一次注册
template <typename T>
struct EnvBinder
{
    static_assert( fieldKindOf<T>() != kUnknown,
                   "BIND_ENV: unsupported variable type" );
    static_assert( std::is_same_v<T, std::string> || sizeof( T ) <= 8,
                   "BIND_ENV: variable type wider than 8 bytes" );

    EnvBinder( T* addr, const char* envName )
    {
        if ( addr != nullptr )
        {
            bindEnvVar( static_cast<unsigned char>( fieldKindOf<T>() ),
                        static_cast<void*>( addr ),
                        defaultTextOf( *addr ),
                        envName );
        }
    }
};

}  // namespace detail

/************************************************************************
 * @brief   参数注册器：DEF_xxx 宏展开出的静态对象，负责把参数登记到全局表
 * **********************************************************************
 * @remarks 仅供 DEF_xxx 宏使用，业务代码不需要直接构造
 ************************************************************************/
class YY_API YRegistrar
{
    DELETE_COPY_MOVE( YRegistrar )

public:
    /************************************************************************
     * @brief   登记一个启动参数
     * @param   name 参数名（不含前导 '-'）
     * @param   type 类型标记：b/i/I/u/U/d/s
     * @param   addr 参数变量地址
     * @param   def  默认值的字符串形式（用于帮助文本）
     * @param   help 参数说明
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YRegistrar( const char* name,
                char type,
                void* addr,
                const char* def,
                const char* help );

    /************************************************************************
     * @brief   登记一个同时绑定环境变量的启动参数（DEF_ENV_xxx 使用）
     * @param   envName 环境变量名（可为空，表示不绑定环境变量）
     ************************************************************************/
    YRegistrar( const char* name,
                char type,
                void* addr,
                const char* def,
                const char* help,
                const char* envName );

    ~YRegistrar() = default;
};

/************************************************************************
 * @brief   模板参数注册器：DEF_FIELD 宏展开出的静态对象
 * @tparam T 成员类型（编译期由 decltype(成员) 推导）
 * @details 构造时把成员当前值拷贝为默认值快照（用于帮助文本），并把
 *          主参数与别名登记到全局注册表；parse() 按登记的类型解析命令
 *          行值并写入成员地址。支持别名：多个名字共享同一地址与类型。
 * @remarks 注册顺序 = 定义顺序（同一 TU 内静态初始化顺序确定）。
 ************************************************************************/
template <typename T>
class YFieldRegistrar
{
public:
    /************************************************************************
     * @brief   构造注册器（由 DEF_FIELD 宏展开，勿直接构造）
     * @param   name 主参数名（不含前导 '-'）
     * @param   aliases 别名列表（不含前导 '-'，可为空）
     * @param   addr  成员地址
     * @param   help  参数说明
     * **********************************************************************
     * @remarks 由 YY_DEF_FIELD 宏展开使用，通过友元函数访问
     ************************************************************************/
    YFieldRegistrar( const char* name,
                     const std::vector<std::string>& aliases,
                     T* addr,
                     const char* help );

    ~YFieldRegistrar() = default;
};

/************************************************************************
 * @brief   解析启动参数
 * @param   argc 参数个数
 * @param   argv 参数列表（argv[0] 为程序名）
 * @param   err  失败原因输出（可为 nullptr）
 * @return  true 解析成功；false 未知参数或值类型不匹配
 * **********************************************************************
 * @remarks 解析前不会重置已赋值的 FLG_xxx / 结构体成员，默认值来自声明处
 ************************************************************************/
YY_API bool parse( int argc,
                   const char* const* argv,
                   std::string* err = nullptr );

/************************************************************************
 * @brief   解析已绑定的环境变量（只处理声明过环境变量名的参数）
 * @param   err 失败原因输出（可为 nullptr）
 * @return  true 解析成功；false 某个已设置的环境变量值类型不匹配
 * **********************************************************************
 * @remarks
 * - 与 parse() 相互独立，库内不隐式调用任何一方：先 parseEnv 再 parse 则
 *   命令行覆盖环境变量；先 parse 再 parseEnv 则环境变量覆盖命令行；
 * - 环境变量未设置（unset）时跳过，保留目标变量当前值，不重置默认值；
 * - 值为空串时：std::string 类型视为显式赋空串，数值/bool 类型按解析失败处理；
 * - 采用两阶段提交：全部命中的环境变量都解析成功后才统一写入目标变量，
 *   任一失败则本次 parseEnv 不修改任何目标变量；
 * - 只影响绑定了环境变量名的变量，不清空也不修改位置参数 args()；
 * - 同一变量只按地址绑定一个环境变量名（重复 BIND_ENV 以最后一次为准）。
 ************************************************************************/
YY_API bool parseEnv( std::string* err = nullptr );

/************************************************************************
 * @brief   生成帮助文本（Usage + 每个参数的名称/类型/默认值/说明）
 * @return  帮助文本
 * **********************************************************************
 * @remarks 由调用方决定是否打印，库内不自动退出
 ************************************************************************/
YY_API std::string helpText();

/************************************************************************
 * @brief   获取位置参数
 * @return  不含程序名、不含 flag 及其值的参数列表
 * **********************************************************************
 * @remarks 内容是最近一次 parse() 的结果
 ************************************************************************/
YY_API const StringList& args();

/************************************************************************
 * @brief   查询参数类型标记（供 YCmdLineParser 判定是否需要吞下一个 token）
 * @param   name 参数名（不含前导 '-'）
 * @return  'b' 布尔开关；其它非 0 值需要值；0 未注册
 * **********************************************************************
 * @remarks 内部接口，一般不需要直接调用
 ************************************************************************/
YY_API char typeOf( const std::string& name );

}  // namespace flag
}  // namespace yy

/************************************************************************
 * @brief   定义一个启动参数（内部宏，勿直接使用）
 * **********************************************************************
 * @remarks 展开出全局变量 FLG_<name> 与一个静态注册对象
 ************************************************************************/
#define YY_DEF_FLAG( ctype, name, def, help, typeChar ) \
    ctype FLG_##name = def;                             \
    static ::yy::flag::YRegistrar _yy_flag_reg_##name(  \
        #name, typeChar, static_cast<void*>( &FLG_##name ), #def, help )

/// 布尔开关：DEF_bool( verbose, false, "输出调试日志" )
#define DEF_bool( name, def, help ) YY_DEF_FLAG( bool, name, def, help, 'b' )

/// 32 位有符号整数：DEF_int32( port, 8080, "监听端口" )
#define DEF_int32( name, def, help ) \
    YY_DEF_FLAG( std::int32_t, name, def, help, 'i' )

/// 64 位有符号整数
#define DEF_int64( name, def, help ) \
    YY_DEF_FLAG( std::int64_t, name, def, help, 'I' )

/// 32 位无符号整数
#define DEF_uint32( name, def, help ) \
    YY_DEF_FLAG( std::uint32_t, name, def, help, 'u' )

/// 64 位无符号整数
#define DEF_uint64( name, def, help ) \
    YY_DEF_FLAG( std::uint64_t, name, def, help, 'U' )

/// 双精度浮点：DEF_double( timeout, 1.5, "超时（秒）" )
#define DEF_double( name, def, help ) \
    YY_DEF_FLAG( double, name, def, help, 'd' )

/// 字符串：DEF_string( cfg, "app.conf", "配置文件路径" )
#define DEF_string( name, def, help ) \
    YY_DEF_FLAG( std::string, name, def, help, 's' )

/// 绑定结构体成员为启动参数（类型自动推导，支持多个别名）
/// DEF_FIELD( port, g_cfg.port, "监听端口", "p" );
/// DEF_FIELD( verbose, g_cfg.verbose, "输出调试日志", "v", "debug" );
/// DEF_FIELD( cfg, g_cfg.cfg, "配置文件路径" );
#define DEF_FIELD( name, member, help, ... )                                \
    static ::yy::flag::YFieldRegistrar<decltype( member )>                  \
        _yy_field_reg_##name( #name,                                        \
                              ::std::vector<::std::string> { __VA_ARGS__ }, \
                              &( member ),                                  \
                              help )

#define YY_FLAG_CONCAT_INNER( a, b ) a##b
#define YY_FLAG_CONCAT( a, b )       YY_FLAG_CONCAT_INNER( a, b )

/// 给已有变量（普通全局变量、FLG_xxx 或结构体成员）追加环境变量来源
/// 若变量已通过 DEF_xxx / DEF_FIELD / DEF_ENV_xxx 注册，则直接挂到原条目上；
/// 否则登记为"仅环境变量"参数（只由 parseEnv 读取，不作为命令行参数）。
/// 默认值取绑定瞬间变量当前值的快照。
/// BIND_ENV( g_cfg.port, "APP_PORT" );
#define BIND_ENV( member, envName )                                          \
    static ::yy::flag::detail::EnvBinder<decltype( member )> YY_FLAG_CONCAT( \
        _yy_env_binder_, __LINE__ )( &( member ), ( envName ) )

/************************************************************************
 * @brief   定义一个全局变量 FLG_<name>（可同时在命令行使用）并绑定环境变量
 *          用法与 DEF_xxx 对应：DEF_ENV_int32( port, "APP_PORT", 8080, "端口" )
 * @remarks 不要对同一个 name 重复混用 DEF_xxx 与 DEF_ENV_xxx（会重复定义
 * FLG_xxx）； 若已用 DEF_xxx 定义，请改用 BIND_ENV( FLG_xxx, "ENV_NAME" )。
 ************************************************************************/
#define YY_DEF_ENV_FLAG( ctype, name, envName, def, help, typeChar ) \
    ctype FLG_##name = def;                                          \
    static ::yy::flag::YRegistrar _yy_env_flag_reg_##name(           \
        #name,                                                       \
        typeChar,                                                    \
        static_cast<void*>( &FLG_##name ),                           \
        #def,                                                        \
        help,                                                        \
        envName )

/// 布尔开关：DEF_ENV_bool( verbose, "APP_VERBOSE", false, "输出调试日志" )
#define DEF_ENV_bool( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( bool, name, envName, def, help, 'b' )

/// 32 位有符号整数
#define DEF_ENV_int32( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( std::int32_t, name, envName, def, help, 'i' )

/// 64 位有符号整数
#define DEF_ENV_int64( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( std::int64_t, name, envName, def, help, 'I' )

/// 32 位无符号整数
#define DEF_ENV_uint32( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( std::uint32_t, name, envName, def, help, 'u' )

/// 64 位无符号整数
#define DEF_ENV_uint64( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( std::uint64_t, name, envName, def, help, 'U' )

/// 双精度浮点
#define DEF_ENV_double( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( double, name, envName, def, help, 'd' )

/// 字符串
#define DEF_ENV_string( name, envName, def, help ) \
    YY_DEF_ENV_FLAG( std::string, name, envName, def, help, 's' )
