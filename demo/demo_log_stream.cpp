/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   新版日志流式打印与 yypack 结构体反射打印演示
 * @file    demo_log_stream.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * 演示内容：
 * - 兼容原有 C printf 风格：yyInfo("...", ...)
 * - Qt QDebug 风格流式输出：yyInfo() << "x=" << x << ...
 * - yypack 结构体反射直接输出到 YDebug 流（STRUCT{...}）
 * - 默认格式与 spdlog 风格 pattern 切换、控制台颜色输出
 ************************************************************************/
#define DEFINE_MOD_NAME "demo_log"
#include "yy/YDebugLog.h"
#include "yy/yypack_print.h"

#include <iostream>
#include <string>

struct DemoDeviceConfig
{
    int id { 0 };
    std::string name;
    double threshold { 0.0 };
};
YY_PACK_PRINT( DemoDeviceConfig, id, name, threshold );

int main()
{
    std::cout << "=== demo_log_stream ===" << std::endl;

    yy::YMessageLoggerCtrl::setLevel( yy::Level_All );
    yy::YMessageLoggerCtrl::setOutType( yy::Out_Console );
    yy::YMessageLoggerCtrl::setSyncType();
    yy::YMessageLoggerCtrl::setPattern( "" );

    const DemoDeviceConfig cfg { 7, "cam0", 0.75 };

    // 1) 兼容原有 printf 写法
    yyInfo( "printf  : id=%d name=%s threshold=%.2f",
            cfg.id,
            cfg.name.c_str(),
            cfg.threshold );

    // 2) 新增 << 流式写法（基础类型 / 字符串 / bool / 指针）
    yyInfo() << "stream  : id=" << cfg.id << " name=" << cfg.name
             << " enabled=" << true << " ptr=" << static_cast<const void*>(
                    &cfg );

    // 3) yypack 结构体反射直接打印到 YDebug 流
    yyInfo() << "yypack  : " << cfg;

    // 4) 自定义 pattern + 流式输出（pattern 中的 %v 接收流式消息）
    yy::YMessageLoggerCtrl::setPattern( "%H:%M:%S.%e [%l] %v" );
    yyInfo() << "pattern : " << cfg;
    yy::YMessageLoggerCtrl::setPattern( "" );

    // 5) 级别过滤：Warning 不输出，Error 输出
    yy::YMessageLoggerCtrl::setLevel( yy::Level_Error );
    yyInfo() << "filtered info (should not appear)";
    yyError() << "error   : level filter works";
    yy::YMessageLoggerCtrl::setLevel( yy::Level_All );

    yy::YMessageLoggerCtrl::flush();
    std::cout << "=== demo_log_stream done ===" << std::endl;
    return 0;
}
