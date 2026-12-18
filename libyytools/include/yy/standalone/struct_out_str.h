/************************************************************************
 * @copyright Copyright (c) 2025
 *            All rights reserved.
 * **********************************************************************
 * @brief   结构体调试输出（C++20 版）：把结构体字段展开成可读文本
 *          通过 XPACK_EXT_STR 声明结构体的字段列表，
 *          再用 STR_STRU( obj, txt ) 生成形如
 *          "TestStruct{ module_id: 1, str: \"abc\" }" 的调试字符串，
 *          支持嵌套结构体、数组与第三方结构体。
 * @file    struct_out_str.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2025-03-13
 * **********************************************************************
 * @remarks
 * - 本头是 C++20 专属（依赖 concepts 与 std::format），仅供调试使用；
 *   工程本体按 C++17 构建，不 include 它。
 * - 为让 C++17 下误 include 时不编译失败，用 YY_HAS_CXX20 隔离整个实现：
 *   C++17 下 STR_STRU 退化为 no-op（只清空目标字符串），
 *   XPACK_EXT_STR 退化为空宏，保证误用本头的 C++17 翻译单元仍能编译。
 * - 库特性宏（如 __cpp_lib_format）只有在包含对应标准库头文件
 *   （或 <version>）之后才会被定义，因此本头先引入 <version> 再做探测，
 *   否则探测恒为假。
 * - XPACK_EXT_STR 必须在结构体定义之后（成员需已声明）调用，
 *   它为 XPackTraits<StructName> 生成特化，提供字段名与成员指针的 tuple；
 *   字段列表最多 30 个（FOR_EACH 宏族的展开上限）。
 * - 数组字段按元素逐个展开并以逗号分隔；嵌套结构体递归展开。
 * - 输出为调试用途，不做转义与格式化美化，不可直接作为序列化协议使用
 *   （序列化请用 yy/standalone/serialize.h 或 yypack 系列）。
 ************************************************************************/

/***********************************************************************
//使用示例
struct TestStruct
{
    int module_id;
    int algo_id;
    int enable;
    int channel_output;
    float dc_value;
    std::string str;
};

XPACK_EXT_STR( TestStruct,
               module_id,
               algo_id,
               enable,
               channel_output,
               dc_value,
               str );

struct ThirdPartyStruct
{
    int x;
    char c;
    double d[ 2 ];
};

XPACK_EXT_STR( ThirdPartyStruct, x, c, d );  // 外部声明

struct Test2
{
    int a {};
    TestStruct b[ 2 ];
    char c {};
    int d[ 10 ] {};
};

XPACK_EXT_STR( Test2, a, b, c, d );

int test()
{
    // 测试嵌套结构和第三方结构体
    Test2 obj = {
        .a = 42,
        .b = { { 9, 32, 1, 7, 3.1415F, "223" }, { 1, 2, 3, 4, 5.5, "aaaa" } },
        .c = 65, // ASCII 码 'A'
        .d = { 1, 2, 3, 4, 5, 6 }
    };

    ThirdPartyStruct tps = { 100, 'Z', { 2.71828 } };

    std::string txt;
    STR_STRU( obj, txt );
    std::cout << txt << "\n\n";

    STR_STRU( tps, txt );
    std::cout << txt << "\n";
}
************************************************************************/
#pragma once

// 本头文件是 C++20 专属的调试工具（concepts + std::format），仅供 demo 使用；
// xms 工程按 C++17 构建，不 include 它。为让 C++17 下误 include 时不编译失败，
// 用 YY_HAS_CXX20 隔离整个实现，C++17 下 STR_STRU 退化为 no-op。
// 库特性宏（如 __cpp_lib_format）只有在包含对应标准库头文件（或 <version>）之后
// 才会被定义，因此先引入 <version> 再做探测，否则探测恒为假。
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

// C++17 fallback：编译通过但不产出结构化字符串（本头在工程中无实际使用）。
#define STR_STRU( A, B ) ( (void)sizeof( A ), ( B ).clear() )
// 字段声明在本模式下退化为空操作，保证误用本头的 C++17 翻译单元仍能编译。
#define XPACK_EXT_STR( StructName, ... )

#else  // YY_HAS_CXX20

#include <concepts>
#include <format>
#include <iomanip>
#include <sstream>
#include <tuple>
#include <type_traits>

// 宏展开辅助
// 基础宏
#define EXPAND( ... )            __VA_ARGS__
#define FOR_EACH_1( What, T, X ) What( T, X )
#define FOR_EACH_2( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_1( What, T, __VA_ARGS__ ) )
#define FOR_EACH_3( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_2( What, T, __VA_ARGS__ ) )
#define FOR_EACH_4( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_3( What, T, __VA_ARGS__ ) )
#define FOR_EACH_5( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_4( What, T, __VA_ARGS__ ) )
#define FOR_EACH_6( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_5( What, T, __VA_ARGS__ ) )
#define FOR_EACH_7( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_6( What, T, __VA_ARGS__ ) )
#define FOR_EACH_8( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_7( What, T, __VA_ARGS__ ) )
#define FOR_EACH_9( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_8( What, T, __VA_ARGS__ ) )
#define FOR_EACH_10( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_9( What, T, __VA_ARGS__ ) )
#define FOR_EACH_11( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_10( What, T, __VA_ARGS__ ) )
#define FOR_EACH_12( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_11( What, T, __VA_ARGS__ ) )
#define FOR_EACH_13( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_12( What, T, __VA_ARGS__ ) )
#define FOR_EACH_14( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_13( What, T, __VA_ARGS__ ) )
#define FOR_EACH_15( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_14( What, T, __VA_ARGS__ ) )
#define FOR_EACH_16( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_15( What, T, __VA_ARGS__ ) )
#define FOR_EACH_17( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_16( What, T, __VA_ARGS__ ) )
#define FOR_EACH_18( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_17( What, T, __VA_ARGS__ ) )
#define FOR_EACH_19( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_18( What, T, __VA_ARGS__ ) )
#define FOR_EACH_20( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_19( What, T, __VA_ARGS__ ) )
#define FOR_EACH_21( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_20( What, T, __VA_ARGS__ ) )
#define FOR_EACH_22( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_21( What, T, __VA_ARGS__ ) )
#define FOR_EACH_23( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_22( What, T, __VA_ARGS__ ) )
#define FOR_EACH_24( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_23( What, T, __VA_ARGS__ ) )
#define FOR_EACH_25( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_24( What, T, __VA_ARGS__ ) )
#define FOR_EACH_26( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_25( What, T, __VA_ARGS__ ) )
#define FOR_EACH_27( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_26( What, T, __VA_ARGS__ ) )
#define FOR_EACH_28( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_27( What, T, __VA_ARGS__ ) )
#define FOR_EACH_29( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_28( What, T, __VA_ARGS__ ) )
#define FOR_EACH_30( What, T, X, ... ) \
    What( T, X ), EXPAND( FOR_EACH_29( What, T, __VA_ARGS__ ) )

// 参数选择器宏
#define GET_MACRO( _1,   \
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
#define FOR_EACH( What, T, ... )    \
    EXPAND( GET_MACRO( __VA_ARGS__, \
                       FOR_EACH_30, \
                       FOR_EACH_29, \
                       FOR_EACH_28, \
                       FOR_EACH_27, \
                       FOR_EACH_26, \
                       FOR_EACH_25, \
                       FOR_EACH_24, \
                       FOR_EACH_23, \
                       FOR_EACH_22, \
                       FOR_EACH_21, \
                       FOR_EACH_20, \
                       FOR_EACH_19, \
                       FOR_EACH_18, \
                       FOR_EACH_17, \
                       FOR_EACH_16, \
                       FOR_EACH_15, \
                       FOR_EACH_14, \
                       FOR_EACH_13, \
                       FOR_EACH_12, \
                       FOR_EACH_11, \
                       FOR_EACH_10, \
                       FOR_EACH_9,  \
                       FOR_EACH_8,  \
                       FOR_EACH_7,  \
                       FOR_EACH_6,  \
                       FOR_EACH_5,  \
                       FOR_EACH_4,  \
                       FOR_EACH_3,  \
                       FOR_EACH_2,  \
                       FOR_EACH_1 )( What, T, __VA_ARGS__ ) )

#define XPACK_MAKE_PAIR( T, X ) std::make_pair( #X, &T::X )

// 元数据存储模板
template <typename T>
struct XPackTraits
{
    /************************************************************************
     * @brief   禁止默认元数据模板直接提供字段列表
     * **********************************************************************
     * @remarks
     * XPackTraits 是元数据存储模板
     * 具体类型由 XPACK_EXT_STR 宏提供特化实现，返回字段名与成员指针组成的 tuple
     ************************************************************************/
    static constexpr auto fields() = delete;

    /************************************************************************
     * @brief   禁止默认元数据模板直接提供结构体名称
     * **********************************************************************
     * @remarks
     * XPackTraits 是元数据存储模板
     * 具体类型由 XPACK_EXT_STR 宏提供特化实现，返回类型名的字符串字面量
     ************************************************************************/
    static constexpr const char* structName() = delete;
};

// 可序列化概念
template <typename T>
concept XPackStruct = requires {
    { XPackTraits<T>::structName() } -> std::convertible_to<const char*>;
    {
        XPackTraits<T>::fields()
    } -> std::same_as<decltype( XPackTraits<T>::fields() )>;
};

// 外部声明宏
#define XPACK_EXT_STR( StructName, ... )                                  \
    template <>                                                           \
    struct XPackTraits<StructName>                                        \
    {                                                                     \
        static constexpr auto fields()                                    \
        {                                                                 \
            using T = StructName;                                         \
            return std::make_tuple(                                       \
                FOR_EACH( XPACK_MAKE_PAIR, T, __VA_ARGS__ ) );            \
        }                                                                 \
        static constexpr const char* structName() { return #StructName; } \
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
        ss << indent << XPackTraits<T>::structName() << " " << name << " = {\n";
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
    constexpr auto fields = XPackTraits<T>::fields();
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
