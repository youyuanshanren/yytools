/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: jsonParse - 解析一段设备配置 JSON
 * @file    demo_json.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>

#include "yy/YJson.h"
#include "yy/YLibraryGuard.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Json Utilities Demo ===\n" << std::endl;

    // 测试1: jsonParse - 解析一段设备配置 JSON
    std::cout << "[Test 1] jsonParse: device config" << std::endl;
    const std::string configText = R"({
        "device": {
            "name": "meter-001",
            "baudrate": 9600,
            "sensors": [
                {"id": 1, "type": "temperature", "unit": "C"},
                {"id": 2, "type": "pressure", "unit": "kPa"}
            ]
        },
        "enable_log": true
    })";
    yy::json config;
    std::string err;
    bool ok = yy::jsonParse( configText, config, &err );
    std::cout << "  parse ok: " << ok << std::endl;
    if ( !ok )
    {
        std::cout << "  err: " << err << std::endl;
    }
    std::cout << std::endl;

    // 测试2: jsonValue / jsonGet - 点路径取值，带默认值与类型容错
    std::cout << "[Test 2] dot-path get with default" << std::endl;
    std::string name =
        yy::jsonValue( config, "device.name", std::string( "unknown" ) );
    int baudrate   = yy::jsonValue( config, "device.baudrate", 115200 );
    bool enableLog = yy::jsonValue( config, "enable_log", false );
    double gain =
        yy::jsonValue( config, "device.gain", 0.5 );  // 路径不存在 -> 默认值
    int nameAsInt =
        yy::jsonValue( config, "device.name", 0 );  // 类型不符 -> 默认值
    std::cout << "  device.name: " << name << std::endl;
    std::cout << "  device.baudrate: " << baudrate << std::endl;
    std::cout << "  enable_log: " << enableLog << std::endl;
    std::cout << "  device.gain (missing -> default): " << gain << std::endl;
    std::cout << "  device.name as int (type mismatch -> default): "
              << nameAsInt << std::endl;
    std::cout << std::endl;

    // 测试3: 修改后 pretty dump
    std::cout << "[Test 3] modify & pretty dump" << std::endl;
    config[ "device" ][ "baudrate" ]            = 115200;
    config[ "device" ][ "extra" ][ "firmware" ] = "v2.3.1";
    std::string pretty = yy::jsonDump( config, true, &err );
    if ( pretty.empty() )
    {
        std::cout << "  dump failed: " << err << std::endl;
    }
    else
    {
        std::cout << pretty << std::endl;
    }
    std::cout << std::endl;

    // 测试4: 非法 JSON 的容错路径
    std::cout << "[Test 4] invalid json tolerance" << std::endl;
    yy::json bad;
    std::string badErr;
    bool badOk = yy::jsonParse( "{ \"device\": }", bad, &badErr );
    std::cout << "  parse ok: " << badOk << std::endl;
    std::cout << "  err: " << badErr << std::endl;
    std::cout << "  invalid json rejected: " << std::boolalpha << !badOk
              << std::noboolalpha << std::endl;
    std::cout << std::endl;

    std::cout << "=== Json Utilities demo completed! ===" << std::endl;
    return 0;
}
