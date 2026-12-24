/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack 公共成员注册表演示：一次登记，多族派生复用
 * @file    demo_yypack_members.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * YY_PACK_MEMBERS( TYPE, ... ) 登记唯一一份成员列表，各族用 _X 派生宏
 * 声明默认能力，无需重复写成员：
 *   YY_PACK_TEXT_X / YY_PACK_PRINT_X / YY_PACK_JSON_X / YY_PACK_TOML_X /
 *   YY_PACK_STRUCT_STR_X / YY_PACK_BUFFER_X / YY_PACK_STREAM_X
 * 与各族完整宏（YY_PACK_TEXT / YY_PACK_JSON 等）互不冲突，需要成员级
 * 修饰时仍写完整宏。
 ************************************************************************/
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

#include "yy/yypack_buffer.h"
#include "yy/yypack_json.h"
#include "yy/yypack_print.h"
#include "yy/yypack_stream.h"
#include "yy/yypack_struct_str.h"
#include "yy/yypack_text.h"
#include "yy/yypack_toml.h"
#include "yy/yypack_xml.h"

struct SensorSample
{
    int         id;
    std::string name;
    double      value;
};
YY_PACK_MEMBERS( SensorSample, id, name, value );
YY_PACK_TEXT_X( SensorSample );
YY_PACK_PRINT_X( SensorSample );
YY_PACK_JSON_X( SensorSample );
YY_PACK_TOML_X( SensorSample );
YY_PACK_STRUCT_STR_X( SensorSample );
YY_PACK_BUFFER_X( SensorSample );
YY_PACK_STREAM_X( SensorSample );

static bool check( bool cond, const char* what )
{
    if ( !cond )
    {
        std::cout << "[FAIL] " << what << std::endl;
    }
    return cond;
}

int main()
{
    std::cout << "=== yypack Members Demo ===" << std::endl;
    bool ok = true;

    SensorSample cfg { 7, "temp", 12.5 };

    // JSON（同时证明可驱动 XML）
    const std::string json = yypack::json_pack::encode( cfg );
    std::cout << "[json] " << json << std::endl;
    SensorSample jsonBack {};
    std::string  err;
    ok = check( yypack::json_pack::decode( json, jsonBack, &err )
                    && jsonBack.id == 7 && jsonBack.name == "temp",
                "JSON_X roundtrip" )
         && ok;

    const std::string xml = yypack::xml_pack::encode( cfg, "SensorSample" );
    SensorSample      xmlBack {};
    ok = check( yypack::xml_pack::decode( xml, xmlBack, &err )
                    && xmlBack.id == 7 && xmlBack.name == "temp",
                "XML driven by JSON_X" )
         && ok;

    // TOML
    const std::string toml = yypack::toml_pack::encode( cfg );
    SensorSample      tomlBack {};
    ok = check( yypack::toml_pack::decode( toml, tomlBack, &err )
                    && tomlBack.id == 7 && tomlBack.name == "temp",
                "TOML_X roundtrip" )
         && ok;

    // TEXT / PRINT
    const std::string txt = yy::text::toString( cfg, "cfg" );
    std::cout << "[text]\n" << txt << std::endl;
    ok = check( txt.find( "SensorSample cfg = {" ) != std::string::npos,
                "TEXT_X contains type and var name" )
         && ok;

    std::ostringstream os;
    os << cfg;
    std::cout << "[print] " << os.str() << std::endl;
    ok = check( os.str().find( "SensorSample{" ) == 0, "PRINT_X prefix" )
         && ok;

    // STRUCT_STR
    const std::string strTxt = yy::structToStr( cfg, "cfg" );
    ok = check( strTxt.find( "SensorSample cfg = {" ) != std::string::npos,
                "STRUCT_STR_X" )
         && ok;

    // BUFFER
    uint8_t mem[ 128 ];
    size_t  used = 0;
    ok = check( yy::buffer::write( cfg, mem, sizeof( mem ), &used ),
                "BUFFER_X write" )
         && ok;
    SensorSample bufBack {};
    size_t       consumed = 0;
    ok = check( yy::buffer::read( bufBack, mem, used, &consumed )
                    && bufBack.id == 7 && bufBack.name == "temp",
                "BUFFER_X read" )
         && ok;

    // STREAM
    yy::DataStream ds;
    ds << cfg;
    yy::DataStream in( ds.dataPtr(), ds.size() );
    SensorSample   sBack {};
    in >> sBack;
    ok = check( sBack.id == 7 && sBack.name == "temp", "STREAM_X roundtrip" )
         && ok;

    std::cout << "\n=== yypack Members Demo " << ( ok ? "PASS" : "FAIL" )
              << " ===" << std::endl;
    return ok ? 0 : 1;
}
