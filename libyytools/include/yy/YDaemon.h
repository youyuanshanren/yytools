/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   守护进程模块：daemonize / writePidFile
 * @file    daemon.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - Linux/Android/QNX：double-fork + setsid + chdir + umask + dup2(/dev/null)
 * - Windows：不支持，返回 false，请使用服务控制管理器（SCM）
 ************************************************************************/
#pragma once

#include <cstdint>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   守护进程化选项
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
struct YDaemonOptions
{
    std::string workingDir;    // 工作目录，空 = 不切换
    int umaskValue { 022 };    // umask 值
    std::string pidFile;       // pid 文件路径，空 = 不写
    bool keepStdio { false };  // true = 不重定向 stdio（便于调试）
};

/************************************************************************
 * @brief   守护进程化
 * @param   opts 守护进程选项
 * @return  true 表示已在守护进程中继续执行；false 表示失败
 * **********************************************************************
 * @remarks
 * - 流程：double-fork + setsid（防重新获得控制终端）+ chdir + umask
 *   + stdio 重定向到 /dev/null（keepStdio=true 时跳过）
 * - 父进程会在 fork 后立即 _exit(0)，调用方应在子进程中调用本函数
 * - Windows 不支持：返回 false 并记录错误日志
 ************************************************************************/
class YDaemon
{
public:
    static YY_API bool daemonize(
        const YDaemonOptions& opts = YDaemonOptions {} );

    /************************************************************************
     * @brief   把进程 pid 写入 pid 文件
     * @param   path pid 文件路径
     * @param   pid  要写入的 pid，0 表示当前进程 pid
     * @return  true 表示写入成功；false 表示失败
     * **********************************************************************
     * @remarks
     * @remarks 原子写：先写临时文件再 rename 覆盖目标
     ************************************************************************/
    static YY_API bool writePidFile( const std::string& path, int64_t pid = 0 );
};

}  // namespace yy
