/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   操作系统模块：环境变量、用户目录、进程信息、CPU/内存页等
 *          （参考 co/os.h 风格，跨平台 Windows/Linux/Android/QNX）
 * @file    os.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * - 字符串均使用 ANSI 编码接口（getenv/SetEnvironmentVariableA 等）。
 * - exename 复用 YString::getSelfProcessName，避免重复实现。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   进程表中的一项
 * @date    2026-12-09
 ************************************************************************/
struct YProcEntry
{
    int64_t pid { 0 };    ///< 进程 ID
    int64_t ppid { 0 };   ///< 父进程 ID（取不到为 0）
    std::string name;     ///< 进程名 / 可执行文件名
    std::string cmdline;  ///< 完整命令行（取不到时为 "[name]"）
};

/************************************************************************
 * @class   YOs
 * @brief   操作系统工具集（静态方法）：环境变量、目录、进程信息
 * @date    2026-11-26
 * **********************************************************************
 * @remarks 自由函数收拢为 YOs 静态方法，消除 yy::os:: 二级命名空间
 ************************************************************************/
class YY_API YOs
{
public:
    /************************************************************************
     * @brief   读取环境变量
     * @param   name 环境变量名
     * @return  std::string 变量值，不存在返回空串
     * @remarks 空串无法区分"不存在"与"值为空"，需要区分时请用 envFind
     ************************************************************************/
    static YY_API std::string envGet( const std::string& name );

    /************************************************************************
     * @brief   查找环境变量（区分"不存在"与"值为空串"）
     * @param   name 环境变量名
     * @param   value 变量值输出（可为 nullptr，仅探测是否存在）
     * @return  true 变量存在（值可为空串，已写入 value）；false
     * 不存在或参数非法
     ************************************************************************/
    static YY_API bool envFind( const std::string& name, std::string* value );

    /************************************************************************
     * @brief   设置环境变量
     * @param   name 环境变量名
     * @param   value 变量值
     * @return  true 表示设置成功；false 表示设置失败
     * @remarks 仅影响当前进程及其子进程
     ************************************************************************/
    static YY_API bool envSet( const std::string& name,
                               const std::string& value );

    /************************************************************************
     * @brief   删除环境变量
     * @param   name 环境变量名
     * @return  true 表示删除成功（或原本就不存在）；false 表示删除失败
     ************************************************************************/
    static YY_API bool envDel( const std::string& name );

    /************************************************************************
     * @brief   获取当前用户主目录
     * @return  std::string 主目录路径，获取失败返回空串
     * @remarks POSIX 取 $HOME（回退 getpwuid），Windows 取 %USERPROFILE%
     ************************************************************************/
    static YY_API std::string homedir();

    /************************************************************************
     * @brief   获取当前工作目录
     * @return  std::string 工作目录路径，获取失败返回空串
     ************************************************************************/
    static YY_API std::string cwd();

    /************************************************************************
     * @brief   获取当前进程可执行文件完整路径
     * @return  std::string 可执行文件路径，获取失败返回空串
     * @remarks Windows: GetModuleFileNameA；Linux/Android: /proc/self/exe；
     * QNX: /proc/self/exefile
     ************************************************************************/
    static YY_API std::string exepath();

    /************************************************************************
     * @brief   获取当前进程可执行文件所在目录
     * @return  std::string 目录路径，获取失败返回空串
     * @remarks 由 exepath 经 yy::dirname 计算
     ************************************************************************/
    static YY_API std::string exedir();

    /************************************************************************
     * @brief   获取当前进程可执行文件名（不含路径）
     * @return  std::string 可执行文件名
     * @remarks 复用 YString::getSelfProcessName
     ************************************************************************/
    static YY_API std::string exename();

    /************************************************************************
     * @brief   获取当前进程 ID
     * @return  int64_t 进程 ID
     ************************************************************************/
    static YY_API int64_t pid();

    /************************************************************************
     * @brief   获取 CPU 逻辑核数
     * @return  int 在线 CPU 数，获取失败返回 -1
     * @remarks POSIX: sysconf(_SC_NPROCESSORS_ONLN)；
     * Windows: GetNativeSystemInfo().dwNumberOfProcessors
     ************************************************************************/
    static YY_API int cpunum();

    /************************************************************************
     * @brief   获取内存页大小
     * @return  int64_t 页大小（字节），获取失败返回 -1
     * @remarks POSIX: sysconf(_SC_PAGESIZE)；Windows: dwPageSize
     ************************************************************************/
    static YY_API int64_t pagesize();

    /************************************************************************
     * @brief   毫秒级休眠
     * @param   ms 休眠时长（毫秒），<=0 直接返回
     * @remarks POSIX 使用 nanosleep，被信号打断时自动继续休眠剩余时间
     ************************************************************************/
    static YY_API void sleepMs( int64_t ms );

    /************************************************************************
     * @brief   判断进程是否存活
     * @param   pid 进程 ID
     * @return  true 存活；false 已退出 / 不存在 / pid 非法
     * @remarks
     * - POSIX：kill(pid, 0)；EPERM 视为存活。Linux/Android 额外读取
     *   /proc/<pid>/stat 状态位，僵尸进程（Z/X）返回 false；
     * - Windows：OpenProcess + GetExitCodeProcess == STILL_ACTIVE；
     * - pid <= 0 一律返回 false（不做进程组 / 广播语义）。
     * - 与 YLockFile 一致：pid 复用无法区分，调用方需结合启动时间等判据。
     ************************************************************************/
    static YY_API bool isProcessAlive( int64_t pid );

    /************************************************************************
     * @brief   枚举当前系统的进程列表
     * @return  std::vector<YProcEntry> 进程表快照，失败返回空
     * @remarks
     * - Linux/Android/QNX：遍历 /proc/<pid>，名字取自 stat 的 comm 字段，
     *   命令行取自 cmdline（NUL 分隔，转为空格）；
     * - Windows：CreateToolhelp32Snapshot 取 pid/ppid/映像名，
     *   QueryFullProcessImageNameA 取完整路径作为 cmdline；
     * - 无权限读取的进程条目仍会返回，只缺 cmdline；不保证顺序。
     ************************************************************************/
    static YY_API std::vector<YProcEntry> listProcesses();
};

}  // namespace yy

// Backward compatibility: yy::os aliases
namespace yy {
namespace os {
using ::yy::YOs;
using ::yy::YProcEntry;
}  // namespace os
}  // namespace yy
