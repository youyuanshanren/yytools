/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   BUFFER 族：在指定内存区域内写入 / 读取解析（二进制）
 * @file    yypack_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * BUFFER 族提供三个互斥的宏（同一类型只能声明其中一个）：
 *
 *   YY_PACK_BUFFER( TYPE, m1, m2, ... )                  基础宏：裸成员列表
 *   YY_PACK_BUFFER_MEMBER( TYPE, C( e, d, m ), O( m ) )  MEMBER 宏：分组声明
 *   YY_PACK_BUFFER_X( TYPE )                             派生宏：复用
 * YY_PACK_MEMBERS
 *
 * 基础宏 —— 全部成员都是常规成员，直接裸写：
 *   YY_PACK_BUFFER( DeviceConfig, id, name, channels );
 *
 * MEMBER 宏 —— 需要成员级自定义时使用，**必须列全该类型的全部成员**：
 *   YY_PACK_BUFFER_MEMBER( DeviceConfig, C( encPrice, decPrice, price ),
 *                          O( id, name, channels ) );
 *   分组只有两种：
 *     O( m1, m2, ... )      普通成员，按默认二进制规则写入
 *     C( encFunc, decFunc, m )  成员自定义编解码
 *
 * 派生宏 —— 成员已在 YY_PACK_MEMBERS( TYPE, ... ) 登记（见
 * yy/yypack_member.h）时使用，无需重复写成员列表：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_BUFFER_X( DeviceConfig );
 *
 * 自定义编解码函数签名（底层流 + 成员值 + 字段名）：
 *   bool enc( yy::DataStream& s, const MemberType& value, const char* fieldName
 * ); bool dec( yy::DataStream& s, MemberType& value, const char* fieldName );
 *
 * 三个宏生成同一份 traits，重复声明会编译报错。
 *
 * 调用示例：
 *   #include "yy/yypack_buffer.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_BUFFER( DeviceConfig, id, name, channels );
 *
 *   DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
 *
 *   uint8_t mem[ 256 ];
 *   size_t  used = 0;
 *   bool ok = yy::buffer::write( cfg, mem, sizeof( mem ), &used );
 *
 *   DeviceConfig back;
 *   size_t      pos = 0;
 *   bool ok2 = yy::buffer::read( back, mem, used, &pos );
 *
 * 面向对象写法：
 *   yy::BufferWriter w( mem, sizeof( mem ) );
 *   w << cfg;
 *   bool ok = w.ok();
 *   size_t used = w.written();
 *
 * 边界与安全：
 * - 内存区由调用方提供，写入严格受容量约束，越界即失败，不写坏内存区；
 * - 读取时按剩余长度判定，截断 / 非法数据返回 false；
 * - 容器元素个数受 DataStream::setMaxElementCount 上限保护。
 *
 * 与 JSON 族的关系：两族语法相似但**互不干涉**。JSON 的 FLAG（OE / EN / SL /
 * M / A / I / B）在 BUFFER 族中不存在，写到那些分组名会编译报错。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstring>
#include <string>
#include <tuple>
#include <type_traits>

#include "yy/yypack_data_stream.h"
#include "yy/yypack_fields.h"
#include "yy/yypack_member.h"

namespace yy {

/************************************************************************
 * @brief   内存区写入器：把对象直接写进调用方提供的内存区
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 内部使用 DataStream 的外部内存区模式，数据**直接**写入目标地址，
 * 不做中间拷贝；容量不足时写入失败（ok() 为 false）。
 ************************************************************************/
class BufferWriter
{
public:
    /************************************************************************
     * @brief   构造
     * @param   mem      目标内存区
     * @param   capacity 内存区字节数
     ************************************************************************/
    BufferWriter( void* mem, size_t capacity )
        : _ds( DataStream::writeTo( mem, capacity ) )
    {
        // 固定为 BUFFER 族：本族成员（及嵌套成员）一律按 BufferFields 顺序
        _ds.setBinaryFamily( DataStream::BinaryFamily::Buffer );
    }

    /************************************************************************
     * @brief   写入对象
     * @param   value 待写入对象
     * @return  BufferWriter& 自身引用，便于链式调用
     ************************************************************************/
    template <typename T>
    BufferWriter& operator<<( const T& value )
    {
        _ds.write( value );
        return *this;
    }

    /************************************************************************
     * @brief   状态是否正常
     * @return  bool 正常返回 true
     ************************************************************************/
    bool ok() const { return _ds.ok(); }

    /************************************************************************
     * @brief   已写入字节数
     * @return  size_t 字节数
     ************************************************************************/
    size_t written() const { return _ds.size(); }

    /************************************************************************
     * @brief   错误描述
     * @return  const std::string& 错误描述
     ************************************************************************/
    const std::string& errorString() const { return _ds.errorString(); }

    /************************************************************************
     * @brief   底层数据流（供需要精细控制的场景）
     * @return  DataStream& 底层数据流
     ************************************************************************/
    DataStream& stream() { return _ds; }

private:
    DataStream _ds;
};

/************************************************************************
 * @brief   内存区读取器：从调用方提供的内存区解析对象
 * @date    2026-12-21
 ************************************************************************/
class BufferReader
{
public:
    /************************************************************************
     * @brief   构造
     * @param   mem    数据首地址
     * @param   length 字节数
     ************************************************************************/
    BufferReader( const void* mem, size_t length )
        : _ds( DataStream::readFrom( mem, length ) )
    {
        // 固定为 BUFFER 族：与 BufferWriter 对称，保证读写顺序一致
        _ds.setBinaryFamily( DataStream::BinaryFamily::Buffer );
    }

    /************************************************************************
     * @brief   读取对象
     * @param   value 待读取对象
     * @return  BufferReader& 自身引用，便于链式调用
     ************************************************************************/
    template <typename T>
    BufferReader& operator>>( T& value )
    {
        _ds.read( value );
        return *this;
    }

    /************************************************************************
     * @brief   状态是否正常
     * @return  bool 正常返回 true
     ************************************************************************/
    bool ok() const { return _ds.ok(); }

    /************************************************************************
     * @brief   已消费字节数
     * @return  size_t 字节数
     ************************************************************************/
    size_t consumed() const { return _ds.pos(); }

    /************************************************************************
     * @brief   错误描述
     * @return  const std::string& 错误描述
     ************************************************************************/
    const std::string& errorString() const { return _ds.errorString(); }

    /************************************************************************
     * @brief   底层数据流（供需要精细控制的场景）
     * @return  DataStream& 底层数据流
     ************************************************************************/
    DataStream& stream() { return _ds; }

private:
    DataStream _ds;
};

namespace buffer {

/************************************************************************
 * @brief   把对象写入指定内存区域
 * @param   obj      待写入对象
 * @param   mem      目标内存区
 * @param   capacity 内存区字节数
 * @param   used     实际写入字节数（可为 nullptr）
 * @return  bool 写入成功返回 true；容量不足返回 false
 * @date    2026-12-21
 ************************************************************************/
template <typename T>
inline bool write( const T& obj,
                   void* mem,
                   size_t capacity,
                   size_t* used = nullptr )
{
    BufferWriter writer( mem, capacity );
    writer << obj;
    if ( !writer.ok() )
    {
        return false;
    }
    if ( used != nullptr )
    {
        *used = writer.written();
    }
    return true;
}

/************************************************************************
 * @brief   从指定内存区域解析对象
 * @param   obj      待读取对象
 * @param   mem      数据首地址
 * @param   length   字节数
 * @param   consumed 已消费字节数（可为 nullptr）
 * @return  bool 解析成功返回 true；数据不足 / 非法返回 false
 * @date    2026-12-21
 ************************************************************************/
template <typename T>
inline bool read( T& obj,
                  const void* mem,
                  size_t length,
                  size_t* consumed = nullptr )
{
    BufferReader reader( mem, length );
    reader >> obj;
    if ( !reader.ok() )
    {
        return false;
    }
    if ( consumed != nullptr )
    {
        *consumed = reader.consumed();
    }
    return true;
}

}  // namespace buffer

namespace detail {

/************************************************************************
 * @brief   BUFFER 族自定义编码项
 * @param   ENC 编码函数
 * @param   DEC 解码函数
 * @param   M   成员名
 ************************************************************************/
#define YY_PACK_BUFFER_ITEM_C( ENC, DEC, M )                              \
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
 * @brief   BUFFER 族普通成员项
 * @param   M 成员名
 ************************************************************************/
#define YY_PACK_BUFFER_ITEM_O( M )                               \
    yy::detail::PackBinaryField<yy::detail::MemberRef<T, &T::M>> \
    {                                                            \
        #M, {}, nullptr, nullptr                                 \
    }

#define YY_PACK_BUFFER_GRP_O( ... ) \
    YY_PACK_FOREACH_ITEM( YY_PACK_BUFFER_ITEM_O, __VA_ARGS__ )
#define YY_PACK_BUFFER_GRP_C( ENC, DEC, M ) YY_PACK_BUFFER_ITEM_C( ENC, DEC, M )

#define YY_PACK_BUFFER_DISPATCH( M )        YY_PACK_BUFFER_GRP_##M

}  // namespace detail
}  // namespace yy

/************************************************************************
 * @brief   BUFFER 族 traits 声明（基础宏与 MEMBER 宏共用）
 * @param   TYPE    结构体类型名
 * @param   FIELDS  字段元数据表达式（逗号分隔的 PackBinaryField 项）
 * **********************************************************************
 * @remarks
 * 仅供 YY_PACK_BUFFER / YY_PACK_BUFFER_MEMBER 内部使用，不对外承诺语义。
 ************************************************************************/
#define YY_PACK_BUFFER_DECLARE( TYPE, FIELDS )                 \
    template <>                                                \
    struct yy::detail::BufferFields<TYPE>                      \
    {                                                          \
        static inline auto fields()                            \
        {                                                      \
            using T = TYPE;                                    \
            return std::make_tuple( FIELDS );                  \
        }                                                      \
    };                                                         \
    template <>                                                \
    struct yy::detail::is_yypack_buffer<TYPE> : std::true_type \
    {                                                          \
    };

/************************************************************************
 * @brief   声明结构体的 BUFFER 族能力（指定内存区二进制读写）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  成员名列表（裸成员，最多 30 个）
 * **********************************************************************
 * @remarks
 * - 生成 yy::detail::BufferFields<TYPE> 特化与 is_yypack_buffer<TYPE> 标记；
 * - 声明后即可用 yy::buffer::write / read 或 yy::BufferWriter / BufferReader；
 * - 成员顺序即序列化顺序，读写两端一致；
 * - 需要成员级自定义时改用 YY_PACK_BUFFER_MEMBER；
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
 *   YY_PACK_BUFFER( DeviceConfig, id, name, channels );
 ************************************************************************/
#define YY_PACK_BUFFER( TYPE, ... ) \
    YY_PACK_BUFFER_DECLARE(         \
        TYPE, YY_PACK_FOREACH_ITEM( YY_PACK_BUFFER_ITEM_O, __VA_ARGS__ ) )

/************************************************************************
 * @brief   声明结构体的 BUFFER 族能力（成员级自定义形态）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * @param   ...  分组列表：O( 普通成员 ) / C( 编码函数, 解码函数, 成员 )
 * **********************************************************************
 * @remarks
 * - 与 YY_PACK_BUFFER / YY_PACK_BUFFER_X 生成**完全相同**的
 * traits，三者只能选其一；
 * - **必须列全该类型的全部成员**（定制的写 C 组，其余写 O 组），
 *   漏写的成员不会被序列化；
 * - O 组内可列多个成员，组数最多 30，单组内成员最多 30；
 * - 本宏**不识别** JSON 族的 FLAG / M / A / I / B。
 *
 * 使用示例：
 *   YY_PACK_BUFFER_MEMBER( DeviceConfig,
 *                          C( encPrice, decPrice, price ),
 *                          O( id, name, channels ) );
 ************************************************************************/
#define YY_PACK_BUFFER_MEMBER( TYPE, ... ) \
    YY_PACK_BUFFER_DECLARE(                \
        TYPE, YY_PACK_FOREACH_GROUP( YY_PACK_BUFFER_DISPATCH, __VA_ARGS__ ) )

/************************************************************************
 * @brief   由成员注册表派生 BUFFER 族能力（不重复写成员列表）
 * @param   TYPE 结构体类型名（须在全局命名空间调用）
 * **********************************************************************
 * @remarks
 * - 需先调用 YY_PACK_MEMBERS( TYPE, ... )（见 yy/yypack_member.h）；
 * - 等价于 YY_PACK_BUFFER( TYPE, 全部成员... )，成员按登记顺序全部走
 *   默认二进制规则（无自定义编解码）；
 * - 与 YY_PACK_BUFFER / YY_PACK_BUFFER_MEMBER 生成同一份 traits，三者
 *   只能选其一（重复声明会编译报错）；
 * - 需要成员级自定义编解码时仍用 YY_PACK_BUFFER_MEMBER。
 *
 * 使用示例：
 *   YY_PACK_MEMBERS( DeviceConfig, id, name, channels );
 *   YY_PACK_BUFFER_X( DeviceConfig );
 ************************************************************************/
#define YY_PACK_BUFFER_X( TYPE )                               \
    template <>                                                \
    struct yy::detail::BufferFields<TYPE>                      \
    {                                                          \
        static inline auto fields()                            \
        {                                                      \
            return yy::detail::deriveBinaryFields<TYPE>();     \
        }                                                      \
    };                                                         \
    template <>                                                \
    struct yy::detail::is_yypack_buffer<TYPE> : std::true_type \
    {                                                          \
    };
