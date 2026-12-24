/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   结构体可读字符串打印（C++17）
 *          一行宏把任意结构体转成可读文本，支持嵌套结构、
 *          C 数组与第三方结构体；不使用 concepts / std::format。
 * @file    yypack_struct_str.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.2
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * - 提供函数 yy::structToStr(obj, name) 与宏 YY_STRUCT_STR(obj, txt)；
 * - 成员元数据由 YY_PACK_STRUCT_STR 声明，或先登记 YY_PACK_MEMBERS
 *   再用 YY_PACK_STRUCT_STR_X 派生；
 * - 纯 C++17 实现（if constexpr / fold expression / ostringstream），
 *   不再有 C++20 专属的 concepts / std::format / YY_HAS_CXX20 分支；
 * - 旧版独立单文件打印工具已归档到 yy/standalone/struct_out_str.h，
 *   与本头互不依赖。
 *
 * 使用示例：
 *   #include "yy/yypack_struct_str.h"
 *
 *   struct Point { int x; int y; };
 *   struct CameraCfg
 *   {
 *       int         id;
 *       Point       offset;
 *       float       gains[ 2 ];
 *       std::string name;
 *   };
 *   YY_PACK_STRUCT_STR( Point, x, y );
 *   YY_PACK_STRUCT_STR( CameraCfg, id, offset, gains, name );
 *
 *   CameraCfg cfg { 1, { 2, 3 }, { 1.5F, 2.5F }, "cam0" };
 *   std::string txt;
 *   YY_STRUCT_STR( cfg, txt );
 *   std::cout << txt << "\n";
 ************************************************************************/
#ifndef YY_YYPACK_STRUCT_STR_H
#define YY_YYPACK_STRUCT_STR_H

#include <cstddef>
#include <iomanip>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#include "yy/yypack_fields.h"
#include "yy/yypack_member.h"

namespace yy {
namespace detail {

/************************************************************************
 * @brief   STRUCT_STR 族字段元数据容器（主模板为空，由 YY_PACK_STRUCT_STR 生成特化）
 * @tparam  T 目标结构体类型
 ************************************************************************/
template <typename T>
struct StructStrFields
{
};

/************************************************************************
 * @brief   是否已声明 STRUCT_STR 族
 * @tparam  T 待检查的类型
 ************************************************************************/
template <typename T>
struct is_struct_str : std::false_type
{
};

/************************************************************************
 * @brief   数值元素类型判定
 ************************************************************************/
template <typename T>
struct StructStrIsNumeric
    : std::disjunction<std::is_arithmetic<T>,
                       std::is_same<T, char>,
                       std::is_same<T, signed char>,
                       std::is_same<T, unsigned char>>
{
};

/************************************************************************
 * @brief   最内层数值数组判定
 ************************************************************************/
template <typename T>
struct StructStrIsInnermostNumericArray
    : std::conjunction<std::is_array<T>,
                       StructStrIsNumeric<typename std::remove_extent<T>::type>>
{
};

/************************************************************************
 * @brief   去掉引用与 cv 限定
 ************************************************************************/
template <typename T>
using StructStrRemoveCvRef =
    typename std::remove_cv<typename std::remove_reference<T>::type>::type;

/************************************************************************
 * @brief   按 4 位小数格式化浮点标量（局部设置格式，不污染外层流）
 ************************************************************************/
template <typename T>
inline void structStrAppendFloat( std::ostringstream& ss, T val )
{
    std::ostringstream tmp;
    tmp.setf( std::ios::fixed );
    tmp << std::setprecision( 4 ) << val;
    ss << tmp.str();
}

template <typename T>
void structStrCodeImpl( const T& obj,
                        const char* name,
                        std::string& txt,
                        bool is_root,
                        int indent_level,
                        bool compact );

/************************************************************************
 * @brief   递归序列化数组
 ************************************************************************/
template <typename Array>
void structStrSerializeArray( std::ostringstream& ss,
                              const Array& arr,
                              int indent_level,
                              bool compact )
{
    using Element         = typename std::remove_extent<Array>::type;
    constexpr size_t size = std::extent<Array, 0>::value;
    constexpr bool is_innermost =
        StructStrIsInnermostNumericArray<Array>::value;

    const std::string indent( static_cast<size_t>( indent_level ) * 4, ' ' );

    if ( !is_innermost )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";
    }

    for ( size_t i = 0; i < size; ++i )
    {
        if ( i != 0 )
        {
            if ( is_innermost )
            {
                ss << ", ";
            }
            else
            {
                ss << ",\n";
            }
        }

        if ( !is_innermost )
        {
            ss << indent << "    ";
        }

        const auto& elem = arr[ i ];
        if constexpr ( std::is_array<Element>::value )
        {
            structStrSerializeArray(
                ss,
                elem,
                is_innermost ? indent_level : indent_level + 1,
                compact );
        }
        else if constexpr ( is_struct_str<Element>::value )
        {
            std::string nested_txt;
            structStrCodeImpl(
                elem, nullptr, nested_txt, false, indent_level + 1, compact );
            ss << nested_txt;
        }
        else if constexpr ( std::is_same<Element, char>::value
                            || std::is_same<Element, signed char>::value
                            || std::is_same<Element, unsigned char>::value )
        {
            ss << static_cast<int>( elem );
        }
        else if constexpr ( std::is_same<Element, const char*>::value
                            || std::is_same<Element, char*>::value
                            || std::is_same<Element, std::string>::value )
        {
            ss << std::quoted( elem );
        }
        else
        {
            ss << elem;
        }
    }

    if ( is_innermost )
    {
        ss << " }";
    }
    else
    {
        ss << "\n" << indent << "}";
    }
}

/************************************************************************
 * @brief   输出结构体字段
 ************************************************************************/
template <typename T>
void structStrCodeImpl( const T& obj,
                        const char* name,
                        std::string& txt,
                        bool is_root,
                        int indent_level,
                        bool compact )
{
    std::ostringstream ss;
    const std::string indent( static_cast<size_t>( indent_level ) * 4, ' ' );

    if ( is_root )
    {
        ss << indent << StructStrFields<T>::typeName();
        if ( name != nullptr && name[ 0 ] != '\0' )
        {
            ss << " " << name;
        }
        ss << " = {\n";
    }
    else if ( !compact )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";
    }

    constexpr auto fields = StructStrFields<T>::fields();
    std::apply(
        [ & ]( const auto&... field )
        {
            ( (
                  [ & ]( const auto& f )
                  {
                      const std::string fieldIndent(
                          static_cast<size_t>( indent_level + 1 ) * 4, ' ' );
                      ss << fieldIndent << "." << f.name << " = ";

                      using MemberType =
                          StructStrRemoveCvRef<decltype( obj.*( f.ref.ptr ) )>;
                      if constexpr ( is_struct_str<MemberType>::value )
                      {
                          std::string nested_txt;
                          structStrCodeImpl( obj.*( f.ref.ptr ),
                                             nullptr,
                                             nested_txt,
                                             false,
                                             indent_level + 1,
                                             compact );
                          ss << nested_txt;
                      }
                      else if constexpr ( std::is_array<MemberType>::value )
                      {
                          structStrSerializeArray( ss,
                                                   obj.*( f.ref.ptr ),
                                                   indent_level + 1,
                                                   compact );
                      }
                      else if constexpr ( std::is_floating_point<
                                              MemberType>::value )
                      {
                          structStrAppendFloat( ss, obj.*( f.ref.ptr ) );
                      }
                      else if constexpr ( std::is_same<MemberType,
                                                       const char*>::value
                                          || std::is_same<MemberType,
                                                          char*>::value
                                          || std::is_same<MemberType,
                                                          std::string>::value )
                      {
                          ss << std::quoted( obj.*( f.ref.ptr ) );
                      }
                      else if constexpr ( std::is_same<MemberType, char>::value
                                          || std::is_same<MemberType,
                                                          signed char>::value
                                          || std::is_same<
                                              MemberType,
                                              unsigned char>::value )
                      {
                          ss << static_cast<int>( obj.*( f.ref.ptr ) );
                      }
                      else
                      {
                          ss << obj.*( f.ref.ptr );
                      }

                      if ( !compact )
                      {
                          ss << ",\n";
                      }
                      else
                      {
                          ss << ", ";
                      }
                  } )( field ),
              ... );
        },
        fields );

    if ( compact )
    {
        std::string temp = ss.str();
        if ( temp.size() >= 2 && temp.substr( temp.size() - 2 ) == ", " )
        {
            temp.resize( temp.size() - 2 );
        }
        ss.str( temp );
        ss << " }";
    }
    else
    {
        const std::string closingIndent(
            static_cast<size_t>( indent_level ) * 4, ' ' );
        ss << closingIndent << "}";
    }

    if ( is_root )
    {
        ss << ";";
    }

    txt = ss.str();
}

}  // namespace detail

/************************************************************************
 * @brief   将结构体转换为可读字符串
 * @tparam T 已通过 YY_PACK_STRUCT_STR 声明成员元数据的结构体类型
 * @param   obj 待输出对象
 * @param   name 根变量名；为空时不打印根变量名
 * @return  std::string 可读文本（根对象以分号结尾）
 ************************************************************************/
template <typename T>
std::string structToStr( const T& obj, const char* name = nullptr )
{
    std::string txt;
    detail::structStrCodeImpl( obj, name, txt, true, 0, false );
    return txt;
}

}  // namespace yy

#define YY_STRUCT_STR( obj, out ) ( ( out ) = yy::structToStr( ( obj ), #obj ) )

//=============================================================================
// STRUCT_STR 族宏：裸成员列表
//=============================================================================

/************************************************************************
 * @brief   STRUCT_STR 族普通成员项
 * @param   M 成员名
 ************************************************************************/
#define YY_PACK_STRUCT_STR_ITEM_O( M )                               \
    yy::detail::PackField<yy::detail::MemberRef<T, &T::M>>           \
    {                                                                \
        #M, yy::detail::MemberRef<T, &T::M> {}                      \
    }

/************************************************************************
 * @brief   STRUCT_STR 族 traits 声明
 * @param   TYPE    结构体类型名
 * @param   FIELDS  字段元数据表达式
 ************************************************************************/
#define YY_PACK_STRUCT_STR_DECLARE( TYPE, FIELDS )                      \
    template <>                                                         \
    struct yy::detail::StructStrFields<TYPE>                            \
    {                                                                  \
        static constexpr const char* typeName() { return #TYPE; }      \
        static constexpr auto fields()                                    \
        {                                                              \
            using T = TYPE;                                            \
            return std::make_tuple( FIELDS );                          \
        }                                                              \
    };                                                                 \
    template <>                                                         \
    struct yy::detail::is_struct_str<TYPE> : std::true_type            \
    {                                                                  \
    };

/************************************************************************
 * @brief   声明结构体的 STRUCT_STR 族能力（结构体 → 可读字符串）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  成员名列表（裸成员，最多 30 个，顺序即输出顺序）
 * **********************************************************************
 * @remarks
 * - 生成 yy::detail::StructStrFields<TYPE> 特化与 is_struct_str<TYPE> 标记；
 * - 成员顺序即打印顺序；
 * - 支持嵌套结构体（嵌套类型也需声明 YY_PACK_STRUCT_STR）、
 *   C 数值数组、结构体数组、std::string / 字符指针；
 * - 与 JSON / TEXT / PRINT / BUFFER / STREAM 各族互不干涉，
 *   同一类型可同时声明多个族的宏。
 *
 * 使用示例：
 *   struct Point { int x; int y; };
 *   YY_PACK_STRUCT_STR( Point, x, y );
 ************************************************************************/
#define YY_PACK_STRUCT_STR( TYPE, ... ) \
    YY_PACK_STRUCT_STR_DECLARE(         \
        TYPE, YY_PACK_FOREACH_ITEM( YY_PACK_STRUCT_STR_ITEM_O, __VA_ARGS__ ) )

/************************************************************************
 * @brief   由成员注册表派生 STRUCT_STR 族能力（不重复写成员列表）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * **********************************************************************
 * @remarks
 * - 需先调用 YY_PACK_MEMBERS( TYPE, ... )（见 yy/yypack_member.h）；
 * - 与 YY_PACK_STRUCT_STR 生成同一份 traits，二者只能选其一
 *   （重复声明会编译报错）；
 * - MemberList 的元素类型（PackField）与 StructStrFields 元素同型，
 *   直接复用，无转换开销。
 *
 * 使用示例：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name );
 *   YY_PACK_STRUCT_STR_X( DeviceConfig );
 ************************************************************************/
#define YY_PACK_STRUCT_STR_X( TYPE )                                    \
    template <>                                                         \
    struct yy::detail::StructStrFields<TYPE>                            \
    {                                                                   \
        static constexpr const char* typeName() { return #TYPE; }       \
        static constexpr auto fields()                                  \
        {                                                               \
            return yy::detail::MemberList<TYPE>::fields();              \
        }                                                               \
    };                                                                  \
    template <>                                                         \
    struct yy::detail::is_struct_str<TYPE> : std::true_type             \
    {                                                                   \
    };

#endif  // YY_YYPACK_STRUCT_STR_H
