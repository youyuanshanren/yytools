/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   pugixml 适配层：非抛式 XML 解析、点路径取值与序列化
 * @file    YXml.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * libyytools/include/yy/3rd/pugixml 为 pugixml v1.16 官方源码（pugixml.hpp /
 * pugiconfig.hpp 声明 + pugixml.cpp 实现，MIT 许可证，详见
 * libyytools/include/yy/3rd/pugixml/LICENSE.md），版权归 Arseny Kapoulkine 所有。
 * 实现体 pugixml.cpp 编入 yytools 库（src/xml_impl.cpp 内部 include），
 * 调用方只包含本适配头，避免每个 TU 重复编译 36 万行实现。
 * 本适配层将 pugixml 的错误路径（parse_result 状态码）封装为返回
 * bool/默认值的非抛式接口；取值路径支持 "a.b.c" 点路径逐级下钻
 * （仅元素层级），末段支持 "@属性名" 后缀访问属性（如 "device@id"）。
 ************************************************************************/
#pragma once

#include <sstream>
#include <string>
#include <utility>

#include "yy/3rd/pugixml/pugixml.hpp"

namespace yy {

// pugixml DOM 类型直接透出别名：调用方需要遍历树、建树、写文件等
// 完整能力，与 TomlTable 直接透出 toml::table 的做法一致。
// yy::json = nlohmann::json 的做法一致。
using XmlDocument  = pugi::xml_document;
using XmlNode      = pugi::xml_node;
using XmlAttribute = pugi::xml_attribute;

/************************************************************************
 * @brief   解析 XML 文本（非抛式）
 * @param   text 待解析的 XML 文本
 * @param   out 解析成功时写入结果；失败时保持原值不变
 * @param   err 可选，失败时写入错误描述，成功时清空
 * @return  bool 解析成功返回 true
 * **********************************************************************
 * @remarks
 * 编译库时启用 PUGIXML_NO_EXCEPTIONS，parse 本就不抛；此处对
 * result 布尔判断后透传 description 与偏移量（形如
 * "Error parsing document content (offset 17)"）
 ************************************************************************/
inline bool xmlParse( const std::string& text,
                      XmlDocument& out,
                      std::string* err = nullptr )
{
    pugi::xml_parse_result result = out.load_string( text.c_str() );
    if ( !result )
    {
        if ( err != nullptr )
        {
            *err = std::string( result.description() ) + " (offset "
                   + std::to_string( result.offset ) + ")";
        }
        return false;
    }
    if ( err != nullptr )
    {
        err->clear();
    }
    return true;
}

/************************************************************************
 * @brief   序列化 XML 文档为字符串（非抛式）
 * @param   doc 待序列化的 XML 文档
 * @param   pretty true 时带换行缩进；false 时紧凑单行
 * @param   err 可选，失败时写入错误描述，成功时清空
 * @return  std::string 序列化结果；失败时返回空串
 * **********************************************************************
 * @remarks
 * 无声明头时 pugixml 会自动补写 <?xml version='1.0'?>；
 * 需自定义 encoding 声明时在树首插入 xml_declaration 节点
 * （见 xmlMakeDeclaration）
 ************************************************************************/
inline std::string xmlDump( const XmlDocument& doc,
                            bool pretty      = false,
                            std::string* err = nullptr )
{
    try
    {
        if ( err != nullptr )
        {
            err->clear();
        }
        std::ostringstream oss;
        unsigned int flags = pretty ? pugi::format_indent : pugi::format_raw;
        doc.save( oss, "    ", flags );
        return oss.str();
    }
    catch ( ... )
    {
        if ( err != nullptr )
        {
            *err = "unknown exception while dumping xml";
        }
        return std::string();
    }
}

/************************************************************************
 * @brief   在文档首部生成标准 XML 声明节点
 * @param   doc 目标文档（在树首插入 xml_declaration）
 * @param   version XML 版本号，默认 "1.0"
 * @param   encoding 编码名，默认 "utf-8"
 * @return  XmlNode 插入的声明节点
 * **********************************************************************
 * @remarks
 * 不调本函数时 save 会自动补 <?xml version='1.0'?>（单引号、
 * 无 encoding）；调用后输出自定义声明
 ************************************************************************/
inline XmlNode xmlMakeDeclaration( XmlDocument& doc,
                                   const std::string& version  = "1.0",
                                   const std::string& encoding = "utf-8" )
{
    pugi::xml_node decl = doc.prepend_child( pugi::node_declaration );
    decl.append_attribute( "version" ).set_value( version.c_str() );
    if ( !encoding.empty() )
    {
        decl.append_attribute( "encoding" ).set_value( encoding.c_str() );
    }
    return decl;
}

/************************************************************************
 * @brief   按 "a.b.c" 点路径逐级下钻查找元素节点
 * @param   doc 被查找的文档（路径相对根元素：首段是根元素的子元素）
 * @param   path 点路径，如 "device.sensor.id"
 * @return  XmlNode 命中的元素节点；路径不存在/段名无效时返回空节点
 *          （空节点可由隐式 bool 转换判断，语义同 pugixml）
 * **********************************************************************
 * @remarks
 * 路径含空段（如 "a..b"）或首段为空时返回空节点
 ************************************************************************/
inline XmlNode xmlFind( const XmlDocument& doc, const std::string& path )
{
    if ( path.empty() )
    {
        return XmlNode();
    }
    XmlNode node = doc.document_element();
    size_t pos   = 0;
    while ( true )
    {
        size_t dot = path.find( '.', pos );
        size_t len = ( dot == std::string::npos ) ? path.size() - pos
                                                  : dot - pos;
        if ( len == 0 )
        {
            return XmlNode();
        }
        std::string seg = path.substr( pos, len );
        if ( !node )
        {
            return XmlNode();
        }
        node = node.child( seg.c_str() );
        if ( dot == std::string::npos )
        {
            break;
        }
        pos = dot + 1;
    }
    return node;
}

/************************************************************************
 * @brief   按点路径读取文本（非抛式，支持 @属性段）
 * @param   doc 被查找的文档
 * @param   path 点路径，如 "device.sensor.name" / "sensor@id" / "@id"
 *             （"@id" 取根元素自身的属性）
 * @param   out 成功时写入取值；失败时保持原值不变
 * @return  bool 取值成功返回 true；路径不存在时返回 false
 * **********************************************************************
 * @remarks
 * 路径相对根元素：首段是根元素的子元素名；"@属性" 取属性值，
 * 只能出现在路径末段（"a.b@id" 对元素 a.b 取属性 id）；
 * 元素节点取 child_value()（<a>text</a> 的 text）
 ************************************************************************/
inline bool xmlGetStr( const XmlDocument& doc,
                       const std::string& path,
                       std::string& out )
{
    size_t at = path.rfind( '@' );
    if ( at != std::string::npos )
    {
        // 末段属性语法："@attr"（根元素属性）或 "elem.path@attr"
        std::string attr_name = path.substr( at + 1 );
        if ( attr_name.empty() )
        {
            return false;  // "sensor@" 空属性名非法
        }
        std::string elem_path = path.substr( 0, at );
        XmlNode node          = elem_path.empty() ? doc.document_element()
                                                  : xmlFind( doc, elem_path );
        if ( !node )
        {
            return false;
        }
        XmlAttribute attr = node.attribute( attr_name.c_str() );
        if ( !attr )
        {
            return false;
        }
        out = attr.as_string();
        return true;
    }
    XmlNode node = xmlFind( doc, path );
    if ( !node )
    {
        return false;
    }
    const char* value = node.child_value();
    if ( value == nullptr )
    {
        return false;
    }
    out = value;
    return true;
}

/************************************************************************
 * @brief   按点路径读取整数（非抛式，末段支持 @属性）
 * @param   doc 被查找的文档
 * @param   path 点路径
 * @param   out 成功时写入取值；失败时保持原值不变
 * @return  bool 取值成功返回 true
 * **********************************************************************
 * @remarks
 * 数值文本按 strtoll 解析；空串/解析失败返回 false
 ************************************************************************/
inline bool xmlGetLong( const XmlDocument& doc,
                        const std::string& path,
                        long long& out )
{
    std::string text;
    if ( !xmlGetStr( doc, path, text ) )
    {
        return false;
    }
    try
    {
        size_t used = 0;
        out         = std::stoll( text, &used );
        return used > 0;
    }
    catch ( ... )
    {
        return false;
    }
}

/************************************************************************
 * @brief   按点路径读取双精度浮点数（非抛式，末段支持 @属性）
 * @param   doc 被查找的文档
 * @param   path 点路径
 * @param   out 成功时写入取值；失败时保持原值不变
 * @return  bool 取值成功返回 true
 * **********************************************************************
 * @remarks
 * 数值文本按 strtod 语义解析；空串/解析失败返回 false
 ************************************************************************/
inline bool xmlGetDouble( const XmlDocument& doc,
                          const std::string& path,
                          double& out )
{
    std::string text;
    if ( !xmlGetStr( doc, path, text ) )
    {
        return false;
    }
    try
    {
        size_t used = 0;
        out         = std::stod( text, &used );
        return used > 0;
    }
    catch ( ... )
    {
        return false;
    }
}

/************************************************************************
 * @brief   按点路径读取布尔值（非抛式，末段支持 @属性）
 * @param   doc 被查找的文档
 * @param   path 点路径
 * @param   out 成功时写入取值；失败时保持原值不变
 * @return  bool 取值成功返回 true
 * **********************************************************************
 * @remarks
 * 文本语义与 YIniSettings 对齐：true/1/yes/on/y/t
 * （不分大小写）为真，其余为假
 ************************************************************************/
inline bool xmlGetBool( const XmlDocument& doc,
                        const std::string& path,
                        bool& out )
{
    std::string text;
    if ( !xmlGetStr( doc, path, text ) )
    {
        return false;
    }
    for ( auto& c : text )
    {
        c = static_cast<char>(
            std::tolower( static_cast<unsigned char>( c ) ) );
    }
    out = ( text == "true" || text == "1" || text == "yes" || text == "on"
            || text == "y" || text == "t" );
    return true;
}

/************************************************************************
 * @brief   按点路径读取文本，失败时回退默认值（非抛式）
 * @param   doc 被查找的文档
 * @param   path 点路径
 * @param   default_value 路径不存在时返回的默认值
 * @return  std::string 取到的值或默认值
 * **********************************************************************
 * @remarks
 * 与 yy::jsonValue 语义一致
 ************************************************************************/
inline std::string xmlValue( const XmlDocument& doc,
                             const std::string& path,
                             std::string default_value )
{
    std::string out;
    if ( !xmlGetStr( doc, path, out ) )
    {
        return default_value;
    }
    return out;
}

}  // namespace yy
