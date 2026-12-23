/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   系统信息模块：内存信息、磁盘剩余空间、标准路径定位
 *          （与既有 os.h 同域，跨平台 Windows/Linux/Android/QNX）
 * @file    sys_info.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 不使用 std::filesystem，一切基于 POSIX/WinAPI 原生实现。
 * - Linux/Android 内存信息来自 sysinfo()，RSS 读 /proc/self/statm；
 *   Windows 来自 GlobalMemoryStatusEx；QNX 不保证 sysinfo 字段可用，
 *   仅尝试解析 /proc/meminfo，失败时相应字段保持 0。
 * - 磁盘信息：POSIX 用 statvfs（区分 f_bfree 与 f_bavail），
 *   Windows 用 GetDiskFreeSpaceExW。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   内存信息
 * @date    2026-12-09
 * **********************************************************************
 * @remarks 获取失败时对应字段保持 0（不抛异常、不返回错误码）
 ************************************************************************/

/************************************************************************
 * @brief   平台标识信息（全静态接口）
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 与既有模块的分工：
 * - yy::os（os.h）：进程与环境的**动态**信息（pid、cwd、env、exe 路径）；
 * - yy::os::memInfo / diskFree / stdPath（sys_info.h 本文件前半部分）：
 *   **资源数值**信息；
 * - yy::YSysInfo（本类）：**平台身份**信息 —— 「我现在跑在什么系统上、
 *   什么版本、什么架构、这台机器是谁」。
 *
 * 这三类信息之前是空白的：库内没有任何接口能回答「当前是 QNX 还是
 * Android」「内核版本号」「CPU 架构」「机器唯一标识」这类问题，
 * 而这些恰恰是跨平台工程（车载 / 工控 / Android 设备）日志与上报的
 * 必备字段。
 *
 * 全部为静态成员函数，不持有状态、线程安全；调用形态为
 * 「YSysInfo::kernelType()」。
 ************************************************************************/
class YY_API YSysInfo
{
public:
    struct MemInfo
    {
        uint64_t totalBytes { 0 };      // 物理内存总量
        uint64_t availableBytes { 0 };  // 可用内存
        uint64_t freeBytes { 0 };       // 空闲内存
        uint64_t rssBytes { 0 };        // 当前进程常驻集大小
        uint64_t swapTotalBytes { 0 };  // 交换区总量（无则 0）
        uint64_t swapFreeBytes { 0 };   // 交换区可用
    };

    /************************************************************************
     * @brief   获取当前系统内存信息
     * @return  MemInfo 内存信息
     * **********************************************************************
     * @remarks
     * - Windows: GlobalMemoryStatusEx，rss 取进程 WorkingSetSize
     * - Linux/Android: sysinfo()，rss 取 /proc/self/statm 第二字段 × 页大小
     * - QNX: 尝试解析 /proc/meminfo，不可用时返回全 0
     ************************************************************************/
    static YY_API MemInfo memInfo();

    /************************************************************************
     * @brief   磁盘剩余空间（指定路径所在卷）
     * @param   path 任意路径（文件或目录均可），空串表示当前工作目录
     * @return  DiskSpace 磁盘空间信息
     * **********************************************************************
     * @remarks
     * - freeBytes 为含 root 保留块的空闲空间；availableBytes 为非特权用户可用
     * - 获取失败时返回全 0
     ************************************************************************/
    struct DiskSpace
    {
        uint64_t totalBytes { 0 };
        uint64_t freeBytes { 0 };       // 空闲（含 root 保留块）
        uint64_t availableBytes { 0 };  // 非特权用户可用
    };

    /************************************************************************
     * @brief   获取指定路径所在卷的剩余空间
     * @param   path 任意路径（文件或目录均可），空串表示当前工作目录
     * @return  DiskSpace 磁盘空间信息
     * **********************************************************************
     * @remarks
     * - POSIX: statvfs（f_bavail 为非特权可用，f_bfree 含保留块）
     * - Windows: GetDiskFreeSpaceExW
     ************************************************************************/
    static YY_API DiskSpace diskFree( const std::string& path );

    /************************************************************************
     * @brief   标准路径定位（QStandardPaths 风格）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * - Linux/QNX: XDG_CONFIG_HOME / XDG_DATA_HOME / XDG_CACHE_HOME /
     *   XDG_RUNTIME_DIR，未设置时回退 ~/.config、~/.local/share、~/.cache、/tmp
     * - Windows:
     * %APPDATA%（Config/Data）、%LOCALAPPDATA%（Cache）、%TEMP%（Runtime）
     * - Android: 环境变量 YY_ANDROID_APP_HOME 指向的应用私有目录（其下再分
     *   config/data/cache/run 子目录）；未设置时回退
     * /data/local/tmp/yytools_<exeName>
     ************************************************************************/
    enum class YStdPath
    {
        ConfigDir,   // 配置目录
        DataDir,     // 数据目录
        CacheDir,    // 缓存目录
        RuntimeDir,  // 运行时目录（socket/pid 等）
        HomeDir      // 用户主目录
    };

    /************************************************************************
     * @brief   获取标准路径
     * @param   type 路径类型
     * @return  std::string 目录路径（末尾不带分隔符），获取失败返回空串
     * **********************************************************************
     * @remarks 目录不会被自动创建，仅做路径推导
     ************************************************************************/
    static YY_API std::string stdPath( YStdPath type );
    /************************************************************************
     * @brief   内核类型
     * @return  std::string 内核名："linux" / "windows" / "macos" / "qnx" /
     *          "android" / "unknown"
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * - Android 归入 "android"（其内核是 Linux，但产品身份不同，
     *   与 Qt 把 productType 区分开的做法一致）。
     ************************************************************************/
    static std::string kernelType();

    /************************************************************************
     * @brief   内核版本
     * @return  std::string 版本串，如 "5.15.0-91-generic" / "10.0.19045"；
     *          获取失败返回空串
     **********************************************************************/
    static std::string kernelVersion();

    /************************************************************************
     * @brief   产品类型
     * @return  std::string 产品名："windows" / "linux" / "android" /
     *          "macos" / "qnx" / "unknown"
     **********************************************************************/
    static std::string productType();

    /************************************************************************
     * @brief   产品版本
     * @return  std::string 版本串
     * @remarks
     * - Linux/Android：优先解析 /etc/os-release 的 VERSION_ID
     *   （如 "22.04"）；读不到时 Android 回退为编译期 API 级别字符串。
     * - Windows：GetVersionEx 的 major.minor.build。
     ************************************************************************/
    static std::string productVersion();

    /************************************************************************
     * @brief   人类可读的产品名
     * @return  std::string 如 "Ubuntu 22.04.3 LTS" / "Windows 10"
     *          获取失败返回空串
     **********************************************************************/
    static std::string prettyProductName();

    /************************************************************************
     * @brief   机器唯一标识
     * @return  std::string 唯一标识；获取失败返回空串
     * @remarks
     * - Linux：/etc/machine-id，回退 /var/lib/dbus/machine-id；
     * - Android：/sys/class/dmi/id/product_uuid 或
     * /proc/sys/kernel/random/boot_id；
     * - Windows：注册表 HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid；
     * - QNX：主机名 + 启动时间组合的稳定串。
     ************************************************************************/
    static std::string machineUniqueId();

    /************************************************************************
     * @brief   主机名
     * @return  std::string 主机名；获取失败返回空串
     ************************************************************************/
    static std::string hostName();

    /************************************************************************
     * @brief   当前 CPU 架构
     * @return  std::string 架构名："x86_64" / "arm64" / "x86" / "arm" /
     *          "riscv64" / "unknown"
     ************************************************************************/
    static std::string currentCpuArchitecture();

    /************************************************************************
     * @brief   运行时 ABI 标识
     * @return  std::string 如 "linux-gnu" / "linux-android" /
     *          "windows-msvc" / "qnx-nto"
     * @remarks 用于区分同一 OS 下的不同 C 运行时，跨平台协议里需要
     ************************************************************************/
    static std::string buildAbi();
};

}  // namespace yy
