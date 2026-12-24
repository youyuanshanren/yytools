/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack 全族演示：同一结构体用不同宏声明，获得不同能力
 * @file    demo_yypack_all.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * 核心思想：一次定义结构体，对同一类型分别声明各族宏，各族互不干涉。
 *   - JSON 族：紧凑 / pretty 编解码，OE 省略、SL 单行数组、M 必填；
 *   - TEXT 族：可读多行字符串 + 代码声明形态，C 组自定义格式化；
 *   - PRINT 族：std::cout << obj 单行紧凑打印，C 组自定义格式化；
 *   - STRUCT_STR 族：yy::structToStr 可读字符串（类型名 + 变量名）；
 *   - BUFFER 族：指定内存区写入 / 读取往返；
 *   - STREAM 族：流式连续写入多个对象 + saveToFile / loadFromFile。
 * 嵌套结构体 DeviceChannel 同样声明全部六族，递归时各走各的族。
 ************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if !defined( _MSC_VER )
#include <sys/time.h>
#else
struct timeval
{
    long tv_sec;
    long tv_usec;
};
#endif

#include "yy/yypack_buffer.h"
#include "yy/yypack_json.h"
#include "yy/yypack_print.h"
#include "yy/yypack_stream.h"
#include "yy/yypack_struct_str.h"
#include "yy/yypack_text.h"

//=============================================================================
// 辅助函数（须在结构体宏声明之前定义）
//=============================================================================

/************************************************************************
 * @brief   TEXT 族成员自定义格式化：金额（可读形态）
 * @param   value     成员值
 * @param   fieldName 字段名
 * @return  std::string 格式化后的文本
 ************************************************************************/
static std::string formatAmount( const double& value, const char* fieldName )
{
    std::ostringstream os;
    os << std::fixed << std::setprecision( 2 ) << value << " CNY ("
       << ( fieldName != nullptr ? fieldName : "" ) << ")";
    return os.str();
}

/************************************************************************
 * @brief   PRINT 族成员自定义格式化：金额（紧凑形态）
 * @param   value     成员值
 * @param   fieldName 字段名
 * @return  std::string 格式化后的文本
 ************************************************************************/
static std::string formatAmountCompact( const double& value, const char* fieldName )
{
    (void)fieldName;
    std::ostringstream os;
    os << std::fixed << std::setprecision( 2 ) << value << "CNY";
    return os.str();
}

//=============================================================================
// 结构体定义（一次定义，六族共用）
//=============================================================================

// 嵌套结构体：六族各自声明
struct DeviceChannel
{
    int         index;
    std::string name;
    bool        enabled;
};
YY_PACK_JSON( DeviceChannel, O(index), O(name), O(enabled) );
YY_PACK_TEXT( DeviceChannel, index, name, enabled );
YY_PACK_PRINT( DeviceChannel, index, name, enabled );
YY_PACK_STRUCT_STR( DeviceChannel, index, name, enabled );
YY_PACK_BUFFER( DeviceChannel, index, name, enabled );
YY_PACK_STREAM( DeviceChannel, index, name, enabled );

// 主结构体：六族各自声明
struct DeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    double           price;
    std::vector<int> channels;
    DeviceChannel    primary;
};

// JSON 族：OE 省略空 name、SL 单行数组、M 必填 serial
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),
              M(serial),
              O(price),
              X(F(SL), channels),
              O(primary) );

// TEXT 族：C 组自定义 price 格式化
YY_PACK_TEXT_MEMBER( DeviceConfig,
                     O(id),
                     O(name),
                     C( formatAmount, price ),
                     O(serial),
                     O(channels),
                     O(primary) );

// PRINT 族：C 组自定义 price 格式化（紧凑形态）
YY_PACK_PRINT_MEMBER( DeviceConfig,
                      O(id),
                      O(name),
                      C( formatAmountCompact, price ),
                      O(serial),
                      O(channels),
                      O(primary) );

// STRUCT_STR 族：裸成员列表（channels 为 std::vector，STRUCT_STR 不支持，跳过）
YY_PACK_STRUCT_STR( DeviceConfig, id, name, serial, price, primary );

// BUFFER 族
YY_PACK_BUFFER_MEMBER( DeviceConfig,
                      O(id),
                      O(name),
                      O(serial),
                      O(price),
                      O(channels),
                      O(primary) );

// STREAM 族
YY_PACK_STREAM_MEMBER( DeviceConfig,
                       O(id),
                       O(name),
                       O(serial),
                       O(price),
                       O(channels),
                       O(primary) );

// 第三方结构体：只写类外声明，不修改 <sys/time.h>
YY_PACK_JSON( timeval, O(tv_sec, tv_usec) );

//=============================================================================
// 辅助函数
//=============================================================================

static bool check( bool cond, const char* what )
{
    if ( !cond )
    {
        std::cout << "[FAIL] " << what << std::endl;
    }
    return cond;
}

//=============================================================================
// 主函数：六族各演示一段
//=============================================================================

int main()
{
    std::cout << "=== yypack All Families Demo ===" << std::endl;
    bool ok = true;

    DeviceConfig cfg { 7, "cam0", "SN-ABC", 12.5, { 1, 2, 3 },
                       { 0, "ch0", true } };

    // -----------------------------------------------------------------
    // 1. JSON 族：紧凑输出 + 解码
    // -----------------------------------------------------------------
    std::cout << "\n--- JSON ---\n" << std::endl;
    std::string compact = yypack::json_pack::encode( cfg );
    std::cout << "[compact] " << compact << std::endl;

    ok = check( compact.find( "\"id\":7" ) != std::string::npos,
                "JSON: compact contains id" )
         && check( compact.find( "\"name\":\"cam0\"" ) != std::string::npos,
                   "JSON: compact contains name" )
         && check( compact.find( "\"serial\":\"SN-ABC\"" ) != std::string::npos,
                   "JSON: compact contains serial" )
         && check( compact.find( "\"channels\":[1,2,3]" ) != std::string::npos,
                   "JSON: SL flag keeps array single line" )
         && ok;

    DeviceConfig jsonBack {};
    std::string  err;
    bool         jsonOk = yypack::json_pack::decode( compact, jsonBack, &err );
    ok = check( jsonOk && jsonBack.id == 7 && jsonBack.name == "cam0"
                    && jsonBack.serial == "SN-ABC"
                    && jsonBack.channels.size() == 3,
                "JSON: decode roundtrip" )
         && ok;

    // pretty 输出
    std::string pretty = yypack::json_pack::encode( cfg, 4, ' ' );
    std::cout << "[pretty]\n" << pretty << std::endl;
    ok = check( pretty.find( "\"channels\": [1, 2, 3]" ) != std::string::npos,
                "JSON: pretty with SL" )
         && ok;

    // OE：空 name 省略（顶层 name 字段不出现，嵌套 primary.name 仍在）
    DeviceConfig emptyName { 8, "", "SN-EMPTY", 0.0, {}, { 0, "", false } };
    std::string  noName = yypack::json_pack::encode( emptyName );
    std::cout << "[OE] " << noName << std::endl;
    ok = check( noName.find( "\"id\":8,\"serial" ) != std::string::npos,
                "JSON: OE omits top-level empty name" )
         && ok;

    // 第三方 timeval
    timeval tv { 1700000000, 500 };
    std::string tvJson = yypack::json_pack::encode( tv );
    timeval   tvBack {};
    bool      tvOk = yypack::json_pack::decode( tvJson, tvBack, &err );
    ok = check( tvOk && tvBack.tv_sec == tv.tv_sec && tvBack.tv_usec == tv.tv_usec,
                "JSON: third-party timeval roundtrip" )
         && ok;

    // -----------------------------------------------------------------
    // 2. TEXT 族：可读多行字符串 + 代码声明
    // -----------------------------------------------------------------
    std::cout << "\n--- TEXT ---\n" << std::endl;
    std::string readable = yy::text::toString( cfg, "cfg" );
    std::cout << "[toString]\n" << readable << std::endl;
    ok = check( readable.find( "DeviceConfig cfg = {" ) != std::string::npos,
                "TEXT: toString contains type and variable name" )
         && check( readable.find( ".price = 12.50 CNY (price)," ) != std::string::npos,
                   "TEXT: custom format for price" )
         && check( readable.find( ".primary = {" ) != std::string::npos,
                   "TEXT: nested struct rendered" )
         && ok;

    std::string decl = yy::text::toDeclaration( cfg, "cfg" );
    std::cout << "[toDeclaration]\n" << decl << std::endl;
    ok = check( decl.find( "DeviceConfig cfg" ) != std::string::npos
                    && decl.find( "id = 7;" ) != std::string::npos,
                "TEXT: toDeclaration contains type and field assignment" )
         && ok;

    // -----------------------------------------------------------------
    // 3. PRINT 族：std::cout << obj 单行紧凑
    // -----------------------------------------------------------------
    std::cout << "\n--- PRINT ---\n" << std::endl;
    std::ostringstream printed;
    printed << cfg;
    std::cout << "[print] " << printed.str() << std::endl;
    ok = check( printed.str().find( "DeviceConfig{" ) == 0,
                "PRINT: output starts with type name" )
         && check( printed.str().find( "price=12.50CNY" ) != std::string::npos,
                   "PRINT: compact custom format for price" )
         && check( printed.str().find( "primary={index=0,name=\"ch0\",enabled=1}" )
                       != std::string::npos,
                   "PRINT: nested struct compactly" )
         && ok;

    // -----------------------------------------------------------------
    // 4. STRUCT_STR 族：yy::structToStr 可读字符串
    // -----------------------------------------------------------------
    std::cout << "\n--- STRUCT_STR ---\n" << std::endl;
    std::string strTxt = yy::structToStr( cfg, "cfg" );
    std::cout << "[structToStr]\n" << strTxt << std::endl;
    ok = check( strTxt.find( "DeviceConfig cfg = {" ) != std::string::npos,
                "STRUCT_STR: contains type and variable name" )
         && check( strTxt.find( ".price = 12.5000," ) != std::string::npos,
                   "STRUCT_STR: float uses 4 decimals" )
         && check( strTxt.find( ".primary = {" ) != std::string::npos,
                   "STRUCT_STR: nested struct rendered" )
         && ok;

    // -----------------------------------------------------------------
    // 5. BUFFER 族：指定内存区写入 / 读取往返
    // -----------------------------------------------------------------
    std::cout << "\n--- BUFFER ---\n" << std::endl;
    uint8_t mem[ 128 ];
    size_t  used = 0;
    bool    writeOk = yy::buffer::write( cfg, mem, sizeof( mem ), &used );
    std::cout << "[buffer write] ok=" << writeOk << " used=" << used << std::endl;

    DeviceConfig bufBack {};
    size_t       consumed = 0;
    bool readOk = yy::buffer::read( bufBack, mem, used, &consumed );
    std::cout << "[buffer read] ok=" << readOk << " consumed=" << consumed
              << " id=" << bufBack.id << " name=" << bufBack.name << std::endl;
    ok = check( writeOk && readOk && bufBack.id == cfg.id
                    && bufBack.name == cfg.name
                    && bufBack.serial == cfg.serial
                    && bufBack.channels == cfg.channels,
                "BUFFER: roundtrip values match" )
         && check( consumed == used, "BUFFER: consumed == written" )
         && ok;

    // -----------------------------------------------------------------
    // 6. STREAM 族：流式连续写入 + 落盘 / 载入
    // -----------------------------------------------------------------
    std::cout << "\n--- STREAM ---\n" << std::endl;
    const char* kTmpFile = "demo_yypack_all_tmp.bin";

    DeviceConfig cfg2 { 8, "cam1", "SN-DEF", 99.9, { 4, 5, 6 },
                        { 1, "ch1", false } };

    yy::DataStream ds;
    ds.setByteOrder( yy::ByteOrder::BigEndian );
    ds.setVersion( 1 );
    bool headerOk = ds.writeHeader();
    ds << cfg << cfg2;
    bool saved = ds.saveToFile( kTmpFile );
    std::cout << "[stream write] header=" << headerOk << " saved=" << saved
              << " size=" << ds.size() << std::endl;

    yy::DataStream in;
    bool          loaded = in.loadFromFile( kTmpFile );
    bool          readHeaderOk = loaded ? in.readHeader() : false;
    DeviceConfig  s1 {};
    DeviceConfig  s2 {};
    in >> s1 >> s2;
    std::cout << "[stream read] loaded=" << loaded << " header=" << readHeaderOk
              << " s1=" << s1.name << "/" << s1.id
              << " s2=" << s2.name << "/" << s2.id << std::endl;

    ok = check( headerOk && saved && loaded && readHeaderOk,
                "STREAM: write / save / load succeeded" )
         && check( s1.id == cfg.id && s1.name == cfg.name
                      && s2.id == cfg2.id && s2.name == cfg2.name,
                   "STREAM: roundtrip values match" )
         && ok;

    std::remove( kTmpFile );

    // -----------------------------------------------------------------
    // 总结：同一结构体，六族宏各自独立声明，全部正常工作
    // -----------------------------------------------------------------
    std::cout << "\n=== yypack All Families Demo "
              << ( ok ? "PASS" : "FAIL" ) << " ===" << std::endl;
    return ok ? 0 : 1;
}
