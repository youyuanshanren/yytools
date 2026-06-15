/*******************************************************************************
 * @copyright
 * Copyright (c) 2024
 * *****************************************************************************
 * @brief
 * @file    struct_out_str.h
 * @author  wyl
 * @version 0.0.1
 * @date    2025-03-13
 * *****************************************************************************
 * @remarks
 ******************************************************************************/

/***********************************************************************
//浣跨敤绀轰緥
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

XPACK_EXT_STR( ThirdPartyStruct, x, c, d );  // 澶栭儴澹版槑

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
    // 娴嬭瘯宓屽缁撴瀯鍜岀涓夋柟缁撴瀯浣?    Test2 obj = {
        .a = 42,
        .b = { { 9, 32, 1, 7, 3.1415F, "223" }, { 1, 2, 3, 4, 5.5, "aaaa" } },
        .c = 65, // ASCII 'A'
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

#include <concepts>
#include <format>
#include <iomanip>
#include <sstream>
#include <tuple>
#include <type_traits>

// 瀹忓睍寮€杈呭姪
// 鍩虹瀹?#define EXPAND( ... )            __VA_ARGS__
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

// 鍙傛暟閫夋嫨鍣ㄥ畯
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

// 涓诲叆鍙ｅ畯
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

// 鍏冩暟鎹瓨鍌ㄦā鏉?template <typename T>
struct XPackTraits
{
    static constexpr auto fields()             = delete;
    static constexpr const char* struct_name() = delete;
};

// 鍙簭鍒楀寲姒傚康
template <typename T>
concept XPackStruct = requires {
    { XPackTraits<T>::struct_name() } -> std::convertible_to<const char*>;
    {
        XPackTraits<T>::fields()
    } -> std::same_as<decltype( XPackTraits<T>::fields() )>;
};

// 澶栭儴澹版槑瀹?#define XPACK_EXT_STR( StructName, ... )                                   \
    template <>                                                            \
    struct XPackTraits<StructName>                                         \
    {                                                                      \
        static constexpr auto fields()                                     \
        {                                                                  \
            using T = StructName;                                          \
            return std::make_tuple(                                        \
                FOR_EACH( XPACK_MAKE_PAIR, T, __VA_ARGS__ ) );             \
        }                                                                  \
        static constexpr const char* struct_name() { return #StructName; } \
    };

namespace XPACK::txt {

// 鍓嶅悜澹版槑 code_impl
template <typename T>
void code_impl( const T& obj,
                const char* name,
                std::string& txt,
                bool is_root,
                int indent_level,
                bool compact = false );

// 绫诲瀷鐗瑰緛锛氬垽鏂槸鍚︽槸鏁板€肩被鍨嬶紙涓嶅寘鎷瓧绗︿覆鍜岀粨鏋勪綋锛?template <typename T>
struct is_numeric_element
    : std::disjunction<std::is_arithmetic<T>,
                       std::is_same<T, char>,
                       std::is_same<T, signed char>,
                       std::is_same<T, unsigned char>>
{
};

// 鍒ゆ柇鏄惁涓烘渶鍐呭眰鏁板€兼暟缁勶紙鍏冪礌绫诲瀷涓嶆槸鏁扮粍锛?template <typename T>
struct is_innermost_numeric_array
    : std::conjunction<std::is_array<T>,
                       is_numeric_element<std::remove_extent_t<T>>>
{
};

// 閫掑綊搴忓垪鍖栧缁存暟缁?template <typename Array>
void serialize_array( std::stringstream& ss,
                      const Array& arr,
                      int indent_level,
                      bool compact )
{
    using Element               = std::remove_extent_t<Array>;
    constexpr size_t size       = std::extent_v<Array, 0>;
    constexpr bool is_innermost = is_innermost_numeric_array<Array>::value;

    const std::string indent( indent_level * 4, ' ' );
    // const bool is_numeric = is_numeric_element<Element>::value;

    // 澶栧眰鏁扮粍锛氭崲琛?缂╄繘
    if ( !is_innermost )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";  // 鏈€鍐呭眰鏁扮粍锛氱揣鍑戞ā寮?    }

    for ( size_t i = 0; i < size; ++i )
    {
        // 鍏冪礌鍒嗛殧绗﹀鐞?        if ( i != 0 )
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

        // 闈炴渶鍐呭眰鏁扮粍鍏冪礌缂╄繘
        if ( !is_innermost )
        {
            ss << indent << "    ";
        }

        // 閫掑綊澶勭悊鍏冪礌
        const auto& elem = arr[ i ];
        if constexpr ( std::is_array_v<Element> )
        {
            serialize_array( ss,
                             elem,
                             is_innermost ? indent_level : indent_level + 1,
                             compact );
        }
        else if constexpr ( XPackStruct<Element> )
        {
            std::string nested_txt;
            code_impl(
                elem, nullptr, nested_txt, false, indent_level + 1, compact );
            ss << nested_txt;
        }
        else
        {
            // 鍩烘湰绫诲瀷澶勭悊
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

    // 鏁扮粍闂悎澶勭悊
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
void code_impl( const T& obj,
                const char* name,
                std::string& txt,
                bool is_root,
                int indent_level,
                bool compact )
{
    std::stringstream ss;
    const std::string indent( indent_level * 4, ' ' );

    // 缁撴瀯浣撳ご
    if ( is_root )
    {
        ss << indent << XPackTraits<T>::struct_name() << " " << name
           << " = {\n";
    }
    else if ( !compact )
    {
        ss << "{\n";
    }
    else
    {
        ss << "{ ";  // 绱у噾妯″紡鐩存帴浠?{ 寮€澶?    }

    // 澶勭悊瀛楁
    constexpr auto fields = XPackTraits<T>::fields();
    std::apply(
        [ & ]( const auto&... field )
        {
            ( (
                  [ & ]<typename Field>( const Field& f )
                  {
                      const std::string field_indent( ( indent_level + 1 ) * 4,
                                                      ' ' );
                      ss << field_indent << "." << f.first << " = ";

                      // using MemberType =
                      //     std::decay_t<decltype( obj.*( f.second ) )>;

                      using MemberType =
                          std::remove_cvref_t<decltype( obj.*( f.second ) )>;
                      if constexpr ( XPackStruct<MemberType> )
                      {
                          std::string nested_txt;
                          code_impl( obj.*( f.second ),
                                     nullptr,
                                     nested_txt,
                                     false,
                                     indent_level + 1 );
                          ss << nested_txt;
                      }
                      else if constexpr ( std::is_array_v<MemberType> )
                      {
                          serialize_array( ss,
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
                          // 瀛楃涓茬被鍨嬶細娣诲姞寮曞彿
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
                          ss << ", ";  // 绱у噾妯″紡瀛楁鐢ㄩ€楀彿鍒嗛殧
                      }
                  } )( field ),
              ... );
        },
        fields );

    // 缁撴瀯浣撳熬
    if ( compact )
    {
        // 绉婚櫎鏈€鍚庝竴涓?", "
        std::string temp = ss.str();
        if ( temp.size() >= 2 && temp.substr( temp.size() - 2 ) == ", " )
        {
            temp.resize( temp.size() - 2 );
        }
        ss.str( temp );
        ss << " }";  // 绱у噾妯″紡闂悎鎷彿
    }
    else
    {
        const std::string closing_indent( indent_level * 4, ' ' );
        ss << closing_indent << "}";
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
    code_impl( obj, name, txt, true, 0 );
}

}  // namespace XPACK::txt

#define STR_STRU( A, B ) XPACK::txt::code( A, #A, B )
