/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   PRINT 族：重载 operator<<，让 std::cout << obj 直接打印结构体
 * @file    yypack_print.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * PRINT 族提供三个互斥的宏（同一类型只能声明其中一个）：
 *
 *   YY_PACK_PRINT( TYPE, m1, m2, ... )                  基础宏：裸成员列表
 *   YY_PACK_PRINT_MEMBER( TYPE, C( func, m ), O( m ) )   MEMBER 宏：分组声明
 *   YY_PACK_PRINT_X( TYPE )                              派生宏：复用
 * YY_PACK_MEMBERS
 *
 * 基础宏 —— 全部成员都是常规成员，直接裸写：
 *   YY_PACK_PRINT( DeviceConfig, id, name, channels );
 *
 * MEMBER 宏 —— 需要成员级自定义时使用，**必须列全该类型的全部成员**：
 *   YY_PACK_PRINT_MEMBER( DeviceConfig, C( fmtPrice, price ), O( id, name ) );
 *   分组只有两种：
 *     O( m1, m2, ... )  普通成员，按默认规则紧凑打印
 *     C( func, m )      成员自定义格式化
 *
 * 派生宏 —— 成员已在 YY_PACK_MEMBERS( TYPE, ... ) 登记（见
 * yy/yypack_member.h）时使用，无需重复写成员列表：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_PRINT_X( DeviceConfig );
 *
 * 自定义格式化函数签名（成员值 + 字段名 → 字符串）：
 *   std::string func( const MemberType& value, const char* fieldName );
 *
 * 三个宏生成同一份 traits，重复声明会编译报错。
 *
 * 输出为单行紧凑形式，适合日志：
 *   DeviceConfig{id=7, name="cam0", channels={1,2,3}}
 *
 * 生成的 operator<< 位于**调用宏时所处的命名空间**（全局结构体就在全局
 * 命名空间），符合 C++ 对运算符重载的查找规则；第三方结构体同样适用 ——
 * 在能看见该类型的命名空间里写一次宏即可，不修改其定义。
 *
 * 与 JSON 族的关系：两族语法相似但**互不干涉**。JSON 的 FLAG（OE / EN / SL /
 * M / A / I / B）在 PRINT 族中不存在，写到那些分组名会编译报错。
 *
 * 使用示例：
 *   #include "yy/yypack_print.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_PRINT( DeviceConfig, id, name, channels );
 *
 *   DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
 *   std::cout << cfg << std::endl;
 ************************************************************************/
#pragma once

#include <ostream>
#include <string>
#include <tuple>

#include "yy/YDebugLog.h"
#include "yy/yypack_text.h"

namespace yy {
namespace detail {

/************************************************************************
 * @brief   PRINT 族紧凑输出
 * @param   os   输出流
 * @param   obj  结构体引用
 * @tparam  T   已通过 YY_PACK_PRINT 声明的结构体类型
 ************************************************************************/
template <typename T>
inline void printToStream( std::ostream& os, const T& obj )
{
    packRenderStruct( os,
                      obj,
                      PrintFields<T>::fields(),
                      PrintFields<T>::typeName(),
                      nullptr,
                      true,
                      "",
                      "",
                      true,
                      "." );
}

/************************************************************************
 * @brief   PRINT 族直接输出到日志流式对象（零中间字符串适配）
 * @param   dbg  日志流式会话对象
 * @param   obj  结构体引用
 * @tparam  T    已通过 YY_PACK_PRINT 声明的结构体类型
 ************************************************************************/
template <typename T>
inline void printToDebug( yy::YDebug& dbg, const T& obj )
{
    struct DebugStreambuf : std::streambuf
    {
        yy::YDebug* owner { nullptr };

        int overflow( int c ) override
        {
            if ( c != EOF )
            {
                const char ch = static_cast<char>( c );
                owner->write( &ch, 1 );
            }
            return c;
        }

        std::streamsize xsputn( const char* s, std::streamsize n ) override
        {
            owner->write( s, static_cast<size_t>( n ) );
            return n;
        }
    } buf;

    buf.owner = &dbg;
    std::ostream os( &buf );
    printToStream( os, obj );
}

}  // namespace detail
}  // namespace yy

//=============================================================================
// PRINT 族宏：基础宏（裸成员）/ MEMBER 宏（O / C 分组）
//=============================================================================

/************************************************************************
 * @brief   PRINT 族普通成员项
 * @param   M 成员名
 ************************************************************************/
#define YY_PACK_PRINT_ITEM_O( M )                              \
    yy::detail::PackTextField<yy::detail::MemberRef<T, &T::M>> \
    {                                                          \
        #M, {}, nullptr                                        \
    }

/************************************************************************
 * @brief   PRINT 族自定义格式化成员项
 * @param   FUNC 自定义格式化函数
 * @param   M    成员名
 ************************************************************************/
#define YY_PACK_PRINT_ITEM_C( FUNC, M )                                  \
    yy::detail::PackTextField<yy::detail::MemberRef<T, &T::M>>           \
    {                                                                    \
        #M, {},                                                          \
            yy::detail::PackFormatFn(                                    \
                []( const void* owner, const char* name ) -> std::string \
                {                                                        \
                    return FUNC( ( *static_cast<const T*>( owner ) ).M,  \
                                 name );                                 \
                } )                                                      \
    }

#define YY_PACK_PRINT_GRP_O( ... ) \
    YY_PACK_FOREACH_ITEM( YY_PACK_PRINT_ITEM_O, __VA_ARGS__ )
#define YY_PACK_PRINT_GRP_C( FUNC, M ) YY_PACK_PRINT_ITEM_C( FUNC, M )

#define YY_PACK_PRINT_DISPATCH( M )    YY_PACK_PRINT_GRP_##M

/************************************************************************
 * @brief   PRINT 族 traits 声明（基础宏与 MEMBER 宏共用）
 * @param   TYPE    结构体类型名
 * @param   FIELDS  字段元数据表达式（逗号分隔的 PackTextField 项）
 * **********************************************************************
 * @remarks
 * 仅供 YY_PACK_PRINT / YY_PACK_PRINT_MEMBER 内部使用，不对外承诺语义。
 ************************************************************************/
#define YY_PACK_PRINT_DECLARE( TYPE, FIELDS )                     \
    template <>                                                   \
    struct yy::detail::PrintFields<TYPE>                          \
    {                                                             \
        static constexpr const char* typeName() { return #TYPE; } \
        static inline auto fields()                               \
        {                                                         \
            using T = TYPE;                                       \
            return std::make_tuple( FIELDS );                     \
        }                                                         \
    };                                                            \
    template <>                                                   \
    struct yy::detail::is_yypack_print<TYPE> : std::true_type     \
    {                                                             \
    };

/************************************************************************
 * @brief   声明结构体的 PRINT 族能力（重载 operator<<）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  成员名列表（裸成员，最多 30 个）
 * **********************************************************************
 * @remarks
 * - 生成 yy::detail::PrintFields<TYPE> 特化与 is_yypack_print<TYPE> 标记；
 * - 同时生成 operator<<(std::ostream&, const TYPE&) 与
 *   operator<<(yy::YDebug&, const TYPE&)，后者可直接用于
 *   yyInfo() << obj 流式日志；
 * - 生成的 operator<< 位于调用宏时所处的命名空间；
 * - 需要成员级自定义时改用 YY_PACK_PRINT_MEMBER；
 * - 本宏**不识别** JSON 族的 FLAG / M / A / I / B；
 * - 同一个类型只能声明一次（重复声明会导致 traits 特化重复而编译报错）。
 *
 * 使用示例：
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_PRINT( DeviceConfig, id, name, channels );
 ************************************************************************/
#define YY_PACK_PRINT( TYPE, ... )                                        \
    YY_PACK_PRINT_DECLARE(                                                \
        TYPE, YY_PACK_FOREACH_ITEM( YY_PACK_PRINT_ITEM_O, __VA_ARGS__ ) ) \
    inline std::ostream& operator<<( std::ostream& os, const TYPE& obj )  \
    {                                                                     \
        yy::detail::printToStream( os, obj );                             \
        return os;                                                        \
    }                                                                     \
    inline yy::YDebug& operator<<( yy::YDebug& dbg, const TYPE& obj )     \
    {                                                                     \
        yy::detail::printToDebug( dbg, obj );                             \
        return dbg;                                                       \
    }

/************************************************************************
 * @brief   声明结构体的 PRINT 族能力（成员级自定义形态）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  分组列表：O( 普通成员 ) / C( 自定义格式化函数, 成员 )
 * **********************************************************************
 * @remarks
 * - 与 YY_PACK_PRINT / YY_PACK_PRINT_X 生成**完全相同**的 traits 与
 *   operator<<，三者只能选其一；
 * - **必须列全该类型的全部成员**（定制的写 C 组，其余写 O 组），
 *   漏写的成员不会被打印；
 * - O 组内可列多个成员，组数最多 30，单组内成员最多 30；
 * - 本宏**不识别** JSON 族的 FLAG / M / A / I / B。
 *
 * 使用示例：
 *   YY_PACK_PRINT_MEMBER( DeviceConfig, C( fmtPrice, price ), O( id, name ) );
 ************************************************************************/
#define YY_PACK_PRINT_MEMBER( TYPE, ... )                                    \
    YY_PACK_PRINT_DECLARE(                                                   \
        TYPE, YY_PACK_FOREACH_GROUP( YY_PACK_PRINT_DISPATCH, __VA_ARGS__ ) ) \
    inline std::ostream& operator<<( std::ostream& os, const TYPE& obj )     \
    {                                                                        \
        yy::detail::printToStream( os, obj );                                \
        return os;                                                           \
    }                                                                        \
    inline yy::YDebug& operator<<( yy::YDebug& dbg, const TYPE& obj )        \
    {                                                                        \
        yy::detail::printToDebug( dbg, obj );                                \
        return dbg;                                                          \
    }

/************************************************************************
 * @brief   由成员注册表派生 PRINT 族能力（不重复写成员列表）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * **********************************************************************
 * @remarks
 * - 需先调用 YY_PACK_MEMBERS( TYPE, ... )（见 yy/yypack_member.h）；
 * - 等价于 YY_PACK_PRINT( TYPE, 全部成员... )，成员按登记顺序全部使用
 *   默认格式化；
 * - 与 YY_PACK_PRINT / YY_PACK_PRINT_MEMBER 生成同一份 traits 与
 *   operator<<，三者只能选其一（重复声明会编译报错）；
 * - 需要成员级自定义格式化时仍用 YY_PACK_PRINT_MEMBER。
 *
 * 使用示例：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_PRINT_X( DeviceConfig );
 ************************************************************************/
#define YY_PACK_PRINT_X( TYPE )                                          \
    template <>                                                          \
    struct yy::detail::PrintFields<TYPE>                                 \
    {                                                                    \
        static constexpr const char* typeName() { return #TYPE; }        \
        static inline auto fields()                                      \
        {                                                                \
            return yy::detail::deriveTextFields<TYPE>();                 \
        }                                                                \
    };                                                                   \
    template <>                                                          \
    struct yy::detail::is_yypack_print<TYPE> : std::true_type            \
    {                                                                    \
    };                                                                   \
    inline std::ostream& operator<<( std::ostream& os, const TYPE& obj ) \
    {                                                                    \
        yy::detail::printToStream( os, obj );                            \
        return os;                                                       \
    }                                                                    \
    inline yy::YDebug& operator<<( yy::YDebug& dbg, const TYPE& obj )    \
    {                                                                    \
        yy::detail::printToDebug( dbg, obj );                            \
        return dbg;                                                      \
    }
