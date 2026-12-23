# yytools Windows / MSVC 编译测试报告

日期：2026-11-27　｜　宿主：Windows 10/11（x64）　｜　源码：`\\10.75.50.193\shared\05-git\yytools`

> **命名说明**：本报告为历史记录（2026-11-27 / 2026-12-11 / 2026-12-16 三个批次）。文中出现的旧文件名
> （`cmd_line.h` / `debug_log.h` / `data_stream.h` 等）已于 2026-12-23 命名统一批次改为 Y 前缀
> （`YCmdLine.h` / `YDebugLog.h` / `yypack_data_stream.h` 等），对照关系见《yytools已实现模块.md》头部
> 的命名说明与《QtCore类能力评估与Y前缀命名方案.md》。历史正文按当时状态保留，未逐一改写。

## 1. 结论

源码在 Windows 上从零开始完成了一次完整的 configure → build → ctest：

| 项目 | 结果 |
| --- | --- |
| 编译 | 库 + 21 个 demo + 24 个单测二进制全部生成，**0 error / 0 warning** |
| 单元测试 | **24/24 通过**（连跑 3 轮并行 `-j4` 均为 100%） |
| demo 冒烟 | 21 个 demo 全部退出码 0，关键路径输出与 Linux 一致 |
| 静态库 | `yytools.lib` 约 7.7 MB（Release，x64） |

Linux / Android 侧行为未改变：所有改动要么带 `_WIN32` 守卫，要么是跨平台通用的写法，`/utf-8`、`NOMINMAX` 等只作用于 MSVC 分支。

## 2. 环境与命令

- Qt 6.11.2 `msvc2022_64`（含 CMake 3.30.5 / Ninja 1.12.1），安装于 `C:\App\Qt`
- Visual Studio 2022 Community 17.14（MSVC 19.43.34810.0，x64）
- Windows SDK 10.0.22621.0

```bat
tools\build_windows_msvc.bat all
```

脚本行为：`vcvars64.bat` → 生成 Ninja 工程（`BUILD_DEMO=ON`、`BUILD_TESTS=ON`、Release）→ 编译 → `ctest -j4`。
默认构建目录 `%LOCALAPPDATA%\yytools-build-msvc`，可用 `BUILD_DIR` / `SRC_DIR` / `QT_DIR` 覆盖。

> 本机特有的环境坑：`vcvars64.bat` 探测不到 Windows SDK（`WindowsSdkDir` 为空），`LIB/INCLUDE` 里缺 UCRT/UM，直接链接会报 `LNK1104: kernel32.lib`；同时初始 `PATH` 不含 `System32`，`rc.exe`/`mt.exe` 也找不到。脚本在检测到该情况时按 `Windows Kits\10` 手工补齐 `LIB/INCLUDE/PATH` 并显式传 `CMAKE_RC_COMPILER` / `CMAKE_MT`。**这是机器环境问题，不是工程问题。**

## 3. 修复清单

### 3.1 构建配置（平台无关的关键项）

| 文件 | 问题 | 处理 |
| --- | --- | --- |
| `libyytools/CMakeLists.txt` | 源码是 UTF-8 无 BOM，MSVC 按系统代码页 936 解码，中文注释里的字节被当成续行符，行号整体错位，`frame_pool.h`/`string.cpp`/`task_thread_pool.cpp` 等报出大量假错误 | MSVC 下加 `/utf-8` |
| 同上 | `windows.h` 的 `min`/`max` 宏污染 `std::numeric_limits<int>::min()`（`string.cpp:327`） | 加 `PUBLIC` 宏 `NOMINMAX`、`WIN32_LEAN_AND_MEAN`，公共头里也做 `#ifndef` 兜底 |
| 同上 | 库固定 `STATIC`，但 `export.h` 让消费方按 `dllimport` 声明，链接全部 `LNK2019`（找不到 `__imp_` 符号） | 新增 `YY_TOOLS_STATIC` 分支使 `YY_API` 为空，并 `PUBLIC` 下发 |
| `catch_test/CMakeLists.txt` | 定义了 `COMMON_COMPILE_OPTIONS` 却从未 `target_compile_options`，等于没生效（`/utf-8` 缺失） | 逐目标应用，并补 `_CRT_SECURE_NO_WARNINGS` |
| `demo/CMakeLists.txt` | 缺 `_CRT_SECURE_NO_WARNINGS`，`fopen/localtime` 报 C4996 | 同库保持一致 |

### 3.2 库源码

| 文件 | 位置 | 问题 | 处理 |
| --- | --- | --- | --- |
| `include/yy/platform_compat.h` | 16–20、31–39 | Windows 分支仍编译 `pthreadIdToInt`，`pthread_t` 在该平台不存在 | `#if !defined(_WIN32)` 守卫；`windows.h` 前加 `NOMINMAX` |
| `include/yy/debug_simple.h` | 19、116 | 同上宏污染；`%03ld` 接 `duration::rep`（Windows 为 `__int64`）触发 C4477 且有 UB | 加 `NOMINMAX`；`static_cast<long>(ms.count())`（毫秒取模恒 0~999，窄化安全） |
| `fs.cpp` | 47、60 | `using StatStruct = struct _stat64;` 在 `yy::fs` 内被当作新声明的不完整类型 | 全局作用域 `typedef struct _stat64 YyFsStat64;` 后再引用 |
| `encoding.cpp` | 469+ | Windows 分支用 `WideCharToMultiByte(cp=1200)` 输出 UTF-16——该 API 不支持 UTF-16 作为目标，恒返回 0，而旧代码按 `olen < 0` 判失败，于是"成功"返回空串（`test_encoding` 的 UTF-8→UTF-16LE 用例即此） | 重写：UTF-16 两端按码元自行拼装/拆解（LE/BE 字节序），只有 ANSI 代码页之间走 WinAPI；失败判定改为 `wsize>0 && olen==0` |

### 3.3 测试与 demo（多为可移植性，不是库缺陷）

| 文件 | 问题 | 处理 |
| --- | --- | --- |
| `catch_test/test_lock_file.cpp` | `using namespace yy` 后 `LockFile` 与 `windows.h` 的全局函数 `::LockFile` 二义 | 统一写 `yy::LockFile` |
| `catch_test/test_yy_message_bus.cpp` | lambda `[&bus]` 内使用 `M`，MSVC 报 C3493 | 捕获改为 `[&bus, M]` |
| `catch_test/test_yy_share_memory.cpp` | `PosixShareMemory` 在 Windows 不存在 | 与 Android 合流，走 `SysvShareMemory`（Windows 内部实现为命名文件映射） |
| `demo/demo_share_memory.cpp` | `initFromFd`（memfd/dmabuf 接管）Windows 未提供 | `_WIN32` 下跳过并打印说明，保留原演示语义 |
| `demo/demo_fs.cpp` | demo 在 `mv`/`removeTree` 时仍持有 `dst.txt` 读句柄；Windows 不允许移动/删除已打开文件，于是 `mv` 返回 0、`removeTree` 失败 | 读出内容后 `r.close()`，两个平台结果一致 |
| `catch_test/test_yy_loop_task_queue.cpp` | ① 4 个工作线程里直接调 `REQUIRE`——Catch2 断言仅限测试主线程，实测触发**堆损坏** `0xC0000374`（并行 ctest 下约 25% 概率崩） ② 20ms/60ms 快慢比断言撞上 Windows 默认 15.6ms 定时器精度，偶发失败 | ① 子线程只累计 `atomic` 失败数，断言回主线程 ② 间隔改为 20ms/100ms |

修复后 `test_yy_loop_task_queue` 在 4 进程并发压力下 24/24 稳定通过。

## 4. Windows 语义要点（后续开发会撞到的）

1. **必须 `/utf-8`**：仓库源码是 UTF-8 无 BOM，不加这个选项 MSVC 会按 936 解码，症状是"莫名字符串 undeclared + 行号错位"，极易误判为代码 bug。
2. **`NOMINMAX` 必须跟 `windows.h` 一起出现**：`std::min/std::max/numeric_limits` 全部会被宏打断，且公共头会把污染传给调用方。
3. **静态库不能用 `dllimport`**：`__imp_` 符号找不到时，Linux 一切正常、Windows 全量 `LNK2019`。
4. **`_stat64` 是全局 struct tag**，命名空间内写 `struct _stat64` 会声明新类型。
5. **UTF-16 不是代码页**：`MultiByteToWideChar` / `WideCharToMultiByte` 都不能以 1200/12001 直通。
6. **打开的文件不能改名/删除**：POSIX 可以，Windows 会 `ERROR_SHARING_VIOLATION`，跨平台代码要在删除/移动前显式关闭句柄。
7. **定时器精度 15.6ms**：`wait_for(20ms)` 实际约 31ms，涉及毫秒级节拍的测试/参数需要按平台留裕量（或按需 `timeBeginPeriod`，但那是全局系统设置，不建议库内擅自动用）。
8. **fd 传递类能力（memfd / dmabuf / `initFromFd`）在 Windows 无对应机制**，相关 API 已按平台缺省，调用方需要走 Sysv（命名文件映射）方案。
9. **Catch2 断言不能在线程里打**，否则堆损坏/随机崩溃，且只在并发/负载下暴露。

## 5. 遗留与建议

- `demo_datatime` 的 `getWriteReadTimeSecondCount` 在 Windows 返回 0（Linux 非 0），属于语义差异，未纳入本次改动，需要的话可单独核对实现。
- `fs::symlink` 在 Windows 需要管理员或开发者模式，demo 已能优雅跳过。
- CMake 配置阶段有 `GNUInstallDirs` / `no target architecture is known` 的提示，原因是本机 SDK 探测异常导致 ABI 探测降级，只影响默认 install 目录名（`lib` vs `lib64`），不影响编译产物；如需消除可传 `-DCMAKE_INSTALL_LIBDIR=lib`。
- 本次改动尚未提交 git，建议按"构建配置 / 库缺陷 / 测试可移植性"拆成 3 个提交，便于回溯。

## 6. 后续批次未在 MSVC 侧回归（2026-12-11）

本报告记录的是 2026-11-27 的编译结果。之后新增的内容**均未在 MSVC 下重新编译/运行**：

- Qt 风格批次（`sync.h` / `double_buffer.h` / `data_stream.h` / `file.h` / `SysInfo` / `stream_buffer.h`）；
- 启动参数 `flag.h` / `flag.cpp`（`std::from_chars` 整数解析、`std::strtod` 浮点解析）；
- P-01 批次 1 的 8 个单测与 `TripleBuffer` 新实现（`std::atomic` CAS + 新数据标志）。

这些代码只依赖 C++17 标准库，按现有 MSVC 配置预计可编译；`test_fs_ext` 的 `chmod/access`
用例已用 `#ifndef _WIN32` 守卫，Windows 下只跑跨平台部分。下次 Windows 环境复核时需补跑
`flag` / P-01 批次 1 的单测与 44 个 demo。

## 7. MinGW i686 交叉 + Win10 实机补充验证（2026-12-16，flag 批次）

2026-12-16 的模板版 flag 批次（`DEF_FIELD`）在 Windows 侧做了 **MinGW i686 交叉编译 +
Win10 Pro 实机执行**验证（`cmake/mingw-i686.toolchain.cmake`，产物静态链接 PE32，
`CMAKE_EXE_LINKER_FLAGS_INIT` 含 `-static -static-libgcc -static-libstdc++`，可直接
拷到 Win10 运行，不依赖运行时 DLL）：

| 项 | 结果 |
| --- | --- |
| 编译（i686-w64-mingw32-g++ 交叉） | `test_flag.exe` / `test_flag_field.exe` / `demo_flag_field.exe` 全部生成，0 error |
| Win10 Pro 实机执行（ssh `win10` → `10.75.50.208`） | `test_flag` **50 断言 / 7 用例全绿**、`test_flag_field` **60 断言 / 7 用例全绿**；`demo_flag_field --port=9000 -v --cfg=t.conf` 解析正常，`--help` 输出 `-port,-p [int, default=8080]` 等 coost 风格别名 |

注意边界：**这验证的是 mingw（GCC）工具链下的 Windows 行为，不是 MSVC**。MSVC 语义差异
（`/utf-8`、`NOMINMAX`、`__imp_` 符号等，见本报告 §3.1/§4）与第 6 节遗留的 MSVC 实机
回归仍待补做——`flag` 模块含 `std::from_chars`（整数）与 `std::strtod`（浮点），MSVC
下预计可编译，但按本报告惯例仍需实机复核。
