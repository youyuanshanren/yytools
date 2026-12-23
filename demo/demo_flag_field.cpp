/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   模板版 flag 宏示例：结构体成员绑定 + 类型自动推导 + 别名
 * @file    demo_flag_field.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-16
 * **********************************************************************
 * @remarks
 * 运行示例：
 *   ./demo_flag_field --port 9000 -v --cfg=a=b -- -x y
 *   ./demo_flag_field -p 9000 -c debug.log
 ************************************************************************/

#include <iostream>
#include <string>

#include "yy/YFlag.h"
#include "yy/YLibraryGuard.h"

struct AppConfig
{
    bool verbose     = false;       ///< 输出调试日志
    int port         = 8080;        ///< 监听端口
    int64_t maxBytes = 1048576;     ///< 最大字节数
    double timeout   = 1.5;         ///< 超时（秒）
    std::string cfg  = "app.conf";  ///< 配置文件路径
    char level       = 'i';         ///< 日志级别（字符）
    bool help        = false;       ///< 打印帮助
};

AppConfig g_cfg;

// 类型自动推导，默认值来自结构体声明处；别名可多个
DEF_FIELD( verbose, g_cfg.verbose, "输出调试日志", "v", "debug" );
DEF_FIELD( port, g_cfg.port, "监听端口", "p" );
DEF_FIELD( maxBytes, g_cfg.maxBytes, "最大字节数" );
DEF_FIELD( timeout, g_cfg.timeout, "超时（秒）", "t" );
DEF_FIELD( cfg, g_cfg.cfg, "配置文件路径", "c" );
DEF_FIELD( level, g_cfg.level, "日志级别（字符）" );
DEF_FIELD( help, g_cfg.help, "打印帮助" );

int main( int argc, const char** argv )
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放

    std::string err;
    if ( !yy::flag::parse( argc, argv, &err ) )
    {
        std::cerr << "error: " << err << "\n\n" << yy::flag::helpText();
        return 1;
    }

    if ( g_cfg.help )
    {
        std::cout << yy::flag::helpText();
        return 0;
    }

    std::cout << "=== flag field demo ===\n"
              << "  verbose  : " << std::boolalpha << g_cfg.verbose << "\n"
              << "  port     : " << g_cfg.port << "\n"
              << "  maxBytes : " << g_cfg.maxBytes << "\n"
              << "  timeout  : " << g_cfg.timeout << "\n"
              << "  cfg      : " << g_cfg.cfg << "\n"
              << "  level    : " << g_cfg.level << "\n";

    const auto& rest = yy::flag::args();
    std::cout << "  args(" << rest.size() << "):";
    for ( const auto& arg : rest )
    {
        std::cout << ' ' << arg;
    }
    std::cout << std::endl;
    return 0;
}