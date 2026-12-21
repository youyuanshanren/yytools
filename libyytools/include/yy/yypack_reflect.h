/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   结构体成员反射（C++17）：YY_PACK_REFLECT 类外声明成员列表，
 *          生成 yy::YYReflectTraits 元数据（成员名 + 成员指针 tuple）
 * @file    yypack_reflect.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * **本头已降级为兼容层，新代码不再推荐使用 YY_PACK_REFLECT。**
 *
 * 宏族重构后，各用途有各自的类型级宏，每个宏对结构体定义一次即满足
 * 对应功能，无需先声明反射：
 *
 *   | 用途                     | 宏                | 头文件                |
 *   |--------------------------|-------------------|-----------------------|
 *   | JSON 互转（可衍生 XML）  | YY_PACK_JSON      | yy/yypack_json.h      |
 *   | 结构体 → 字符串          | YY_PACK_TEXT      | yy/yypack_text.h      |
 *   | 重载 operator<<          | YY_PACK_PRINT     | yy/yypack_print.h     |
 *   | 指定内存区二进制读写     | YY_PACK_BUFFER    | yy/yypack_buffer.h    |
 *   | 流式二进制序列化         | YY_PACK_STREAM    | yy/yypack_stream.h    |
 *
 * 各族的分组语法互相独立：JSON 族的 FLAG（OE / EN / M / SL）、M / A / I / B
 * 等修饰**只在 JSON 族内有效**，其它族不识别。各族元数据容器彼此独立，
 * 修饰语义不会外溢。
 *
 * YY_PACK_REFLECT 的保留用途（仍然可用，行为不变）：
 * - yy::structToStr / YY_STRUCT_STR 的成员来源；
 * - yy::DataStream 对「未声明 STREAM 族」类型的自动序列化（旧路径）；
 * - JSON 族对「未显式声明成员」的自动吸收。
 *
 * 细节：
 * - YY_PACK_REFLECT( Type, member1, member2, ... )：在结构体**外部**声明
 *   参与反射的成员（最多 30 个），生成 yy::YYReflectTraits<Type> 特化：
 *   fields() 返回 (成员名, 成员指针) 组成的 tuple，structName() 返回
 *   类型名字符串。第三方/不可改动的结构体同样适用（外部声明即可）；
 * - 主模板为空：未声明反射的类型没有 fields()/structName() 成员，
 *   is_yyreflect_struct<T> 据此在编译期区分（未反射类型为 false）；
 * - 成员顺序即序列化顺序：写读两端使用同一 tuple 顺序，天然一致；
 * - 纯头文件、零依赖，仅用 C++17 基线（tuple / 折叠表达式 / void_t）；
 * - 注意：与 standalone/serialize.h 的 XSER_OUT 是两套独立机制。
 *   standalone/serialize.h 为独立单文件实现（C++03 兼容），其成员声明
 *   不能驱动 DataStream/JSON；需要让 DataStream 支持自定义结构体时，
 *   用本头的 YY_PACK_REFLECT 声明，或改用 YY_PACK_STREAM。
 *
 * 迁移示例：
 *   // 旧：JSON 需要两行，且第二行只能写「差异」
 *   YY_PACK_REFLECT( DeviceConfig, id, name, channels );
 *   YY_PACK_JSON( DeviceConfig, X(F(OE), name), X(F(SL), channels) );
 *   // 新：一行，列全字段
 *   YY_PACK_JSON( DeviceConfig, O(id), X(F(OE), name), X(F(SL), channels) );
 *
 * 使用示例：
 *   #include "yy/yypack_data_stream.h"
 *
 *   struct Point { int x; int y; };
 *   struct CameraCfg
 *   {
 *       int         id;
 *       Point       offset;      // 嵌套反射结构体，自动递归
 *       float       gains[ 2 ];  // C 数组成员（uint32 长度前缀 + 逐元素）
 *       std::string name;
 *   };
 *   YY_PACK_REFLECT( Point, x, y );
 *   YY_PACK_REFLECT( CameraCfg, id, offset, gains, name );
 *
 *   CameraCfg cfg { 1, { 2, 3 }, { 1.5F, 2.5F }, "cam0" };
 *   yy::DataStream ds;
 *   ds << cfg;                          // 按成员顺序自动写入
 *
 *   yy::DataStream in( ds.data() );
 *   CameraCfg back;
 *   in >> back;                         // 按同一顺序读回
 *
 *   结构体打印与 JSON 使用同一份 YY_PACK_REFLECT 声明，详见
 *   yypack_struct_str.h 与 yypack_json.h。
 ************************************************************************/
#ifndef YY_YYPACK_REFLECT_H
#define YY_YYPACK_REFLECT_H

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

//=============================================================================
// 宏展开基础设施：支持最多 30 个成员
// 采用"展开宏 → 参数消费"模式，兼容 MSVC 预处理器
// 原理: 将 __VA_ARGS__ 与逆序数字序列拼接，从序列中取第 N 个值得到参数个数
//=============================================================================

#define YYPACK_REFLECT_EXPAND( ... )            __VA_ARGS__
#define YYPACK_REFLECT_FOR_EACH_1( What, T, X ) What( T, X )
#define YYPACK_REFLECT_FOR_EACH_2( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_1( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_3( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_2( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_4( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_3( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_5( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_4( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_6( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_5( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_7( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_6( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_8( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_7( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_9( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(             \
                      YYPACK_REFLECT_FOR_EACH_8( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_10( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_9( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_11( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_10( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_12( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_11( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_13( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_12( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_14( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_13( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_15( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_14( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_16( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_15( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_17( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_16( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_18( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_17( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_19( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_18( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_20( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_19( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_21( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_20( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_22( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_21( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_23( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_22( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_24( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_23( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_25( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_24( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_26( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_25( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_27( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_26( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_28( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_27( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_29( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_28( What, T, __VA_ARGS__ ) )
#define YYPACK_REFLECT_FOR_EACH_30( What, T, X, ... ) \
    What( T, X ), YYPACK_REFLECT_EXPAND(              \
                      YYPACK_REFLECT_FOR_EACH_29( What, T, __VA_ARGS__ ) )

// 参数选择器宏
#define YYPACK_REFLECT_GET_MACRO( _1,   \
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
                                  NAME, \
                                  ... ) \
    NAME

// 主入口宏
#define YYPACK_REFLECT_FOR_EACH( What, T, ... )      \
    YYPACK_REFLECT_EXPAND( YYPACK_REFLECT_GET_MACRO( \
        __VA_ARGS__,                                 \
        YYPACK_REFLECT_FOR_EACH_30,                  \
        YYPACK_REFLECT_FOR_EACH_29,                  \
        YYPACK_REFLECT_FOR_EACH_28,                  \
        YYPACK_REFLECT_FOR_EACH_27,                  \
        YYPACK_REFLECT_FOR_EACH_26,                  \
        YYPACK_REFLECT_FOR_EACH_25,                  \
        YYPACK_REFLECT_FOR_EACH_24,                  \
        YYPACK_REFLECT_FOR_EACH_23,                  \
        YYPACK_REFLECT_FOR_EACH_22,                  \
        YYPACK_REFLECT_FOR_EACH_21,                  \
        YYPACK_REFLECT_FOR_EACH_20,                  \
        YYPACK_REFLECT_FOR_EACH_19,                  \
        YYPACK_REFLECT_FOR_EACH_18,                  \
        YYPACK_REFLECT_FOR_EACH_17,                  \
        YYPACK_REFLECT_FOR_EACH_16,                  \
        YYPACK_REFLECT_FOR_EACH_15,                  \
        YYPACK_REFLECT_FOR_EACH_14,                  \
        YYPACK_REFLECT_FOR_EACH_13,                  \
        YYPACK_REFLECT_FOR_EACH_12,                  \
        YYPACK_REFLECT_FOR_EACH_11,                  \
        YYPACK_REFLECT_FOR_EACH_10,                  \
        YYPACK_REFLECT_FOR_EACH_9,                   \
        YYPACK_REFLECT_FOR_EACH_8,                   \
        YYPACK_REFLECT_FOR_EACH_7,                   \
        YYPACK_REFLECT_FOR_EACH_6,                   \
        YYPACK_REFLECT_FOR_EACH_5,                   \
        YYPACK_REFLECT_FOR_EACH_4,                   \
        YYPACK_REFLECT_FOR_EACH_3,                   \
        YYPACK_REFLECT_FOR_EACH_2,                   \
        YYPACK_REFLECT_FOR_EACH_1 )( What, T, __VA_ARGS__ ) )

#define YYPACK_REFLECT_MAKE_PAIR( T, X ) std::make_pair( #X, &T::X )

namespace yy {

//=============================================================================
// 成员元数据存储模板：主模板为空，具体类型由 YY_PACK_REFLECT 生成特化
//=============================================================================

/************************************************************************
 * @brief   结构体成员元数据存储模板
 * @tparam T 目标结构体类型
 * **********************************************************************
 * @remarks
 * 主模板为空（不提供 fields / structName），只有经过 YY_PACK_REFLECT
 * 声明的类型才有对应特化；is_yyreflect_struct<T> 据此做编译期判定
 ************************************************************************/
template <typename T>
struct YYReflectTraits
{
};

//=============================================================================
// 编译期判定：类型是否已通过 YY_PACK_REFLECT 声明成员反射
//=============================================================================

/************************************************************************
 * @brief   判断类型是否已声明成员反射
 * @tparam T 待检查的类型
 * **********************************************************************
 * @remarks
 * 未反射类型（主模板无 fields/structName 成员）在 void_t 检测处
 * 替换失败，退化为 false_type，不会产生编译错误
 ************************************************************************/
template <typename T, typename = void>
struct is_yyreflect_struct : std::false_type
{
};

/************************************************************************
 * @brief   判断类型是否已声明成员反射（已声明类型的偏特化）
 * @tparam T 已通过 YY_PACK_REFLECT 声明反射的类型
 * **********************************************************************
 * @remarks
 * 同时探测 fields() 与 structName() 两个元数据接口的可用性
 ************************************************************************/
template <typename T>
struct is_yyreflect_struct<
    T,
    std::void_t<decltype( YYReflectTraits<T>::fields() ),
                decltype( YYReflectTraits<T>::structName() )>> : std::true_type
{
};

}  // namespace yy

//=============================================================================
// 外部声明宏：生成 yy::YYReflectTraits<Type> 特化
//=============================================================================

/************************************************************************
 * @brief   在结构体外部声明参与反射的成员（类反射元数据风格）
 * @param   StructName 目标结构体类型名
 * @param   ... 成员名列表（最多 30 个，顺序即序列化顺序）
 * **********************************************************************
 * @remarks
 * 生成 yy::YYReflectTraits<StructName> 特化：fields() 返回 (成员名,
 * 成员指针) tuple，structName() 返回类型名。支持在第三方结构体
 * 定义之外声明，不必修改其定义
 ************************************************************************/
#define YY_PACK_REFLECT( StructName, ... )                                \
    template <>                                                           \
    struct yy::YYReflectTraits<StructName>                                \
    {                                                                     \
        static constexpr auto fields()                                    \
        {                                                                 \
            using T = StructName;                                         \
            return std::make_tuple( YYPACK_REFLECT_FOR_EACH(              \
                YYPACK_REFLECT_MAKE_PAIR, T, __VA_ARGS__ ) );             \
        }                                                                 \
        static constexpr const char* structName() { return #StructName; } \
    };

#endif  // YY_YYPACK_REFLECT_H
