/************************************************************************
 * @copyright Copyright (c) 2025
 *            All rights reserved.
 * **********************************************************************
 * @brief   结构体可读字符串打印（XPACK_EXT_STR + STR_STRU）
 *          一行宏把任意结构体转成可读文本，支持嵌套结构、数组与第三方结构体。
 * @file    struct_out_str.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2025-03-13
 * **********************************************************************
 * @remarks
 * - XPACK_EXT_STR( Type, member1, member2, ... )（定义在 member_reflect.h）：
 *   在结构体外声明参与打印的成员，支持嵌套结构体、数组（含结构体数组），
 *   以及无法改动的第三方结构体（外部声明即可）；同一份成员声明同时供
 *   data_stream.h 的 DataStream 序列化复用；
 * - STR_STRU( obj, txt )：把对象打印成"成员名 = 值"的可读字符串，含嵌套；
 *   根对象输出"类型名 变量名 = { ... };"，标量浮点固定 4 位小数（数组
 *   元素按默认格式输出），字符按整数值输出，字符串加引号，最内层数值
 *   数组单行、外层数组换行缩进；
 * - C++20 专属实现（concepts + std::format）：整个实现用 YY_HAS_CXX20
 *   隔离，C++17 下误 include 不报错，STR_STRU 退化为 no-op；
 * - YY_HAS_CXX20 探测须先包含 <version> 再判 __cpp_lib_format：库特性宏
 *   只有在包含对应标准库头（或 <version>）之后才会被定义；
 * - 本工具仅供 demo / 调试使用（xms 工程按 C++17 构建，不 include 本文件）。
 *
 * 使用示例：
 *   struct Point { int x; int y; };
 *   struct CameraCfg
 *   {
 *       int         id;
 *       Point       offset;      // 嵌套结构体
 *       float       gains[ 2 ];  // 数值数组（单行输出）
 *       std::string name;
 *   };
 *   XPACK_EXT_STR( Point, x, y );
 *   XPACK_EXT_STR( CameraCfg, id, offset, gains, name );
 *
 *   CameraCfg cfg = { 1, { 2, 3 }, { 1.5F, 2.5F }, "cam0" };
 *   std::string txt;
 *   STR_STRU( cfg, txt );        // 生成含嵌套与数组的可读文本
 *   std::cout << txt << "\n";
 ************************************************************************/
#pragma once

#include "yy/member_reflect.h"

#if defined( __has_include )
#if __has_include( <version> )
#include <version>
#endif
#endif

#if defined( __cpp_concepts ) && __cpp_concepts >= 201907L \
    && defined( __cpp_lib_format ) && __cpp_lib_format >= 201907L
#define YY_HAS_CXX20 1
#endif

#ifndef YY_HAS_CXX20

#include <string>

// C++17 fallback：STR_STRU 编译通过但不产出结构化文本（打印实现是
// C++20 专属，本头在工程中无实际使用）。XPACK_EXT_STR / XPackTraits
// 来自 member_reflect.h，C++17 下仍生成成员元数据（供 DataStream 等
// 使用），不再退化为 no-op。
#define STR_STRU( A, B ) ( (void)sizeof( A ), ( B ).clear() )

#else  // YY_HAS_CXX20

#include <concepts>
#include <format>
#include <iomanip>
#include <sstream>
#include <tuple>
#include <type_traits>



// 成员反射基础设施（YYR_* 宏、XPackTraits 主模板、XPACK_EXT_STR 外部
// 声明宏、is_xpack_struct 判定）统一来自 member_reflect.h（C++17 即可用），
// 本头只负责把元数据转成可读文本；此处通过 yy:: 前缀引用元数据模板。

// 可打印结构体概念（已由 XPACK_EXT_STR 声明成员元数据的类型）
template <typename T>
concept XPackStruct = requires {
    { yy::XPackTraits<T>::structName() } -> std::convertible_to<const char*>;
    {
        yy::XPackTraits<T>::fields()
    } -> std::same_as<decltype( yy::XPackTraits<T>::fields() )>;
};

namespace XPACK::txt {

// 前向声明 codeImpl
template <typename T>

/************************************************************************
 * @brief   声明将结构体字段输出为结构化文本的函数
 * @tparam T 待输出的结构体类型
 * @param   obj 待输出对象
 * @param   name 根对象名称，嵌套对象可传空指针
 * @param   txt 接收文本的strings
 * @param   is_root 是否为根对象
 * @param   indent_level 当前缩进层级
 * @param   compact 是否使用紧凑格式
 * **********************************************************************
 * @remarks
 * 这是 codeImpl 的前向声明，实现在本头文件后续定义
 * 根对象会输出类型名和变量名，紧凑模式减少换行和缩进
 ************************************************************************/
void codeImpl( const T& obj,
               const char* name,
               std::string& txt,
               bool is_root,
               int indent_level,
               bool compact = false );

// 类型特征：判断是否是数值类型（不包括字符串和结构体）
template <typename T>
struct is_numeric_element
    : std::disjunction<std::is_arithmetic<T>,
                       std::is_same<T, char>,
                       std::is_same<T, signed char>,
                       std::is_same<T, unsigned char>>
{
};

// 判断是否为最内层数值数组（元素类型不是数组）
template <typename T>
struct is_innermost_numeric_array
    : std::conjunction<std::is_array<T>,
                       is_numeric_element<std::remove_extent_t<T>>>
{
};

// 递归序列化多维数组
template <typename Array>

/************************************************************************
 * @brief   递归将多维数组序列化为文本
 * @tparam Array 待序列化的数组类型
 * @param   ss 接收文本的输出流
 * @param   arr 待序列化数组
 * @param   indent_level 当前缩进层级
 * @param   compact 紧凑模式标记，递归时继续传递
 * **********************************************************************
 * @remarks
 * 使用最内层数值数组判定来决定采用紧凑单行格式还是换行缩进格式
 * 最内层数值数组按一行输出，外层数组按层级换行缩进
 * 数组元素为结构体时递归调用 codeImpl
 ************************************************************************/
void serializeArray( std::stringstream& ss,
                     const Array& arr,
                     int indent_level,
                     bool compact )
{
    using Element               = std::remove_extent_t<Array>;
    constexpr size_t size       = std::extent_v<Array, 0>;
    constexpr bool is_innermost = is_innermost_numeric_array<Array>::value;

    const std::string indent( indent_level * 4, ' ' );
    // const bool is_numeric = is_numeric_element<Element>::value;

    // 外层数组：换行+缩进
    if ( !is_innermost )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";  // 最内层数组：紧凑模式
    }

    for ( size_t i = 0; i < size; ++i )
    {
        // 元素分隔符处理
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

        // 非最内层数组元素缩进
        if ( !is_innermost )
        {
            ss << indent << "    ";
        }

        // 递归处理元素
        const auto& elem = arr[ i ];
        if constexpr ( std::is_array_v<Element> )
        {
            serializeArray( ss,
                            elem,
                            is_innermost ? indent_level : indent_level + 1,
                            compact );
        }
        else if constexpr ( XPackStruct<Element> )
        {
            std::string nested_txt;
            codeImpl(
                elem, nullptr, nested_txt, false, indent_level + 1, compact );
            ss << nested_txt;
        }
        else
        {
            // 基本类型处理
            if constexpr ( std::is_same_v<Element, char>
                           || std::is_same_v<Element, signed char>
                           || std::is_same_v<Element, unsigned char> )
            {
                ss << static_cast<int>( elem );
            }
            else if constexpr ( std::is_same_v<Element, const char*>
                                || std::is_same_v<Element, char*>
                                || std::is_same_v<Element, std::string> )
            {
                ss << std::quoted( elem );
            }
            else
            {
                ss << elem;
            }
        }
    }

    // 数组闭合处理
    if ( is_innermost )
    {
        ss << " }";
    }
    else
    {
        ss << "\n" << indent << "}";
    }
}

template <typename T>

/************************************************************************
 * @brief   将结构体字段按配置格式写入文本
 * @tparam T 待输出的结构体类型
 * @param   obj 待输出对象
 * @param   name 根对象名称，嵌套对象可传空指针
 * @param   txt 接收文本的字符串
 * @param   is_root 是否为根对象
 * @param   indent_level 当前缩进层级
 * @param   compact 是否使用紧凑格式
 * **********************************************************************
 * @remarks
 * 根据字段类型分别处理嵌套结构体、数组、浮点数、字符串和字符
 * 浮点数按四位小数输出，字符按整数值输出，字符串加引号
 * 紧凑模式会移除末尾分隔符并压缩换行，根对象输出末尾分号
 ************************************************************************/
void codeImpl( const T& obj,
               const char* name,
               std::string& txt,
               bool is_root,
               int indent_level,
               bool compact )
{
    std::stringstream ss;
    const std::string indent( indent_level * 4, ' ' );

    // 结构体头
    if ( is_root )
    {
        ss << indent << yy::XPackTraits<T>::structName() << " " << name << " = {\n";
    }
    else if ( !compact )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";  // 紧凑模式直接以 { 开头
    }

    // 处理字段
    constexpr auto fields = yy::XPackTraits<T>::fields();
    std::apply(
        [ & ]( const auto&... field )
        {
            ( (
                  [ & ]<typename Field>( const Field& f )
                  {
                      const std::string fieldIndent( ( indent_level + 1 ) * 4,
                                                     ' ' );
                      ss << fieldIndent << "." << f.first << " = ";

                      // using MemberType =
                      //     std::decay_t<decltype( obj.*( f.second ) )>;

                      using MemberType =
                          std::remove_cvref_t<decltype( obj.*( f.second ) )>;
                      if constexpr ( XPackStruct<MemberType> )
                      {
                          std::string nested_txt;
                          codeImpl( obj.*( f.second ),
                                    nullptr,
                                    nested_txt,
                                    false,
                                    indent_level + 1 );
                          ss << nested_txt;
                      }
                      else if constexpr ( std::is_array_v<MemberType> )
                      {
                          serializeArray( ss,
                                          obj.*( f.second ),
                                          indent_level + 1,
                                          compact );
                      }
                      else if constexpr ( std::is_floating_point_v<MemberType> )
                      {
                          ss << std::format( "{0:.4f}", obj.*( f.second ) );
                      }
                      else if constexpr ( std::is_same_v<MemberType,
                                                         const char*>
                                          || std::is_same_v<MemberType, char*>
                                          || std::is_same_v<MemberType,
                                                            std::string> )
                      {
                          // 字符串类型：添加引号
                          ss << std::quoted( obj.*( f.second ) );
                      }
                      else if constexpr ( std::is_same_v<MemberType, char>
                                          || std::is_same_v<MemberType,
                                                            signed char>
                                          || std::is_same_v<MemberType,
                                                            unsigned char> )
                      {
                          ss << static_cast<int>( obj.*( f.second ) );
                      }
                      else
                      {
                          ss << obj.*( f.second );
                      }

                      if ( !compact )
                      {
                          ss << ",\n";
                      }
                      else
                      {
                          ss << ", ";  // 紧凑模式字段用逗号分隔
                      }
                  } )( field ),
              ... );
        },
        fields );

    // 结构体尾
    if ( compact )
    {
        // 移除最后一个 ", "
        std::string temp = ss.str();
        if ( temp.size() >= 2 && temp.substr( temp.size() - 2 ) == ", " )
        {
            temp.resize( temp.size() - 2 );
        }
        ss.str( temp );
        ss << " }";  // 紧凑模式闭合括号
    }
    else
    {
        const std::string closingIndent( indent_level * 4, ' ' );
        ss << closingIndent << "}";
    }

    if ( is_root )
    {
        ss << ";";
    }

    txt = ss.str();
}

template <typename T>
void code( const T& obj, const char* name, std::string& txt )
{
    codeImpl( obj, name, txt, true, 0 );
}

}  // namespace XPACK::txt

#define STR_STRU( A, B ) XPACK::txt::code( A, #A, B )

#endif  // YY_HAS_CXX20
