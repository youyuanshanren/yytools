/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   程序启动参数（coost 风格的声明式 flag 宏）
 *
 * 用法一（coost 同款，独立变量）：在 .cpp 的全局作用域用 DEF_xxx 声明
 * 参数（默认值 + 说明写在一处），然后在 main 里调用 yy::flag::parse()，
 * 直接读 FLG_xxx 即可：
 *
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
 *
 * 用法二（模板版 DEF_FIELD，绑定配置结构体成员）：类型由成员自动推导，
 * 默认值取自结构体声明处的初始化，并支持别名（不限个数）：
 *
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
 *
 * 支持的写法（"-" 与 "--" 等价）：
 *   -port=9000   --port=9000   -port 9000   --port 9000
 *   -verbose     --verbose=false   -verbose 0
 *   --           之后的 token 全部作为位置参数
 *
 * 解析失败（未知参数 / 值类型不匹配）返回 false 并写 err，**不退出进程**，
 * 便于单测；帮助文本由 yy::flag::helpText() 返回，打印时机交给调用方。
 * @file    flag.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.2
 * @date    2026-12-16
 * **********************************************************************
 * @remarks
 * - DEF_xxx / DEF_FIELD 只能在 .cpp 中使用（会定义全局变量或静态注册
 *   对象），不要放进头文件；
 * - DEF_xxx 类型仅覆盖 bool / int32 / int64 / uint32 / uint64 / double /
 *   string；DEF_FIELD 由成员类型推导，覆盖 bool / 8~64 位整数（含 char）/
 *   double / std::string，但不支持 128 位整数与自定义枚举；
 * - 刻意不做：配置文件覆盖、子命令、环境变量绑定、单位后缀
 *   （配置文件用 IniSettings / json.h，环境变量用 getenv，避免隐式优先级）。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

#include "yy/cmd_line.h"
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

}  // namespace detail

/************************************************************************
 * @brief   参数注册器：DEF_xxx 宏展开出的静态对象，负责把参数登记到全局表
 * **********************************************************************
 * @remarks 仅供 DEF_xxx 宏使用，业务代码不需要直接构造
 ************************************************************************/
class YY_API Registrar
{
    DELETE_COPY_MOVE( Registrar )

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
    Registrar( const char* name,
               char type,
               void* addr,
               const char* def,
               const char* help );

    ~Registrar() = default;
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
class FieldRegistrar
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
    FieldRegistrar( const char* name,
                    const std::vector<std::string>& aliases,
                    T* addr,
                    const char* help );

    ~FieldRegistrar() = default;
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
 * @brief   查询参数类型标记（供 CmdLineParser 判定是否需要吞下一个 token）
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
    static ::yy::flag::Registrar _yy_flag_reg_##name(   \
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
    static ::yy::flag::FieldRegistrar<decltype( member )>                   \
        _yy_field_reg_##name( #name,                                        \
                              ::std::vector<::std::string> { __VA_ARGS__ }, \
                              &( member ),                                  \
                              help )
