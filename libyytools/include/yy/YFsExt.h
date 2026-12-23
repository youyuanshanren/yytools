/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统扩展模块：递归遍历、通配符匹配与查找、目录树复制、
 *          权限设置与访问检测（POSIX/Windows 原生 API，不依赖
 *          std::filesystem，兼容 QNX libc++8）
 * @file    fs_ext.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 与既有 yy/YFs.h 同处 namespace yy::fs，符号互不重名。
 * - 路径分隔符统一使用 '/'；Windows 上 pattern 中的 '\' 会被视作 '/'。
 * - glob 的通配语义：'*' 不跨目录，'**' 跨目录（可跨零层）。
 * - matchPattern 为 fnmatch 风格：'*' 匹配任意长度（含 '/'）、'?' 匹配
 *   单字符、'[...]' 为字符集（支持范围与 '!'/'^' 取反），'\' 为转义符。
 * - 本模块不使用 std::filesystem，全部基于 POSIX/WinAPI 原生实现。
 ************************************************************************/
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "yy/YFs.h"
#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   递归遍历选项
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - includeDirs/includeFiles 只影响是否回调，不影响是否继续下钻。
 * - maxDepth 以"直接子项深度为 0"计：maxDepth=0 只回调 root 的直接子项，
 *   maxDepth=1 额外回调其下一层；maxDepth<0 表示不限深度。
 ************************************************************************/
struct WalkOptions
{
    bool followSymlinks { false };  // 是否跟随符号链接进入子目录
    bool includeDirs { true };      // 结果是否包含目录本身
    bool includeFiles { true };     // 结果是否包含普通文件
    int maxDepth { -1 };            // 最大递归深度，<0 表示不限
    bool skipHidden { false };      // 跳过以 '.' 开头的项
};

/************************************************************************
 * @brief   递归遍历回调
 * @param   path 条目完整路径
 * @param   name 条目名称（不含目录部分）
 * @param   isDir 条目是否为目录
 * @param   depth 条目深度（root 的直接子项为 0）
 * **********************************************************************
 * @remarks
 ************************************************************************/
using WalkFn = std::function<void( const std::string& path,
                                   const std::string& name,
                                   bool isDir,
                                   int depth )>;

/************************************************************************
 * @brief   递归遍历目录：按深度优先顺序回调每个条目
 * @param   root 遍历起始目录
 * @param   fn   条目回调函数
 * @param   opts 遍历选项
 * @return  int 遍历到的条目总数；root 不是目录或回调为空时返回 0
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - root 本身不会被回调；root 的直接子项深度为 0，依次递增。
 * - 返回值 = 遍历过程中访问到的条目数，与 includeDirs/includeFiles 无关
 *   （这两个选项只决定是否回调）；skipHidden 过滤掉的条目不计入。
 * - followSymlinks=false 时符号链接不视为目录，也不会被下钻；
 *   followSymlinks=true 时按链接目标判断是否目录并下钻。
 * - POSIX 下对已访问过的目录（dev+ino）做去重，避免符号链接成环导致死循环。
 ************************************************************************/
YY_API int walkDir( const std::string& root,
                    const WalkFn& fn,
                    const WalkOptions& opts = WalkOptions {} );

/************************************************************************
 * @brief   fnmatch 风格通配符匹配
 * @param   name 待匹配的字符串
 * @param   pattern 通配符模式
 * @return  bool 匹配返回 true；否则返回 false
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - '*' 匹配任意长度字符（含 '/'）；'?' 匹配单个字符；'[abc]'/'[a-z]'/
 *   '[!abc]' 为字符集；'\' 为转义符（转义下一个字符）。
 * - 空模式只匹配空字符串；'*' 单独出现可匹配任意字符串。
 * - 该函数为纯字符串匹配，不区分文件/目录，也不做隐藏文件过滤；
 *   glob 的按目录分段匹配另有实现（'*' 不跨 '/'）。
 ************************************************************************/
YY_API bool matchPattern( const std::string& name, const std::string& pattern );

/************************************************************************
 * @brief   通配符查找
 * @param   pattern 通配符模式，形如 "dir/xxx.txt" 或 "dir/xxx/xxx.cpp"
 *                       （xxx 处为通配符）
 * @return  std::vector<std::string> 匹配到的文件路径列表（已排序）
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - 以 pattern 中第一个通配符字符（'*' / '?' / '['）为界：其前最后一个
 *   '/' 之前的部分作为查找根目录，其余部分作为匹配模式；根目录递归收集
 *   所有普通文件后逐个匹配（相对路径按 '/' 分段匹配）。
 * - '**' 跨目录（可跨零层目录），'*' 不跨目录。
 * - 与 shell 一致：以 '.' 开头的隐藏文件不会被 '*'/'?' 模式匹配到。
 * - 只返回普通文件，目录本身不出现在结果中。
 * - 模式中不含通配符时，按字面路径处理：若指向普通文件则返回该路径，
 *   否则返回空列表。
 ************************************************************************/
YY_API std::vector<std::string> glob( const std::string& pattern );

/************************************************************************
 * @brief   递归复制目录树
 * @param   src 源目录
 * @param   dst 目标目录（不存在时会创建，含其父目录）
 * @param   overwrite 目标已存在时是否覆盖已有文件
 * @return  bool 复制成功返回 true；失败返回 false
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - 不跟随符号链接：源树中的符号链接被跳过并记录日志（不复制其目标）。
 * - overwrite=false 时，目标已存在的文件保持原内容不覆盖。
 * - 不保留源文件的权限位与时间戳。
 ************************************************************************/
YY_API bool copyTree( const std::string& src,
                      const std::string& dst,
                      bool overwrite = true );

/************************************************************************
 * @brief   设置文件权限
 * @param   path 文件或目录路径
 * @param   mode 权限位（只取 0777 范围内的位）
 * @return  bool 设置成功返回 true；失败返回 false
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - POSIX 使用 chmod(path, mode & 0777)。
 * - Windows 使用 _chmod，只有只读/可写两种状态：mode 含 0200 写位时
 *   文件可写，否则置为只读（NTFS 无 Unix 式执行位语义）。
 ************************************************************************/
YY_API bool chmod( const std::string& path, unsigned int mode );

/************************************************************************
 * @brief   访问权限检测
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
enum class YAccessMode
{
    Read,    // F_OK / R_OK
    Write,   // W_OK
    Execute  // X_OK
};

/************************************************************************
 * @brief   访问权限检测
 * @param   path 文件或目录路径
 * @param   mode 检测模式
 * @return  bool 具备对应权限（或路径存在）返回 true；否则返回 false
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks
 * - POSIX：Read→R_OK，Write→W_OK，Execute→X_OK；路径不存在一律返回 false。
 * - Windows：_access 仅支持 0/2/4，Read→4、Write→2；Execute 不受支持，
 *   恒返回 false 并记录日志。
 ************************************************************************/
YY_API bool access( const std::string& path, YAccessMode mode );

}  // namespace yy

// Backward compatibility
namespace yy {
namespace fs {
using ::yy::copyTree;
using ::yy::glob;
using ::yy::matchPattern;
using ::yy::walkDir;
using ::yy::WalkOptions;
}  // namespace fs
}  // namespace yy
