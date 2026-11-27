#include <iostream>

#include "yy/json.h"

int main()
{
    std::cout << "=== Json Utilities Demo ===\n" << std::endl;

    // 测试1: json_parse - 解析一段设备配置 JSON
    std::cout << "[Test 1] json_parse: device config" << std::endl;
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
    bool ok = yy::json_parse(configText, config, &err);
    std::cout << "  parse ok: " << ok << std::endl;
    if (!ok) {
        std::cout << "  err: " << err << std::endl;
    }
    std::cout << std::endl;

    // 测试2: json_value / json_get - 点路径取值，带默认值与类型容错
    std::cout << "[Test 2] dot-path get with default" << std::endl;
    std::string name = yy::json_value(config, "device.name", std::string("unknown"));
    int baudrate = yy::json_value(config, "device.baudrate", 115200);
    bool enableLog = yy::json_value(config, "enable_log", false);
    double gain = yy::json_value(config, "device.gain", 0.5);  // 路径不存在 -> 默认值
    int nameAsInt = yy::json_value(config, "device.name", 0);  // 类型不符 -> 默认值
    std::cout << "  device.name: " << name << std::endl;
    std::cout << "  device.baudrate: " << baudrate << std::endl;
    std::cout << "  enable_log: " << enableLog << std::endl;
    std::cout << "  device.gain (missing -> default): " << gain << std::endl;
    std::cout << "  device.name as int (type mismatch -> default): " << nameAsInt << std::endl;
    std::cout << std::endl;

    // 测试3: 修改后 pretty dump
    std::cout << "[Test 3] modify & pretty dump" << std::endl;
    config["device"]["baudrate"] = 115200;
    config["device"]["extra"]["firmware"] = "v2.3.1";
    std::string pretty = yy::json_dump(config, true, &err);
    if (pretty.empty()) {
        std::cout << "  dump failed: " << err << std::endl;
    } else {
        std::cout << pretty << std::endl;
    }
    std::cout << std::endl;

    // 测试4: 非法 JSON 的容错路径
    std::cout << "[Test 4] invalid json tolerance" << std::endl;
    yy::json bad;
    std::string badErr;
    bool badOk = yy::json_parse("{ \"device\": }", bad, &badErr);
    std::cout << "  parse ok: " << badOk << std::endl;
    std::cout << "  err: " << badErr << std::endl;
    std::cout << "  invalid json rejected: " << std::boolalpha << !badOk << std::noboolalpha
              << std::endl;
    std::cout << std::endl;

    std::cout << "=== Json Utilities demo completed! ===" << std::endl;
    return 0;
}
