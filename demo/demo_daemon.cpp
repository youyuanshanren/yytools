/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   守护进程演示：daemonize + writePidFile
 * @file    demo_daemon.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - POSIX only (Linux/Android/QNX)；Windows 不支持
 ************************************************************************/
#include <cstdint>
#include <iostream>
#include <string>

#include "yy/YDaemon.h"

using namespace yy;

int main()
{
    std::cout << "=== YDaemon demo ===" << std::endl;

#ifndef _WIN32

    // writePidFile
    std::string pidPath = "/tmp/demo_daemon.pid";
    bool ok = YDaemon::writePidFile( pidPath );
    std::cout << "  writePidFile(" << pidPath << "): "
              << ( ok ? "ok" : "failed" ) << std::endl;

    // 读取 pid 文件内容验证
    FILE* f = std::fopen( pidPath.c_str(), "r" );
    if ( f )
    {
        int64_t pid = 0;
        int n = std::fscanf( f, "%lld", &pid );
        std::fclose( f );
        std::cout << "  pid file content: " << ( n == 1 ? std::to_string( pid ) : "parse error" )
                  << std::endl;
    }

    // daemonize（不实际 fork，仅演示调用）
    // 实际使用应在 fork 后的子进程中调用
    YDaemonOptions opts;
    opts.workingDir = "/tmp";
    opts.pidFile = "/tmp/demo_daemon.pid";
    std::cout << "  daemonize: would fork to background (not called in demo)" << std::endl;

#else
    std::cout << "  daemonize: not supported on Windows" << std::endl;
#endif

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
