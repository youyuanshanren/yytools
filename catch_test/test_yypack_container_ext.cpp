/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   容器扩展宏（序列 / 关联 / 文本 / 字节）单元测试
 * @file    test_yypack_container_ext.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * ************************************************************************
 * @remarks
 * 覆盖：
 * - YY_PACK_AS_SEQUENCE：类序列容器（模拟 Qt 的 QList）走「长度 + 逐元素」路径；
 * - YY_PACK_AS_ASSOC：类关联容器（模拟 Qt 的 QMap）走「长度 + 逐 kv 对」路径；
 * - YY_PACK_AS_TEXT：类文本容器（模拟 Qt 的 QString）走「长度 + 字节」路径；
 * - YY_PACK_AS_BYTES：类字节容器（模拟 Qt 的 QByteArray）走「长度 + 字节」路径；
 * - 上述四类扩展在 BUFFER / STREAM 两族均生效，且不影响 STL 容器的既有行为。
 *
 * 说明：本文件不引入 Qt（yytools 不依赖 Qt），用形态等价的模拟类型验证
 * 扩展机制本身；接入真实 Qt 类型时只需把 YY_PACK_AS_* 的实参换成
 * QList / QMap / QString / QByteArray。
 ************************************************************************/
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"
#include "yy/yypack_text.h"

#include "catch.hpp"

// 注意：各族宏须在全局命名空间调用（模板显式特化要求），
// 故此处不使用匿名 namespace。

//======= 模拟 Qt 的类容器 =======

/************************************************************************
 * @brief   模拟 QList：只有 append，没有 push_back
 ************************************************************************/
template <typename T>
class SimList
{
public:
    using value_type = T;

    void append( const T& v )
    {
        _items.push_back( v );
    }

    void clear()
    {
        _items.clear();
    }

    size_t size() const
    {
        return _items.size();
    }

    typename std::vector<T>::iterator begin()
    {
        return _items.begin();
    }

    typename std::vector<T>::iterator end()
    {
        return _items.end();
    }

    typename std::vector<T>::const_iterator begin() const
    {
        return _items.begin();
    }

    typename std::vector<T>::const_iterator end() const
    {
        return _items.end();
    }

    std::vector<T> _items;
};

/************************************************************************
 * @brief   模拟 QMap：元素是带 first / second 的键值对
 ************************************************************************/
template <typename K, typename V>
class SimMap
{
public:
    using key_type     = K;
    using mapped_type  = V;
    using value_type   = std::pair<K, V>;

    void insert( const K& k, const V& v )
    {
        _items.push_back( std::make_pair( k, v ) );
    }

    void clear()
    {
        _items.clear();
    }

    size_t size() const
    {
        return _items.size();
    }

    typename std::vector<std::pair<K, V>>::const_iterator begin() const
    {
        return _items.begin();
    }

    typename std::vector<std::pair<K, V>>::const_iterator end() const
    {
        return _items.end();
    }

    std::vector<std::pair<K, V>> _items;
};

/************************************************************************
 * @brief   模拟 QString：文本内容
 ************************************************************************/
class SimText
{
public:
    std::string _text;
};

/************************************************************************
 * @brief   模拟 QByteArray：二进制内容
 ************************************************************************/
class SimBytes
{
public:
    std::string _bytes;
};

//======= 声明扩展 =======

YY_PACK_AS_SEQUENCE( SimList );
YY_PACK_AS_ASSOC( SimMap );
YY_PACK_AS_TEXT( SimText,
                 v._text,
                 v._text = s );
YY_PACK_AS_BYTES( SimBytes,
                  v._bytes,
                  v._bytes = s );

struct ExtConfig
{
    SimList<int>                channels;
    SimMap<std::string, int>    tags;
    SimText                     title;
    SimBytes                    payload;
};

YY_PACK_TEXT( ExtConfig, channels, tags, title, payload );
YY_PACK_BUFFER( ExtConfig, channels, tags, title, payload );
YY_PACK_STREAM( ExtConfig, channels, tags, title, payload );

static ExtConfig makeExtConfig()
{
    ExtConfig cfg;
    cfg.channels.append( 1 );
    cfg.channels.append( 2 );
    cfg.channels.append( 3 );
    cfg.tags.insert( "a", 10 );
    cfg.tags.insert( "b", 20 );
    cfg.title._text   = "cam0";
    cfg.payload._bytes = std::string( "\x01\x02\x03", 3 );
    return cfg;
}

TEST_CASE( "扩展 traits 标记正确", "[yypack][extend]" )
{
    REQUIRE( yy::detail::IsPackSequence<SimList<int>>::value );
    REQUIRE( yy::detail::IsPackAssoc<SimMap<std::string, int>>::value );
    REQUIRE( yy::detail::IsPackText<SimText>::value );
    REQUIRE( yy::detail::IsPackBytes<SimBytes>::value );

    // STL 容器不受扩展宏影响
    REQUIRE_FALSE( yy::detail::IsPackSequence<std::vector<int>>::value );
    REQUIRE_FALSE( yy::detail::IsPackAssoc<std::vector<int>>::value );
    REQUIRE_FALSE( yy::detail::IsPackText<std::string>::value );
    REQUIRE_FALSE( yy::detail::IsPackBytes<std::string>::value );
}

TEST_CASE( "BUFFER 族支持扩展容器往返", "[yypack][extend][buffer]" )
{
    const ExtConfig cfg = makeExtConfig();

    uint8_t mem[ 256 ] = { 0 };
    size_t  used = 0;
    REQUIRE( yy::buffer::write( cfg, mem, sizeof( mem ), &used ) );
    REQUIRE( used > 0 );

    ExtConfig back;
    REQUIRE( yy::buffer::read( back, mem, used, nullptr ) );
    REQUIRE( back.channels._items == std::vector<int>{ 1, 2, 3 } );
    REQUIRE( back.tags._items.size() == 2 );
    REQUIRE( back.tags._items[ 0 ].first == "a" );
    REQUIRE( back.tags._items[ 0 ].second == 10 );
    REQUIRE( back.title._text == "cam0" );
    REQUIRE( back.payload._bytes == std::string( "\x01\x02\x03", 3 ) );
}

TEST_CASE( "STREAM 族支持扩展容器往返", "[yypack][extend][stream]" )
{
    const ExtConfig cfg = makeExtConfig();

    yy::DataStream ds;
    REQUIRE( ds.write( cfg ) );

    yy::DataStream in( ds.data() );
    ExtConfig back;
    REQUIRE( in.read( back ) );
    REQUIRE( back.channels._items == std::vector<int>{ 1, 2, 3 } );
    REQUIRE( back.tags._items.size() == 2 );
    REQUIRE( back.title._text == "cam0" );
    REQUIRE( back.payload._bytes == std::string( "\x01\x02\x03", 3 ) );
}

TEST_CASE( "TEXT 族按文本 / 字节形态渲染扩展容器", "[yypack][extend][text]" )
{
    const ExtConfig cfg = makeExtConfig();

    const std::string txt = yy::text::toString( cfg );

    // 文本容器按字符串输出（带引号），不会逐字符展开
    REQUIRE( txt.find( ".title = \"cam0\"," ) != std::string::npos );
    // 序列容器仍按集合形态渲染
    REQUIRE( txt.find( ".channels = { 1, 2, 3 }," ) != std::string::npos );
}

TEST_CASE( "扩展容器不影响 STL 容器既有行为", "[yypack][extend]" )
{
    // STL 容器字节布局必须保持不变：uint32 元素数 + 逐元素
    std::vector<int> v { 1, 2, 3 };

    yy::DataStream ds;
    REQUIRE( ds.write( v ) );
    REQUIRE( ds.size() == 4 + 3 * 4 );

    yy::DataStream in( ds.data() );
    std::vector<int> back;
    REQUIRE( in.read( back ) );
    REQUIRE( back == v );
}
