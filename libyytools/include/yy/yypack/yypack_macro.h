/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack 主宏：YY_PACK_JSON 类外声明结构体的编解码入口
 * @file    yypack_macro.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-18
 * **********************************************************************
 * @remarks
 * 本文件移植自 xpack（https://github.com/xyz347/xpack），按 Apache License 2.0
 * 使用，原始版权与许可声明保留如下（完整许可文本见 third_party/xpack/LICENSE）：
 *
 *   Copyright (C) 2021 Duowan Inc. All rights reserved.
 *   Licensed under the Apache License, Version 2.0 (the "License");
 *   you may not use this file except in compliance with the License.
 *   You may obtain a copy of the License at
 *       http://www.apache.org/licenses/LICENSE-2.0
 *   Unless required by applicable law or agreed to in writing, software
 *   distributed under the License is distributed on an "AS IS" BASIS,
 *   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *   See the License for the specific language governing permissions and
 *   limitations under the License.
 *
 * 用法：
 *   struct Point { int x; int y; };
 *   YY_PACK_JSON( Point, O(x, y) );   // 须在全局命名空间调用
 *
 * 独立性：
 * - 本宏**可独立使用**，不强制要求先声明 YY_PACK_REFLECT；未显式声明的
 *   成员只有在存在反射元数据（YY_PACK_REFLECT）时才会被自动吸收；
 * - 本族的 FLAG（F(OE) / F(EN) / F(SL) / M / A / I / B / C）**只在本族内
 *   有效**：TEXT / PRINT / BUFFER / STREAM 族各自使用自己的分组语法，
 *   不识别、也不解析 JSON 的这些修饰（各族元数据容器彼此独立）。
 *
 * 移植改动：
 * - 只保留类外声明路径（xpack 的类内 XPACK 宏路径已移除），
 *   主宏名由 XPACK_OUT 改为 YY_PACK_JSON；
 * - 生成的 __yy_pack_encode_out / __yy_pack_decode_out 与具体后端解耦，
 *   可被 YYEncoder<Writer> / YYDecoder<Node> 驱动；
 * - 支持自动吸收 yy::YYReflectTraits<T> 中未显式声明的成员
 *   （见 detail::yy_pack_encode_absorb_reflect / decode_absorb_reflect）；
 * - 成员分组沿用 xpack 语义：X / O 普通、F 带 FLAG、M 必填、A 带别名、
 *   B 位域、I 继承基类、C 自定义编解码、E 枚举；
 * - 命名空间由 xpack 改为 yypack，宏前缀同步改为 YY_PACK_ / YYPACK_。
 ************************************************************************/

#ifndef YY_YYPACK_MACRO_H
#define YY_YYPACK_MACRO_H

#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#include "yy/yypack_reflect.h"
#include "yypack_config.h"
#include "yypack_expand.h"
#include "yypack_extend.h"
#include "yypack_traits.h"

namespace yypack {
namespace detail {

/************************************************************************
 * @brief   YY_PACK_REFLECT 未显式声明成员的编码隐式吸收
 ************************************************************************/
template <typename Encoder, typename T>
inline void yy_pack_encode_absorb_reflect(
    Encoder& __enc,
    const T& __self,
    bool& __ret,
    const std::set<std::string>& __explicit_names )
{
    if constexpr ( yy::is_yyreflect_struct<T>::value )
    {
        constexpr auto __fields = yy::YYReflectTraits<T>::fields();
        std::apply(
            [ & ]( const auto&... __f )
            {
                ( (
                      [ & ]()
                      {
                          if ( __explicit_names.find(
                                   std::string( __f.first ) )
                               == __explicit_names.end() )
                          {
                              __ret |= __enc.encode( __f.first,
                                                     __self.*( __f.second ),
                                                     static_cast<const Extend*>(
                                                         nullptr ) );
                          }
                      }() ),
                  ... );
            },
            __fields );
    }
    else
    {
        (void)__enc;
        (void)__self;
        (void)__ret;
        (void)__explicit_names;
    }
}

/************************************************************************
 * @brief   YY_PACK_REFLECT 未显式声明成员的解码隐式吸收
 ************************************************************************/
template <typename Decoder, typename T>
inline void yy_pack_decode_absorb_reflect(
    Decoder& __dec,
    T& __self,
    bool& __ret,
    const std::set<std::string>& __explicit_names )
{
    if constexpr ( yy::is_yyreflect_struct<T>::value )
    {
        constexpr auto __fields = yy::YYReflectTraits<T>::fields();
        std::apply(
            [ & ]( const auto&... __f )
            {
                ( (
                      [ & ]()
                      {
                          if ( __explicit_names.find(
                                   std::string( __f.first ) )
                               == __explicit_names.end() )
                          {
                              __ret |= __dec.decode( __f.first,
                                                     __self.*( __f.second ),
                                                     static_cast<const Extend*>(
                                                         nullptr ) );
                          }
                      }() ),
                  ... );
            },
            __fields );
    }
    else
    {
        (void)__dec;
        (void)__self;
        (void)__ret;
        (void)__explicit_names;
    }
}

}  // namespace detail
}  // namespace yypack

/************************************************************************
 * @brief   字段 FLAG 展开辅助
 ************************************************************************/
#define YYPACK_EXPAND_FLAG_F( ... )                                        \
    int __yy_pack_flag = 0 YY_PACK_N2( YY_PACK_L2, YYPACK_ACT_FLAG, 0, __VA_ARGS__ );
#define YYPACK_ACT_FLAG( ARG, F ) | YY_PACK_FLAG_##F

/************************************************************************
 * @brief   解码动作（类外声明，成员级 FLAG 在 __yy_pack_ext 中）
 ************************************************************************/
#define YYPACK_DECODE_ACT_O( ARG, M )                                      \
    __yy_explicit_names.insert( #M );                                      \
    __yy_pack_ret |= __yy_pack_obj.decode(                                 \
        #M, __yy_pack_self.M, &__yy_pack_ext );

#define YYPACK_DECODE_ACT_C( CUSTOM, M )                                   \
    __yy_explicit_names.insert( #M );                                      \
    __yy_pack_ret |= CUSTOM##_decode(                                      \
        __yy_pack_obj, __yy_pack_self, #M, __yy_pack_self.M, &__yy_pack_ext );

#define YYPACK_DECODE_ACT_E( ARG, M ) YYPACK_DECODE_ACT_O( ARG, M )

#define YYPACK_DECODE_ACT_A( ARG, M, NAME )                                \
    {                                                                      \
        static yypack::Alias __yy_pack_alias( #M, NAME );                  \
        yypack::Extend       __yy_pack_ext(                                \
            __yy_pack_flag, &__yy_pack_alias );                            \
        const char* __new_name =                                           \
            __yy_pack_alias.Name( __yy_pack_obj.Name() );                  \
        __yy_explicit_names.insert( #M );                                  \
        __yy_pack_ret |= __yy_pack_obj.decode(                             \
            __new_name, __yy_pack_self.M, &__yy_pack_ext );                \
    }

#define YYPACK_DECODE_ACT_I( ARG, P )                                      \
    {                                                                      \
        yypack::Extend __yy_pack_tmp_ext( 0, nullptr );                    \
        __yy_pack_tmp_ext.ctrl_flag |= YY_PACK_CTRL_FLAG_INHERIT;          \
        __yy_pack_ret |= __yy_pack_obj.decode(                             \
            static_cast<P&>( __yy_pack_self ), &__yy_pack_tmp_ext );       \
    }

#define YYPACK_DECODE_ACT_B( ARG, B )                                      \
    {                                                                      \
        yy_pack_decltype( __yy_pack_self.B ) __yy_pack_tmp = 0;            \
        __yy_explicit_names.insert( #B );                                  \
        __yy_pack_ret |= __yy_pack_obj.decode(                             \
            #B, __yy_pack_tmp, &__yy_pack_ext );                           \
        __yy_pack_self.B = __yy_pack_tmp;                                  \
    }

/************************************************************************
 * @brief   编码动作
 ************************************************************************/
#define YYPACK_ENCODE_ACT_O( ARG, M )                                      \
    __yy_explicit_names.insert( #M );                                      \
    __yy_pack_ret |= __yy_pack_obj.encode(                                 \
        #M, __yy_pack_self.M, &__yy_pack_ext );

#define YYPACK_ENCODE_ACT_C( CUSTOM, M )                                   \
    __yy_explicit_names.insert( #M );                                      \
    __yy_pack_ret |= CUSTOM##_encode(                                      \
        __yy_pack_obj, __yy_pack_self, #M, __yy_pack_self.M, &__yy_pack_ext );

#define YYPACK_ENCODE_ACT_E( ARG, M ) YYPACK_ENCODE_ACT_O( ARG, M )

#define YYPACK_ENCODE_ACT_A( ARG, M, NAME )                                \
    {                                                                      \
        static yypack::Alias __yy_pack_alias( #M, NAME );                  \
        yypack::Extend       __yy_pack_ext(                                \
            __yy_pack_flag, &__yy_pack_alias );                            \
        const char* __new_name =                                           \
            __yy_pack_alias.Name( __yy_pack_obj.Name() );                  \
        __yy_explicit_names.insert( #M );                                  \
        __yy_pack_ret |= __yy_pack_obj.encode(                             \
            __new_name, __yy_pack_self.M, &__yy_pack_ext );                \
    }

#define YYPACK_ENCODE_ACT_I( ARG, P )                                      \
    {                                                                      \
        yypack::Extend __yy_pack_tmp_ext( 0, nullptr );                    \
        __yy_pack_tmp_ext.ctrl_flag |= YY_PACK_CTRL_FLAG_INHERIT;          \
        __yy_pack_ret |= __yy_pack_obj.encode(                             \
            nullptr,                                                       \
            static_cast<const P&>( __yy_pack_self ),                       \
            &__yy_pack_tmp_ext );                                          \
    }

#define YYPACK_ENCODE_ACT_B( ARG, B )                                      \
    {                                                                      \
        auto __yy_pack_tmp = __yy_pack_self.B;                             \
        __yy_explicit_names.insert( #B );                                  \
        __yy_pack_ret |= __yy_pack_obj.encode(                             \
            #B, __yy_pack_tmp, &__yy_pack_ext );                           \
    }

/************************************************************************
 * @brief   L1/L2 分组展开
 ************************************************************************/
// ======== DECODE ========
#define YY_PACK_L1_DECODE( x ) { YY_PACK_L1_DECODE_##x }

#define YY_PACK_L1_DECODE_X( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_DECODE_ACT_O, 0, __VA_ARGS__ )

#define YY_PACK_L1_DECODE_E( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_DECODE_ACT_E, 0, __VA_ARGS__ )

#define YY_PACK_L1_DECODE_B( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_DECODE_ACT_B, 0, __VA_ARGS__ )

#define YY_PACK_L1_DECODE_AF( FLAG, ... )                                  \
    YYPACK_EXPAND_FLAG_##FLAG YY_PACK_N2(                                  \
        YY_PACK_L2_2, YYPACK_DECODE_ACT_A, 0, __VA_ARGS__ )

#define YY_PACK_L1_DECODE_C( CUSTOM, FLAG, ... )                           \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_DECODE_ACT_C, CUSTOM, __VA_ARGS__ )

#define YY_PACK_L1_DECODE_O( ... ) YY_PACK_L1_DECODE_X( F(0), __VA_ARGS__ )
#define YY_PACK_L1_DECODE_M( ... ) YY_PACK_L1_DECODE_X( F(M), __VA_ARGS__ )
#define YY_PACK_L1_DECODE_A( ... ) YY_PACK_L1_DECODE_AF( F(0), __VA_ARGS__ )

#define YY_PACK_L1_DECODE_I( ... )                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_DECODE_ACT_I, 0, __VA_ARGS__ )

// ======== ENCODE ========
#define YY_PACK_L1_ENCODE( x ) { YY_PACK_L1_ENCODE_##x }

#define YY_PACK_L1_ENCODE_X( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_ENCODE_ACT_O, 0, __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_E( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_ENCODE_ACT_E, 0, __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_B( FLAG, ... )                                   \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_ENCODE_ACT_B, 0, __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_AF( FLAG, ... )                                  \
    YYPACK_EXPAND_FLAG_##FLAG YY_PACK_N2(                                  \
        YY_PACK_L2_2, YYPACK_ENCODE_ACT_A, 0, __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_C( CUSTOM, FLAG, ... )                           \
    YYPACK_EXPAND_FLAG_##FLAG yypack::Extend __yy_pack_ext(                \
        __yy_pack_flag, nullptr );                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_ENCODE_ACT_C, CUSTOM, __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_O( ... ) YY_PACK_L1_ENCODE_X( F(0), __VA_ARGS__ )
#define YY_PACK_L1_ENCODE_M( ... ) YY_PACK_L1_ENCODE_X( F(M), __VA_ARGS__ )
#define YY_PACK_L1_ENCODE_A( ... ) YY_PACK_L1_ENCODE_AF( F(0), __VA_ARGS__ )

#define YY_PACK_L1_ENCODE_I( ... )                                         \
    YY_PACK_N2( YY_PACK_L2, YYPACK_ENCODE_ACT_I, 0, __VA_ARGS__ )

/************************************************************************
 * @brief   生成 encode_out / decode_out 函数的起始部分
 ************************************************************************/
#define YYPACK_DECODE_BEGIN_OUT( NAME )                                    \
    template <typename __YY_DOC>                                           \
    bool __yy_pack_decode_out( __YY_DOC& __yy_pack_obj,                    \
                               NAME& __yy_pack_self,                       \
                               const yypack::Extend* __yy_pack_extp )      \
    {                                                                      \
        (void)__yy_pack_obj;                                               \
        (void)__yy_pack_self;                                              \
        (void)__yy_pack_extp;                                              \
        bool                  __yy_pack_ret = false;                       \
        std::set<std::string> __yy_explicit_names;                         \
        (void)__yy_explicit_names;

#define YYPACK_ENCODE_BEGIN_OUT( NAME )                                    \
    template <typename __YY_DOC>                                           \
    bool __yy_pack_encode_out( __YY_DOC& __yy_pack_obj,                    \
                               const NAME& __yy_pack_self,                 \
                               const yypack::Extend* __yy_pack_extp )      \
    {                                                                      \
        (void)__yy_pack_obj;                                               \
        (void)__yy_pack_self;                                              \
        (void)__yy_pack_extp;                                              \
        bool                  __yy_pack_ret = false;                       \
        std::set<std::string> __yy_explicit_names;                         \
        (void)__yy_explicit_names;

/************************************************************************
 * @brief   类外编解码声明主宏
 * @param   NAME 结构体类型名（须在全局命名空间调用）
 * @param   ... O/M/X/A/AF/I/B/C/E 分组列表
 ************************************************************************/
#define YY_PACK_JSON( NAME, ... )                                          \
    namespace yypack                                                       \
    {                                                                      \
        template <>                                                        \
        struct is_yypack_out<NAME>                                         \
        {                                                                  \
            static bool const value = true;                                \
        };                                                                 \
        YYPACK_DECODE_BEGIN_OUT( NAME )                                    \
        YY_PACK_N( YY_PACK_L1, YY_PACK_L1_DECODE, __VA_ARGS__ )            \
        ::yypack::detail::yy_pack_decode_absorb_reflect(                   \
            __yy_pack_obj,                                                 \
            __yy_pack_self,                                                \
            __yy_pack_ret,                                                 \
            __yy_explicit_names );                                         \
        return __yy_pack_ret;                                              \
        }                                                                  \
        YYPACK_ENCODE_BEGIN_OUT( NAME )                                    \
        YY_PACK_N( YY_PACK_L1, YY_PACK_L1_ENCODE, __VA_ARGS__ )            \
        ::yypack::detail::yy_pack_encode_absorb_reflect(                   \
            __yy_pack_obj,                                                 \
            __yy_pack_self,                                                \
            __yy_pack_ret,                                                 \
            __yy_explicit_names );                                         \
        return __yy_pack_ret;                                              \
        }                                                                  \
    }

#endif  // YY_YYPACK_MACRO_H
