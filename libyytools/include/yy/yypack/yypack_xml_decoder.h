/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   XmlNode / XmlDecoder：基于 pugixml 的 XML 解码后端
 * @file    yypack_xml_decoder.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * - 移植自 xpack（https://github.com/xyz347/xpack）的 xml_decoder.h，
 *   按 Apache License 2.0 使用（原始版权与许可声明见
 *   libyytools/include/yy/3rd/xpack/LICENSE）；解析后端由 rapidxml 改为 pugixml
 *   （libyytools/include/yy/3rd/pugixml v1.16，MIT），实现体经
 *   libyytools/src/xml_impl.cpp 编入 yytools；
 * - XmlNode 持有 pugi::xml_node（可附属性命中），实现 YYDecoder<Node>
 *   所需接口，与 JsonNode 对称；
 * - 字段读取规则（与 XmlWriter 编码规则对称）：
 *   - 普通字段：按子元素名查找；
 *   - ATTR / xml 别名 attr：元素缺失时回退查属性；
 *   - XML_CONTENT FLAG：直接取当前节点文本；
 *   - cdata xml 别名：期望首子节点为 CDATA/文本节点；
 *   - sbs xml 别名：同名兄弟元素全部视为数组元素（平铺）；
 * - 必填字段（M FLAG）缺失、类型不符、XML 语法错误抛
 *   std::runtime_error（带路径/错误描述）；对外便捷 API 位于
 *   yypack_xml_pack.h，使用 try/catch 转 bool + err 字符串。
 ************************************************************************/
#ifndef YY_YYPACK_XML_DECODER_H
#define YY_YYPACK_XML_DECODER_H

#include <cstddef>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "yypack_config.h"
#include "yypack_decoder.h"
#include "yypack_extend.h"
#include "yypack_numeric.h"
#include "yypack_traits.h"
#include "yypack_util.h"

#include "yy/YXml.h"

namespace yypack {

/************************************************************************
 * @brief   XML 节点适配器
 ************************************************************************/
class XmlNode
{
public:
    typedef YYDecoder<XmlNode> decoder;
    typedef size_t YIterator;

    explicit XmlNode( pugi::xml_node node = pugi::xml_node() )
        : _node( node )
        , _attr( pugi::xml_attribute() )
        , _inited( false )
        , _sbs( false )
    {
    }

    static const char* Name() { return "xml"; }

    operator bool() const { return _node; }

    bool IsNull() const { return false; }

    /************************************************************************
     * @brief   按 key 查找子节点：元素优先，缺失回退属性
     * @remarks sbs 别名：同名兄弟全部平铺进 _childs，数组语义
     ************************************************************************/
    XmlNode Find( decoder& de, const char* key, const Extend* ext )
    {
        (void)de;
        if ( Extend::XmlContent( ext ) )
        {
            return *this;
        }
        this->init();
        if ( key == nullptr || key[ 0 ] == '\0' )
        {
            return XmlNode();
        }
        size_t hit = findChild( key );
        if ( hit != SIZE_MAX )
        {
            if ( Extend::AliasFlag( ext, "xml", "sbs" ) )
            {
                // sbs：返回父节点本身（_childs 已平铺为全部同名兄弟），
                // Size/At 即数组长度/元素
                this->initSbs( key );
                return XmlNode( _node );
            }
            return XmlNode( _childs[ hit ] );
        }
        // 元素缺失：回退查属性（ATTR 语义）
        pugi::xml_attribute attr = _node.attribute( key );
        if ( attr )
        {
            XmlNode tmp( _node );
            tmp._attr = attr;
            return tmp;
        }
        return XmlNode();
    }

    size_t Size( decoder& de )
    {
        (void)de;
        this->init();
        return _childs.size();
    }

    XmlNode At( size_t index )
    {
        this->init();
        if ( index >= _childs.size() )
        {
            return XmlNode();
        }
        return XmlNode( _childs[ index ] );
    }

    XmlNode Next( decoder& de,
                  const XmlNode& parent,
                  YIterator& iter,
                  std::string& key )
    {
        (void)de;
        parent.init();
        if ( _node != parent._node )
        {
            ++iter;
        }
        else
        {
            iter = 0;
        }
        if ( iter < parent._childs.size() )
        {
            key = parent._childs[ iter ].name();
            return XmlNode( parent._childs[ iter ] );
        }
        return XmlNode();
    }

    bool Get( decoder& de, std::string& val, const Extend* ext )
    {
        if ( ext != nullptr && ext->alias != nullptr
             && ext->alias->Flag( "xml", "cdata" ) )
        {
            pugi::xml_node first = _node.first_child();
            if ( first
                 && ( first.type() == pugi::node_cdata
                      || first.type() == pugi::node_pcdata ) )
            {
                // cdata 节点 child_value() 为空，须走 text()
                val = first.text().as_string();
                return true;
            }
            de.decode_exception( "not cdata type", nullptr );
        }
        val = getVal();
        return true;
    }

    bool Get( decoder& de, bool& val, const Extend* ext )
    {
        (void)ext;
        std::string v = getVal();
        if ( v == "1" || v == "true" || v == "TRUE" || v == "True" )
        {
            val = true;
        }
        else if ( v == "0" || v == "false" || v == "FALSE" || v == "False" )
        {
            val = false;
        }
        else
        {
            de.decode_exception( "parse bool fail.", nullptr );
        }
        return true;
    }

    template <class T>
    typename yy_enable_if<numeric<T>::is_integer, bool>::type
    Get( decoder& de, T& val, const Extend* ext )
    {
        (void)ext;
        std::string v = getVal();
        if ( Util::atoi( v, val ) )
        {
            return true;
        }
        de.decode_exception( "parse int fail. not integer or overflow",
                             nullptr );
        return false;
    }

    template <class T>
    typename yy_enable_if<numeric<T>::is_float, bool>::type
    Get( decoder& de, T& val, const Extend* ext )
    {
        (void)ext;
        std::string v = getVal();
        if ( v.length() == 1 && v[ 0 ] == '-' )
        {
            return false;
        }
        const char* data = v.c_str();
        char* end        = nullptr;
        double d         = std::strtod( data, &end );
        if ( static_cast<size_t>( end - data ) == v.length() )
        {
            val = static_cast<T>( d );
            return true;
        }
        de.decode_exception( "parse double fail.", nullptr );
        return false;
    }

private:
    /************************************************************************
     * @brief   惰性缓存元素级子节点（过滤文本/注释等非元素节点）
     * @remarks const：Next() 持有 const 引用父节点时也要触发缓存
     ************************************************************************/
    void init() const
    {
        if ( _inited )
        {
            return;
        }
        _inited = true;
        for ( pugi::xml_node child = _node.first_child(); child;
              child                = child.next_sibling() )
        {
            if ( child.type() == pugi::node_element )
            {
                _childs.push_back( child );
                _index.emplace( child.name(), _childs.size() - 1 );
            }
        }
    }

    /************************************************************************
     * @brief   sbs：同名兄弟全部平铺为数组元素
     ************************************************************************/
    void initSbs( const char* key ) const
    {
        _childs.clear();
        _sbs = true;
        for ( pugi::xml_node child = _node.first_child(); child;
              child                = child.next_sibling() )
        {
            if ( child.type() == pugi::node_element
                 && std::string( child.name() ) == key )
            {
                _childs.push_back( child );
            }
        }
    }

    pugi::xml_node _node;
    pugi::xml_attribute _attr;  // Find 命中属性时非空
    mutable bool _inited;
    mutable bool _sbs;
    mutable std::vector<pugi::xml_node> _childs;
    mutable std::map<std::string, size_t> _index;

    size_t findChild( const char* key ) const
    {
        std::map<std::string, size_t>::const_iterator it = _index.find( key );
        return it == _index.end() ? SIZE_MAX : it->second;
    }

    std::string getVal() const
    {
        if ( _attr )
        {
            return _attr.as_string();
        }
        return _node.child_value();
    }
};

/************************************************************************
 * @brief   XML 解码器
 ************************************************************************/
class XmlDecoder
{
public:
    template <class T>
    bool decode( const std::string& str, T& val )
    {
        yy::XmlDocument doc;
        std::string err;
        if ( !yy::xmlParse( str, doc, &err ) )
        {
            throw std::runtime_error( "Parse xml fail. err=" + err );
        }
        pugi::xml_node root = doc.document_element();
        if ( !root )
        {
            throw std::runtime_error( "Parse xml fail. no root element" );
        }
        (void)YYDecoder<XmlNode>(
            nullptr, static_cast<const char*>( nullptr ), XmlNode( root ) )
            .decode( val, nullptr );
        return true;
    }

    template <class T>
    bool decode_file( const std::string& fname, T& val )
    {
        std::string data;
        if ( !Util::readfile( fname, data ) )
        {
            throw std::runtime_error( "read xml file fail. path=" + fname );
        }
        return this->decode( data, val );
    }
};

}  // namespace yypack

#endif  // YY_YYPACK_XML_DECODER_H
