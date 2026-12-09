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
namespace os {

/************************************************************************
 * @brief   内存信息
 * @date    2026-12-09
 * **********************************************************************
 * @remarks 获取失败时对应字段保持 0（不抛异常、不返回错误码）
 ************************************************************************/
struct MemInfo
{
    uint64_t totalBytes     { 0 };  // 物理内存总量
    uint64_t availableBytes { 0 };  // 可用内存
    uint64_t freeBytes      { 0 };  // 空闲内存
    uint64_t rssBytes       { 0 };  // 当前进程常驻集大小
    uint64_t swapTotalBytes { 0 };  // 交换区总量（无则 0）
    uint64_t swapFreeBytes  { 0 };  // 交换区可用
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
YY_API MemInfo memInfo();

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
    uint64_t totalBytes     { 0 };
    uint64_t freeBytes      { 0 };  // 空闲（含 root 保留块）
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
YY_API DiskSpace diskFree( const std::string& path );

/************************************************************************
 * @brief   标准路径定位（QStandardPaths 风格）
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - Linux/QNX: XDG_CONFIG_HOME / XDG_DATA_HOME / XDG_CACHE_HOME /
 *   XDG_RUNTIME_DIR，未设置时回退 ~/.config、~/.local/share、~/.cache、/tmp
 * - Windows: %APPDATA%（Config/Data）、%LOCALAPPDATA%（Cache）、%TEMP%（Runtime）
 * - Android: 环境变量 YY_ANDROID_APP_HOME 指向的应用私有目录（其下再分
 *   config/data/cache/run 子目录）；未设置时回退 /data/local/tmp/yytools_<exeName>
 ************************************************************************/
enum class StdPath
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
YY_API std::string stdPath( StdPath type );

}  // namespace os
}  // namespace yy
