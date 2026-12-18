/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack JSON 编解码演示（yypack_json.h）
 * @file    demo_yypack_json.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-18
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 自有结构体同时声明 YY_PACK_REFLECT + YY_PACK_JSON（含 OE/M/SL FLAG，
 *      JSON 自动吸收未显式声明成员）；
 *   2. 紧凑输出与 4 空格 pretty 输出；
 *   3. 第三方结构体 <sys/time.h> timeval 类外声明（不修改系统头文件）；
 *   4. 从文件读取 JSON 并解码。
 ************************************************************************/
#include <cstdio>
#include <fstream>
#include <iostream>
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

#include "yy/yypack_json.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};
YY_PACK_REFLECT( DeviceConfig, id, name, serial, channels );
YY_PACK_JSON( DeviceConfig,
              X(F(OE), name),
              M(serial),
              X(F(SL), channels) );

// 第三方结构体：只写类外声明，不修改 <sys/time.h>
YY_PACK_REFLECT( timeval, tv_sec, tv_usec );
YY_PACK_JSON( timeval, O(tv_sec, tv_usec) );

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
    std::cout << "=== yypack JSON Demo ===" << std::endl;
    bool ok = true;

    // 1. 紧凑输出 + 解码
    DeviceConfig cfg { 7, "cam0", "SN-ABC", { 1, 2, 3 } };
    std::string compact = yypack::json_pack::encode( cfg );
    std::cout << "[compact] " << compact << std::endl;
    ok = check( compact.find( "\"name\":\"cam0\"" ) != std::string::npos,
                "compact output contains name" )
         && check( compact.find( "\"serial\":\"SN-ABC\"" ) != std::string::npos,
                   "compact output contains serial" )
         && check( compact.find( "\"channels\":[1,2,3]" ) != std::string::npos,
                   "compact output contains channels" )
         && check( compact.find( "\"id\":7" ) != std::string::npos,
                   "REFLECT implicit member id absorbed" )
         && ok;

    DeviceConfig decoded {};
    std::string  err;
    bool         decodedOk = yypack::json_pack::decode( compact, decoded, &err );
    std::cout << "[decode] ok=" << decodedOk << " err=" << err << std::endl;
    ok = check( decodedOk, "decode compact json" )
         && check( !err.size(), "decode err empty" )
         && check( decoded.id == 7 && decoded.name == "cam0"
                       && decoded.serial == "SN-ABC"
                       && decoded.channels.size() == 3,
                   "decoded values match" )
         && ok;

    // 2. pretty 输出（4 空格 + SL 单行数组）
    std::string pretty = yypack::json_pack::encode( cfg, 4, ' ' );
    std::cout << "[pretty]\n" << pretty << std::endl;
    ok = check( pretty.find( "\"channels\": [1, 2, 3]" ) != std::string::npos,
                "SL flag keeps array single line in pretty output" )
         && ok;

    // 3. OE：空 name 省略
    DeviceConfig emptyName { 8, "", "SN-EMPTY", {} };
    std::string  noName = yypack::json_pack::encode( emptyName );
    std::cout << "[OE] " << noName << std::endl;
    ok = check( noName.find( "\"name\"" ) == std::string::npos,
                "OE omits empty name" )
         && ok;

    // 4. 第三方 timeval
    timeval tv { 1700000000, 500 };
    std::string tvJson = yypack::json_pack::encode( tv );
    std::cout << "[timeval] " << tvJson << std::endl;
    timeval tvBack {};
    bool    tvOk = yypack::json_pack::decode( tvJson, tvBack, &err );
    ok = check( tvOk && tvBack.tv_sec == tv.tv_sec
                    && tvBack.tv_usec == tv.tv_usec,
                "third-party timeval roundtrip" )
         && ok;

    // 5. 文件读写
    const std::string file = "demo_yypack_json_tmp.json";
    {
        std::ofstream ofs( file.c_str(), std::ios::binary );
        ofs << compact;
    }
    DeviceConfig fileCfg {};
    bool         fileOk = yypack::json_pack::decode_file( file, fileCfg, &err );
    std::remove( file.c_str() );
    ok = check( fileOk && fileCfg.id == 7 && fileCfg.serial == "SN-ABC",
                "decode_file roundtrip" )
         && ok;

    // 6. mandatory 缺失：decode 返回 false 且 err 非空
    DeviceConfig missing {};
    std::string  missingErr;
    bool         missingOk = yypack::json_pack::decode( "{\"id\":9}",
                                                        missing,
                                                        &missingErr );
    std::cout << "[mandatory] ok=" << missingOk << " err=" << missingErr
              << std::endl;
    ok = check( !missingOk && !missingErr.empty(),
                "mandatory missing returns false with error" )
         && ok;

    std::cout << "=== yypack JSON Demo " << ( ok ? "PASS" : "FAIL" ) << " ==="
              << std::endl;
    return ok ? 0 : 1;
}
