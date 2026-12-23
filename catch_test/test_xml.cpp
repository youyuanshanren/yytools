/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy/YXml.h 适配层测试：解析、序列化、点路径取值、属性访问
 * @file    test_xml.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>

#include "yy/YXml.h"

#include "catch.hpp"

namespace {

// 测试用例共用的基础文档：
// <config device="meter-001">
//   <network><port>8080</port></network>
//   <sensor enabled="true" rate="25.5">front-camera</sensor>
//   <empty/>
// </config>
const char* kSampleXml =
    R"(<config device="meter-001">)"
    R"(<network><port>8080</port></network>)"
    R"(<sensor enabled="true" rate="25.5">front-camera</sensor>)"
    R"(<empty/></config>)";

}  // namespace

TEST_CASE( "xml parse and dump roundtrip" )
{
    std::string err;
    yy::XmlDocument doc;
    CHECK( yy::xmlParse( kSampleXml, doc, &err ) );
    CHECK( err.empty() );
    CHECK( doc.document_element().name() == std::string( "config" ) );

    // 紧凑输出无换行
    std::string compact = yy::xmlDump( doc, false, &err );
    CHECK( err.empty() );
    CHECK( compact.find( '\n' ) == std::string::npos );
    CHECK( compact.find( "<port>8080</port>" ) != std::string::npos );

    // pretty 输出带换行缩进
    std::string pretty = yy::xmlDump( doc, true, &err );
    CHECK( err.empty() );
    CHECK( pretty.find( '\n' ) != std::string::npos );

    // 解析 -> dump -> 再解析 往返一致
    yy::XmlDocument doc2;
    CHECK( yy::xmlParse( compact, doc2, &err ) );
    CHECK( yy::xmlDump( doc2 ) == compact );

    // 非法 XML 返回 false 且带错误描述
    yy::XmlDocument bad;
    CHECK( !yy::xmlParse( "<a><b></a>", bad, &err ) );
    CHECK( !err.empty() );
}

TEST_CASE( "xml dot path get" )
{
    std::string err;
    yy::XmlDocument doc;
    REQUIRE( yy::xmlParse( kSampleXml, doc, &err ) );

    // 元素文本取值
    std::string value;
    CHECK( yy::xmlGetStr( doc, "network.port", value ) );
    CHECK( value == "8080" );

    CHECK( yy::xmlGetStr( doc, "sensor", value ) );
    CHECK( value == "front-camera" );

    // 属性取值："根元素@attr"（空元素路径取根属性）与 "elem@attr"
    CHECK( yy::xmlGetStr( doc, "@device", value ) );
    CHECK( value == "meter-001" );
    CHECK( yy::xmlGetStr( doc, "sensor@rate", value ) );
    CHECK( value == "25.5" );

    // 路径不存在 / 空段 / 空属性名
    CHECK( !yy::xmlGetStr( doc, "network.missing", value ) );
    CHECK( !yy::xmlGetStr( doc, "a..b", value ) );
    CHECK( !yy::xmlGetStr( doc, "sensor@", value ) );
    CHECK( !yy::xmlGetStr( doc, "", value ) );
}

TEST_CASE( "xml typed get and default value" )
{
    yy::XmlDocument doc;
    REQUIRE( yy::xmlParse( kSampleXml, doc ) );

    // 整数（元素文本与属性两种路径）
    long long port = 0;
    CHECK( yy::xmlGetLong( doc, "network.port", port ) );
    CHECK( port == 8080 );

    // 浮点属性
    double rate = 0.0;
    CHECK( yy::xmlGetDouble( doc, "sensor@rate", rate ) );
    CHECK( rate == 25.5 );

    // 布尔属性
    bool enabled = false;
    CHECK( yy::xmlGetBool( doc, "sensor@enabled", enabled ) );
    CHECK( enabled );

    // 文本非数字返回 false
    long long num = 0;
    CHECK( !yy::xmlGetLong( doc, "sensor", num ) );

    // 默认值回退
    CHECK( yy::xmlValue( doc, "network.missing", "fallback" ) ==
           "fallback" );
    CHECK( yy::xmlValue( doc, "sensor@rate", "0" ) == "25.5" );

    // 空元素 child_value 为空串（取值成功但内容为空）
    std::string empty_text = "sentinel";
    CHECK( yy::xmlGetStr( doc, "empty", empty_text ) );
    CHECK( empty_text.empty() );
}

TEST_CASE( "xml build and serialize" )
{
    yy::XmlDocument doc;
    yy::XmlNode root = doc.append_child( "config" );
    root.append_attribute( "device" ) = "meter-001";
    yy::XmlNode net = root.append_child( "network" );
    net.append_child( "port" ).append_child( pugi::node_pcdata ).set_value(
        "8080" );

    std::string err;
    std::string out = yy::xmlDump( doc, false, &err );
    CHECK( err.empty() );
    CHECK( out.find( R"(device="meter-001")" ) != std::string::npos );
    CHECK( out.find( "<port>8080</port>" ) != std::string::npos );

    // 建树 -> 解析往返
    yy::XmlDocument doc2;
    CHECK( yy::xmlParse( out, doc2, &err ) );
    std::string value;
    CHECK( yy::xmlGetStr( doc2, "network.port", value ) );
    CHECK( value == "8080" );

    // 自定义声明头：带双引号 encoding 的声明（pugixml 自补的声明是单引号）
    yy::XmlDocument doc3;
    doc3.append_child( "root" );
    yy::xmlMakeDeclaration( doc3 );
    std::string with_decl = yy::xmlDump( doc3 );
    CHECK( with_decl.find( "<?xml version=\"1.0\" encoding=\"utf-8\"?>" ) !=
           std::string::npos );
}
