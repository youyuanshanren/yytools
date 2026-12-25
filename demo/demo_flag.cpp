/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   flag 宏示例：声明处给默认值，main 里解析后直接读 FLG_xxx
 * @file    demo_flag.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 运行示例：
 *   ./demo_flag --port 9000 -verbose --cfg=a=b -- -x y
 *   APP_PORT=9100 APP_VERBOSE=1 ./demo_flag          # 环境变量生效
 *   APP_PORT=9100 ./demo_flag --port 9200            # 命令行覆盖环境变量
 ************************************************************************/

#include <iostream>
#include <string>

#include "yy/YFlag.h"
#include "yy/YLibraryGuard.h"

DEF_bool( verbose, false, "输出调试日志" );
DEF_int32( port, 8080, "监听端口" );
DEF_int64( maxBytes, 1048576, "最大字节数" );
DEF_uint32( workers, 4, "工作线程数" );
DEF_uint64( seed, 0, "随机种子" );
DEF_double( timeout, 1.5, "超时（秒）" );
DEF_string( cfg, "app.conf", "配置文件路径" );
DEF_bool( help, false, "打印帮助" );

// 给已有参数绑定环境变量名（与 --port / --verbose 写同一个变量）
BIND_ENV( FLG_port, "APP_PORT" );
BIND_ENV( FLG_verbose, "APP_VERBOSE" );

int main( int argc, const char** argv )
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放

    std::string err;
    // 先读环境变量再解析命令行：命令行覆盖环境变量；
    // 若希望环境变量覆盖命令行，交换这两个调用的顺序即可
    if ( !yy::flag::parseEnv( &err ) )
    {
        std::cerr << "env error: " << err << std::endl;
        return 1;
    }
    if ( !yy::flag::parse( argc, argv, &err ) )
    {
        std::cerr << "error: " << err << "\n\n" << yy::flag::helpText();
        return 1;
    }

    if ( FLG_help )
    {
        std::cout << yy::flag::helpText();
        return 0;
    }

    std::cout << "=== flag demo ===\n"
              << "  verbose  : " << std::boolalpha << FLG_verbose << "\n"
              << "  port     : " << FLG_port << "\n"
              << "  maxBytes : " << FLG_maxBytes << "\n"
              << "  workers  : " << FLG_workers << "\n"
              << "  seed     : " << FLG_seed << "\n"
              << "  timeout  : " << FLG_timeout << "\n"
              << "  cfg      : " << FLG_cfg << "\n";

    const auto& rest = yy::flag::args();
    std::cout << "  args(" << rest.size() << "):";
    for ( const auto& arg : rest )
    {
        std::cout << ' ' << arg;
    }
    std::cout << std::endl;
    return 0;
}
