/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   枚举 <-> 字符串双向映射（日志 / 配置可读化）
 *          纯头文件 + 宏注册，无第三方依赖。
 * @file    enum_str.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 用法（条目以"逗号分隔的 (名字, 值)"书写，最多 32 项）：
 * @code
 *   YY_ENUM_DEFINE( Color, (Red, 1), (Green, 2), (Blue, 3) )
 *
 *   yy::enumToString( Color::Red );            // "Red"
 *   yy::stringToEnum<Color>( "Green" );        // std::optional<Color>
 *   yy::enumCount<Color>();                    // 3
 * @endcode
 * - 宏会同时生成 `enum class Color { ... }` 与 `yy::EnumTraits<Color>` 特化；
 * - 映射表放在内联成员函数内的静态数组里，多编译单元共享同一份，
 *   不存在 ODR 冲突，也不需要额外 .cpp；
 * - 未注册的枚举值 `enumToString` 返回 ""，`stringToEnum` 返回 nullopt，
 *   不抛异常；
 * - 未用 YY_ENUM_DEFINE 注册的枚举直接调用会编译失败（EnumTraits 无定义），
 *   这是有意为之，避免静默返回空串。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

namespace yy {

/************************************************************************
 * @brief   枚举条目（值 + 名字）
 * @tparam  E 枚举类型
 * @date    2026-12-09
 ************************************************************************/
template <typename E>
struct EnumEntry
{
    E value;           ///< 枚举值
    const char* name;  ///< 对应的字符串名字
};

/************************************************************************
 * @brief   枚举特征类：由 YY_ENUM_DEFINE 特化提供映射表
 * @tparam  E 枚举类型
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 特化必须提供：count() / toString() / fromString()，可选 entries()。
 ************************************************************************/
template <typename E>
struct EnumTraits;

/************************************************************************
 * @brief   枚举值转字符串
 * @tparam  E 已注册的枚举类型
 * @param   value 枚举值
 * @return  const char* 名字；未注册值返回 ""
 * **********************************************************************
 * @remarks
 * 返回的是静态字符串字面量，生命周期与程序一致，无需释放。
 ************************************************************************/
template <typename E>
inline const char* enumToString( E value ) noexcept
{
    return EnumTraits<E>::toString( value );
}

/************************************************************************
 * @brief   字符串转枚举值
 * @tparam  E 已注册的枚举类型
 * @param   name 名字（大小写敏感，与注册时完全一致）
 * @param   out 输出：转换成功时写入
 * @return  true 转换成功；false 名字不存在
 * **********************************************************************
 * @remarks
 * 非抛出式接口，便于在配置解析等失败可容忍的场景直接使用。
 ************************************************************************/
template <typename E>
inline bool enumFromString( std::string_view name, E& out ) noexcept
{
    return EnumTraits<E>::fromString( name, out );
}

/************************************************************************
 * @brief   字符串转枚举值（optional 版本）
 * @tparam  E 已注册的枚举类型
 * @param   name 名字
 * @return  std::optional<E> 转换失败返回 nullopt
 * **********************************************************************
 * @remarks
 ************************************************************************/
template <typename E>
inline std::optional<E> stringToEnum( std::string_view name ) noexcept
{
    E out {};
    if ( EnumTraits<E>::fromString( name, out ) )
    {
        return out;
    }
    return std::nullopt;
}

/************************************************************************
 * @brief   枚举条目数量
 * @tparam  E 已注册的枚举类型
 * @return  size_t 注册的条目数
 * **********************************************************************
 * @remarks
 ************************************************************************/
template <typename E>
inline size_t enumCount() noexcept
{
    return EnumTraits<E>::count();
}

}  // namespace yy

// ===========================================================================
// 预处理器工具（内部使用，随 YY_ENUM_DEFINE 一起展开）
// ===========================================================================
#define YY_PP_CAT_IMPL( a, b ) a##b
#define YY_PP_CAT( a, b )      YY_PP_CAT_IMPL( a, b )

// 参数个数（最多 32 个条目）
#define YY_PP_NARG( ... )      \
    YY_PP_NARG_I( __VA_ARGS__, \
                  32,          \
                  31,          \
                  30,          \
                  29,          \
                  28,          \
                  27,          \
                  26,          \
                  25,          \
                  24,          \
                  23,          \
                  22,          \
                  21,          \
                  20,          \
                  19,          \
                  18,          \
                  17,          \
                  16,          \
                  15,          \
                  14,          \
                  13,          \
                  12,          \
                  11,          \
                  10,          \
                  9,           \
                  8,           \
                  7,           \
                  6,           \
                  5,           \
                  4,           \
                  3,           \
                  2,           \
                  1,           \
                  0 )
#define YY_PP_NARG_I( _1,   \
                      _2,   \
                      _3,   \
                      _4,   \
                      _5,   \
                      _6,   \
                      _7,   \
                      _8,   \
                      _9,   \
                      _10,  \
                      _11,  \
                      _12,  \
                      _13,  \
                      _14,  \
                      _15,  \
                      _16,  \
                      _17,  \
                      _18,  \
                      _19,  \
                      _20,  \
                      _21,  \
                      _22,  \
                      _23,  \
                      _24,  \
                      _25,  \
                      _26,  \
                      _27,  \
                      _28,  \
                      _29,  \
                      _30,  \
                      _31,  \
                      _32,  \
                      N,    \
                      ... ) \
    N

// 对每个条目应用 M（M 接收形如 (Red, 1) 的单个参数）
#define YY_PP_FOR_EACH_1( M, a )       M( a )
#define YY_PP_FOR_EACH_2( M, a, ... )  M( a ) YY_PP_FOR_EACH_1( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_3( M, a, ... )  M( a ) YY_PP_FOR_EACH_2( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_4( M, a, ... )  M( a ) YY_PP_FOR_EACH_3( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_5( M, a, ... )  M( a ) YY_PP_FOR_EACH_4( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_6( M, a, ... )  M( a ) YY_PP_FOR_EACH_5( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_7( M, a, ... )  M( a ) YY_PP_FOR_EACH_6( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_8( M, a, ... )  M( a ) YY_PP_FOR_EACH_7( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_9( M, a, ... )  M( a ) YY_PP_FOR_EACH_8( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_10( M, a, ... ) M( a ) YY_PP_FOR_EACH_9( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_11( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_10( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_12( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_11( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_13( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_12( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_14( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_13( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_15( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_14( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_16( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_15( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_17( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_16( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_18( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_17( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_19( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_18( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_20( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_19( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_21( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_20( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_22( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_21( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_23( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_22( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_24( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_23( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_25( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_24( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_26( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_25( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_27( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_26( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_28( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_27( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_29( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_28( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_30( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_29( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_31( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_30( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH_32( M, a, ... ) \
    M( a ) YY_PP_FOR_EACH_31( M, __VA_ARGS__ )
#define YY_PP_FOR_EACH( M, ... ) \
    YY_PP_CAT( YY_PP_FOR_EACH_, YY_PP_NARG( __VA_ARGS__ ) )( M, __VA_ARGS__ )

// 单个条目 (名字, 值) 的两种展开形式
#define YY_ENUM_ENTRY_DECL_IMPL( name, value ) name = value,
#define YY_ENUM_ENTRY_DECL( entry )            YY_ENUM_ENTRY_DECL_IMPL entry

#define YY_ENUM_ENTRY_ROW_IMPL( name, value ) \
    { static_cast<EnumType>( value ), #name },
#define YY_ENUM_ENTRY_ROW( entry ) YY_ENUM_ENTRY_ROW_IMPL entry

/************************************************************************
 * @brief   定义枚举并注册 <-> 字符串映射
 * @param   Name 枚举类型名
 * @param   ... 条目列表，形如 (Red, 1), (Green, 2)，至少 1 项、最多 32 项
 * **********************************************************************
 * @remarks
 * 展开后等价于：
 * - `enum class Name : int { Red = 1, Green = 2, ... };`
 * - 全特化 `yy::EnumTraits<Name>`，内含静态映射表与查找函数。
 * 名称区分大小写；值允许重复（此时 enumToString 返回第一个匹配项）。
 ************************************************************************/
#define YY_ENUM_DEFINE( Name, ... )                                          \
    enum class Name                                                          \
    {                                                                        \
        YY_PP_FOR_EACH( YY_ENUM_ENTRY_DECL, __VA_ARGS__ )                    \
    };                                                                       \
    template <>                                                              \
    struct yy::EnumTraits<Name>                                              \
    {                                                                        \
        using EnumType = Name;                                               \
                                                                             \
        static constexpr std::size_t kCount = YY_PP_NARG( __VA_ARGS__ );     \
                                                                             \
        struct Row                                                           \
        {                                                                    \
            EnumType value;                                                  \
            const char* name;                                                \
        };                                                                   \
                                                                             \
        static const Row* rows() noexcept                                    \
        {                                                                    \
            static const Row kRows[] = { YY_PP_FOR_EACH( YY_ENUM_ENTRY_ROW,  \
                                                         __VA_ARGS__ ) };    \
            return kRows;                                                    \
        }                                                                    \
                                                                             \
        static std::size_t count() noexcept { return kCount; }               \
                                                                             \
        static const char* toString( EnumType v ) noexcept                   \
        {                                                                    \
            const Row* p = rows();                                           \
            for ( std::size_t i = 0; i < kCount; ++i )                       \
            {                                                                \
                if ( p[ i ].value == v )                                     \
                {                                                            \
                    return p[ i ].name;                                      \
                }                                                            \
            }                                                                \
            return "";                                                       \
        }                                                                    \
                                                                             \
        static bool fromString( std::string_view s, EnumType& out ) noexcept \
        {                                                                    \
            const Row* p = rows();                                           \
            for ( std::size_t i = 0; i < kCount; ++i )                       \
            {                                                                \
                if ( s == p[ i ].name )                                      \
                {                                                            \
                    out = p[ i ].value;                                      \
                    return true;                                             \
                }                                                            \
            }                                                                \
            return false;                                                    \
        }                                                                    \
    };
