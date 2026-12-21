/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   二进制数据流：类 QDataStream 的流式序列化 / 反序列化
 * @file    yypack_data_stream.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 与 standalone/serialize.h（独立单文件实现）的分工 ——
 * 这是选型时最容易混淆的一点，两者定位不同、互不替代：
 *
 *   standalone/serialize.h —— **对象级**结构化序列化
 *     * 面向「把一个结构体存成 JSON / XML / 二进制包」；
 *     * 强项是成员级映射与多格式输出；
 *     * 接口形态是 write(obj, buffer) / read(obj, buffer)：
 *       **一次一个对象**，buffer 即全部内容。
 *
 *   yy::DataStream（本文件）—— **流级**二进制序列化
 *     * 面向「往一个字节流里连续写多个对象 / 读一个协议包」；
 *     * 强项是：顺序流、字节序可控、版本可控、内建覆盖全部常用 STL 容器；
 *     * 接口形态是 <<obj >>obj 连续使用，中间不需要重新指定边界。
 *
 * 为什么单开一个头而不扩展 serialize.h：
 *   standalone/serialize.h 是独立单文件实现，带 C++03/C++14/C++17/C++20
 *   多分支兼容逻辑（SERIALIZE_CPPXX 宏），改动风险高且会污染其跨版本
 *   兼容承诺。yypack_data_stream.h 只吃本库基线 C++17，边界干净。
 *
 * 字节序：默认 BigEndian（与 QDataStream 默认一致，便于移植既有协议代码），
 *   可用 setByteOrder() 切到 LittleEndian。定长整数一律按固定宽度存储，
 *   跨平台一致；浮点按 IEEE-754 位模式存储。
 *
 * 长度前缀：字符串与字节数组用 quint32（4 字节）长度前缀，与 QDataStream 一致。
 *
 * 支持的 STL 容器：
 *   vector（含 vector<bool>）、list、deque、set、unordered_set、
 *   map、unordered_map、array、pair、tuple、optional、variant，
 *   以及嵌套组合（如 vector<map<string, vector<int>>>）。
 *
 * 自定义结构体支持（与 yypack_reflect.h 协同）：
 *   用 YY_PACK_REFLECT( Type, m1, m2, ... ) 在类外声明成员后，write / read
 *   自动按成员顺序序列化（成员指针反射，无需手写逐成员读写）。
 *   - 嵌套反射结构体自动递归；C 数组成员按 uint32 长度前缀 + 逐元素处理；
 *   - 与 yypack_struct_str.h 的 YY_STRUCT_STR 可读打印共用同一份成员声明；
 *   - 与 standalone/serialize.h 的 XSER_OUT 互不相干：其完全独立可移植，
 *     其声明不驱动 DataStream（两套宏请勿混用于同一类型）。
 ************************************************************************/
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <deque>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "yy/global_macro.h"
#include "yy/yypack_fields.h"
#include "yy/yypack_reflect.h"

namespace yy {

/************************************************************************
 * @brief   字节序
 * @date    2026-12-11
 ************************************************************************/
enum class ByteOrder
{
    BigEndian,     ///< 高位在前（默认，与 QDataStream 一致）
    LittleEndian   ///< 低位在前
};

namespace data_stream_detail {

    /************************************************************************
     * @brief   std::vector 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdVector : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::vector 类型traits（偏特化）
     ************************************************************************/
    template <typename T, typename A>
    struct IsStdVector<std::vector<T, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::list 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdList : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::list 类型traits（偏特化）
     ************************************************************************/
    template <typename T, typename A>
    struct IsStdList<std::list<T, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::deque 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdDeque : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::deque 类型traits（偏特化）
     ************************************************************************/
    template <typename T, typename A>
    struct IsStdDeque<std::deque<T, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::set 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdSet : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::set 类型traits（偏特化）
     ************************************************************************/
    template <typename T, typename C, typename A>
    struct IsStdSet<std::set<T, C, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::unordered_set 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdUnorderedSet : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::unordered_set 类型traits（偏特化）
     ************************************************************************/
    template <typename T, typename H, typename E, typename A>
    struct IsStdUnorderedSet<std::unordered_set<T, H, E, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::map 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdMap : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::map 类型traits（偏特化）
     ************************************************************************/
    template <typename K, typename V, typename C, typename A>
    struct IsStdMap<std::map<K, V, C, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::unordered_map 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdUnorderedMap : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::unordered_map 类型traits（偏特化）
     ************************************************************************/
    template <typename K, typename V, typename H, typename E, typename A>
    struct IsStdUnorderedMap<std::unordered_map<K, V, H, E, A>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::array 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdArray : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::array 类型traits（偏特化）
     ************************************************************************/
    template <typename T, size_t N>
    struct IsStdArray<std::array<T, N>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::pair 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdPair : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::pair 类型traits（偏特化）
     ************************************************************************/
    template <typename A, typename B>
    struct IsStdPair<std::pair<A, B>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::tuple 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdTuple : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::tuple 类型traits（偏特化）
     ************************************************************************/
    template <typename... Args>
    struct IsStdTuple<std::tuple<Args...>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::optional 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdOptional : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::optional 类型traits（偏特化）
     ************************************************************************/
    template <typename T>
    struct IsStdOptional<std::optional<T>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   std::variant 类型traits
     ************************************************************************/
    template <typename T>
    struct IsStdVariant : std::false_type
    {
    };

    /************************************************************************
     * @brief   std::variant 类型traits（偏特化）
     ************************************************************************/
    template <typename... Args>
    struct IsStdVariant<std::variant<Args...>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   容器是否提供 push_back（std 风格）
     * @tparam  C 容器类型
     ************************************************************************/
    template <typename C, typename = void>
    struct HasPushBack : std::false_type
    {
    };

    template <typename C>
    struct HasPushBack<
        C,
        std::void_t<decltype( std::declval<C&>().push_back(
            std::declval<typename C::value_type>() ) )>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   容器是否提供 append（Qt 风格）
     * @tparam  C 容器类型
     ************************************************************************/
    template <typename C, typename = void>
    struct HasAppend : std::false_type
    {
    };

    template <typename C>
    struct HasAppend<
        C,
        std::void_t<decltype( std::declval<C&>().append(
            std::declval<typename C::value_type>() ) )>> : std::true_type
    {
    };

    /************************************************************************
     * @brief   向序列容器追加一个元素（兼容 push_back / append 两种风格）
     * @param   c 容器引用
     * @param   v 元素值
     ************************************************************************
     * @remarks
     * std 系容器用 push_back，Qt 系容器用 append，两者通过 traits 探测。
     ************************************************************************/
    template <typename C, typename V>
    inline void packSequenceAppend( C& c, V&& v )
    {
        if constexpr ( HasPushBack<C>::value )
        {
            c.push_back( std::forward<V>( v ) );
        }
        else
        {
            c.append( std::forward<V>( v ) );
        }
    }
}  // namespace data_stream_detail

/************************************************************************
 * @brief   二进制数据流：连续写入 / 读取多个对象的字节流
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 有写模式（默认）与读模式两种状态，构造时确定，之后不可切换。
 * - 写失败不抛异常，错误记录在 status() / errorString() 里；
 *   读失败（数据不足 / 格式非法）同样以状态码表达。
 * - 不可拷贝（内部有游标）。
 ************************************************************************/
class DataStream
{
public:
    /************************************************************************
     * @brief   流状态
     * @date    2026-12-11
     ************************************************************************/
    enum class Status
    {
        Ok = 0,          ///< 正常
        ReadPastEnd,     ///< 读取越界（数据不足）
        WriteFailed,     ///< 写入失败
        InvalidData,     ///< 数据格式非法（如容器长度超限、variant 下标越界）
        NotReadable,     ///< 当前是写模式，不可读
        NotWritable,     ///< 当前是读模式，不可写
        OpenFailed       ///< 文件打开 / 读取失败
    };

    /************************************************************************
     * @brief   构造写模式数据流
     * @date    2026-12-11
     **********************************************************************/
    /************************************************************************
     * @brief   二进制族上下文：决定嵌套成员按哪一族的元数据编解码
     * @date    2026-12-21
     **********************************************************************
     * @remarks
     * 同一个类型可以同时声明 BUFFER 族与 STREAM 族，两族元数据彼此独立，
     * 成员顺序可以不同。本枚举用于把「当前正在按哪一族编解码」传递给
     * 嵌套成员，保证嵌套结构体也用同一族的字段顺序。
     ************************************************************************/
    enum class BinaryFamily
    {
        None = 0,  ///< 未指定（顶层默认按 STREAM 族处理）
        Buffer,    ///< BUFFER 族
        Stream     ///< STREAM 族
    };

    /************************************************************************
     * @brief   设置二进制族上下文
     * @param   family 族
     * @date    2026-12-21
     ************************************************************************/
    void setBinaryFamily( BinaryFamily family )
    {
        _family = family;
    }

    /************************************************************************
     * @brief   获取当前二进制族上下文
     * @return  BinaryFamily 族
     * @date    2026-12-21
     ************************************************************************/
    BinaryFamily binaryFamily() const
    {
        return _family;
    }

    DataStream() = default;

    /************************************************************************
     * @brief   构造读模式数据流
     * @param   data 待读取的字节数据（内部拷贝一份）
     * @date    2026-12-11
     **********************************************************************/
    explicit DataStream( std::vector<uint8_t> data )
        : _buffer( std::move( data ) ), _readMode( true ) {}

    /************************************************************************
     * @brief   构造写模式数据流，写入调用方提供的内存区域
     * @param   mem      目标内存区
     * @param   capacity 内存区字节数
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 与默认构造（内部自增长缓冲）的区别：数据**直接**写入调用方的内存区，
     * 越界即失败（Status::WriteFailed），不做任何拷贝，也不会写坏内存区。
     * 适合协议包 / 环形缓冲等「写进指定区域」的场景。
     ************************************************************************/
    static DataStream writeTo( void* mem, size_t capacity )
    {
        DataStream ds;
        ds._external    = static_cast<uint8_t*>( mem );
        ds._externalRO  = nullptr;
        ds._capacity    = capacity;
        return ds;
    }

    /************************************************************************
     * @brief   构造读模式数据流，从外部只读内存区读取（不拷贝）
     * @param   data  数据首地址
     * @param   size  字节数
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 与 DataStream(const uint8_t*, size_t) 的区别：后者会拷贝一份数据，
     * 本工厂函数直接引用调用方的内存区（零拷贝），读越界按剩余长度判定。
     ************************************************************************/
    static DataStream readFrom( const void* data, size_t size )
    {
        DataStream ds;
        ds._buffer.clear();
        ds._external   = nullptr;
        ds._externalRO = static_cast<const uint8_t*>( data );
        ds._capacity   = size;
        ds._readMode   = true;
        return ds;
    }

    /************************************************************************
     * @brief   构造读模式数据流（从字节数组）
     * @param   data 待读取的字节数据
     * @param   size 字节数
     ************************************************************************/
    DataStream( const uint8_t* data, size_t size )
        : _buffer( data, data + size ), _readMode( true ) {}

    DELETE_COPY( DataStream )

    /************************************************************************
     * @brief   移动构造（DataStream 含游标，移动后原对象不可用）
     * @date    2026-12-21
     ************************************************************************/
    DataStream( DataStream&& ) = default;

    /************************************************************************
     * @brief   移动赋值
     * @date    2026-12-21
     ************************************************************************/
    DataStream& operator=( DataStream&& ) = default;

    /************************************************************************
     * @brief   获取字节序
     * @return  ByteOrder 当前字节序
     **********************************************************************/
    ByteOrder byteOrder() const
    {
        return _byteOrder;
    }

    /************************************************************************
     * @brief   设置字节序
     * @param   order 目标字节序（只影响后续的写入/读取）
     * @remarks 已写入的数据不会因为改字节序而改变
     **********************************************************************/
    void setByteOrder( ByteOrder order )
    {
        _byteOrder = order;
    }

    /************************************************************************
     * @brief   获取协议版本号
     * @return  int 版本号，默认 1
     **********************************************************************/
    int version() const
    {
        return _version;
    }

    /************************************************************************
     * @brief   设置协议版本号
     * @param   ver 版本号（>=0）
     * @remarks 版本号不会自动写入数据流，需要用 writeHeader() 落盘
     ************************************************************************/
    void setVersion( int ver )
    {
        _version = ver < 0 ? 0 : ver;
    }

    /************************************************************************
     * @brief   获取当前状态
     * @return  Status 状态码
     **********************************************************************/
    Status status() const
    {
        return _status;
    }

    /************************************************************************
     * @brief   状态是否正常
     * @return  bool 正常返回 true
     **********************************************************************/
    bool ok() const
    {
        return _status == Status::Ok;
    }

    /************************************************************************
     * @brief   重置状态
     * @remarks 不清空缓冲区与游标
     **********************************************************************/
    void resetStatus()
    {
        _status      = Status::Ok;
        _errorString.clear();
    }

    /************************************************************************
     * @brief   获取错误描述
     * @return  const std::string& 错误描述，无错误时为空串
     **********************************************************************/
    const std::string& errorString() const
    {
        return _errorString;
    }

    /************************************************************************
     * @brief   设置单次容器读取的最大元素个数（防御恶意/损坏数据）
     * @param   value 上限，最小 1
     * @remarks 读取到的长度前缀超过该上限时直接判为 InvalidData，
     *   避免被一个伪造的长度撑爆内存
     **********************************************************************/
    void setMaxElementCount( uint32_t value )
    {
        _maxElementCount = value < 1 ? 1 : value;
    }

    /************************************************************************
     * @brief   获取单次容器读取的最大元素个数
     * @return  uint32_t 上限
     **********************************************************************/
    uint32_t maxElementCount() const
    {
        return _maxElementCount;
    }

    // -----------------------------------------------------------------
    // 流头（magic + 版本 + 字节序）
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   写入流头
     * @return  bool 写入成功返回 true
     * @date    2026-12-11
     **********************************************************************
     * @remarks 布局：magic "YYDS"(4) + version(uint16) + byteOrder(uint8)
     ************************************************************************/
    bool writeHeader()
    {
        static const char kMagic[ 4 ] = { 'Y', 'Y', 'D', 'S' };
        if ( !writeRaw( kMagic, 4 ) )
        {
            return false;
        }
        if ( !writeUInt16( static_cast<uint16_t>( _version ) ) )
        {
            return false;
        }
        uint8_t order = _byteOrder == ByteOrder::BigEndian ? 0 : 1;
        return writeUInt8( order );
    }

    /************************************************************************
     * @brief   读取流头并校验
     * @return  bool 校验通过返回 true
     * @date    2026-12-11
     **********************************************************************
     * @remarks magic 不匹配时状态置为 InvalidData；版本与字节序按流头
     *   覆盖当前设置（调用方通常希望「以数据为准」）
     ************************************************************************/
    bool readHeader()
    {
        char magic[ 4 ] = { 0, 0, 0, 0 };
        if ( !readRaw( magic, 4 ) )
        {
            return false;
        }
        if ( std::memcmp( magic, "YYDS", 4 ) != 0 )
        {
            setError( Status::InvalidData, "data stream: bad magic" );
            return false;
        }
        uint16_t ver = 0;
        if ( !readUInt16( ver ) )
        {
            return false;
        }
        uint8_t order = 0;
        if ( !readUInt8( order ) )
        {
            return false;
        }
        _version   = ver;
        _byteOrder = ( order == 0 ) ? ByteOrder::BigEndian : ByteOrder::LittleEndian;
        return true;
    }

    // -----------------------------------------------------------------
    // 定长整数读写
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   写入 1 字节无符号整数
     ************************************************************************/
    bool writeUInt8( uint8_t v )
    {
        return writeRaw( &v, 1 );
    }

    /************************************************************************
     * @brief   写入 1 字节有符号整数
     ************************************************************************/
    bool writeInt8( int8_t v )
    {
        uint8_t u = static_cast<uint8_t>( v );
        return writeRaw( &u, 1 );
    }

    /************************************************************************
     * @brief   写入 2 字节无符号整数
     ************************************************************************/
    bool writeUInt16( uint16_t v )
    {
        uint8_t b[ 2 ];
        store( b, static_cast<uint64_t>( v ), 2 );
        return writeRaw( b, 2 );
    }

    /************************************************************************
     * @brief   写入 2 字节有符号整数
     ************************************************************************/
    bool writeInt16( int16_t v )
    {
        uint8_t b[ 2 ];
        store( b, static_cast<uint64_t>( static_cast<uint16_t>( v ) ), 2 );
        return writeRaw( b, 2 );
    }

    /************************************************************************
     * @brief   写入 4 字节无符号整数
     ************************************************************************/
    bool writeUInt32( uint32_t v )
    {
        uint8_t b[ 4 ];
        store( b, static_cast<uint64_t>( v ), 4 );
        return writeRaw( b, 4 );
    }

    /************************************************************************
     * @brief   写入 4 字节有符号整数
     ************************************************************************/
    bool writeInt32( int32_t v )
    {
        uint8_t b[ 4 ];
        store( b, static_cast<uint64_t>( static_cast<uint32_t>( v ) ), 4 );
        return writeRaw( b, 4 );
    }

    /************************************************************************
     * @brief   写入 8 字节无符号整数
     ************************************************************************/
    bool writeUInt64( uint64_t v )
    {
        uint8_t b[ 8 ];
        store( b, v, 8 );
        return writeRaw( b, 8 );
    }

    /************************************************************************
     * @brief   写入 8 字节有符号整数
     ************************************************************************/
    bool writeInt64( int64_t v )
    {
        uint8_t b[ 8 ];
        store( b, static_cast<uint64_t>( v ), 8 );
        return writeRaw( b, 8 );
    }

    /************************************************************************
     * @brief   写入布尔值（1 字节，0/1）
     ************************************************************************/
    bool writeBool( bool v )
    {
        return writeUInt8( v ? 1 : 0 );
    }

    /************************************************************************
     * @brief   写入单精度浮点（IEEE-754 位模式，4 字节）
     ************************************************************************/
    bool writeFloat( float v )
    {
        uint32_t bits = 0;
        std::memcpy( &bits, &v, 4 );
        return writeUInt32( bits );
    }

    /************************************************************************
     * @brief   写入双精度浮点（IEEE-754 位模式，8 字节）
     ************************************************************************/
    bool writeDouble( double v )
    {
        uint64_t bits = 0;
        std::memcpy( &bits, &v, 8 );
        return writeUInt64( bits );
    }

    /************************************************************************
     * @brief   写入字符串（uint32 长度前缀 + 原始字节）
     * @param   v 字符串
     * @remarks 按 UTF-8 字节存储，长度是**字节数**不是字符数
     ************************************************************************/
    bool writeString( const std::string& v )
    {
        if ( !writeUInt32( static_cast<uint32_t>( v.size() ) ) )
        {
            return false;
        }
        if ( v.empty() )
        {
            return true;
        }
        return writeRaw( v.data(), v.size() );
    }

    /************************************************************************
     * @brief   写入原始字节
     * @param   data 数据指针
     * @param   size 字节数
     * @remarks 不带长度前缀
     ************************************************************************/
    bool writeRaw( const void* data, size_t size )
    {
        if ( _readMode )
        {
            setError( Status::NotWritable, "data stream: not writable" );
            return false;
        }
        if ( size == 0 )
        {
            return true;
        }
        if ( _external != nullptr )
        {
            if ( _pos + size > _capacity )
            {
                setError( Status::WriteFailed,
                          "data stream: external buffer overflow" );
                return false;
            }
            std::memcpy( _external + _pos, data, size );
            _pos += size;
            return true;
        }
        const uint8_t* p = static_cast<const uint8_t*>( data );
        _buffer.insert( _buffer.end(), p, p + size );
        _pos = _buffer.size();
        return true;
    }

    // -----------------------------------------------------------------
    // 定长整数读取
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   读取 1 字节无符号整数
     ************************************************************************/
    bool readUInt8( uint8_t& v )
    {
        uint8_t b = 0;
        if ( !readRaw( &b, 1 ) )
        {
            return false;
        }
        v = b;
        return true;
    }

    /************************************************************************
     * @brief   读取 1 字节有符号整数
     ************************************************************************/
    bool readInt8( int8_t& v )
    {
        uint8_t b = 0;
        if ( !readUInt8( b ) )
        {
            return false;
        }
        v = static_cast<int8_t>( b );
        return true;
    }

    /************************************************************************
     * @brief   读取 2 字节无符号整数
     ************************************************************************/
    bool readUInt16( uint16_t& v )
    {
        uint8_t b[ 2 ] = { 0, 0 };
        if ( !readRaw( b, 2 ) )
        {
            return false;
        }
        v = static_cast<uint16_t>( load( b, 2 ) );
        return true;
    }

    /************************************************************************
     * @brief   读取 2 字节有符号整数
     ************************************************************************/
    bool readInt16( int16_t& v )
    {
        uint16_t u = 0;
        if ( !readUInt16( u ) )
        {
            return false;
        }
        v = static_cast<int16_t>( u );
        return true;
    }

    /************************************************************************
     * @brief   读取 4 字节无符号整数
     ************************************************************************/
    bool readUInt32( uint32_t& v )
    {
        uint8_t b[ 4 ] = { 0, 0, 0, 0 };
        if ( !readRaw( b, 4 ) )
        {
            return false;
        }
        v = static_cast<uint32_t>( load( b, 4 ) );
        return true;
    }

    /************************************************************************
     * @brief   读取 4 字节有符号整数
     ************************************************************************/
    bool readInt32( int32_t& v )
    {
        uint32_t u = 0;
        if ( !readUInt32( u ) )
        {
            return false;
        }
        v = static_cast<int32_t>( u );
        return true;
    }

    /************************************************************************
     * @brief   读取 8 字节无符号整数
     ************************************************************************/
    bool readUInt64( uint64_t& v )
    {
        uint8_t b[ 8 ] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        if ( !readRaw( b, 8 ) )
        {
            return false;
        }
        v = load( b, 8 );
        return true;
    }

    /************************************************************************
     * @brief   读取 8 字节有符号整数
     ************************************************************************/
    bool readInt64( int64_t& v )
    {
        uint64_t u = 0;
        if ( !readUInt64( u ) )
        {
            return false;
        }
        v = static_cast<int64_t>( u );
        return true;
    }

    /************************************************************************
     * @brief   读取布尔值
     ************************************************************************/
    bool readBool( bool& v )
    {
        uint8_t b = 0;
        if ( !readUInt8( b ) )
        {
            return false;
        }
        v = ( b != 0 );
        return true;
    }

    /************************************************************************
     * @brief   读取单精度浮点
     ************************************************************************/
    bool readFloat( float& v )
    {
        uint32_t bits = 0;
        if ( !readUInt32( bits ) )
        {
            return false;
        }
        std::memcpy( &v, &bits, 4 );
        return true;
    }

    /************************************************************************
     * @brief   读取双精度浮点
     ************************************************************************/
    bool readDouble( double& v )
    {
        uint64_t bits = 0;
        if ( !readUInt64( bits ) )
        {
            return false;
        }
        std::memcpy( &v, &bits, 8 );
        return true;
    }

    /************************************************************************
     * @brief   读取字符串（uint32 长度前缀 + 原始字节）
     * @param   v 接收字符串
     * @remarks 长度前缀非法（超过剩余字节数）时返回 false 并置 InvalidData
     ************************************************************************/
    bool readString( std::string& v )
    {
        uint32_t len = 0;
        if ( !readUInt32( len ) )
        {
            return false;
        }
        if ( len > remaining() )
        {
            setError( Status::InvalidData, "data stream: string length exceeds buffer" );
            return false;
        }
        v.assign( len, '\0' );
        if ( len > 0 && !readRaw( &v[ 0 ], len ) )
        {
            return false;
        }
        return true;
    }

    /************************************************************************
     * @brief   读取原始字节
     * @param   data 接收缓冲区
     * @param   size 字节数
     ************************************************************************/
    bool readRaw( void* data, size_t size )
    {
        if ( !_readMode )
        {
            setError( Status::NotReadable, "data stream: not readable" );
            return false;
        }
        if ( size > remaining() )
        {
            setError( Status::ReadPastEnd, "data stream: read past end" );
            return false;
        }
        if ( size > 0 )
        {
            const uint8_t* src = ( _externalRO != nullptr )
                                     ? ( _externalRO + _pos )
                                     : ( _buffer.data() + _pos );
            std::memcpy( data, src, size );
            _pos += size;
        }
        return true;
    }

    // -----------------------------------------------------------------
    // 通用模板接口
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   按字段元数据写入结构体（BUFFER / STREAM 两族共用底层）
     * @param   obj    待写入结构体
     * @param   fields 字段元数据 tuple
     * @return  bool 写入成功返回 true
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 字段带自定义编码（PackBinaryField::enc）时优先用自定义编码，
     * 否则走默认的类型分派（算术 / 字符串 / 数组 / 容器 / 嵌套结构体）。
     ************************************************************************/
    template <typename T, typename Fields>
    bool writeFields( const T& obj, const Fields& fields )
    {
        bool ok = true;
        std::apply(
            [ & ]( const auto&... f )
            {
                ( ( ok = ok && writeOneField( obj, f ) ), ... );
            },
            fields );
        return ok;
    }

    /************************************************************************
     * @brief   按字段元数据读取结构体（BUFFER / STREAM 两族共用底层）
     * @param   obj    待读取结构体
     * @param   fields 字段元数据 tuple
     * @return  bool 读取成功返回 true
     * @date    2026-12-21
     ************************************************************************/
    template <typename T, typename Fields>
    bool readFields( T& obj, const Fields& fields )
    {
        bool ok = true;
        std::apply(
            [ & ]( const auto&... f )
            {
                ( ( ok = ok && readOneField( obj, f ) ), ... );
            },
            fields );
        return ok;
    }

    /************************************************************************
     * @brief   写入任意受支持类型的对象
     * @param   value 待写入对象
     * @return  bool 写入成功返回 true
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * 支持：布尔、定长整数、浮点、string、vector/list/deque/set/
     *   unordered_set/map/unordered_map/array/pair/tuple/optional/variant，
     *   以及它们的任意嵌套组合；用 YY_PACK_REFLECT 声明过成员反射的
     *   自定义结构体也自动支持（按成员顺序，嵌套递归）。
     ************************************************************************/
    template <typename T>
    bool write( const T& value )
    {
        using U = typename std::remove_cv<typename std::remove_reference<T>::type>::type;

        if constexpr ( std::is_same<U, bool>::value )
        {
            return writeBool( value );
        }
        else if constexpr ( std::is_same<U, float>::value )
        {
            return writeFloat( value );
        }
        else if constexpr ( std::is_same<U, double>::value )
        {
            return writeDouble( value );
        }
        else if constexpr ( std::is_same<U, std::string>::value )
        {
            return writeString( value );
        }
        else if constexpr ( std::is_same<U, char>::value )
        {
            // char 的符号性由实现决定（ARM 上常为 unsigned），
            // 按原始字节存，避免 0x80~0xFF 被截断
            return writeUInt8( static_cast<uint8_t>( value ) );
        }
        else if constexpr ( std::is_same<U, signed char>::value )
        {
            return writeInt8( static_cast<int8_t>( value ) );
        }
        else if constexpr ( std::is_same<U, unsigned char>::value )
        {
            return writeUInt8( static_cast<uint8_t>( value ) );
        }
        else if constexpr ( std::is_same<U, short>::value )
        {
            return writeInt16( static_cast<int16_t>( value ) );
        }
        else if constexpr ( std::is_same<U, unsigned short>::value )
        {
            return writeUInt16( static_cast<uint16_t>( value ) );
        }
        else if constexpr ( std::is_same<U, int>::value )
        {
            return writeInt32( static_cast<int32_t>( value ) );
        }
        else if constexpr ( std::is_same<U, unsigned int>::value )
        {
            return writeUInt32( static_cast<uint32_t>( value ) );
        }
        else if constexpr ( std::is_same<U, long>::value || std::is_same<U, long long>::value )
        {
            return writeInt64( static_cast<int64_t>( value ) );
        }
        else if constexpr ( std::is_same<U, unsigned long>::value
                            || std::is_same<U, unsigned long long>::value )
        {
            return writeUInt64( static_cast<uint64_t>( value ) );
        }
        else if constexpr ( data_stream_detail::IsStdVector<U>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            if constexpr ( std::is_same<typename U::value_type, bool>::value )
            {
                // vector<bool> 是位压缩特化，libc++（NDK）迭代器解引用返回
                // __bit_const_reference 代理类型，直接传给 write() 会命中
                // "unsupported type" 静态断言；按元素取值后显式写 bool。
                for ( size_t i = 0; i < value.size(); ++i )
                {
                    if ( !writeBool( static_cast<bool>( value[ i ] ) ) )
                    {
                        return false;
                    }
                }
            }
            else
            {
                for ( const auto& item : value )
                {
                    if ( !write( item ) )
                    {
                        return false;
                    }
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdList<U>::value || data_stream_detail::IsStdDeque<U>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            for ( const auto& item : value )
            {
                if ( !write( item ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdSet<U>::value || data_stream_detail::IsStdUnorderedSet<U>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            for ( const auto& item : value )
            {
                if ( !write( item ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdMap<U>::value || data_stream_detail::IsStdUnorderedMap<U>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            for ( const auto& kv : value )
            {
                if ( !write( kv.first ) || !write( kv.second ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( detail::IsPackSequence<U>::value )
        {
            // 扩展序列容器（如 Qt 的 QList）：uint32 元素数 + 逐元素，
            // 格式与 std::vector 一致。
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            for ( const auto& item : value )
            {
                if ( !write( item ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( detail::IsPackAssoc<U>::value )
        {
            // 扩展关联容器（如 Qt 的 QMap / QHash）：uint32 元素数 + 逐对
            // （先键后值），格式与 std::map 一致。
            if ( !writeUInt32( static_cast<uint32_t>( value.size() ) ) )
            {
                return false;
            }
            for ( const auto& kv : value )
            {
                if ( !write( kv.first ) || !write( kv.second ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( detail::IsPackText<U>::value )
        {
            // 扩展文本容器（如 Qt 的 QString）：uint32 字节长度 + 字节内容，
            // 格式与 std::string 一致。
            return writeString( detail::PackTextCodec<U>::toBytes( value ) );
        }
        else if constexpr ( detail::IsPackBytes<U>::value )
        {
            // 扩展字节容器（如 Qt 的 QByteArray）：uint32 字节长度 + 原始字节。
            return writeString( detail::PackBytesCodec<U>::toBytes( value ) );
        }
        else if constexpr ( data_stream_detail::IsStdArray<U>::value )
        {
            for ( const auto& item : value )
            {
                if ( !write( item ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdPair<U>::value )
        {
            return write( value.first ) && write( value.second );
        }
        else if constexpr ( data_stream_detail::IsStdTuple<U>::value )
        {
            bool ok = true;
            std::apply(
                [ &ok, this ]( const auto&... args ) {
                    ( ( ok = ok && write( args ) ), ... );
                },
                value );
            return ok;
        }
        else if constexpr ( data_stream_detail::IsStdOptional<U>::value )
        {
            if ( !writeBool( value.has_value() ) )
            {
                return false;
            }
            if ( value.has_value() )
            {
                return write( *value );
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdVariant<U>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( value.index() ) ) )
            {
                return false;
            }
            bool ok = true;
            std::visit(
                [ &ok, this ]( const auto& v ) { ok = ok && write( v ); },
                value );
            return ok;
        }
        else if constexpr ( detail::is_yypack_stream<U>::value
                            || detail::is_yypack_buffer<U>::value )
        {
            // 二进制族结构体：按当前族上下文的成员顺序逐个写入。
            // 同一类型可同时声明 BUFFER 与 STREAM 两族，两族元数据独立、
            // 成员顺序可以不同，故必须按 _family 选对应元数据；
            // 嵌套成员递归时沿用当前族上下文（_family 非 None 时不覆盖）。
            const BinaryFamily saved = _family;
            if ( _family == BinaryFamily::None )
            {
                _family = BinaryFamily::Stream;
            }
            bool ok = true;
            if ( _family == BinaryFamily::Buffer )
            {
                if constexpr ( detail::is_yypack_buffer<U>::value )
                {
                    ok = writeFields( value, detail::BufferFields<U>::fields() );
                }
                else if constexpr ( detail::is_yypack_stream<U>::value )
                {
                    ok = writeFields( value, detail::StreamFields<U>::fields() );
                }
            }
            else
            {
                if constexpr ( detail::is_yypack_stream<U>::value )
                {
                    ok = writeFields( value, detail::StreamFields<U>::fields() );
                }
                else if constexpr ( detail::is_yypack_buffer<U>::value )
                {
                    // 该类型只声明了 BUFFER 族：在 STREAM 上下文下回退到本族
                    ok = writeFields( value, detail::BufferFields<U>::fields() );
                }
            }
            _family = saved;
            return ok;
        }
        else if constexpr ( is_yyreflect_struct<U>::value )
        {
            // 自定义结构体：按 YYReflectTraits 成员顺序逐个写入（嵌套反射
            // 结构体递归走本函数；C 数组成员见 writeFieldValue）
            const auto fields = YYReflectTraits<U>::fields();
            bool ok = true;
            std::apply(
                [ &ok, this, &value ]( const auto&... f ) {
                    ( ( ok = ok && writeFieldValue( value.*( f.second ) ) ), ... );
                },
                fields );
            return ok;
        }
        else
        {
            static_assert( sizeof( U ) == 0,
                           "DataStream: unsupported type, please provide a custom overload" );
            return false;
        }
    }

    /************************************************************************
     * @brief   读取任意受支持类型的对象
     * @param   value 接收对象
     * @return  bool 读取成功返回 true
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - 读取容器前会先读长度前缀；长度超过 maxElementCount() 判为非法。
     * - vector 的元素类型须可默认构造（resize 的要求）。
     * - 用 YY_PACK_REFLECT 声明过成员反射的自定义结构体按成员顺序读回
     *   （与 write 的成员顺序一致）。
     ************************************************************************/
    template <typename T>
    bool read( T& value )
    {
        using U = typename std::remove_cv<typename std::remove_reference<T>::type>::type;

        if constexpr ( std::is_same<U, bool>::value )
        {
            return readBool( value );
        }
        else if constexpr ( std::is_same<U, float>::value )
        {
            return readFloat( value );
        }
        else if constexpr ( std::is_same<U, double>::value )
        {
            return readDouble( value );
        }
        else if constexpr ( std::is_same<U, std::string>::value )
        {
            return readString( value );
        }
        else if constexpr ( std::is_same<U, char>::value )
        {
            uint8_t v = 0;
            if ( !readUInt8( v ) )
            {
                return false;
            }
            value = static_cast<char>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, signed char>::value )
        {
            int8_t v = 0;
            if ( !readInt8( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, unsigned char>::value )
        {
            uint8_t v = 0;
            if ( !readUInt8( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, short>::value )
        {
            int16_t v = 0;
            if ( !readInt16( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, unsigned short>::value )
        {
            uint16_t v = 0;
            if ( !readUInt16( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, int>::value )
        {
            int32_t v = 0;
            if ( !readInt32( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, unsigned int>::value )
        {
            uint32_t v = 0;
            if ( !readUInt32( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, long>::value || std::is_same<U, long long>::value )
        {
            int64_t v = 0;
            if ( !readInt64( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( std::is_same<U, unsigned long>::value
                            || std::is_same<U, unsigned long long>::value )
        {
            uint64_t v = 0;
            if ( !readUInt64( v ) )
            {
                return false;
            }
            value = static_cast<U>( v );
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdVector<U>::value )
        {
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            if constexpr ( std::is_same<typename U::value_type, bool>::value )
            {
                // vector<bool> 是位压缩特化，元素是代理引用，必须走下标赋值
                value.resize( count );
                for ( uint32_t i = 0; i < count; ++i )
                {
                    bool b = false;
                    if ( !readBool( b ) )
                    {
                        return false;
                    }
                    value[ i ] = b;
                }
            }
            else
            {
                value.resize( count );
                for ( uint32_t i = 0; i < count; ++i )
                {
                    if ( !read( value[ i ] ) )
                    {
                        return false;
                    }
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdList<U>::value )
        {
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            for ( uint32_t i = 0; i < count; ++i )
            {
                typename U::value_type item;
                if ( !read( item ) )
                {
                    return false;
                }
                value.push_back( std::move( item ) );
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdDeque<U>::value )
        {
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            value.resize( count );
            for ( uint32_t i = 0; i < count; ++i )
            {
                if ( !read( value[ i ] ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdSet<U>::value || data_stream_detail::IsStdUnorderedSet<U>::value )
        {
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            for ( uint32_t i = 0; i < count; ++i )
            {
                typename U::value_type item;
                if ( !read( item ) )
                {
                    return false;
                }
                value.insert( std::move( item ) );
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdMap<U>::value || data_stream_detail::IsStdUnorderedMap<U>::value )
        {
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            for ( uint32_t i = 0; i < count; ++i )
            {
                typename U::key_type key;
                typename U::mapped_type mapped;
                if ( !read( key ) || !read( mapped ) )
                {
                    return false;
                }
                value.insert( typename U::value_type( std::move( key ), std::move( mapped ) ) );
            }
            return true;
        }
        else if constexpr ( detail::IsPackSequence<U>::value )
        {
            // 扩展序列容器：读回时按「清空 + 逐个追加」处理，
            // 追加动作兼容 push_back（std 风格）与 append（Qt 风格）。
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            for ( uint32_t i = 0; i < count; ++i )
            {
                typename U::value_type item;
                if ( !read( item ) )
                {
                    return false;
                }
                data_stream_detail::packSequenceAppend( value, std::move( item ) );
            }
            return true;
        }
        else if constexpr ( detail::IsPackAssoc<U>::value )
        {
            // 扩展关联容器：逐对读回，键值分别构造后插入。
            uint32_t count = 0;
            if ( !readCount( count ) )
            {
                return false;
            }
            value.clear();
            for ( uint32_t i = 0; i < count; ++i )
            {
                typename U::key_type key;
                typename U::mapped_type mapped;
                if ( !read( key ) || !read( mapped ) )
                {
                    return false;
                }
                value.insert( std::move( key ), std::move( mapped ) );
            }
            return true;
        }
        else if constexpr ( detail::IsPackText<U>::value )
        {
            // 扩展文本容器：读长度 + 字节，再由转换器还原为具体类型。
            std::string bytes;
            if ( !readString( bytes ) )
            {
                return false;
            }
            detail::PackTextCodec<U>::fromBytes( bytes, value );
            return true;
        }
        else if constexpr ( detail::IsPackBytes<U>::value )
        {
            std::string bytes;
            if ( !readString( bytes ) )
            {
                return false;
            }
            detail::PackBytesCodec<U>::fromBytes( bytes, value );
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdArray<U>::value )
        {
            for ( auto& item : value )
            {
                if ( !read( item ) )
                {
                    return false;
                }
            }
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdPair<U>::value )
        {
            return read( value.first ) && read( value.second );
        }
        else if constexpr ( data_stream_detail::IsStdTuple<U>::value )
        {
            bool ok = true;
            std::apply(
                [ &ok, this ]( auto&... args ) {
                    ( ( ok = ok && read( args ) ), ... );
                },
                value );
            return ok;
        }
        else if constexpr ( data_stream_detail::IsStdOptional<U>::value )
        {
            bool has = false;
            if ( !readBool( has ) )
            {
                return false;
            }
            if ( !has )
            {
                value.reset();
                return true;
            }
            typename U::value_type item;
            if ( !read( item ) )
            {
                return false;
            }
            value = std::move( item );
            return true;
        }
        else if constexpr ( data_stream_detail::IsStdVariant<U>::value )
        {
            uint32_t index = 0;
            if ( !readUInt32( index ) )
            {
                return false;
            }
            return readVariantAt( value, index );
        }
        else if constexpr ( detail::is_yypack_stream<U>::value
                            || detail::is_yypack_buffer<U>::value )
        {
            // 二进制族结构体：按当前族上下文的成员顺序逐个读回（与 write 对称）
            const BinaryFamily saved = _family;
            if ( _family == BinaryFamily::None )
            {
                _family = BinaryFamily::Stream;
            }
            bool ok = true;
            if ( _family == BinaryFamily::Buffer )
            {
                if constexpr ( detail::is_yypack_buffer<U>::value )
                {
                    ok = readFields( value, detail::BufferFields<U>::fields() );
                }
                else if constexpr ( detail::is_yypack_stream<U>::value )
                {
                    ok = readFields( value, detail::StreamFields<U>::fields() );
                }
            }
            else
            {
                if constexpr ( detail::is_yypack_stream<U>::value )
                {
                    ok = readFields( value, detail::StreamFields<U>::fields() );
                }
                else if constexpr ( detail::is_yypack_buffer<U>::value )
                {
                    // 该类型只声明了 BUFFER 族：在 STREAM 上下文下回退到本族
                    ok = readFields( value, detail::BufferFields<U>::fields() );
                }
            }
            _family = saved;
            return ok;
        }
        else if constexpr ( is_yyreflect_struct<U>::value )
        {
            // 自定义结构体：按 YYReflectTraits 成员顺序逐个读回（与 write
            // 的成员顺序一致；C 数组成员见 readFieldValue）
            const auto fields = YYReflectTraits<U>::fields();
            bool ok = true;
            std::apply(
                [ &ok, this, &value ]( const auto&... f ) {
                    ( ( ok = ok && readFieldValue( value.*( f.second ) ) ), ... );
                },
                fields );
            return ok;
        }
        else
        {
            static_assert( sizeof( U ) == 0,
                           "DataStream: unsupported type, please provide a custom overload" );
            return false;
        }
    }

    /************************************************************************
     * @brief   流式写入运算符
     * @param   value 待写入对象
     * @return  DataStream& 自身引用，支持链式书写
     ************************************************************************/
    template <typename T>
    DataStream& operator<<( const T& value )
    {
        write( value );
        return *this;
    }

    /************************************************************************
     * @brief   流式读取运算符
     * @param   value 接收对象
     * @return  DataStream& 自身引用，支持链式书写
     ************************************************************************/
    template <typename T>
    DataStream& operator>>( T& value )
    {
        read( value );
        return *this;
    }

    // -----------------------------------------------------------------
    // 缓冲区访问
    // -----------------------------------------------------------------

    /************************************************************************
     * @brief   获取底层缓冲区
     * @return  const std::vector<uint8_t>& 字节数据
     * @remarks 写模式下返回已写入的全部数据；读模式下返回原始数据
     **********************************************************************/
    const std::vector<uint8_t>& data() const
    {
        return _buffer;
    }

    /************************************************************************
     * @brief   获取字节数据首地址（兼容内部缓冲与外部内存区）
     * @return  const uint8_t* 数据首地址；内部缓冲为空时返回 nullptr
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 外部内存区模式下返回调用方提供的地址；内部缓冲模式下返回内部
     * vector 的地址（用 size() 配合取得有效长度）。
     ************************************************************************/
    const uint8_t* dataPtr() const
    {
        if ( _external != nullptr )
        {
            return _external;
        }
        if ( _externalRO != nullptr )
        {
            return _externalRO;
        }
        return _buffer.empty() ? nullptr : _buffer.data();
    }

    /************************************************************************
     * @brief   把已写入的数据保存到文件
     * @param   path 文件路径
     * @return  bool 保存成功返回 true
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 以二进制方式写出当前缓冲区内容；外部内存区模式下写出外部区中
     * 已写入的部分（size() 字节）。写入失败时返回 false 并置错误状态。
     ************************************************************************/
    bool saveToFile( const std::string& path ) const
    {
        std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
        if ( !ofs )
        {
            return false;
        }
        const uint8_t* p = dataPtr();
        const size_t    n = size();
        if ( p != nullptr && n > 0 )
        {
            ofs.write( reinterpret_cast<const char*>( p ),
                       static_cast<std::streamsize>( n ) );
        }
        return ofs.good();
    }

    /************************************************************************
     * @brief   从文件载入数据并切换到读模式
     * @param   path 文件路径
     * @return  bool 载入成功返回 true
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 文件不存在或读取失败时返回 false 并置错误状态；载入成功后可直接
     * 使用 >> 读取对象。
     ************************************************************************/
    bool loadFromFile( const std::string& path )
    {
        std::ifstream ifs( path, std::ios::binary );
        if ( !ifs )
        {
            setError( Status::OpenFailed, "data stream: cannot open file" );
            return false;
        }
        ifs.seekg( 0, std::ios::end );
        const std::streamoff len = ifs.tellg();
        if ( len < 0 )
        {
            setError( Status::OpenFailed, "data stream: cannot read file size" );
            return false;
        }
        ifs.seekg( 0, std::ios::beg );
        _buffer.resize( static_cast<size_t>( len ) );
        if ( len > 0 )
        {
            ifs.read( reinterpret_cast<char*>( _buffer.data() ),
                       static_cast<std::streamsize>( len ) );
            if ( !ifs )
            {
                setError( Status::OpenFailed, "data stream: file read failed" );
                return false;
            }
        }
        _external   = nullptr;
        _externalRO = nullptr;
        _capacity   = _buffer.size();
        _pos        = 0;
        _readMode   = true;
        return true;
    }

    /************************************************************************
     * @brief   取走已写入的数据（清空内部缓冲）
     * @return  std::vector<uint8_t> 字节数据
     **********************************************************************/
    std::vector<uint8_t> takeData()
    {
        _pos = 0;
        return std::move( _buffer );
    }

    /************************************************************************
     * @brief   缓冲区总长度
     * @return  size_t 字节数
     **********************************************************************/
    size_t size() const
    {
        if ( _external != nullptr )
        {
            return _pos;
        }
        if ( _externalRO != nullptr )
        {
            return _capacity;
        }
        return _buffer.size();
    }

    /************************************************************************
     * @brief   剩余未读字节数（读模式）
     * @return  size_t 字节数
     **********************************************************************/
    size_t remaining() const
    {
        const size_t total = ( _externalRO != nullptr ) ? _capacity : _buffer.size();
        return _pos >= total ? 0 : total - _pos;
    }

    /************************************************************************
     * @brief   当前读游标位置
     * @return  size_t 字节偏移
     **********************************************************************/
    size_t pos() const
    {
        return _pos;
    }

    /************************************************************************
     * @brief   移动读游标
     * @param   offset 新的读游标位置
     * @return  bool 位置合法返回 true
     **********************************************************************/
    bool seek( size_t offset )
    {
        const size_t total = ( _externalRO != nullptr ) ? _capacity : _buffer.size();
        if ( offset > total )
        {
            setError( Status::ReadPastEnd, "data stream: seek out of range" );
            return false;
        }
        _pos = offset;
        return true;
    }

    /************************************************************************
     * @brief   是否为读模式
     * @return  bool 读模式返回 true
     **********************************************************************/
    bool isReadMode() const
    {
        return _readMode;
    }



    /************************************************************************
     * @brief   按字节序把整数写入字节数组
     ************************************************************************/
    void store( uint8_t* b, uint64_t v, int bytes ) const
    {
        if ( _byteOrder == ByteOrder::BigEndian )
        {
            for ( int i = bytes - 1; i >= 0; --i )
            {
                b[ i ] = static_cast<uint8_t>( v & 0xFFU );
                v >>= 8;
            }
        }
        else
        {
            for ( int i = 0; i < bytes; ++i )
            {
                b[ i ] = static_cast<uint8_t>( v & 0xFFU );
                v >>= 8;
            }
        }
    }

    /************************************************************************
     * @brief   按字节序从字节数组读出整数
     ************************************************************************/
    uint64_t load( const uint8_t* b, int bytes ) const
    {
        uint64_t v = 0;
        if ( _byteOrder == ByteOrder::BigEndian )
        {
            for ( int i = 0; i < bytes; ++i )
            {
                v = ( v << 8 ) | static_cast<uint64_t>( b[ i ] );
            }
        }
        else
        {
            for ( int i = bytes - 1; i >= 0; --i )
            {
                v = ( v << 8 ) | static_cast<uint64_t>( b[ i ] );
            }
        }
        return v;
    }

    /************************************************************************
     * @brief   读取容器长度前缀并做上限校验
     ************************************************************************/
    bool readCount( uint32_t& count )
    {
        if ( !readUInt32( count ) )
        {
            return false;
        }
        if ( count > _maxElementCount )
        {
            setError( Status::InvalidData, "data stream: container size exceeds limit" );
            return false;
        }
        return true;
    }

    /************************************************************************
     * @brief   按下标读取 variant 的第 index 个候选类型
     ************************************************************************/
    template <typename Variant, size_t I = 0, size_t N = std::variant_size<Variant>::value>
    bool readVariantAt( Variant& v, size_t index )
    {
        if constexpr ( I < N )
        {
            if ( index == I )
            {
                typename std::variant_alternative<I, Variant>::type tmp {};
                if ( !read( tmp ) )
                {
                    return false;
                }
                v = std::move( tmp );
                return true;
            }
            return readVariantAt<Variant, I + 1, N>( v, index );
        }
        else
        {
            setError( Status::InvalidData, "data stream: variant index out of range" );
            return false;
        }
    }

        /************************************************************************
     * @brief   写入单个字段（BUFFER / STREAM 两族共用底层）
     * @param   obj   宿主对象
     * @param   field 字段描述符
     * @return  bool 写入成功返回 true
     * @date    2026-12-21
     * **********************************************************************
     * @remarks
     * 字段带自定义编码（PackBinaryField::enc）时优先用自定义编码，
     * 否则按默认类型分派写入。
     ************************************************************************/
    template <typename T, typename Field>
    bool writeOneField( const T& obj, const Field& field )
    {
        using Ref = typename std::decay_t<Field>::ref_type;
        if ( field.enc )
        {
            return field.enc( static_cast<void*>( this ),
                              static_cast<const void*>( &obj ),
                              field.name );
        }
        return writeFieldValue( obj.*( Ref::ptr ) );
    }

    /************************************************************************
     * @brief   读取单个字段（BUFFER / STREAM 两族共用底层）
     * @param   obj   宿主对象
     * @param   field 字段描述符
     * @return  bool 读取成功返回 true
     * @date    2026-12-21
     ************************************************************************/
    template <typename T, typename Field>
    bool readOneField( T& obj, const Field& field )
    {
        using Ref = typename std::decay_t<Field>::ref_type;
        if ( field.dec )
        {
            return field.dec( static_cast<void*>( this ),
                              static_cast<void*>( &obj ),
                              field.name );
        }
        return readFieldValue( obj.*( Ref::ptr ) );
    }

/************************************************************************
     * @brief   写入单个结构体成员（反射路径）
     * @param   m 成员值引用
     * **********************************************************************
     * @remarks
     * C 数组成员：uint32 长度前缀 + 逐元素 write（元素可为嵌套反射
     * 结构体）；其余类型直接递归走 write()
     ************************************************************************/
    template <typename M>
    bool writeFieldValue( const M& m )
    {
        if constexpr ( std::is_array<M>::value )
        {
            if ( !writeUInt32( static_cast<uint32_t>( std::extent<M>::value ) ) )
            {
                return false;
            }
            for ( const auto& e : m )
            {
                if ( !write( e ) )
                {
                    return false;
                }
            }
            return true;
        }
        else
        {
            return write( m );
        }
    }

    /************************************************************************
     * @brief   读取单个结构体成员（反射路径）
     * @param   m 接收结果的成员引用
     * **********************************************************************
     * @remarks
     * C 数组成员：先读 uint32 长度前缀并校验必须等于数组长度（与
     * writeFieldValue 对应），再逐元素 read；其余类型直接递归走 read()
     ************************************************************************/
    template <typename M>
    bool readFieldValue( M& m )
    {
        if constexpr ( std::is_array<M>::value )
        {
            uint32_t count = 0;
            if ( !readUInt32( count ) )
            {
                return false;
            }
            if ( count != static_cast<uint32_t>( std::extent<M>::value ) )
            {
                setError( Status::InvalidData, "data stream: array size mismatch" );
                return false;
            }
            for ( auto& e : m )
            {
                if ( !read( e ) )
                {
                    return false;
                }
            }
            return true;
        }
        else
        {
            return read( m );
        }
    }

    /************************************************************************
     * @brief   记录错误状态
     ************************************************************************/
    void setError( Status s, const char* msg )
    {
        _status = s;
        _errorString = msg;
    }

    std::vector<uint8_t> _buffer;
    uint8_t*             _external { nullptr };    ///< 外部写入内存区
    const uint8_t*       _externalRO { nullptr };  ///< 外部只读内存区
    size_t               _capacity { 0 };         ///< 外部内存区字节数
    BinaryFamily         _family { BinaryFamily::None }; ///< 二进制族上下文
    size_t               _pos { 0 };
    bool                 _readMode { false };
    ByteOrder            _byteOrder { ByteOrder::BigEndian };
    int                  _version { 1 };
    Status               _status { Status::Ok };
    std::string          _errorString;
    uint32_t             _maxElementCount { 16U * 1024U * 1024U };
};

}  // namespace yy
