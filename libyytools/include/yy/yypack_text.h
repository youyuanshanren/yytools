/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   TEXT 族：结构体 → 字符串（可读值 / 代码声明）
 * @file    yypack_text.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * TEXT 族提供三个互斥的宏（同一类型只能声明其中一个）：
 *
 *   YY_PACK_TEXT( TYPE, m1, m2, ... )                  基础宏：裸成员列表
 *   YY_PACK_TEXT_MEMBER( TYPE, C( func, m ), O( m ) )   MEMBER 宏：分组声明
 *   YY_PACK_TEXT_X( TYPE )                              派生宏：复用 YY_PACK_MEMBERS
 *
 * 基础宏 —— 全部成员都是常规成员，直接裸写：
 *   YY_PACK_TEXT( DeviceConfig, id, name, channels );
 *
 * MEMBER 宏 —— 需要成员级自定义时使用，**必须列全该类型的全部成员**：
 *   YY_PACK_TEXT_MEMBER( DeviceConfig, C( fmtPrice, price ), O( id, name ) );
 *   分组只有两种：
 *     O( m1, m2, ... )  普通成员，按默认规则转字符串
 *     C( func, m )      成员自定义格式化
 *
 * 派生宏 —— 成员已在 YY_PACK_MEMBERS( TYPE, ... ) 登记（见
 * yy/yypack_member.h）时使用，无需重复写成员列表：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_TEXT_X( DeviceConfig );
 *
 * 自定义格式化函数签名（成员值 + 字段名 → 字符串）：
 *   std::string func( const MemberType& value, const char* fieldName );
 *
 * 三个宏生成同一份 traits，重复声明会编译报错。
 *
 * 两个输出形态：
 *   yy::text::toString( obj )         —— 可读值（多行、字段名、类型名）
 *   yy::text::toDeclaration( obj, n )  —— 代码声明（字段名 = 值，供生成器消费）
 *
 * 与 JSON 族的关系：两族语法相似但**互不干涉**。JSON 的 FLAG（OE / EN / SL /
 * M / A / I / B）在 TEXT 族中不存在，写到那些分组名会编译报错（分组名未定义）。
 *
 * 本头同时提供 TEXT / PRINT 两族共用的渲染器（packRenderStruct），
 * PRINT 族（yy/yypack_print.h）复用之。
 *
 * 使用示例：
 *   #include "yy/yypack_text.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_TEXT( DeviceConfig, id, name, channels );
 *
 *   DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
 *   std::string  txt  = yy::text::toString( cfg );
 *   std::string  decl = yy::text::toDeclaration( cfg, "cfg" );
 ************************************************************************/
#pragma once

#include <cstddef>
#include <functional>
#include <iomanip>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "yy/yypack_fields.h"
#include "yy/yypack_member.h"

namespace yy {
namespace detail {

/************************************************************************
 * @brief   成员自定义格式化函数类型（TEXT / PRINT 两族共用）
 * **********************************************************************
 * @remarks
 * 类型擦除：owner 指向宿主对象，name 为字段名；由宏生成的 lambda 负责
 * 还原成具体成员类型后调用用户函数。
 ************************************************************************/
using PackFormatFn = std::function<std::string( const void*, const char* )>;

/************************************************************************
 * @brief   可打印字段描述符（TEXT / PRINT 两族共用元素类型）
 * @tparam  Ref 成员引用类型
 * ************************************************************************
 * @remarks
 * 两族的**元数据容器**互相独立（TextFields<T> / PrintFields<T>），
 * 但字段元素类型共用，渲染器因此可以复用；元数据不共享，修饰不外溢。
 ************************************************************************/
template <typename Ref>
struct PackTextField
{
    using ref_type = Ref;
    const char* name;
    Ref ref;
    PackFormatFn fmt;
};

/************************************************************************
 * @brief   成员注册表元素 → TEXT / PRINT 族字段项
 * @tparam  Ref 成员引用类型
 * @param   f   成员注册表字段项（PackField）
 * @return  PackTextField（使用默认格式化）
 ************************************************************************/
template <typename Ref>
inline PackTextField<Ref> packFieldToText( const PackField<Ref>& f )
{
    return PackTextField<Ref> { f.name, f.ref, nullptr };
}

/************************************************************************
 * @brief   从成员注册表派生 TEXT / PRINT 族字段 tuple
 * @tparam  T 已通过 YY_PACK_MEMBERS 登记的类型
 * @return  std::tuple<PackTextField<Ref>...>
 ************************************************************************/
template <typename T>
inline auto deriveTextFields()
{
    return mapMemberFields<T>(
        []( const auto& f ) { return packFieldToText( f ); } );
}

/************************************************************************
 * @brief   可迭代容器判定（std::string 除外）
 * @tparam  T 待检查的类型
 ************************************************************************/
template <typename T, typename = void>
struct IsPackContainer : std::false_type
{
};

template <typename T>
struct IsPackContainer<T,
                       std::void_t<decltype( std::declval<const T&>().begin() ),
                                   decltype( std::declval<const T&>().end() )>>
    : std::bool_constant<!std::is_same<T, std::string>::value
                         && !std::is_same<T, const char*>::value
                         && !std::is_same<T, char*>::value>
{
};

/************************************************************************
 * @brief   键值对判定（map 元素等）
 * @tparam  T 待检查的类型
 ************************************************************************/
template <typename T, typename = void>
struct IsPackPairLike : std::false_type
{
};

template <typename T>
struct IsPackPairLike<T,
                      std::void_t<decltype( std::declval<const T&>().first ),
                                  decltype( std::declval<const T&>().second )>>
    : std::true_type
{
};

/************************************************************************
 * @brief   浮点标量格式化（固定 4 位小数，局部设置格式不污染外层流）
 ************************************************************************/
template <typename T>
inline void packAppendFloat( std::ostream& os, T val )
{
    std::ostringstream tmp;
    tmp.setf( std::ios::fixed );
    tmp << std::setprecision( 4 ) << val;
    os << tmp.str();
}

/************************************************************************
 * @brief   输出单个标量值（按类型分派）
 ************************************************************************/
template <typename MemberType>
inline void packWriteScalar( std::ostream& os, const MemberType& val )
{
    if constexpr ( std::is_same<MemberType, const char*>::value
                   || std::is_same<MemberType, char*>::value
                   || std::is_same<MemberType, std::string>::value )
    {
        os << std::quoted( val );
    }
    else if constexpr ( std::is_same<MemberType, char>::value
                        || std::is_same<MemberType, signed char>::value
                        || std::is_same<MemberType, unsigned char>::value )
    {
        os << static_cast<int>( val );
    }
    else if constexpr ( std::is_floating_point<MemberType>::value )
    {
        packAppendFloat( os, val );
    }
    else
    {
        os << val;
    }
}

template <typename T, typename Fields>
inline void packRenderStruct( std::ostream& os,
                              const T& obj,
                              const Fields& fields,
                              const char* type_name,
                              const char* var_name,
                              bool compact,
                              const std::string& field_indent,
                              const std::string& close_indent,
                              bool is_root,
                              const char* field_prefix );

/************************************************************************
 * @brief   输出成员值 / 元素值（按类型分派）
 * @param   os      输出流
 * @param   val     值引用
 * @param   indent  当前层字段缩进（嵌套时用于计算子层缩进）
 * @param   compact 是否紧凑单行输出
 ************************************************************************/
template <typename MemberType>
inline void packWriteValueImpl( std::ostream& os,
                                const MemberType& val,
                                const std::string& indent,
                                bool compact,
                                const char* prefix );

/************************************************************************
 * @brief   输出单个成员（自定义格式化优先，否则按类型分派）
 * @param   os    输出流
 * @param   obj   宿主对象
 * @param   field 字段描述符
 * @param   indent 当前层字段缩进
 * @param   compact 是否紧凑单行输出
 ************************************************************************/
template <typename T, typename Field>
inline void packWriteMember( std::ostream& os,
                             const T& obj,
                             const Field& field,
                             const std::string& indent,
                             bool compact,
                             const char* prefix )
{
    using Ref = typename std::decay_t<Field>::ref_type;

    if ( field.fmt )
    {
        os << field.fmt( static_cast<const void*>( &obj ), field.name );
        return;
    }

    packWriteValueImpl( os, obj.*( Ref::ptr ), indent, compact, prefix );
}

/************************************************************************
 * @brief   输出成员值 / 元素值（按类型分派）
 ************************************************************************/
template <typename MemberType>
inline void packWriteValueImpl( std::ostream& os,
                                const MemberType& val,
                                const std::string& indent,
                                bool compact,
                                const char* prefix )
{
    if constexpr ( is_yypack_text<MemberType>::value )
    {
        const auto sub = TextFields<MemberType>::fields();
        packRenderStruct( os,
                          val,
                          sub,
                          nullptr,
                          nullptr,
                          compact,
                          indent + "    ",
                          indent,
                          false,
                          prefix );
    }
    else if constexpr ( is_yypack_print<MemberType>::value )
    {
        const auto sub = PrintFields<MemberType>::fields();
        packRenderStruct( os,
                          val,
                          sub,
                          nullptr,
                          nullptr,
                          compact,
                          indent + "    ",
                          indent,
                          false,
                          prefix );
    }
    else if constexpr ( std::is_array<MemberType>::value )
    {
        os << ( compact ? "{" : "{ " );
        bool first = true;
        for ( const auto& elem : val )
        {
            if ( !first )
            {
                os << ( compact ? "," : ", " );
            }
            first = false;
            packWriteValueImpl( os, elem, indent, compact, prefix );
        }
        os << ( compact ? "}" : " }" );
    }
    else if constexpr ( IsPackText<MemberType>::value )
    {
        // 扩展文本容器（如 Qt 的 QString）：按转换器取字节后当字符串输出，
        // 必须排在 IsPackContainer 之前，否则会被逐字符展开。
        os << std::quoted( PackTextCodec<MemberType>::toBytes( val ) );
    }
    else if constexpr ( IsPackBytes<MemberType>::value )
    {
        // 扩展字节容器（如 Qt 的 QByteArray）：按转换器取字节后原样输出。
        const std::string bytes = PackBytesCodec<MemberType>::toBytes( val );
        os << bytes;
    }
    else if constexpr ( IsPackContainer<MemberType>::value )
    {
        os << ( compact ? "{" : "{ " );
        bool first = true;
        for ( const auto& elem : val )
        {
            if ( !first )
            {
                os << ( compact ? "," : ", " );
            }
            first = false;
            if constexpr ( IsPackPairLike<
                               typename std::decay_t<decltype( elem )>>::value )
            {
                os << elem.first << ": ";
                packWriteValueImpl( os, elem.second, indent, compact, prefix );
            }
            else
            {
                packWriteValueImpl( os, elem, indent, compact, prefix );
            }
        }
        os << ( compact ? "}" : " }" );
    }
    else
    {
        packWriteScalar( os, val );
    }
}

/************************************************************************
 * @brief   输出结构体（TEXT / PRINT 两族共用渲染器）
 * @param   os           输出流
 * @param   obj          结构体引用
 * @param   fields       字段元数据 tuple
 * @param   type_name    类型名（根对象用；嵌套传 nullptr）
 * @param   var_name     根变量名
 * @param   compact      是否紧凑单行输出
 * @param   field_indent 字段缩进
 * @param   close_indent 结束括号缩进
 * @param   is_root      是否根对象
 * @param   field_prefix 非紧凑输出时字段名前的前缀（"." 或 ""）
 ************************************************************************/
template <typename T, typename Fields>
inline void packRenderStruct( std::ostream& os,
                              const T& obj,
                              const Fields& fields,
                              const char* type_name,
                              const char* var_name,
                              bool compact,
                              const std::string& field_indent,
                              const std::string& close_indent,
                              bool is_root,
                              const char* field_prefix )
{
    if ( is_root )
    {
        if ( type_name != nullptr )
        {
            os << type_name;
        }
        if ( !compact )
        {
            if ( var_name != nullptr && var_name[ 0 ] != '\0' )
            {
                os << " " << var_name;
            }
            os << " = ";
        }
        os << ( compact ? "{" : "{\n" );
    }
    else
    {
        os << ( compact ? "{" : "{\n" );
    }

    bool first = true;
    std::apply(
        [ & ]( const auto&... f )
        {
            ( (
                  [ & ]( const auto& field )
                  {
                      if ( compact )
                      {
                          if ( !first )
                          {
                              os << ",";
                          }
                          os << field.name << "=";
                      }
                      else
                      {
                          os << field_indent << field_prefix << field.name
                             << " = ";
                      }
                      first = false;
                      packWriteMember(
                          os, obj, field, field_indent, compact, field_prefix );
                      if ( !compact )
                      {
                          os << ",\n";
                      }
                  } )( f ),
              ... );
        },
        fields );

    if ( compact )
    {
        os << "}";
    }
    else
    {
        os << close_indent << "}";
    }
}

}  // namespace detail

namespace text {

/************************************************************************
 * @brief   结构体 → 可读字符串
 * @tparam  T 已通过 YY_PACK_TEXT 声明的结构体类型
 * @param   obj 待输出对象
 * @param   name 根变量名；为空时不打印变量名
 * @return  std::string 可读文本
 ************************************************************************/
template <typename T>
inline std::string toString( const T& obj, const char* name = nullptr )
{
    std::ostringstream os;
    detail::packRenderStruct( os,
                              obj,
                              detail::TextFields<T>::fields(),
                              detail::TextFields<T>::typeName(),
                              name,
                              false,
                              "    ",
                              "",
                              true,
                              "." );
    return os.str();
}

/************************************************************************
 * @brief   结构体 → 代码声明（字段名 = 值）
 * @tparam  T 已通过 YY_PACK_TEXT 声明的结构体类型
 * @param   obj 待输出对象
 * @param   name 变量名
 * @return  std::string 代码片段
 * **********************************************************************
 * @remarks
 * yytools 不提供「成员类型名字符串」（C++17 无反射），因此本形态只输出
 * 字段名与取值；类型信息由调用方（代码生成器）自行补全。
 ************************************************************************/
template <typename T>
inline std::string toDeclaration( const T& obj, const char* name = nullptr )
{
    std::ostringstream os;
    os << detail::TextFields<T>::typeName();
    if ( name != nullptr && name[ 0 ] != '\0' )
    {
        os << " " << name;
    }
    os << "\n{\n";

    const auto fields = detail::TextFields<T>::fields();
    std::apply(
        [ & ]( const auto&... f )
        {
            ( (
                  [ & ]( const auto& field )
                  {
                      os << "    " << field.name << " = ";
                      detail::packWriteMember(
                          os, obj, field, "    ", true, "" );
                      os << ";\n";
                  } )( f ),
              ... );
        },
        fields );

    os << "};";
    return os.str();
}

}  // namespace text
}  // namespace yy

//=============================================================================
// TEXT 族宏：基础宏（裸成员）/ MEMBER 宏（O / C 分组）
//=============================================================================

/************************************************************************
 * @brief   TEXT 族普通成员项
 * @param   M 成员名
 ************************************************************************/
#define YY_PACK_TEXT_ITEM_O( M )                               \
    yy::detail::PackTextField<yy::detail::MemberRef<T, &T::M>> \
    {                                                          \
        #M, {}, nullptr                                        \
    }

/************************************************************************
 * @brief   TEXT 族自定义格式化成员项
 * @param   FUNC 自定义格式化函数
 * @param   M    成员名
 ************************************************************************/
#define YY_PACK_TEXT_ITEM_C( FUNC, M )                                   \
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

#define YY_PACK_TEXT_GRP_O( ... ) \
    YY_PACK_FOREACH_ITEM( YY_PACK_TEXT_ITEM_O, __VA_ARGS__ )
#define YY_PACK_TEXT_GRP_C( FUNC, M ) YY_PACK_TEXT_ITEM_C( FUNC, M )

#define YY_PACK_TEXT_DISPATCH( M )    YY_PACK_TEXT_GRP_##M

/************************************************************************
 * @brief   TEXT 族 traits 声明（基础宏与 MEMBER 宏共用）
 * @param   TYPE    结构体类型名
 * @param   FIELDS  字段元数据表达式（逗号分隔的 PackTextField 项）
 * **********************************************************************
 * @remarks
 * 仅供 YY_PACK_TEXT / YY_PACK_TEXT_MEMBER 内部使用，不对外承诺语义。
 ************************************************************************/
#define YY_PACK_TEXT_DECLARE( TYPE, FIELDS )                      \
    template <>                                                   \
    struct yy::detail::TextFields<TYPE>                           \
    {                                                             \
        static constexpr const char* typeName() { return #TYPE; } \
        static inline auto fields()                               \
        {                                                         \
            using T = TYPE;                                       \
            return std::make_tuple( FIELDS );                     \
        }                                                         \
    };                                                            \
    template <>                                                   \
    struct yy::detail::is_yypack_text<TYPE> : std::true_type      \
    {                                                             \
    };

/************************************************************************
 * @brief   声明结构体的 TEXT 族能力（结构体 → 字符串）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  成员名列表（裸成员，最多 30 个）
 * **********************************************************************
 * @remarks
 * - 生成 yy::detail::TextFields<TYPE> 特化：fields() 返回 (字段名, 成员引用,
 *   自定义格式化) tuple，typeName() 返回类型名；
 * - 成员顺序即输出顺序；
 * - 需要成员级自定义时改用 YY_PACK_TEXT_MEMBER；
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
 *   YY_PACK_TEXT( DeviceConfig, id, name, channels );
 ************************************************************************/
#define YY_PACK_TEXT( TYPE, ... ) \
    YY_PACK_TEXT_DECLARE(         \
        TYPE, YY_PACK_FOREACH_ITEM( YY_PACK_TEXT_ITEM_O, __VA_ARGS__ ) )

/************************************************************************
 * @brief   声明结构体的 TEXT 族能力（成员级自定义形态）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  分组列表：O( 普通成员 ) / C( 自定义格式化函数, 成员 )
 * **********************************************************************
 * @remarks
 * - 与 YY_PACK_TEXT / YY_PACK_TEXT_X 生成**完全相同**的 traits，三者只能选其一；
 * - **必须列全该类型的全部成员**（定制的写 C 组，其余写 O 组），
 *   漏写的成员不会被序列化；
 * - O 组内可列多个成员，组数最多 30，单组内成员最多 30；
 * - 本宏**不识别** JSON 族的 FLAG / M / A / I / B。
 *
 * 使用示例：
 *   YY_PACK_TEXT_MEMBER( DeviceConfig, C( fmtPrice, price ), O( id, name ) );
 ************************************************************************/
#define YY_PACK_TEXT_MEMBER( TYPE, ... ) \
    YY_PACK_TEXT_DECLARE(                \
        TYPE, YY_PACK_FOREACH_GROUP( YY_PACK_TEXT_DISPATCH, __VA_ARGS__ ) )

/************************************************************************
 * @brief   由成员注册表派生 TEXT 族能力（不重复写成员列表）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * **********************************************************************
 * @remarks
 * - 需先调用 YY_PACK_MEMBERS( TYPE, ... )（见 yy/yypack_member.h）；
 * - 等价于 YY_PACK_TEXT( TYPE, 全部成员... )，成员按登记顺序全部使用
 *   默认格式化；
 * - 与 YY_PACK_TEXT / YY_PACK_TEXT_MEMBER 生成同一份 traits，三者只能
 *   选其一（重复声明会编译报错）；
 * - 需要成员级自定义格式化时仍用 YY_PACK_TEXT_MEMBER。
 *
 * 使用示例：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_TEXT_X( DeviceConfig );
 ************************************************************************/
#define YY_PACK_TEXT_X( TYPE )                                        \
    template <>                                                       \
    struct yy::detail::TextFields<TYPE>                               \
    {                                                                 \
        static constexpr const char* typeName() { return #TYPE; }     \
        static inline auto fields()                                   \
        {                                                             \
            return yy::detail::deriveTextFields<TYPE>();              \
        }                                                             \
    };                                                                \
    template <>                                                       \
    struct yy::detail::is_yypack_text<TYPE> : std::true_type          \
    {                                                                 \
    };
