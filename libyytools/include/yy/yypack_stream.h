/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   STREAM 族：流式二进制序列化（可落文件）
 * @file    yypack_stream.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * STREAM 族提供三个互斥的宏（同一类型只能声明其中一个）：
 *
 *   YY_PACK_STREAM( TYPE, m1, m2, ... )                  基础宏：裸成员列表
 *   YY_PACK_STREAM_MEMBER( TYPE, C( e, d, m ), O( m ) )  MEMBER 宏：分组声明
 *   YY_PACK_STREAM_X( TYPE )                             派生宏：复用
 * YY_PACK_MEMBERS
 *
 * 基础宏 —— 全部成员都是常规成员，直接裸写：
 *   YY_PACK_STREAM( DeviceConfig, id, name, channels );
 *
 * MEMBER 宏 —— 需要成员级自定义时使用，**必须列全该类型的全部成员**：
 *   YY_PACK_STREAM_MEMBER( DeviceConfig, C( encPrice, decPrice, price ),
 *                          O( id, name, channels ) );
 *   分组只有两种：
 *     O( m1, m2, ... )          普通成员，按默认二进制规则写入
 *     C( encFunc, decFunc, m )  成员自定义编解码
 *
 * 派生宏 —— 成员已在 YY_PACK_MEMBERS( TYPE, ... ) 登记（见
 * yy/yypack_member.h）时使用，无需重复写成员列表：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_STREAM_X( DeviceConfig );
 *
 * 自定义编解码函数签名（底层流 + 成员值 + 字段名）：
 *   bool enc( yy::DataStream& s, const MemberType& value, const char* fieldName
 * ); bool dec( yy::DataStream& s, MemberType& value, const char* fieldName );
 *
 * 三个宏生成同一份 traits，重复声明会编译报错。
 *
 * 调用示例：
 *   #include "yy/yypack_stream.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_STREAM( DeviceConfig, id, name, channels );
 *
 *   DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
 *   yy::DataStream ds;
 *   ds.setByteOrder( yy::ByteOrder::BigEndian );
 *   ds.setVersion( 1 );
 *   ds.writeHeader();
 *   ds << cfg << cfg;                     // 连续写入多个对象
 *   ds.saveToFile( "cfg.bin" );          // 落文件
 *
 *   yy::DataStream in;
 *   in.loadFromFile( "cfg.bin" );
 *   in.readHeader();
 *   DeviceConfig back;
 *   in >> back;
 *
 * 与 JSON 族的关系：两族语法相似但**互不干涉**。JSON 的 FLAG（OE / EN / SL /
 * M / A / I / B）在 STREAM 族中不存在，写到那些分组名会编译报错。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <string>
#include <tuple>
#include <type_traits>

#include "yy/yypack_data_stream.h"
#include "yy/yypack_fields.h"
#include "yy/yypack_member.h"

namespace yy {
namespace detail {

/************************************************************************
 * @brief   STREAM 族自定义编码项
 * @param   ENC 编码函数
 * @param   DEC 解码函数
 * @param   M   成员名
 ************************************************************************/
#define YY_PACK_STREAM_ITEM_C( ENC, DEC, M )                              \
    yy::detail::PackBinaryField<yy::detail::MemberRef<T, &T::M>>          \
    {                                                                     \
        #M, {},                                                           \
            yy::detail::PackEncodeFn(                                     \
                []( void* stream,                                         \
                    const void* owner,                                    \
                    const char* name ) -> bool                            \
                {                                                         \
                    return ENC( *static_cast<yy::DataStream*>( stream ),  \
                                ( *static_cast<const T*>( owner ) ).M,    \
                                name );                                   \
                } ),                                                      \
            yy::detail::PackDecodeFn(                                     \
                []( void* stream, void* owner, const char* name ) -> bool \
                {                                                         \
                    return DEC( *static_cast<yy::DataStream*>( stream ),  \
                                ( *static_cast<T*>( owner ) ).M,          \
                                name );                                   \
                } )                                                       \
    }

/************************************************************************
 * @brief   STREAM 族普通成员项
 * @param   M 成员名
 ************************************************************************/
#define YY_PACK_STREAM_ITEM_O( M )                               \
    yy::detail::PackBinaryField<yy::detail::MemberRef<T, &T::M>> \
    {                                                            \
        #M, {}, nullptr, nullptr                                 \
    }

#define YY_PACK_STREAM_GRP_O( ... ) \
    YY_PACK_FOREACH_ITEM( YY_PACK_STREAM_ITEM_O, __VA_ARGS__ )
#define YY_PACK_STREAM_GRP_C( ENC, DEC, M ) YY_PACK_STREAM_ITEM_C( ENC, DEC, M )

#define YY_PACK_STREAM_DISPATCH( M )        YY_PACK_STREAM_GRP_##M

}  // namespace detail
}  // namespace yy

/************************************************************************
 * @brief   STREAM 族 traits 声明（基础宏与 MEMBER 宏共用）
 * @param   TYPE    结构体类型名
 * @param   FIELDS  字段元数据表达式（逗号分隔的 PackBinaryField 项）
 * **********************************************************************
 * @remarks
 * 仅供 YY_PACK_STREAM / YY_PACK_STREAM_MEMBER 内部使用，不对外承诺语义。
 ************************************************************************/
#define YY_PACK_STREAM_DECLARE( TYPE, FIELDS )                 \
    template <>                                                \
    struct yy::detail::StreamFields<TYPE>                      \
    {                                                          \
        static inline auto fields()                            \
        {                                                      \
            using T = TYPE;                                    \
            return std::make_tuple( FIELDS );                  \
        }                                                      \
    };                                                         \
    template <>                                                \
    struct yy::detail::is_yypack_stream<TYPE> : std::true_type \
    {                                                          \
    };

/************************************************************************
 * @brief   声明结构体的 STREAM 族能力（流式二进制序列化）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  成员名列表（裸成员，最多 30 个）
 * **********************************************************************
 * @remarks
 * - 生成 yy::detail::StreamFields<TYPE> 特化与 is_yypack_stream<TYPE> 标记；
 * - 声明后该类型即可用 `ds << obj` / `ds >> obj`；
 * - 成员顺序即序列化顺序，读写两端一致；
 * - 需要成员级自定义时改用 YY_PACK_STREAM_MEMBER；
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
 *   YY_PACK_STREAM( DeviceConfig, id, name, channels );
 ************************************************************************/
#define YY_PACK_STREAM( TYPE, ... ) \
    YY_PACK_STREAM_DECLARE(         \
        TYPE, YY_PACK_FOREACH_ITEM( YY_PACK_STREAM_ITEM_O, __VA_ARGS__ ) )

/************************************************************************
 * @brief   声明结构体的 STREAM 族能力（成员级自定义形态）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  分组列表：O( 普通成员 ) / C( 编码函数, 解码函数, 成员 )
 * **********************************************************************
 * @remarks
 * - 与 YY_PACK_STREAM / YY_PACK_STREAM_X 生成**完全相同**的
 * traits，三者只能选其一；
 * - **必须列全该类型的全部成员**（定制的写 C 组，其余写 O 组），
 *   漏写的成员不会被序列化；
 * - O 组内可列多个成员，组数最多 30，单组内成员最多 30；
 * - 本宏**不识别** JSON 族的 FLAG / M / A / I / B。
 *
 * 使用示例：
 *   YY_PACK_STREAM_MEMBER( DeviceConfig,
 *                          C( encPrice, decPrice, price ),
 *                          O( id, name, channels ) );
 ************************************************************************/
#define YY_PACK_STREAM_MEMBER( TYPE, ... ) \
    YY_PACK_STREAM_DECLARE(                \
        TYPE, YY_PACK_FOREACH_GROUP( YY_PACK_STREAM_DISPATCH, __VA_ARGS__ ) )

/************************************************************************
 * @brief   由成员注册表派生 STREAM 族能力（不重复写成员列表）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * **********************************************************************
 * @remarks
 * - 需先调用 YY_PACK_MEMBERS( TYPE, ... )（见 yy/yypack_member.h）；
 * - 等价于 YY_PACK_STREAM( TYPE, 全部成员... )，成员按登记顺序全部走
 *   默认二进制规则（无自定义编解码）；
 * - 与 YY_PACK_STREAM / YY_PACK_STREAM_MEMBER 生成同一份 traits，三者
 *   只能选其一（重复声明会编译报错）；
 * - 需要成员级自定义编解码时仍用 YY_PACK_STREAM_MEMBER。
 *
 * 使用示例：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_STREAM_X( DeviceConfig );
 ************************************************************************/
#define YY_PACK_STREAM_X( TYPE )                               \
    template <>                                                \
    struct yy::detail::StreamFields<TYPE>                      \
    {                                                          \
        static inline auto fields()                            \
        {                                                      \
            return yy::detail::deriveBinaryFields<TYPE>();     \
        }                                                      \
    };                                                         \
    template <>                                                \
    struct yy::detail::is_yypack_stream<TYPE> : std::true_type \
    {                                                          \
    };
