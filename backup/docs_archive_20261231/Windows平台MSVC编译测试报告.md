# yytools Windows / MSVC 编译测试报告（历史记录，已压缩）

> 日期：2026-11-27 / 2026-12-11 / 2026-12-16 三个批次
> 宿主：Windows 10/11（x64）　｜　源码：`\\10.75.50.193\shared\05-git\yytools`
> **命名说明**：本报告为历史记录，文中旧文件名（`cmd_line.h` / `debug_log.h` / `data_stream.h` 等）已于 2026-12-23
> 命名统一批次改为 Y 前缀，对应关系见《yytools已实现模块.md》头部命名说明与 §三.33。历史正文按当时状态保留。

## 1. 结论（2026-11-27 批次）

| 项目 | 结果 |
| --- | --- |
| 编译 | 库 + 21 个 demo + 24 个单测二进制全部生成，**0 error / 0 warning** |
| 单元测试 | **24/24 通过**（连跑 3 轮并行 `-j4` 均为 100%） |
| demo 冒烟 | 21 个 demo 全部退出码 0，关键路径输出与 Linux 一致 |
| 静态库 | `yytools.lib` 约 7.7 MB（Release，x64） |

环境：Qt 6.11.2 `msvc2022_64`（CMake 3.30.5 / Ninja 1.12.1）；Visual Studio 2022 Community 17.14（MSVC 19.43.34810.0）；
Windows SDK 10.0.22621.0。构建命令：`tools\build_windows_msvc.bat all`（`vcvars64.bat` → Ninja Release → 编译 → `ctest -j4`）。
默认构建目录 `%LOCALAPPDATA%\yytools-build-msvc`，可用 `BUILD_DIR` / `SRC_DIR` / `QT_DIR` 覆盖。

## 2. 本批修复要点

- 构建配置：MSVC 加 `/utf-8`（UTF-8 无 BOM 源码按 936 解码会报假错误）；`NOMINMAX` + `WIN32_LEAN_AND_MEAN`；
  静态库新增 `YY_TOOLS_STATIC` 分支使 `YY_API` 为空，并 `PUBLIC` 下发；`catch_test` / `demo` 补齐
  `COMMON_COMPILE_OPTIONS` 与 `_CRT_SECURE_NO_WARNINGS`。
- 库源码：`platform_compat.h` / `debug_simple.h` 的 Windows 分支守卫与 `%03ld` 窄化修复；`fs.cpp` 的
  `struct _stat64` 改为全局 typedef；`encoding.cpp` 重写 UTF-16LE/BE 码元拼装/拆解（`WideCharToMultiByte`
  不支持 UTF-16 作为目标代码页，旧实现恒返回空串）。
- 测试与 demo：`LockFile` 与全局 `::LockFile` 二义、lambda 捕获、`PosixShareMemory` 改走 `SysvShareMemory`
  （Windows 下为命名文件映射）、demo 关闭读句柄后再移动/删除、`test_yy_loop_task_queue` 子线程断言改主线程汇总、
  间隔放宽以适配 15.6ms 定时器精度。

## 3. Windows 语义要点（后续开发会撞到的）

1. **必须 `/utf-8`**：仓库源码是 UTF-8 无 BOM，不加该选项 MSVC 按 936 解码，症状是“莫名字符串 undeclared + 行号错位”。
2. **`NOMINMAX` 必须跟 `windows.h` 一起出现**：`std::min/max/numeric_limits` 会被宏打断，且公共头会把污染传给调用方。
3. **静态库不能用 `dllimport`**：`__imp_` 符号找不到时 Linux 正常、Windows 全量 `LNK2019`。
4. **`_stat64` 是全局 struct tag**：命名空间内写 `struct _stat64` 会声明新类型。
5. **UTF-16 不是代码页**：`MultiByteToWideChar` / `WideCharToMultiByte` 不能以 1200/12001 直通。
6. **打开的文件不能改名/删除**：Windows 会 `ERROR_SHARING_VIOLATION`，删除/移动前需显式关闭句柄。
7. **定时器精度 15.6ms**：`wait_for(20ms)` 实际约 31ms，毫秒级测试/参数需留平台裕量。
8. **fd 传递类能力（memfd / dmabuf / `initFromFd`）在 Windows 无对应机制**，调用方走 Sysv（命名文件映射）。
9. **Catch2 断言不能在线程里打**：会触发堆损坏/随机崩溃，只在并发负载下暴露；子线程只累计原子错误数，回主线程断言。
10. 本机特有环境坑：`vcvars64.bat` 探测不到 Windows SDK 时脚本按 `Windows Kits\10` 手工补齐 `LIB/INCLUDE/PATH`
    并显式传 `CMAKE_RC_COMPILER` / `CMAKE_MT`（机器环境问题，非工程问题）。

## 4. MinGW i686 交叉 + Win10 实机补充验证（2026-12-16，flag 批次）

- 工具链 `cmake/mingw-i686.toolchain.cmake`（静态链接 PE32，可直接拷到 Win10 运行）；
- `test_flag` 50 断言 / 7 用例、`test_flag_field` 60 断言 / 7 用例在 Win10 Pro 实机全绿；`demo_flag_field` 解析正常；
- **注意**：这验证的是 mingw（GCC）下的 Windows 行为，**不是 MSVC**。

## 5. 尚未在 MSVC 侧回归（后续批次）

以下新增内容**均未在 MSVC 下重新编译/运行**，只依赖 C++17 标准库，按现有 MSVC 配置预计可编译，下次 Windows 环境复核时需补跑：

- Qt 风格批次（`YSync.h` / `YDoubleBuffer.h` / `yypack_data_stream.h` / `YFile.h` / `YSysInfo.h` / `YStreamBuffer.h`）；
- `YFlag.h` / `YFlag.cpp`（`std::from_chars` 整数解析、`std::strtod` 浮点解析、环境变量绑定）；
- P-01 批次单测与 `TripleBuffer` 新实现；TOML/CBOR/dtoa/XML/yypack 新族；2026-12-31 日志重写与 `YChunkedFile`。

## 6. 遗留与建议

- `demo_datatime` 的 `getWriteReadTimeSecondCount` 在 Windows 返回 0（Linux 非 0），语义差异，未改动；
- `fs::symlink` 在 Windows 需要管理员或开发者模式，demo 已优雅跳过；
- CMake 配置阶段的 `GNUInstallDirs` / `no target architecture is known` 提示源于本机 SDK 探测异常，
  只影响默认 install 目录名（`lib` vs `lib64`），可传 `-DCMAKE_INSTALL_LIBDIR=lib` 消除。
