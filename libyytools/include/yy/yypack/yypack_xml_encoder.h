/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   XmlWriter / XmlEncoder：基于 pugixml 的 XML 编码后端
 * @file    yypack_xml_encoder.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * - 移植自 xpack（https://github.com/xyz347/xpack）的 xml_encoder.h，
 *   按 Apache License 2.0 使用（原始版权与许可声明见
 *   third_party/xpack/LICENSE）；后端由 rapidxml + 自写序列化改为
 *   pugixml（third_party/pugixml v1.16，MIT），实现体经
 *   libyytools/src/xml_impl.cpp 编入 yytools；
 * - 通过 YYEncoder<XmlWriter> 驱动通用编码逻辑（与 JsonWriter 对称），
 *   无需改动 YY_PACK_JSON 宏：宏生成的 __yy_pack_encode_out 本就是
 *   后端无关模板；
 * - 字段落地规则（与 xpack XML 语义一致）：
 *   - 普通字段：子元素 <key>value</key>；
 *   - ATTR FLAG / xml 别名 attr：当前元素的属性 key="value"；
 *   - XML_CONTENT FLAG：值作为当前元素的文本内容；
 *   - cdata xml 别名：值写入 CDATA 节点；
 *   - 数组：容器元素标签为 key，元素标签取 vec_key——别名
 *     "xml:key,vl@elem" 指定元素标签（默认与容器同名）；
 *     "sbs" 别名则容器透明、元素平铺在父级；
 * - 标量转义与缩进由 pugixml save 完成；indentCount>0 时校验
 *   indentChar 仅允许空格/制表符（同 xpack，非法值抛 runtime_error，
 *   xml_pack 便捷层捕获）；
 * - 序列化不输出 XML 声明头（format_no_declaration，同 xpack）。
 ************************************************************************/
#ifndef YY_YYPACK_XML_ENCODER_H
#define YY_YYPACK_XML_ENCODER_H

#include <cstddef>
#include <stdexcept>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "yypack_config.h"
#include "yypack_encoder.h"
#include "yypack_extend.h"
#include "yypack_numeric.h"
#include "yypack_traits.h"
#include "yypack_util.h"

#include "yy/xml.h"

namespace yypack {

/************************************************************************
 * @brief   XML 写入器：实现 YYEncoder<Writer> 的 Writer 接口
 ************************************************************************/
class XmlWriter : private yy_noncopyable
{
public:
    static constexpr bool support_null = false;

    XmlWriter( int indentCount   = -1,
               char indentChar   = ' ',
               int decimalPlaces = 324 )
        : _indentCount( indentCount )
        , _indentChar( indentChar )
        , _decimalPlaces( decimalPlaces )
    {
        if ( _indentCount > 0 && _indentChar != ' ' &&
             _indentChar != '\t' )
        {
            throw std::runtime_error(
                "XmlWriter: indentChar must be space or tab" );
        }
    }

    ~XmlWriter() = default;

    static const char* Name() { return "xml"; }

    /************************************************************************
     * @brief   数组元素标签：栈顶数组的 vec_key
     ************************************************************************/
    const char* IndexKey( size_t index )
    {
        (void)index;
        return _stack.empty() ? "" : _stack.back().vec_key.c_str();
    }

    std::string String() const
    {
        std::ostringstream oss;
        // 紧凑模式（indentCount<=0）走 format_raw：无换行、无空元素空格，
        // 与 xpack 紧凑输出一致；pretty 模式仅追加 format_indent
        unsigned int flags = pugi::format_no_declaration;
        if ( _indentCount > 0 )
        {
            flags |= pugi::format_indent;
        }
        else
        {
            // 紧凑模式：format_raw 去掉换行与空元素空格，与 xpack 一致
            flags |= pugi::format_raw;
        }
        std::string indent;
        if ( _indentCount > 0 )
        {
            indent.assign( static_cast<size_t>( _indentCount ),
                           _indentChar );
        }
        _doc.save( oss, indent.c_str(), flags );
        return oss.str();
    }

    /************************************************************************
     * @brief   数组开始：容器元素标签为 key，元素标签记入 vec_key
     * @remarks sbs 别名（无顶层标签）时容器透明：元素直接平铺在父级
     ************************************************************************/
    void ArrayBegin( const char* key, const Extend* ext )
    {
        std::string elem_tag;
        bool sbs = ext != nullptr && ext->alias != nullptr &&
                   ext->alias->Flag( "xml", "sbs" );
        if ( !_stack.empty() && !_stack.back().vec_key.empty() )
        {
            // vector<vector<T>>：嵌套数组沿用外层元素标签
            elem_tag = key != nullptr ? std::string( key )
                                      : _stack.back().vec_key;
        }
        else if ( ext != nullptr && ext->alias != nullptr &&
                  ext->alias->Flag( "xml", "vl", &elem_tag ) )
        {
            // 别名 "xml:key,vl@elem"：指定数组元素标签
        }
        else
        {
            elem_tag = key != nullptr ? std::string( key )
                                      : std::string();
        }

        if ( sbs )
        {
            // 容器透明：帧节点即当前节点，元素平铺
            _stack.push_back( Frame { _curNode(), elem_tag, true } );
            return;
        }
        _stack.push_back(
            Frame { elem_tag.empty() ? _curNode()
                                     : appendNamedChild( key ),
                    elem_tag,
                    true } );
    }

    void ArrayEnd( const char* key, const Extend* ext )
    {
        (void)key;
        (void)ext;
        if ( !_stack.empty() )
        {
            _stack.pop_back();
        }
    }

    /************************************************************************
     * @brief   对象开始：新子元素；无名（顶层结构体）时容器透明
     ************************************************************************/
    void ObjectBegin( const char* key, const Extend* ext )
    {
        (void)ext;
        _stack.push_back(
            Frame { key != nullptr && key[ 0 ] != '\0'
                        ? appendNamedChild( key )
                        : _curNode(),
                    std::string(),
                    false } );
    }

    void ObjectEnd( const char* key, const Extend* ext )
    {
        (void)key;
        (void)ext;
        if ( !_stack.empty() )
        {
            _stack.pop_back();
        }
    }

    bool WriteNull( const char* key, const Extend* ext )
    {
        (void)ext;
        // support_null = false：空值写成空元素（自闭合），同 xpack
        appendNamedChild( key );
        return true;
    }

    bool encode_bool( const char* key, const bool& val, const Extend* ext )
    {
        return encode_scalar( key, val ? "true" : "false", ext );
    }

    bool encode_string( const char* key,
                        const char* val,
                        size_t length,
                        const Extend* ext )
    {
        return encode_string( key, std::string( val, length ), ext );
    }

    bool encode_string( const char* key,
                        const std::string& val,
                        const Extend* ext )
    {
        if ( Extend::Attribute( ext ) )
        {
            appendAttr( key, val );
            return true;
        }
        if ( Extend::XmlContent( ext ) )
        {
            _curNode().text().set( val.c_str() );
            return true;
        }
        if ( ext != nullptr && ext->alias != nullptr &&
             ext->alias->Flag( "xml", "cdata" ) )
        {
            // CDATA 包在 key 元素内，解码侧 Find(key) 才能命中
            pugi::xml_node child = _curNode().append_child( key );
            child.append_child( pugi::node_cdata ).text().set(
                val.c_str() );
            return true;
        }
        return encode_scalar( key, val, ext );
    }

    template <typename T>
    typename yy_enable_if<numeric<T>::is_integer, bool>::type
    encode_number( const char* key, const T& val, const Extend* ext )
    {
        if ( val == 0 && Extend::OmitEmpty( ext ) )
        {
            return false;
        }
        return encode_scalar( key, Util::itoa( val ), ext );
    }

    template <typename T>
    typename yy_enable_if<numeric<T>::is_float, bool>::type
    encode_number( const char* key, const T& val, const Extend* ext )
    {
        if ( val == 0 && Extend::OmitEmpty( ext ) )
        {
            return false;
        }
        std::ostringstream os;
        os.precision( static_cast<unsigned>( _decimalPlaces + 1 ) );
        os << val;
        return encode_scalar( key, os.str(), ext );
    }

private:
    struct Frame
    {
        pugi::xml_node node;  // 帧容器节点（透明帧即父节点本身）
        std::string vec_key;  // 数组元素标签
        bool in_array;
    };

    /************************************************************************
     * @brief   标量落地：属性 / 文本内容 / CDATA / 子元素（或平铺文本）
     ************************************************************************/
    bool encode_scalar( const char* key,
                        const std::string& val,
                        const Extend* ext )
    {
        if ( Extend::Attribute( ext ) )
        {
            appendAttr( key, val );
            return true;
        }
        if ( Extend::XmlContent( ext ) )
        {
            _curNode().text().set( val.c_str() );
            return true;
        }
        pugi::xml_node parent = _curNode();
        if ( key == nullptr || key[ 0 ] == '\0' )
        {
            // 匿名数组元素：值平铺为当前节点的文本子节点（同 xpack）
            parent.append_child( pugi::node_pcdata ).text().set(
                val.c_str() );
            return true;
        }
        parent.append_child( key ).text().set( val.c_str() );
        return true;
    }

    pugi::xml_node appendNamedChild( const char* key )
    {
        pugi::xml_node parent = _curNode();
        if ( parent == pugi::xml_node() )
        {
            parent = _doc;
        }
        return parent.append_child( key );
    }

    void appendAttr( const char* key, const std::string& val )
    {
        _curNode().append_attribute( key ) = val.c_str();
    }

    pugi::xml_node _curNode() const
    {
        // 空栈（顶层编码）：容器即文档本身，子节点直接挂文档级
        return _stack.empty() ? pugi::xml_node( _doc )
                              : _stack.back().node;
    }

    pugi::xml_document _doc;
    std::vector<Frame> _stack;
    int _indentCount;
    char _indentChar;
    int _decimalPlaces;
};

/************************************************************************
 * @brief   XML 编码便捷类（包装 XmlWriter + YYEncoder）
 ************************************************************************/
class XmlEncoder
{
public:
    XmlEncoder()
        : _indentCount( -1 )
        , _indentChar( ' ' )
        , _decimalPlaces( 324 )
    {
    }

    XmlEncoder( int indentCount, char indentChar, int decimalPlaces = 324 )
        : _indentCount( indentCount )
        , _indentChar( indentChar )
        , _decimalPlaces( decimalPlaces )
    {
    }

    void SetMaxDecimalPlaces( int decimalPlaces )
    {
        _decimalPlaces = decimalPlaces;
    }

    template <class T>
    std::string encode( const T& val, const std::string& root )
    {
        if ( root.empty() )
        {
            // XML 必须单根：无根名时无法生成合法文档，明确报错
            // （xml_pack 便捷层捕获后返回空串）
            throw std::runtime_error(
                "XmlEncoder: root element name required" );
        }
        XmlWriter wr( _indentCount, _indentChar, _decimalPlaces );
        YYEncoder<XmlWriter> en( wr );
        en.encode( root.c_str(), val, nullptr );
        return wr.String();
    }

private:
    int _indentCount;
    char _indentChar;
    int _decimalPlaces;
};

}  // namespace yypack

#endif  // YY_YYPACK_XML_ENCODER_H
