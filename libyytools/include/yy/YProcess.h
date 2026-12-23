/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   子进程启动与输出捕获
 *          跨平台：POSIX（Linux/Android/QNX）基于 fork/execvp + pipe；
 *          Windows 基于 CreateProcess + 匿名管道。
 *          支持指定工作目录、合并 stderr、超时等待、优雅/强制终止、
 *          捕获 stdout/stderr，以及一次性同步运行的静态便捷方法。
 * @file    process.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - POSIX 使用 execvp（按 PATH 搜索程序），不会经过 shell，无注入风险；
 *   程序不存在或执行失败时 start() 返回 false（通过 fail-pipe 探测）。
 * - 析构时若子进程仍在运行会被 kill 并回收，避免僵尸进程。
 * - stdout/stderr 在内部线程中读取直至 EOF，避免管道缓冲区满导致子进程阻塞。
 *   调用 waitForFinished() 返回后 readAllStdout()/readAllStderr() 即完整。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   子进程启动选项
 * @date    2026-12-09
 ************************************************************************/
struct ProcessOptions
{
    std::string workingDir;      ///< 工作目录，空 = 继承当前进程
    bool mergeStderr { false };  ///< true 时 stderr 合并到 stdout
    /// 追加 / 覆盖的环境变量（未列出的仍继承父进程）
    std::map<std::string, std::string> environment;
    /// true 时先清空环境再套用 environment（等价 env -i）
    bool clearEnvironment { false };
};

/************************************************************************
 * @brief   子进程控制器
 * @date    2026-12-09
 ************************************************************************/
class YY_API YProcess
{
public:
    YProcess();
    ~YProcess();

    DELETE_COPY( YProcess )
    DELETE_MOVE( YProcess )

    /************************************************************************
     * @brief   启动子进程
     * @param   program 可执行程序名或路径（POSIX 按 PATH 搜索）
     * @param   args 参数列表（不含程序名本身）
     * @param   opts 启动选项
     * @return  true 启动成功；false 表示 fork/CreateProcess 失败或程序执行失败
     **********************************************************************/
    bool start( const std::string& program,
                const std::vector<std::string>& args = {},
                const ProcessOptions& opts           = {} );

    /************************************************************************
     * @brief   设置后续 start() 的子进程环境变量（覆盖式）
     * @param   env 变量表；调用后后续 start() 只使用这张表 + 继承项
     * **********************************************************************
     * @remarks
     * 只影响子进程，不修改当前进程环境；与 clearEnvironment() 配合可
     * 构造完全隔离的环境。start() 的 ProcessOptions::environment 会再叠加。
     ************************************************************************/
    void setEnvironment( const std::map<std::string, std::string>& env );

    /************************************************************************
     * @brief   清空后续 start() 的子进程环境（仅保留 setEnvironment 设置项）
     ************************************************************************/
    void clearEnvironment();

    /************************************************************************
     * @brief   设置后续 start() 的子进程工作目录
     * @param   dir 目标目录，空串表示继承当前进程
     ************************************************************************/
    void setWorkingDir( const std::string& dir );

    /************************************************************************
     * @brief   启动脱离当前会话的子进程（不捕获输出、不等待）
     * @param   program 可执行程序名或路径
     * @param   args 参数列表（不含程序名本身）
     * @return  true 已成功派生出子进程；false 表示 fork/CreateProcess 失败
     * **********************************************************************
     * @remarks
     * - POSIX：double-fork + setsid，stdin/stdout/stderr 重定向到
     *   /dev/null，祖父进程不等待，孙进程由 init 收养，不产生僵尸；
     * - Windows：CreateProcess + DETACHED_PROCESS，不创建管道；
     * - 因不等待，exec 失败无法回报，返回 true 只代表派生成功；
     * - 沿用 setEnvironment()/clearEnvironment()/setWorkingDir() 的设置。
     ************************************************************************/
    bool startDetached( const std::string& program,
                        const std::vector<std::string>& args = {} );

    /************************************************************************
     * @brief   等待子进程结束
     * @param   timeoutMs 超时毫秒；<0 无限等待
     * @return  true 子进程已结束；false 超时（子进程仍在运行）
     **********************************************************************/
    bool waitForFinished( int timeoutMs = -1 );

    /// 子进程是否仍在运行
    bool isRunning() const;

    /// 退出码（仅 waitForFinished 返回 true 后有效）
    int exitCode() const;

    /************************************************************************
     * @brief   请求终止子进程（POSIX 发 SIGTERM；Windows 等价 kill）
     * @return  true 信号发送成功
     **********************************************************************/
    bool terminate();

    /************************************************************************
     * @brief   强制杀死子进程（POSIX 发 SIGKILL；Windows TerminateProcess）
     * @return  true 操作成功
     **********************************************************************/
    bool kill();

    /// 读取已捕获的全部 stdout（waitForFinished 后为完整内容）
    std::string readAllStdout() const;

    /// 读取已捕获的全部 stderr（mergeStderr 时为空）
    std::string readAllStderr() const;

    /************************************************************************
     * @brief   同步便捷方法：启动 → 等待 → 捕获输出 → 退出码，一步到位
     * @param   program 可执行程序
     * @param   args 参数
     * @param   out 输出：stdout（可为 nullptr 不接收）
     * @param   err 输出：stderr（可为 nullptr 不接收）
     * @param   exitCode 输出：退出码；超时时置 -1（可为 nullptr）
     * @param   timeoutMs 超时毫秒；<0 无限
     * @param   workingDir 工作目录，空 = 继承
     * @return  true 正常结束；false 启动失败或超时
     **********************************************************************
     * @remarks
     * 超时返回 false 时，子进程已被 kill，out/err 中为超时前已捕获的部分输出
     ************************************************************************/
    static bool run( const std::string& program,
                     const std::vector<std::string>& args,
                     std::string* out,
                     std::string* err,
                     int* exitCode,
                     int timeoutMs                 = -1,
                     const std::string& workingDir = "" );

private:
    struct Impl;
    std::unique_ptr<Impl> _p;
    // setEnvironment/clearEnvironment/setWorkingDir 累积的启动选项
    // _pending 下沉到 Impl（YProcess.cpp），头文件只见 unique_ptr<_p>。
};

}  // namespace yy
