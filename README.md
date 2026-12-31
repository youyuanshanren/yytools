# yytools

[English](README.en.md) | [中文](README.md)

一个跨平台（Windows / Linux / Android / QNX）的 C++17 基础工具库，把常用的小功能（日志、命令行解析、字符串、日期时间、线程池、循环任务队列、定时器、共享内存、消息队列、FIFO、序列化、树、无锁三缓冲、进程内消息总线、结构化打印、版本比较、异常处理等）封装成可直接复用的模块。

#### 设计初衷

`QtCore` 是非常优秀的库，类封装完好、使用方便；但它的 Qt 运行时 / moc / 事件循环等依赖，使得它通常很难直接用在很多地方——例如嵌入式 / QNX / Android NDK 环境、不允许引入 Qt 的工程、以及只需要其中一小部分功能的模块。`coost`（Boost 风格的轻量工具库）是同类思路的另一个参考。

本仓库参考 `QtCore` 与 `coost` 的接口风格，并结合自己项目中实际高频使用、而现有库又难以直接落地的功能（跨平台共享内存、命名管道、无锁三缓冲、进程内消息总线、信号槽等），整合成一套**零依赖、可独立编译、可直接嵌入**的基础工具库。

#### 特性

- **跨平台**：同一套 API，Windows 与 Linux/Android 自动切换底层实现（共享内存、FIFO、线程 ID、进程路径、文件监听等）。
- **C++17 基线**：全工程统一 C++17（QNX 7.1 libc++8 / Android NDK / MSVC 均可编译）；主目录新增的 `yypack_*` 头全部为纯 C++17 实现，`standalone/` 下保存可独立拷贝使用的多标准兼容单文件头。
- **第三方依赖仅 4 个**：nlohmann/json（MIT，单头文件，内置）+ toml++（MIT，单头文件，`libyytools/include/yy/3rd/tomlplusplus/`，`toml_settings.h` 非抛式适配）+ pugixml（MIT，一 h 一 cpp，实现体经 `src/xml_impl.cpp` 唯一编译进库）+ xpack（Apache-2.0，单头文件，移植改名为 `yypack/`）；加密（AES）、哈希、CSV、缓存、限流等全部自研实现。
- **不依赖 std::filesystem**：文件系统能力基于 POSIX / WinAPI 原生 API 实现，以兼容 QNX libc++8。
- **Pimpl 风格**：头文件稳定、二进制兼容；对外接口与实现解耦。
- **异步日志 + 文件轮转**：独立的日志线程，支持按大小/日期/序号轮转，支持控制台彩色输出。
- **线程安全**：线程池、定时器、共享内存、FIFO、令牌桶限流器均考虑了并发场景。
- **无锁三缓冲**：适用于"写线程高频更新、读线程按需取最新"的场景（渲染/采集）。
- **进程内消息总线**：单主对象 topic 路由，零拷贝扇出、每订阅串行 FIFO、回调可重入，工作线程池复用 `YTaskThreadPool`。
- **信号槽**：纯头文件实现（C++17+），支持 Direct / Queued / BlockingQueued / Auto，复用 `YTaskThreadPool` 投递，`YReceiver` 析构自动断连。
- **序列化**：头文件实现，支持 C++03 / C++14 / C++17 / C++20 自动检测。

---

## 文件结构

> 命名约定（2026-12-23 起生效，见 `docs/yytools已实现模块.md` §三.33）：公开类统一大写 **Y 开头**，**文件名与类同名**（`task_thread_pool.h` → `YTaskThreadPool.h`），参考 Qt 风格。极少数未加前缀的遗留类型（`TripleBuffer` / `DoubleBuffer` / `StreamBuffer` / `SpscRingBuffer` / `MsgQueue` / `CFifoWrite` / `File` / `LibraryGuard` / `CrashExit` / `Frame` / `ThreadPoolConfig` / `ThreadPoolStats` 等）保持不变，避免破坏既有调用方。

```
yytools/
├── CMakeLists.txt              # 顶层 CMake：控制构建选项、子目录
├── README.md                   # 本文件
├── .clang-format               # 代码风格配置
├── .gitignore
│
├── libyytools/                 # 核心库
│   ├── CMakeLists.txt          # 库构建配置
│   ├── include/yy/             # 公共头文件（对外 API，Y 前缀命名）
│   │   ├── YAes.h              # AES-128/192/256 自研实现 + CTR/CFB 流式模式
│   │   ├── YBacktrace.h        # 调用栈回溯（崩溃现场定位）
│   │   ├── YBase64.h           # Base64 / Base64url / Base32 编解码（RFC 4648）
│   │   ├── YBitArray.h         # 位图 / 位标志集合
│   │   ├── YBlockingQueue.h    # 阻塞队列（生产者-消费者）
│   │   ├── YRingBuffer.h       # SPSC 无锁环形队列（定长，满/空不阻塞）
│   │   ├── YLockFreeQueue.h    # Vyukov 无锁 MPMC 队列 + 无锁对象池（防 ABA）
│   │   ├── YObjectPool.h       # 通用对象池（RAII 句柄，frame_pool 的基座）
│   │   ├── YCache.h            # LRU 缓存 + TTL 缓存（纯头模板）
│   │   ├── YChecksum.h         # 校验和算法（CRC 等）
│   │   ├── YCmdLine.h          # 命令行参数解析
│   │   ├── YCbor.h             # CBOR 编解码（nlohmann 内置 to_cbor/from_cbor 非抛式封装）
│   │   ├── YCsv.h              # CSV 读写（引号/转义/字段内换行）
│   │   ├── YDaemon.h           # 守护进程化（double-fork + pidfile）
│   │   ├── YDtoa.h             # 快速浮点转字符串（std::to_chars 最短往返 / snprintf 回退）
│   │   ├── yypack_fields.h     # 序列化宏族共享底层（字段描述符 / 遍历 / 宏展开基础设施）
│   │   ├── yypack_reflect.h    # 结构体成员反射（内部头文件，不对用户开放）
│   │   ├── yypack_data_stream.h # 流式二进制序列化（类 QDataStream：读写 + 字节序 + 版本）
│   │   ├── yypack_struct_str.h # 结构体 → 可读字符串（C++17，YY_STRUCT_STR / yy::structToStr）
│   │   ├── yypack_text.h       # TEXT 族：结构体 → 字符串（YY_PACK_TEXT / yy::text::toString）
│   │   ├── yypack_print.h      # PRINT 族：重载 operator<<（YY_PACK_PRINT）
│   │   ├── yypack_buffer.h     # BUFFER 族：指定内存区二进制读写（YY_PACK_BUFFER / yy::buffer::*）
│   │   ├── yypack_stream.h     # STREAM 族：流式二进制序列化（YY_PACK_STREAM）
│   │   ├── yypack_json.h       # JSON 编解码入口（YY_PACK_JSON + yypack::json_pack）
│   │   ├── yypack_xml.h        # XML 编解码入口（YY_PACK_JSON XML 后端 + yypack::xml_pack）
│   │   ├── yypack/             # yypack 内部实现头（非直接引用，统一 yypack_ 前缀；移植自 xpack，Apache-2.0）
│   │   ├── standalone/         # 独立单文件头（可单独拷贝，多 C++ 标准兼容）
│   │   │   ├── debug_simple.h  # 独立版轻量级调试打印（线程 ID 已内联）
│   │   │   ├── serialize.h     # 独立版通用序列化（原 serialize.h）
│   │   │   └── struct_out_str.h # 独立版结构体打印（原 struct_out_str.h）
│   │   ├── YDateTime.h         # 日期时间：函数族（getTimestamp 等）+ 分量类 YDate / YTime / YDateTime
│   │   ├── YGeometry.h         # 几何：YPoint / YSize / YRect / YLine（QtCore 几何族）
│   │   ├── YLibrary.h          # 动态库加载（类 QLibrary，dlopen / LoadLibrary）
│   │   ├── YThread.h           # 线程封装（优先级 / 线程名 / CPU 亲和 / 统一线程 ID）
│   │   ├── YEndian.h           # 字节序转换（主机 <-> 网络大端，从 yynet 迁入）
│   │   ├── YSharedDataPointer.h # 隐式共享数据指针（写时复制基座）
│   │   ├── YByteArray.h        # 字节数组（COW 隐式共享，类 QByteArray）
│   │   ├── YBuffer.h           # 内存 IO 设备（类 QBuffer，对 YByteArray 读写）
│   │   ├── YDebugLog.h         # 分级日志（控制台 + 文件）
│   │   ├── YDoubleBuffer.h     # 双缓冲（不丢帧的读写交接，与 triple_buffer 语义互补）
│   │   ├── YEncoding.h         # 编码检测与转换（GBK/UTF-8/UTF-16/Latin1）
│   │   ├── YEnumStr.h          # 枚举 <-> 字符串双向映射（宏注册，纯头文件）
│   │   ├── YException.h        # 异常分类与统一处理
│   │   ├── export.h            # 导出宏（YY_API）
│   │   ├── YFifo.h             # 命名管道（FIFO）读写
│   │   ├── YFile.h             # 文件对象 File / 文件信息 YFileInfo（类 QFile / QFileInfo）
│   │   ├── YFileCipher.h       # 整文件流式加解密（AES-CTR + SHA256 校验）
│   │   ├── YFlag.h             # 启动参数 flag 宏（DEF_bool/int32/... + FLG_xxx + 模板版 DEF_FIELD，默认值写在声明处，支持别名）
│   │   ├── YFramePool.h        # 帧槽位池 + 侵入式计数句柄（基于 object_pool.h 的 MessageBus 薄封装）
│   │   ├── YFs.h               # 文件系统（file/dir/路径/临时文件/权限）
│   │   ├── YFsExt.h            # 文件系统扩展（递归遍历/通配符/目录复制）
│   │   ├── YFileSystemWatcher.h # 文件系统监听（inotify / ReadDirectoryChangesW / 轮询降级）
│   │   ├── global_macro.h      # 通用宏（类型转换、Pimpl 宏、禁用拷贝等）
│   │   ├── YHash.h             # MD5 / SHA1 / SHA256（流式）
│   │   ├── YHashFast.h         # xxHash32/64、MurmurHash3（非加密，纯头文件）
│   │   ├── YJson.h             # nlohmann/json 适配层（异常封装）
│   │   ├── YLibraryGuard.h     # 库生命周期保护类（RAII：构造初始化 / 析构按序释放）
│   │   ├── YLockFile.h         # 跨进程文件锁（PID + 心跳，陈旧锁抢占）
│   │   ├── YLoopTaskQueue.h    # 循环任务队列（常驻周期任务）
│   │   ├── YMappedFile.h       # 内存映射文件 mmap（RAII）
│   │   ├── YMemory.h           # 内存分配器 + STL 分配器封装
│   │   ├── YMessageBus.h       # 进程内消息总线（topic 路由 + 异步回调）
│   │   ├── YMsgQueue.h         # 跨平台消息队列（POSIX mqueue / SysV / stub，自动回退）
│   │   ├── YOs.h               # 系统信息 + 进程判活 / 进程列表
│   │   ├── platform_compat.h   # 平台兼容宏
│   │   ├── YProcess.h          # 子进程启动 / 输出捕获 / 超时 / 环境变量 / 脱离会话
│   │   ├── YRandom.h           # 随机数（可播种、线程安全）
│   │   ├── YRateLimit.h        # 令牌桶限流器（纯头模板）
│   │   ├── YSaveFile.h         # 原子写文件（临时文件 + rename）
│   │   ├── YScopeGuard.h       # 作用域守卫 / defer
│   │   ├── YSettings.h         # INI 配置读写（QSettings 风格）
│   │   ├── YShareMemory.h      # 共享内存（POSIX / SysV / 匿名 / DMA / fd 传递）
│   │   ├── YSignalSlot.h       # 信号槽（Direct / Queued / BlockingQueued / Auto）
│   │   ├── YStopWatch.h        # 计时器（RAII 作用域计时）
│   │   ├── YStreamBuffer.h     # 流式缓冲（固定槽位 + 双水位流控的生产者/消费者）
│   │   ├── YString.h           # 字符串工具（分割、路径、转义等）
│   │   ├── YSync.h             # 读写锁 YReadWriteLock / 计数信号量 YSemaphore
│   │   ├── YSysInfo.h          # 内存信息 / 磁盘空间 / 标准路径定位 / 平台标识 YSysInfo
│   │   ├── YTaskThreadPool.h   # 任务线程池（固定大小，有界队列 + 饱和策略 + 统计）
│   │   ├── YToml.h             # TOML 支持入口（直接透出 toml++，TOML_EXCEPTIONS=0）
│   │   ├── YDynamicThreadPool.h # 动态线程池（core/max + 空闲回收）
│   │   ├── YTimer.h            # 队列定时器（单次 / 周期）
│   │   ├── YTree.h             # 多叉树（迭代器遍历）
│   │   ├── YTripleBuffer.h     # 无锁三缓冲（读写分离）
│   │   ├── YUrl.h              # URL 解析与编解码
│   │   ├── YUuid.h             # UUID v4 生成
│   │   ├── YVersion.h          # 版本号比较
│   │   └── YXml.h              # pugixml 适配层（非抛式解析 + 点路径取值 + 序列化）
│   │   ├── 3rd/                # 第三方头与许可声明（随 include/yy 一起安装/拷贝）
│   │   │   ├── nlohmann/       # nlohmann/json（MIT）
│   │   │   │   ├── LICENSE.MIT
│   │   │   │   └── nlohmann/json.hpp
│   │   │   ├── tomlplusplus/   # toml++（MIT，v3.4.0）
│   │   │   │   ├── LICENSE
│   │   │   │   └── tomlpp/toml.hpp
│   │   │   ├── pugixml/        # pugixml（MIT，v1.16）
│   │   │   │   ├── LICENSE.md
│   │   │   │   └── pugixml.hpp / pugiconfig.hpp / pugixml.cpp
│   │   │   └── xpack/          # xpack（Apache-2.0）：仅许可文本，源码已移植入 include/yy/yypack/
│   │   │       └── LICENSE
│   │
│   ├── src/                    # 库实现（全部 .cpp + 内部私有 .h）
│   │   ├── YAes.cpp
│   │   ├── YBacktrace.cpp
│   │   ├── YCmdLine.cpp
│   │   ├── crash_exit.cpp/h    # 崩溃 / 正常退出时的清理回调（信号 + atexit）
│   │   ├── YCsv.cpp
│   │   ├── YDaemon.cpp
│   │   ├── YDateTime.cpp
│   │   ├── YDebugLog.cpp
│   │   ├── debug_log_save.cpp/h       # 日志文件落盘 + 轮转实现
│   │   ├── debug_log_save_stub.cpp    # QNX 用空实现（无 std::filesystem）
│   │   ├── YDynamicThreadPool.cpp    # 动态线程池实现
│   │   ├── YEncoding.cpp
│   │   ├── YException.cpp
│   │   ├── YFifo.cpp
│   │   ├── YFile.cpp
│   │   ├── YFileCipher.cpp
│   │   ├── YFileSystemWatcher.cpp
│   │   ├── YFlag.cpp
│   │   ├── YFramePool.cpp
│   │   ├── YFs.cpp
│   │   ├── YFsExt.cpp
│   │   ├── YHash.cpp
│   │   ├── YLibrary.cpp
│   │   ├── YLibraryGuard.cpp
│   │   ├── YLockFile.cpp
│   │   ├── YLoopTaskQueue.cpp
│   │   ├── YMappedFile.cpp
│   │   ├── YMemory.cpp
│   │   ├── YMessageBus.cpp
│   │   ├── YMsgQueue.cpp
│   │   ├── YOs.cpp
│   │   ├── YProcess.cpp
│   │   ├── YSaveFile.cpp
│   │   ├── YSettings.cpp
│   │   ├── YShareMemory.cpp
│   │   ├── YString.cpp
│   │   ├── YSysInfo.cpp
│   │   ├── YTaskThreadPool.cpp
│   │   ├── YThread.cpp
│   │   ├── YTimer.cpp
│   │   ├── YUrl.cpp
│   │   ├── YVersion.cpp
│   │   └── xml_impl.cpp                # pugixml 实现体唯一编译单元
│   └── platform/qnx/qnx_gpp_fix.h     # QNX <yvals.h> _C2 宏冲突修复
│
├── catch_test/                 # 单元测试（Catch2，单头文件，编译较慢）
│   ├── catch/catch.hpp         # Catch2 单头文件
│   ├── catch_main.cpp          # CATCH_CONFIG_MAIN 唯一展开点（编译提速）
│   ├── catch_pch.cpp           # catch.hpp 预编译头复用
│   ├── CMakeLists.txt          # 自动为每个 test_*.cpp 生成独立可执行文件
│   └── test_*.cpp
│
├── bench/                      # 微基准（BUILD_BENCH=ON 构建 yy_bench）
│   ├── CMakeLists.txt
│   ├── bench_main.cpp
│   └── yy_bench.h              # YY_BENCH 宏 + 自研 runner
│
├── demo/                       # 示例程序（每个 demo_*.cpp 对应一个可执行）
│   ├── CMakeLists.txt          # file(GLOB) 自动纳入全部 demo_*.cpp
│   └── demo_*.cpp
│
├── docs/                       # 模块台账、使用指南与 API 文档
│   ├── yytools已实现模块.md      # 已落地能力台账（模块/头文件/demo/单测/平台限制）
│   ├── yytools待实现模块.md      # 待实现能力池（按优先级，实现后移入上一份）
│   ├── yypack宏使用指南.md       # yypack 各族序列化宏完整用法
│   └── doxygen/                 # Doxygen 文档生成
│       ├── Doxyfile             # Doxygen 配置文件
│       └── generate_docs.cmake  # CMake 脚本：查找 Doxygen → 配置 → 生成
│
├── cmake/                      # 交叉编译工具链与包配置
│   ├── mingw-i686.toolchain.cmake
│   ├── qnx-aarch64.toolchain.cmake
│   └── yytoolsConfig.cmake.in
│
├── scripts/                    # 辅助脚本（替代历史 temp_scripts/）
│   ├── test.sh                 # 单测构建/运行入口（--list / --build-only / --run-only）
│   ├── package.sh              # 预编译产物打包（linux-x64 / android-arm64 / qnx-aarch64）
│   ├── count.sh                # 刷新《已实现》规模统计数字
│   └── pkg/                    # find_package(yytools) 集成包
│
└── tools/                      # 历史辅助脚本
    ├── format_all.py           # 批量 clang-format
    ├── search_chinese_literal.py
    └── .clang-format
```

---

## 功能设计

### 1. 命令行解析 `yy::YCmdLineParser` + 启动参数 `yy::flag`（`YCmdLine.h` / `YFlag.h`）

**底层解析 `yy::YCmdLineParser`**：把 argv 拆成 `key=value` 映射，支持：

- `-k=v` / `--k=v` / `-k v` / `--k v` 四种写法，`-` 与 `--` 等价
- 布尔开关裸写（`--debug`），也可显式给值（`--debug=false` / `--debug 0`）
- `--` 之后的 token 全部作为位置参数；`-8` 这类负数按位置参数处理
- 值里允许再出现 `=`（`--expr=a=b`）；`--key=` 得到空串
- `has/find/size/str/cmdLine/getArg/args/flags`；`operator[]` 查询不存在的 key 返回空串且**无副作用**
- 从 `argc/argv`、字符串列表、或单字符串构造（首 token 视为程序名）
- `getSysCmdline()`：从 `/proc/<pid>/cmdline`（Linux）或 `CommandLineToArgvW`（Windows）获取系统命令行

**启动参数层 `yy::flag`**：coost 风格的声明式宏，默认值与说明只写一次：

```cpp
DEF_bool( verbose, false, "输出调试日志" );
DEF_int32( port, 8080, "监听端口" );
DEF_string( cfg, "app.conf", "配置文件路径" );

int main( int argc, const char** argv )
{
    std::string err;
    if ( !yy::flag::parse( argc, argv, &err ) ) { std::cerr << err; return 1; }
    std::cout << FLG_port << FLG_cfg << FLG_verbose << std::endl;
}
```

**模板版 `DEF_FIELD`**：绑定配置结构体成员，类型由成员自动推导（bool / 8~64 位整数含 char / float / double / std::string），默认值取自结构体声明处的初始化，并支持**不限个数的别名**：

```cpp
struct AppConfig { bool verbose = false; int port = 8080; double ratio = 1.5; };
AppConfig g_cfg;
DEF_FIELD( port,  g_cfg.port,  "监听端口", "p" );
DEF_FIELD( ratio, g_cfg.ratio, "采样率", "r", "sample-rate" );

int main( int argc, const char** argv )
{
    yy::flag::parse( argc, argv );
    std::cout << g_cfg.port << g_cfg.ratio << std::endl;  // -p 9000 或 --sample-rate=2.5 均可
}
```

`yy::flag::helpText()` 生成 Usage / 默认值 / 说明（DEF_FIELD 显示为 `-port,-p  [int, default=8080]` 风格）；解析失败返回 false + err（不退出进程，便于单测）。刻意不做配置文件覆盖、子命令、环境变量绑定与单位后缀。

### 2. 日期时间 `yy::datatime`（`YDateTime.h`）

- `getTimestamp(time_point, type)`：格式化到秒 / 毫秒 / 微秒
- `getCurrentTimestamp(format)`：自定义 `strftime` 格式
- `getMilliSecondsCount()`、`getCurrentTimeMinuteCount()`：单调 / 日历时间计数
- `setSystemTime(...)`：设置系统时间（Linux 需要 root）
- `getWriteReadTimeSecondCount(path)`：获取文件修改时间

**日期时间分量类 `YDate` / `YTime` / `YDateTime`**（`YDateTime.h`，类 QtCore `QDate` / `QTime` / `QDateTime`）：年月日时分秒分量、加减天数/秒数、字符串与时间戳互转、时区偏移、`QDateTime` 风格比较与格式化。

### 3. 分级日志 `yy::YMessageLogger` / `YMessageLoggerCtrl`（`YDebugLog.h`）

- 9 个等级：`Fatal / Critica / Error / Warning / Notice / Info / Debug / Trace`
- 输出目标：控制台（带 ANSI 颜色）、文件、用户回调（可组合）
- 异步写入：默认由独立工作线程处理；`setSyncType()` 切换为同步
- 文件轮转：按固定名 / 序号 / 日期 / 日期时间四种命名策略；支持最大文件大小与最大文件数
- 崩溃保护：注册 `SIGTERM / SIGSEGV / SIGABRT` 等信号，退出前刷盘
- 宏：`yyFatal / yyCritica / yyError / yyWarning / yyNotice / yyInfo / yyDebug / yyTrace`，自动注入文件名、行号、函数名
- 流式输出（Qt `qDebug` 风格）：`yyInfo() << "x=" << x << " name=" << name;`（printf 写法继续兼容）
- 编译期裁剪：`No_XXX_Output` / `No_Any_Output` / `YY_LOG_ACTIVE_LEVEL`（默认 9），`YYTOOLS_LOG_NO_FILE_SAVE` 可关闭文件落盘
- 时间戳在调用点采样（微秒精度），异步后端只做格式化，不延迟取时
- **自定义格式（spdlog 风格 pattern）**：`YMessageLoggerCtrl::setPattern(" [%%Y-%%m-%%d %%H:%%M:%%S.%%e] [%%l] [%%t] [%%s:%%#] %%v")`；
  pattern 一次性编译成片段数组，占位符 `%Y %m %d %H %M %S %e %l %L %t %n %s %# %! %v %^...%$`（颜色区间仅控制台）、
  `%%` 字面量；未知占位符按原样输出并只告警一次；`setPattern("")` 恢复默认格式（输出与历史版本逐字节一致）

### 4. 轻量调试打印 `standalone/debug_simple.h`

不写文件、只输出到控制台，适合临时调试。

### 5. 异常处理 `yy::YException`（`YException.h`）

- 统一捕获：`processCatchException()` 分类打印 `std::logic_error / runtime_error / system_error / bad_alloc` 等
- 跨编译器：MSVC / GCC / Clang 的异常信息均能正确输出

### 6. 任务线程池 `yy::YTaskThreadPool`（`YTaskThreadPool.h`）

- `pushBack / pushFront`：入队任务；`commit(f, args...)`：异步执行并返回 `std::future`
- `startRun(n)`：启动 n 个工作线程
- `tryStop()`：请求停止（不等待）；`waitStop()`：请求停止并 join
- `shutdown()`：等同 tryStop（平滑关闭，队列排空后退出）；`shutdownNow()`：清空队列立即停止，返回丢弃任务数；
  `awaitTermination(timeout)`：带超时等待全部线程退出
- `clearTask()`：清空任务队列
- `getDefaultQueue()`：全局默认单线程池（供日志、定时器等内部使用）
- **有界队列 + 饱和策略**：`ThreadPoolConfig{thread_num, queue_capacity, policy}` 构造，
  `queue_capacity = 0`（默认）为无界、行为与旧版完全一致；队列满时 `pushBack / commit`
  按 `YSaturationPolicy` 处理——`kCallerRuns`（默认，调用线程执行提供背压）/ `kBlock`（阻塞等空位）/
  `kDiscardOldest` / `kDiscardNewest` / `kAbort`（抛异常）；`pushFront` 插队语义优先，不受容量约束
- **运行统计**：`getStats()` 返回 `ThreadPoolStats`（队列深度、活跃 worker 数、提交/完成/饱和计数、
  worker 异常重启次数与最近异常描述；任务异常被 worker 捕获，不拖垮线程）
- 生命周期：默认池由库内运行时正常持有，停止并 `join` 工作线程后不再接收异步任务
  （`pushBack` 返回 `false`、`pushFront` 不入队；`commit` 仍按原约定同步执行）；`startRun()` 重启时复位停止标志。
  `yy::LibraryGuard` 按引用计数管理最后一个实例的停机，进程正常退出由统一 `atexit` 协调器释放池对象（见 §21）
- 使用注意：`kCallerRuns / kBlock` 饱和路径在持锁状态执行任务，任务体内不得再向同池提交任务（会死锁）；
  `shutdownNow` 丢弃的 `commit` 任务其 future 以 `broken_promise` 异常呈现

### 6a. 动态线程池 `yy::YDynamicThreadPool`（`YDynamicThreadPool.h`）

固定大小池之外的通用组件，core/max 线程数模型（与 `YTaskThreadPool` 并存而非替代——
线程数模型对锁粒度与 worker 生命周期管理的要求差异太大，folly/tbb/Java 标准库均提供多个池实现）：

- 构造即启动：`YDynamicThreadPool(core, max, queue_capacity, policy, keep_alive, expand_threshold)`
- **自动扩容**：队列占用达到 `expand_threshold`%（默认 80%）时创建新 worker，直到 `max`
- **空闲缩容**：worker 空闲超过 `keep_alive` 自动退出，回落到 `core`（`keep_alive = 0` 不回收）
- 复用 `YSaturationPolicy` / `ThreadPoolStats`（`getStats()` 的 `total_workers` 随扩缩容实时变化）
- `shutdown / shutdownNow / awaitTermination` 与 `YTaskThreadPool` 语义一致；析构自动 shutdownNow + 回收
- 扩缩容全程任务不丢不重（5000 并发任务断言级验证）

### 7. 队列定时器 `yy::YQueueTimer`（`YTimer.h`）

- 单次 / 周期两种模式
- 可绑定回调 `TimerTask`
- 内部由 `TimerSystem` 单例管理，按时间排序的多重映射触发
- `laterWorkOnce(task, ms)`：静态便捷方法，执行一次后自动释放

### 8. 共享内存（参考 zmw/zshm 多平台 shm 设计）

- `YPosixShareMemory`：基于 `shm_open + mmap` 的命名段（Linux/QNX；Android 无 shm_open）。
  attach 方只解除映射不 unlink（只有创建方删除名字）；attach 方以实际段大小为准，只允许增长不缩段
- `YSysvShareMemory`：基于 `shmget + shmat`（Linux/Android）或 `CreateFileMapping`（Windows，以 key 派生命名）
- `YAnonymousShareMemory`：匿名段——Linux `memfd_create`、Android `ASharedMemory_create`（API < 26 自动 dlopen 兼容）、
  QNX `shm_open` 后立即 `shm_unlink`、Windows 无名文件映射；段随最后一个 fd/映射关闭由内核回收；
  跨进程用 `getFd()` + `initFromFd()` 配合 fd 传递
- `YDmaShareMemory`：DMA 段——Linux/Android 从 dma-heap 堆节点分配 dmabuf（`init(size, device)`，默认
  `/dev/dma_heap/system`，dmabuf fd 可直接交 Vulkan/EGL/V4L2/DSP 零拷贝）、QNX typed memory
  （`init(size, "/dev/mem/ram/contig-4M")`，`posix_typed_mem_open + MAP_PHYS` 物理连续内存，对端按同一 path
  各自 mmap 即共享，无需传 fd）、`initFromFd()` 接管 gralloc/AHardwareBuffer/V4L2 导出的外部 fd；Windows 不支持
- `YShmFdTransfer`：跨进程 fd 传递（AF_UNIX + SCM_RIGHTS），用于匿名段 / DMA 段这类没有全局名字的共享内存；
  地址 `"@name"` 为抽象 socket，`"/path/sock"` 为文件系统 socket
- 生命周期由调用者按 RAII 管理：析构函数与显式 `release()` 只清理本实例资源，**不注册 `CrashExit` 回调**。进程强杀/崩溃时 OS 回收映射和 fd；创建者的命名 POSIX 段 / SysV 段持久命名项按业务策略清理

### 9. 命名管道 `CFifoWrite / CFifoRead`（`YFifo.h`）

- Linux：POSIX FIFO（`mkfifo + open`）
- Windows：命名管道（`CreateNamedPipe / CreateFile`）
- 读端独立线程轮询，写端非阻塞
- 析构时发送 `@exit` 标记

### 10. 消息队列 `yy::MsgQueue`（`YMsgQueue.h`）

跨平台带边界报文 IPC，补齐 "流式（FIFO）/ 报文（消息队列）/ 零拷贝（共享内存）" 三种本机 IPC 基本形态。

**API**：

```cpp
MsgQueue q;
q.init("my_queue", /*maxMsgSize=*/4096, /*create=*/true);
q.send(data, len);        // 阻塞
q.trySend(data, len);     // 非阻塞（队列满立即 false）
q.recv(out, outCap, &got);
q.tryRecv(out, outCap, &got);
q.setCapacity(65536);     // 仅 SysV 后端可调
q.close();                // 析构自动调用
```

**后端选择（编译时 + 运行时自动回退）**：

| 平台               | 后端                           | 说明                                                                        |
| ------------------ | ------------------------------ | --------------------------------------------------------------------------- |
| Linux glibc        | POSIX mqueue 优先 → SysV 回退 | POSIX `msg_max=10` 太严时自动降级                                         |
| Android NDK bionic | 仅 SysV                        | 无 `mqueue.h`；内核 `CONFIG_SYSVIPC` 禁用时 `init()=false` + 清晰日志 |
| QNX 7.1            | 仅 POSIX mqueue                | SysV msg API 在 `__NYI` 守卫下不可编译                                    |
| Windows            | stub                           | `init()` 恒 false，不崩链接                                               |

**对比选型**：

| 方式        | 边界         | 内核缓冲                                                | 生命周期         | 跨机             |
| ----------- | ------------ | ------------------------------------------------------- | ---------------- | ---------------- |
| FIFO        | 无（字节流） | ~64KB                                                   | 随最后打开者关闭 | ❌               |
| MsgQueue    | 有（报文）   | POSIX 每队列 `maxmsg×msgsize` / SysV 全局 `msgmnb` | 创建方清理       | ❌               |
| ShareMemory | 无（零拷贝） | 无                                                      | 创建方清理       | ❌               |
| zenoh/UDS   | 有           | 内核流控                                                | —               | ✅（UDS 仅本机） |

### 11. 字符串工具 `yy::YString`（`YString.h`）

- `stringSplit` / `stringSplitChar`：按分隔符拆分
- `getFileBaseName`：取路径中的文件名
- `getSelfProcessName`：获取当前进程可执行文件名（Windows `GetModuleFileName` / Linux `/proc/self/exe`）
- `htmlEscape` / `htmlUnescape`、`xmlEscape` / `xmlUnescape`：注入转义与反转义
  （XML 会丢弃 1.0 非法控制字符，数字实体解出非法字符时整体丢弃）
- `shellQuote`：POSIX 单引号包裹（内部 `'` 写成 `'\''`，空串输出 `''`）；
  `shellEscape(str, YShellFlavor::Windows)`：cmd.exe 双引号包裹，`"` → `\"`、`%` → `%%`
- 转义只处理注入语义，与 `YEncoding.h` 的"字符集转码"是两件事，互不替代
- `YString`：SSO 优化的自研字符串类（COW 隐式共享），`YStringMatcher`：Boyer-Moore-Horspool 快速匹配

### 12. 结构体序列化宏族（按用途分族，每个宏定义一次）

结构体序列化能力按**用途**划分成若干族，**每族一个宏，每个宏对结构体定义一次**即满足该用途；各族元数据彼此独立，修饰语义互不外溢。

| 族     | 基础宏             | MEMBER 宏                 | 用途                                      | 头文件                 |
| ------ | ------------------ | ------------------------- | ----------------------------------------- | ---------------------- |
| JSON   | `YY_PACK_JSON`   | —                        | JSON 互转（可衍生 XML / YAML）            | `yy/yypack_json.h`   |
| XML    | `YY_PACK_JSON`   | —                        | XML 互转（与 JSON 共用宏声明）            | `yy/yypack_xml.h`    |
| TEXT   | `YY_PACK_TEXT`   | `YY_PACK_TEXT_MEMBER`   | 结构体 → 字符串（供代码生成器）          | `yy/yypack_text.h`   |
| PRINT  | `YY_PACK_PRINT`  | `YY_PACK_PRINT_MEMBER`  | 重载 `operator<<`，`std::cout << obj` | `yy/yypack_print.h`  |
| BUFFER | `YY_PACK_BUFFER` | `YY_PACK_BUFFER_MEMBER` | 指定内存区二进制写入 / 读取解析           | `yy/yypack_buffer.h` |
| STREAM | `YY_PACK_STREAM` | `YY_PACK_STREAM_MEMBER` | 流式二进制序列化（可落文件）              | `yy/yypack_stream.h` |

非 JSON 族每族提供**两个二选一**的宏，生成完全相同的 traits（同一类型只能用其中一个）：

```cpp
// 基础宏：全部成员常规，裸写成员名
YY_PACK_PRINT( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义，必须列全全部成员
YY_PACK_PRINT_MEMBER( DeviceConfig,
                      C( fmtPrice, price ),   // 定制的写 C 组
                      O( id, name, channels ) );  // 其余写 O 组
```

```cpp
#include "yy/yypack_json.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};

// 一次声明：JSON 编解码（不依赖 YY_PACK_REFLECT）
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),       // 空字符串省略
              M(serial),            // 缺失则抛异常
              X(F(SL), channels) ); // pretty 时数组单行

DeviceConfig cfg { 1, "cam0", "SN-ABC", { 1, 2, 3 } };
std::string text = yypack::json_pack::encode( cfg, 4, ' ' ); // 4 空格缩进

DeviceConfig out;
std::string  err;
bool ok = yypack::json_pack::decode( text, out, &err );      // 非抛式：false + err
```

- **各族分组语法互相独立**：JSON 族的 `O / M / X / A / AF / I / B / C / E` 与 FLAG（`OE / EN / M / SL`）**只在 JSON 族内有效**；TEXT / PRINT / BUFFER / STREAM 族的 MEMBER 宏只认自己的 `O(...)` 与 `C(...)`；
- **XML 后端**（`yypack_xml.h`）：与 JSON 共用 `YY_PACK_JSON` 宏声明，`yypack::xml_pack::encode(val, root)` 单根、`decode(text, out, &err)` 非抛式；FLAG 含 `ATTR`（属性）/ `XML_CONTENT`（文本内容）/ `xml:vl@elem`（数组元素标签）/ `sbs`（平铺）/ `cdata` 别名；
- **第三方容器扩展**：`yy/yypack_fields.h` 提供 `YY_PACK_AS_SEQUENCE` / `YY_PACK_AS_ASSOC` / `YY_PACK_AS_TEXT` / `YY_PACK_AS_BYTES` 四个宏，把 Qt 的 `QList` / `QMap` / `QString` / `QByteArray` 等类容器接入序列化（yytools 本身不依赖 Qt，宏只生成 trait 特化）；
- **各族的成员自定义处理**：TEXT / PRINT 族用 `C( func, member )`（`std::string func(const MemberType&, const char*)`）；BUFFER / STREAM 族用 `C( encFunc, decFunc, member )`（`bool func(yy::DataStream&, ...)`）；
- JSON 族支持 `O / M / X / A / AF / I / B / C / E` 分组，FLAG 支持 `OE / M / EN / SL`；也支持第三方结构体（如 `timeval`）类外声明；
- 便捷 API：`yypack::json_pack::encode(val, indentCount = -1, indentChar = ' ')`、`decode(text, val, &err)`、`decode_file(file, val, &err)`；
- 宏须在**全局命名空间**调用；嵌套结构体需各自声明对应族的宏；每族最多 30 个成员；
- **完整用法见 [`docs/yypack宏使用指南.md`](docs/yypack宏使用指南.md)**；
- 独立版通用序列化位于 `standalone/serialize.h`（原 `serialize.h`，保持 C++03~C++20 多标准兼容与单文件独立）。

### 13. 结构体打印（`yypack_struct_str.h`）

纯 C++17 实现，依赖 `YY_PACK_STRUCT_STR` 声明：

```cpp
#include "yy/yypack_struct_str.h"

struct Person { int id; std::string name; float score; };
YY_PACK_STRUCT_STR( Person, id, name, score );

Person p { 1, "John Doe", 95.5F };
std::string txt;
YY_STRUCT_STR( p, txt );                       // 等价于 yy::structToStr(p, "p")
std::string txt2 = yy::structToStr( p, "p" );
```

- 支持嵌套结构体、结构体数组、C 数值数组与第三方结构体；浮点标量固定 4 位小数，char 按整数输出；
- 独立版打印工具位于 `standalone/struct_out_str.h`（原 `struct_out_str.h`，保持原兼容行为：C++20 完整输出，C++17 no-op）。

### 14. 多叉树 `YTreeNode<Key, Value>`（`YTree.h`）

- `shared_ptr` 节点管理
- 提供前序遍历迭代器，可直接 `for (auto node : *root)`

### 15. 无锁三缓冲 `TripleBuffer<T>`（`YTripleBuffer.h`）

- 三个预分配缓冲：写缓冲 / 空闲缓冲 / 读缓冲
- 通过 `atomic` 交换指针完成读写切换，零锁竞争
- 适合"写线程高频更新、读线程按需取最新"的场景

### 16. 版本比较 `yy::YVersion`（`YVersion.h`）

- 支持 `major.minor.patch.build` 四段版本
- 重载 `< > ==`，便于比较

### 17. 退出清理回调 `CrashExit` 与内部资源释放（`crash_exit.h` / `YLibraryGuard.h`）

- `CrashExit` 是普通静态生命周期对象管理的**正常退出外部清理回调表**，自身不泄漏堆对象，也不负责释放库内工具类或用户 `new` 出来的对象。
- `regeditSigalWork(handle, task)` 为兼容保留旧名，但现在只注册**正常退出 `atexit` 阶段**的清理回调；同一 `handle` 重复注册忽略。回调真正按注册顺序执行，只执行一次，回调内注销不会死锁。库内日志和共享内存均不再使用它。
- 正常退出（`main` 返回或 `exit`）由库内统一注册的单个 `atexit` 协调器执行：外部清理回调 → 停并 join 定时器 → 停并回收默认池 → 排空并 join 日志 worker、释放文件日志与智能指针快照。对象在这些回调运行时尚未析构。
- **异常信号路径绝不执行 `ExitTask` 任务表，也不释放用户对象。** 内建异常信号 handler 在尽力打印诊断后显式调用 `yy::releaseInternalResources(SignalHandler)` 并以 `_Exit` 结束，不再调用 `exit()` 触发完整全局析构。应用自定义信号 handler 时由程序员显式调用同一个函数：

```cpp
#include <cstdlib>
#include "yy/YLibraryGuard.h"

void mySignalHandler( int sig )
{
    // 只管理 yytools 内部静态资源状态；不执行用户回调，不释放用户对象。
    yy::releaseInternalResources( yy::InternalReleaseMode::SignalHandler );
    std::_Exit( 128 + sig );  // 进程终止后由 OS 回收未析构的内存/fd/映射
}
```

- 信号处理器中的 `SignalHandler` 模式只做 lock-free 原子状态收敛，不加锁、不 `join`、不 `delete`；若进程未立即终止而之后走到正常清理，`releaseInternalResources(Normal)` 会幂等完成真正的唤醒、`join` 和物理释放。

### 18. 进程内消息总线 `yy::YMessageBus`（`YMessageBus.h`）

设计参照 nng / nanomsg / zenoh：调用者只面对一个 `YMessageBus` 主对象，订阅写回调即可，句柄析构自动退订。

```cpp
#include "yy/YMessageBus.h"

yy::YMessageBus::Options opts;
opts.workers = 2;                       // 工作线程数（复用 YTaskThreadPool）
yy::YMessageBus bus( opts );             // 主对象，可创建多个，互相隔离

// 订阅：回调在工作线程异步执行，句柄析构 / reset() 即退订
auto sub = bus.subscribe<int>( "sensor", []( std::shared_ptr<const int> v ) {
    // 处理 *v ...
} );

bus.emplace<int>( "sensor", 42 );       // 就地构造并发布
bus.publish( "sensor", std::make_shared<const int>( 43 ) );  // 零拷贝发布

bus.unsubscribe( sub );                 // 退订单个订阅（等价于 sub.reset()）
bus.unsubscribe( "sensor" );            // 按 topic 批量退订，返回注销的订阅数

bus.close();                            // 排空在途任务后停止（析构自动调用）
```

核心保证：

- **线程安全、可重入**：所有公开 API 可在任意线程调用，回调内可以再发布、再订阅、退订
- **每订阅串行 FIFO**：同一订阅的回调按发布顺序串行执行（strand）；不同订阅可并行
- **零拷贝扇出**：消息本体为 `shared_ptr<const void>` + `type_index`，同一 topic 的所有订阅者共享同一份数据
- **类型安全**：类型不匹配的订阅不触发回调，只累加 `mismatch` 计数
- **异常隔离**：回调异常在边界截获，只累加 `callback_errors`，不影响其他订阅
- **背压丢弃**：每订阅待处理队列有界（`Options::queue_capacity`），满时按 `Overflow::DropOldest / DropNewest` 丢弃（不提供 Block，避免回调内重入死锁）

配置与统计：

- `Options`：`workers`（工作线程数，默认 1）、`queue_capacity`（每订阅队列上限，默认 1024）、`overflow`（丢弃策略，默认 DropOldest）
- `Stats`：`published / delivered / no_subscriber / type_mismatch / callback_errors / dropped`，经 `bus.stats()` 获取快照
- `YSubscription`：RAII 句柄，可移动不可复制；`mismatchCount()` 查询本订阅类型不匹配次数

退订方式（均幂等、线程安全，可在回调内调用）：

- 句柄 `reset()` / 析构：RAII 自动退订
- `bus.unsubscribe( sub )`：按句柄退订，与 `subscribe` 对称的便捷入口
- `bus.unsubscribe( topic )`：按 topic 批量退订全部订阅，无需逐个跟踪句柄；退订后对应句柄仍非空但不再接收消息，其 `reset()`/析构依然安全

生命周期约定：

- `YSubscription` 句柄可安全地比 `YMessageBus` 活得久（内部 `weak_ptr` 兜底）
- `close()` / 析构会排空在途任务并停止工作线程，幂等；**不可在工作线程的回调内调用**
- `close()` 与 `publish()` 并发调用时，边界消息可能被丢弃

#### 帧池：定长帧的自动复用（`YFramePool.h`）

算法流里帧结构固定、每帧尺寸固定，若每帧 `make_shared` 就是高频「申请 + 释放」。Bus 按类型持有一个 `YFramePool<T>`：槽位地址终身稳定，引用归零后就地回收复用（不跑析构），`std::vector` / `cv::Mat` 等成员的 capacity 跨帧保留。

`YFramePool<T>` 自 T-18 起是 `yy::YObjectPool<T>`（`YObjectPool.h`，通用对象池：RAII 句柄 `YHandle`、池满回退堆分配、`reset()` 定制点、统计）的薄封装；任意类型需要同款复用语义时直接用 `YObjectPool<T>`，热点无锁场景用 `YLockFreeQueue.h` 的 `yy::YLockFreePool<T>`。

```cpp
yy::YMessageBus::Options opts;
opts.queue_capacity = 2;          // 实时链路建议 1~2，配合 DropOldest 天然「只处理最新帧」
opts.pool_capacity = 32;          // 0 = 自动按 queue_capacity 推算
opts.enable_frame_pool = true;    // false 则 acquire / emplace 完全退回 make_shared
yy::YMessageBus bus( opts );

// 形态 A（默认，API 零破坏）：取池帧，返回普通 shared_ptr，回调签名不变
auto f = bus.acquire<ImageFrame>();
f->id = 1;
bus.publish( "raw", std::shared_ptr<const ImageFrame>( std::move( f ) ) );
// bus.emplace<ImageFrame>( "raw", ... ) 同样自动走池，调用方无感

// 形态 B（热点单跳，稳态 0 分配）：自研侵入式计数句柄，不申请控制块
auto g = bus.acquireFrame<ImageFrame>();
g.writable().id = 2;                     // 仅发布前使用（内部断言 ref==1）
bus.publish( "raw", std::move( g ) );    // publish( topic, Frame<T> ) 重载
auto sub = bus.subscribeFrame<ImageFrame>( "raw", []( ImageFrame h ) {
    // h->id 只读视图；拷贝仅原子 +1，最后一次析构才归池
} );

auto ps = bus.poolStats<ImageFrame>();  // capacity / slots / inUse / recycled / fallback
```

回收定制点（编译期探测，无需注册）：

1. `T::reset()` —— 最优，就地清空，容器 capacity 保留
2. `*p = T{}` —— 无 `reset()` 但可默认构造 + 可赋值，同样不跑析构
3. 析构 + placement new —— 兜底，复用槽位内存但不保留成员 buffer

语义与边界：

- **发布即移交**：`acquire` 得到的可变帧发布后不得再改写（多个订阅者共享同一 const 视图）；publish 后 `reset()` 本地引用只是让它尽早归池，晚归不会出错
- 回收点 = 最后一个引用消失（含各订阅待处理队列里的副本），因此不会出现帧内容被下一帧覆盖的撕裂
- 池满时：形态 A 回退普通堆分配，形态 B 扩槽位并永久保留（上限 4096），两者均计入 `pool_fallback`；既不阻塞也不丢帧，最坏退化为改造前的行为
- `pool_fallback` 持续大于 0 说明在途帧数超过 `pool_capacity`，据此调大容量即可
- 析构顺序安全：回收 deleter / `Frame<T>` 持有池的强引用，池内存存活到最后一帧释放
- 形态不匹配（池化帧发布给 `subscribe<T>` 的 shared_ptr 订阅者，或反之）复用既有 `type_mismatch` 通道，不触发回调
- 极限微基准（单线程、空载荷、帧间隔 0）下加锁空闲栈未必比 glibc tcache 更快；池的收益是**每帧分配次数 2 → 1 → 0、内存高水位恒定、内部 buffer 跨帧复用、无分配器抖动与碎片**，见 `demo/demo_message_bus.cpp` Test 6

### 19. 循环任务队列 `yy::YLoopTaskQueue`（`YLoopTaskQueue.h`）

`YTaskThreadPool` 的任务执行一次即移除；`YLoopTaskQueue` 的任务注册后**常驻**，由一个专用循环线程按注册顺序反复轮询执行，适合心跳、周期采集、轮询检查等需要一直执行的场景。

```cpp
#include "yy/YLoopTaskQueue.h"

yy::YLoopTaskQueue queue;                       // 每圈最小休眠 1ms（可构造时指定）
auto hb   = queue.addTask( [] { /* 心跳 */ }, 200 );  // 最小间隔 200ms
auto tick = queue.addTask( [] { /* 快速任务 */ } );   // 间隔 0 = 每圈都执行

queue.start();

queue.removeTask( tick );                       // 运行中动态移除，返回是否找到
queue.stop();                                   // 跑完当前任务后退出（析构自动调用）
```

核心语义：

- **单线程轮询**：任务间天然串行，单个慢任务会拖慢整圈；需要并行隔离时用 `YQueueTimer` + 线程池
- **每任务独立间隔**：`intervalms` 为两次执行的最小间隔；执行耗时超过间隔时下一圈立即执行，不补发积压
- **动态增删**：`addTask` / `removeTask` 线程安全，可在任务回调内调用（含自删除）；正在执行的任务当次跑完，之后不再执行
- **异常隔离**：任务异常在边界截获，只累加 `errors`，不影响其他任务
- **统计**：`stats()` 返回 `executed`（成功执行次数）/ `errors`（异常次数）快照

与相近模块的分工：

| 模块               | 定位                                                 |
| ------------------ | ---------------------------------------------------- |
| `YTaskThreadPool` | 一次性任务，执行完即移除，多线程并行                 |
| `YQueueTimer`     | 每任务一个对象、独立计时，到期投递到线程池（可并行） |
| `YLoopTaskQueue`  | 集中注册常驻任务，单线程串行轮询，按 id 动态增删     |

生命周期约定：

- 构造后不自动启动，需 `start()`；`start()` / `stop()` 均幂等，`stop()` 后可再次 `start()`
- `stop()` / 析构会等待当前任务执行完成后退出；**不可在任务回调内调用**（会 join 自身）

### 20. 信号槽 `yy::YSignal` / `yy::YReceiver`（`YSignalSlot.h`）

纯头文件的轻量信号槽（C++17 及以上），不依赖 Qt / Boost，线程投递复用 `YTaskThreadPool`。

```cpp
#include "yy/YSignalSlot.h"

yy::YSignal<int, std::string> sig;
auto conn = sig.connect( []( int ) { /* 直连 */ } );                 // Auto：未绑定队列时同步
sig.connect( &obj, &Obj::onValue, yy::YConnectionType::Queued );      // 默认线程池异步
sig.emit( 1, "hi" );
conn.disconnect();
```

- 连接类型：`YConnectionType::Direct`（同步）、`Queued`（异步）、`BlockingQueued`（异步并等待槽完成）、`Auto`（绑定队列时异步，否则同步）。
- 队列选择优先级：`connect` 显式线程池 > `YReceiver` 绑定队列 > `YTaskThreadPool::getDefaultQueue()`；队列已停止时退化为 Direct。
- `YReceiver` 析构时释放存活令牌，emit 与排队任务执行前均跳过其槽并自动清理连接；`YConnection` 可显式 `disconnect()`（析构不自动断连）。
- 槽参数可少于信号参数（取前 N 个），不兼容类型编译期报错。
- emit 先拷贝连接快照再调用，槽内 connect / disconnect 不死锁；公开方法线程安全。
- 槽函数对象按值复制，内部可变状态不跨 emit 累积（需共享状态请捕获 `shared_ptr`）；`BlockingQueued` 槽异常传播到 emit 调用线程，`Queued` 槽异常由线程池兜底。
- `BlockingQueued` 在槽所属线程池的工作线程内 emit 会死锁，需使用方规避。

### 21. 库生命周期保护 `yy::LibraryGuard`（`YLibraryGuard.h`）

在 `main` 栈上创建一个实例即可完成库的初始化与释放，调用时机随作用域自动确定：

```cpp
int main()
{
    yy::LibraryGuard guard;  // 构造 = 初始化库公共资源
    ...
    return 0;                // 析构 = 按确定顺序释放
}
```

- 构造（init）：增加内部服务引用计数；首个实例应用默认日志配置并预启动默认线程池，嵌套实例不改运行状态。
- 析构（shutdown，按引用计数幂等）：只有最后一个实例析构才按固定顺序停机——停并同步 join 定时器 → 停止并 join 默认池 worker、清空剩余任务 → 排空并 join 异步日志 worker → 释放文件日志状态与用户回调/pattern 快照。默认池壳在进程正常退出时由运行时释放。
- 所有 `LibraryGuard` 析构后，默认池处于停止态：`pushBack` 返回 `false`、`pushFront` 不入队（`commit` 保持同步执行）；再次构造 `LibraryGuard` 会重新启动服务。
- 不创建 `LibraryGuard` 时，资源按需惰性创建，由统一的 `atexit` 协调器在正常退出时完整释放，**不再有意泄漏**。普通上下文也可显式调用 `yy::releaseInternalResources(yy::InternalReleaseMode::Normal)` 主动停机（注意它只管理库内静态服务，不执行 `CrashExit` 外部任务）。

### 22. 递归遍历与通配符 `yy::fs::walkDir` / `glob`（`YFsExt.h`）

补齐 `YFs.h` 只有单层 `dir` 迭代的短板，提供递归遍历与 fnmatch 风格匹配。

```cpp
#include "yy/YFsExt.h"

// 递归遍历：深度优先，回调每个条目
yy::fs::WalkOptions opt;
opt.skipHidden = true;
opt.maxDepth   = 3;
yy::fs::walkDir( "/var/log", []( const std::string& path,
                                const std::string& name,
                                bool isDir, int depth ) {
    std::printf( "%*s%s\n", depth * 2, "", name.c_str() );
}, opt );

// 通配符查找："**" 跨目录，"*" 不跨 '/'
auto files = yy::fs::glob( "/project/**/*.cpp" );   // 返回已排序的路径列表

// 独立的模式匹配
yy::fs::matchPattern( "report_2024.csv", "report_*.csv" );  // true
```

- `walkDir` 通过回调返回条目总数（失败为 0）；`WalkOptions` 可控制是否跟随符号链接、
  是否包含目录 / 文件、最大深度、是否跳过隐藏项（以 `.` 开头）。
- `glob` 的 pattern 按最后一个 `/` 拆分为"目录前缀 + 文件名模式"；文件名模式含 `**` 时
  退化为对前缀目录做递归遍历再逐个匹配。
- 遍历不跟随符号链接进入子目录（避免环路），`followSymlinks` 可显式开启。

### 23. 目录递归复制与文件权限（`YFsExt.h`）

```cpp
#include "yy/YFsExt.h"

// 递归复制目录树（dst 不存在会自动创建）
yy::fs::copyTree( "/data/src", "/data/dst", /*overwrite=*/true );

// 权限设置与检测
yy::fs::chmod( "/data/app.sh", 0755 );
bool can = yy::fs::access( "/data/app.sh", yy::fs::YAccessMode::Execute );

// 读取权限位（StatInfo::mode，POSIX 风格 0777）
auto info = yy::fs::getInfo( "/data/app.sh" );
std::printf( "%s\n", yy::fs::modeToString( info.mode ).c_str() );  // rwxr-xr-x
```

- `copyTree` 递归创建子目录并复制文件内容；`overwrite=false` 时保留已存在的目标文件。
- 复制过程**不跟随符号链接**（链接按普通文件处理），避免复制出环路。
- `chmod` 在 POSIX 用 `chmod(2)`，Windows 用 `_chmod`（仅读写属性可映射）。
- `access` 在 POSIX 用 `access(2)`；Windows 的 `_access` 不支持执行位，
  故 `YAccessMode::Execute` 在 Windows 上恒为 false 并记录日志。
- `StatInfo::mode` 为 POSIX 权限位；Windows 上由只读 / 可写属性映射为 0400 / 0200。

### 24. 内存映射文件 `yy::YMappedFile`（`YMappedFile.h`）

大文件零拷贝读、共享配置映射的 RAII 封装，析构自动 `munmap` / `UnmapViewOfFile`。

```cpp
#include "yy/YMappedFile.h"

yy::YMappedFile mf;
if ( mf.open( "config.bin", 4096, /*writable=*/true ) )
{
    std::memcpy( mf.data(), payload, payload_size );
    mf.flush();                       // 刷回磁盘
}
// 析构自动解除映射并关闭句柄
```

- 只读：`open( path )`；读写：`open( path, size, writable )`，写映射会先把文件扩展到 `size`。
- 支持移动构造 / 移动赋值（移动后源对象失效），禁止拷贝。
- POSIX 用 `open` + `mmap`，Windows 用 `CreateFileMapping` + `MapViewOfFile`；
  QNX / Android 走 POSIX 分支（bionic 提供 `sys/mman.h`）。
- `flush()` 走 `msync(MS_SYNC)` / `FlushViewOfFile`，仅写映射有效。

### 25. 内存 / 磁盘 / 标准路径（`YSysInfo.h`）

```cpp
#include "yy/YSysInfo.h"

// 内存信息（总量 / 可用 / 空闲 / 进程 RSS / swap）
auto mem = yy::os::memInfo();
std::printf( "total=%.2f GiB rss=%.2f MiB\n",
             mem.totalBytes / 1073741824.0,
             mem.rssBytes / 1048576.0 );

// 指定路径所在卷的剩余空间
auto disk = yy::os::diskFree( "/var" );

// 标准路径定位（QStandardPaths 风格）
std::string cfg = yy::os::stdPath( yy::os::YStdPath::ConfigDir );
```

| 能力         | Linux / Android                             | Windows                            | QNX                                  |
| ------------ | ------------------------------------------- | ---------------------------------- | ------------------------------------ |
| `memInfo`  | `sysinfo()` + `/proc/self/statm` 取 RSS | `GlobalMemoryStatusEx`           | 解析 `/proc/meminfo`，不可用时置 0 |
| `diskFree` | `statvfs`（区分 free / available）        | `GetDiskFreeSpaceExW`            | `statvfs`                          |
| `stdPath`  | XDG 变量（`XDG_CONFIG_HOME` 等）          | `%APPDATA%` / `%LOCALAPPDATA%` | XDG 变量，RuntimeDir 回退 `/tmp`   |

- Android 上建议由宿主注入 `YY_ANDROID_APP_HOME` 环境变量指向应用私有目录；
  未设置时回退到 `/data/local/tmp/yytools_<exeName>` 下的子目录。

### 26. 守护进程化 `yy::YDaemon::daemonize`（`YDaemon.h`）

```cpp
#include "yy/YDaemon.h"

yy::YDaemonOptions opt;
opt.workingDir = "/var/lib/myapp";
opt.pidFile    = "/var/run/myapp.pid";
if ( yy::YDaemon::daemonize( opt ) )
{
    // 已在守护进程中，stdin/stdout/stderr 已重定向到 /dev/null
}
```

- POSIX 流程：`fork` → 父进程 `_exit(0)` → `setsid` → 再 `fork` → 孙进程继续，
  彻底脱离控制终端；随后按需 `chdir` / `umask`，并把 0/1/2 重定向到 `/dev/null`。
- `keepStdio = true` 时保留 stdio（便于调试与日志外发）。
- `workingDir` 与 `pidFile` 会在 `chdir` 之前被绝对化，避免切换目录后写到错误位置。
- Windows 不支持，返回 false 并提示改用服务控制管理器。

### 27. CSV 读写 `yy::YCsv::csvRead` / `csvWrite`（`YCsv.h`）

```cpp
#include "yy/YCsv.h"

std::vector<yy::CsvRow> rows;
yy::YCsv::csvRead( "data.csv", rows, /*header=*/true );

yy::YCsv::csvWrite( "out.csv", rows, { "名称", "描述" } );
```

- 正确处理引号包裹字段、双引号转义（`""`）、**引号字段内的换行**、CRLF 与 LF 两种换行。
- 写入时按需自动加引号并转义双引号；行尾多余逗号产生的空字段会被保留。
- `csvParseLine` 单独解析一行文本，便于处理流式数据。

### 28. LRU / TTL 缓存 `yy::YLruCache` / `yy::YTtlCache`（`YCache.h`）

纯头文件模板，不占用堆外资源，适合设备状态缓存、会话表、限频表。

```cpp
#include "yy/YCache.h"

yy::YLruCache<std::string, int> lru( 100 );   // 容量 100，满了淘汰最久未使用
lru.put( "a", 1 );
if ( int* v = lru.get( "a" ) ) { /* 命中并提升为最近使用 */ }

yy::YTtlCache<std::string, int> ttl( std::chrono::milliseconds( 500 ) );
ttl.put( "k", 1 );
ttl.purgeExpired();                          // 主动清扫过期项
```

- `YLruCache` 内部为 `std::list` + `std::unordered_map`，`get` 命中即提升为最近使用；
  `setCapacity` 缩容时淘汰多余项；`forEach` 按"最近使用 → 最久未使用"顺序遍历。
- `YTtlCache` 采用惰性过期：访问时判定过期并顺手删除，另提供 `purgeExpired()` 主动清扫。
- **两者均非线程安全**，多线程使用需外部加锁。

### 29. 令牌桶限流器 `yy::YTokenBucket`（`YRateLimit.h`）

```cpp
#include "yy/YRateLimit.h"

yy::YTokenBucket bucket( 100.0 /* 每秒 100 个令牌 */, 200.0 /* 桶容量=最大突发量 */ );
if ( bucket.tryAcquire() ) { /* 处理请求 */ }
bucket.acquire();   // 阻塞等待直到取到令牌
```

- `rate` 决定令牌补充速度，`capacity` 限制突发量；`rate <= 0` 时一律拒绝。
- **内部加锁，线程安全**；`available()` 返回当前可用令牌数。

### 30. AES 加密 `yy::YAes::aesEncryptBlock` / `aesCtrCrypt`（`YAes.h`）

自研 AES 实现（FIPS-197），**不引入任何第三方密码库**。

```cpp
#include "yy/YAes.h"

uint8_t key[ 32 ] = { /* ... */ };
uint8_t iv[ 16 ];
yy::YAes::aesRandomIv( iv );                    // 随机 IV

uint8_t out[ 16 ];
yy::YAes::aesEncryptBlock( key, sizeof( key ), plain, out );   // 单块 ECB（仅供自测）

// 流式 CTR 模式：同一 key+iv 必得同一密文，iv 不得对同一 key 重复使用
yy::YAes::aesCtrCrypt( key, sizeof( key ), iv, in, inLen, out );
```

- 支持 AES-128 / 192 / 256，完整实现 KeyExpansion 与正逆变换；
  正确性由 **FIPS-197 官方测试向量**保证（见 `demo/demo_aes.cpp`）。
- 提供 CTR 与 CFB 两种流式模式；密钥与 IV 不会写入任何日志。

### 31. 整文件加解密 `yy::YFileCipher`（`YFileCipher.h`）

固定分段（默认 64KB）流式处理，内存占用不随文件大小增长，文件内置 SHA256 完整性校验。

```cpp
yy::FileCipherOptions opt;
opt.key          = "my-key";
opt.segment_size = 64 * 1024;
std::string err;
yy::YFileCipher::encrypt( "plain.bin", "cipher.bin", opt, &err );
yy::YFileCipher::decrypt( "cipher.bin", "out.bin", opt, &err );
```

- **内建算法为 AES-256-CTR**（密钥由 `SHA256(key)` 派生），
  每次加密生成随机 IV 并写入文件头 —— 相同密钥加密相同明文会得到不同密文。
- 每段的 CTR 计数器起点由 `SHA256(IV || 段序号)` 派生：段间 keystream 相互独立，
  段内按标准 CTR 连续递增。
- 文件格式（magic `YYFC2`，头 66 字节）：`magic(6) | segment_size(4) | 原始长度(8) | SHA256(32) | IV(16)`。
- 旧格式 `YYFC1`（头 50 字节，密钥流 XOR 占位算法）**仍可解密**，便于读取历史文件。
- 也可通过 `YFileCipherOptions::cipher` 注入自定义 `YStreamCipher` 实现。

### 32. 文件系统监听 `yy::YFileSystemWatcher`（`YFileSystemWatcher.h`）

```cpp
#include "yy/YFileSystemWatcher.h"

yy::YFileSystemWatcher watcher;
watcher.setCallback( []( yy::YFsEvent event, const std::string& path ) {
    std::printf( "[%d] %s\n", static_cast<int>( event ), path.c_str() );
} );
watcher.addPath( "/data/watch" );     // 目录会递归监听其子目录
watcher.start();
watcher.poll( 1000 );                  // 非阻塞等一批事件
// 或 watcher.run();                   // 阻塞直到 stop()
```

- Linux / Android 用 `inotify`（`IN_CREATE|IN_DELETE|IN_MODIFY|IN_MOVED_*|IN_ATTRIB`），
  目录会递归为每个子目录注册 watch。
- `poll( timeoutMs )` 非阻塞等待一批事件并返回处理条数，适合集成进已有事件循环；
  `run()` 则阻塞运行直到 `stop()`。
- 回调在调用 `poll` / `run` 的线程上**同步触发**（不额外创建后台线程）。
- Windows 优先 `ReadDirectoryChangesW` + `OVERLAPPED`（递归子树、缓冲区拼包、路径还原），
  打开 / 投递失败时自动**回落到轮询**而非 `start()` 失败；poll 间隔经 `setPollIntervalMs()` 配置。
- QNX / 其余无 inotify 平台走**轮询实现**（readdir + mtime/size 比对，rename 合并为 delete+create），
  `start()` 返回 true；轮询实现同样服务于 Windows 的降级路径。

### 33. Base64url / Base32（`YBase64.h`）

```cpp
const std::string u = yy::base64UrlEncode( data, len );  // '-' / '_'，默认无填充
const std::string b = yy::base32Encode( data, len );     // A-Z2-7，默认 '=' 填充
std::string raw;
yy::base64UrlDecode( u, raw );
yy::base32Decode( b, raw );
```

- 与 RFC 4648 §5 / §6 官方向量逐条比对通过；编解码往返一致。
- 解码均为严格模式：校验字母表、填充布局与长度，base32 还要求尾部填充位为 0。
- `base64UrlDecode` 同时接受 url 字母表与标准字母表；`base32Decode` 忽略大小写。
- 扩容自既有 `YBase64.h`，未新建类，风格与 `base64Encode/base64Decode` 一致。

### 34. 非加密哈希 `YHashFast.h`

```cpp
uint32_t h32 = yy::xxHash32( data, len );            // 空串 seed=0 -> 0x02CC5D05
uint64_t h64 = yy::xxHash64( data, len );            // 空串 seed=0 -> 0xEF46DB3751D8E999
uint32_t m32 = yy::murmurHash3_x86_32( data, len );
uint64_t m1, m2;
yy::murmurHash3_x64_128( data, len, 0, m1, m2 );

yy::YXxHash64 streaming;                             // 流式，结果与一次性恒等
streaming.update( chunk1, n1 );
streaming.update( chunk2, n2 );
h64 = streaming.digest();
```

- 纯头文件、无第三方依赖；按 little-endian 读取，大端平台结果同样正确。
- `YXxHash32/YXxHash64` 提供 `update/digest/reset`，`digest()` 不改变状态、可重复调用。
- 语义为**非加密**哈希（哈希表 / 分片 / 一致性哈希 / 幂等键），完整性校验请用 `YHash.h`。
- PC 单线程 64MB 实测：xxHash32 ≈ 2.5 GB/s、xxHash64 ≈ 6.2 GB/s、MurmurHash3-32 ≈ 1.8 GB/s。

### 35. 枚举 ↔ 字符串 `YY_ENUM_DEFINE`（`YEnumStr.h`）

```cpp
YY_ENUM_DEFINE( Color, (Red, 1), (Green, 2), (Blue, 3) )

yy::enumToString( Color::Red );          // "Red"
yy::stringToEnum<Color>( "Green" );      // std::optional<Color>
yy::enumFromString( "Blue", out );       // bool 版，失败不改 out
yy::enumCount<Color>();                  // 3
```

- 一条宏同时生成 `enum class Color { ... }` 与 `yy::EnumTraits<Color>` 全特化。
- 映射表放在内联成员函数的静态数组里，多个编译单元共享同一份，无 ODR 冲突。
- 未注册值 `enumToString` 返回 `""`、`stringToEnum` 返回 `nullopt`，全程不抛异常。
- 条目最多 32 个；名字区分大小写；未用宏注册的枚举直接调用会编译失败（避免静默空串）。

### 36. 进程判活 / 进程列表 / 子进程环境（`YOs.h` / `YProcess.h`）

```cpp
const bool alive = yy::os::isProcessAlive( pid );   // 僵尸进程按"已退出"处理
for ( const auto& e : yy::os::listProcesses() )      // pid / ppid / name / cmdline
{
    std::printf( "%lld %s\n", (long long)e.pid, e.cmdline.c_str() );
}

yy::YProcess p;
p.setEnvironment( { { "FOO", "bar" } } );  // 只影响子进程，父进程环境不变
p.clearEnvironment();                      // 等价 env -i（只保留显式设置项）
p.setWorkingDir( "/tmp" );
p.startDetached( "sh", { "-c", "sleep 1; do-something" } );  // double-fork + setsid
```

- POSIX 用 `kill(pid,0)` + `/proc/<pid>/{stat,cmdline}`；Windows 用 `OpenProcess` +
  `CreateToolhelp32Snapshot` + `QueryFullProcessImageNameA`；QNX 仅依赖 `/proc`。
- `startDetached` 在 POSIX 走 double-fork（孙进程由 init 收养，不产生僵尸），
  Windows 用 `DETACHED_PROCESS`；因不等待，**exec 失败无法回报**，返回 true 仅代表派生成功。

### 37. 读写锁 / 计数信号量（`YSync.h`）

```cpp
yy::YReadWriteLock lock;
{
    auto guard = lock.readLock();     // RAII 读锁守卫（析构自动解锁）
    // ... 多个读线程可同时进入
}
{
    auto guard = lock.writeLock();    // RAII 写锁守卫（写者独占）
    // ...
}
lock.tryLockReadFor( 120 );           // 带超时获取读锁（std::shared_mutex 没有的能力）

yy::YSemaphore sem( 3 );               // 3 个资源令牌
sem.acquire();                        // 阻塞获取
sem.acquireFor( 500 );                // 带超时获取
sem.release();                        // 归还一个
```

- 底层复用 `std::shared_timed_mutex`（**不是** `std::shared_mutex` —— 后者没有超时获取），
  不自研读写锁算法，因此不保证写者优先。
- `yy::YSemaphore` 因 C++17 基线没有 `std::counting_semaphore`（C++20 才有），
  用 `mutex + condition_variable` 实现。
- **陷阱**：POSIX 规定「已持写锁的线程再取同锁的读锁」是错误用法（EDEADLK），
  在 Linux 上表现为立即失败且耗时 0ms，而非等待超时。

### 38. 双缓冲（`YDoubleBuffer.h`）

```cpp
yy::DoubleBuffer<Frame> buf;
// 写线程
Frame* w = buf.acquireForWrite();    // 阻塞直到写槽可安全使用
w->score = 0.9;
buf.commit();                        // 发布（会等上一帧被读完）
// 读线程
const Frame* r = buf.acquireForRead();  // 阻塞直到有新帧
use( *r );
buf.release();
```

- **与 `yy::TripleBuffer` 语义不同，不是替代关系**：
  `TripleBuffer` 取最新（连写两帧时中间帧被丢弃）、写者永不阻塞；
  `DoubleBuffer` **不丢帧**（写者提交前等读者用完上一帧）、读写可流水线重叠。
- 适用：渲染/预览用 `TripleBuffer`，逐帧消费/录像用 `DoubleBuffer`。

### 39. 平台标识信息（`YSysInfo.h` 的 `yy::YSysInfo`）

```cpp
yy::YSysInfo::kernelType();             // "linux" / "windows" / "macos" / "qnx" / "android"
yy::YSysInfo::kernelVersion();          // "7.0.0-44-generic"
yy::YSysInfo::productType();            // 同上，但 Android 单独归类
yy::YSysInfo::productVersion();         // "22.04"
yy::YSysInfo::prettyProductName();      // "Linux Mint 22.3"
yy::YSysInfo::machineUniqueId();        // /etc/machine-id / 注册表 MachineGuid
yy::YSysInfo::hostName();
yy::YSysInfo::currentCpuArchitecture(); // "x86_64" / "arm64"
yy::YSysInfo::buildAbi();               // "linux-gnu" / "windows-msvc"
```

- 补的是库内原本完全空白的「平台身份」信息（原有 `YOs.h` / `YSysInfo.h` 给的是资源数值）。
- Linux 读 `/etc/os-release`；Android 用编译期 API 级别；Windows 读注册表 `MachineGuid`。

### 40. 二进制数据流（`yypack_data_stream.h`）

```cpp
yy::DataStream ds;
ds.setByteOrder( yy::ByteOrder::LittleEndian );
ds.writeHeader();                    // magic + 版本 + 字节序

ds << name << id << score;           // 连续写入多个对象
std::vector<int>    v { 1, 2, 3 };
std::map<std::string, std::vector<int>> m;
ds << v << m;                        // 全套 STL 容器 + 任意嵌套

yy::DataStream in( ds.data() );
in.readHeader();
in >> name >> id >> score >> v >> m; // 按序读回
```

- **与 `standalone/serialize.h` 定位不同**：`serialize.h` 是**对象级**（一次一个结构体 → JSON/XML/二进制包）；
  `yypack_data_stream.h` 是**流级**（一条字节流连续写读多个对象，带字节序与版本）。
- 覆盖 `vector`（含 `vector<bool>`）/ `list` / `deque` / `set` / `unordered_*` / `map` /
  `array` / `pair` / `tuple` / `optional` / `variant` 及任意嵌套组合。
- **自定义结构体**：用 `YY_PACK_STREAM( Type, m1, m2, ... )`（`yypack_stream.h`）
  在类外声明成员后，`write` / `read` 自动按成员顺序序列化——嵌套结构体
  递归、C 数组成员带长度前缀。
- 默认**大端**（与 QDataStream 一致）；读取容器长度前缀有 `maxElementCount` 上限防御伪造数据。

### 41. 文件对象 / 文件信息（`YFile.h`）

```cpp
yy::File f( "/data/config.ini", yy::FileMode::ReadOnly );
const std::string first = f.readLine();
const std::string all   = f.readAll();

yy::YFileInfo info( "/data/config.ini" );
info.exists();  info.isFile();  info.size();  info.lastModified();
info.baseName();          // "config"
info.completeBaseName();  // "config"
info.suffix();            // "ini"
info.completeSuffix();    // "ini"
info.absolutePath();      // 所在目录的绝对路径
info.canonicalPath();     // 解析符号链接后的规范路径
```

- `yy::File` / `yy::YFileInfo` 是 `yy::fs` 的**增量层**，底层复用 `fs::file` 与 `fs::getInfo`，
  不重复实现 `fopen` / `stat`；命名派生严格对齐 Qt 语义。
- 所有 I/O 均为**二进制**（不做换行符转换），`readLine()` 会去掉行尾 `\r\n`。

### 42. 流式生产者 / 消费者缓冲（`YStreamBuffer.h`）

```cpp
yy::StreamBuffer<std::string> buf( 8, 2 );   // 8 个槽位，低水位 2

// 生产者：把大文件按块读进缓冲
std::thread producer( [ & ] {
    yy::produceFileChunks( buf, "/data/big.iso", 64 * 1024, 5000 );
    buf.close();
} );
// 消费者
std::string chunk;
while ( buf.read( chunk, -1 ) ) { consume( chunk ); }
```

- **固定槽位、稳态零分配**（对比 `YBlockingQueue` 用 `std::deque` 运行期仍分配节点）。
- **双水位流控**：空闲槽越过低水位 → 生产者被唤醒继续填；槽位占满 → 生产者阻塞（背压）。
- **不丢帧**（与 `YMessageBus` 的 DropOldest/DropNewest 背压策略相反）；
  `close()` 后剩余元素仍可读完，取空后 `read` 返回 false。

### 43. SPSC 无锁环形队列（`YRingBuffer.h`）

```cpp
yy::SpscRingBuffer<int> q( 1024 );   // 容量向上取整到 2 的幂
q.push( item );                      // 满 → false（不覆盖旧数据），永不阻塞
int v;
q.pop( v );                          // 空 → false
```

- **单生产者单消费者**专用：读写游标各占独立 cache line（`alignas(64)` +
  `static_assert` 偏移断言，防伪共享）；多生产者请用 `YMpscQueue` / `YBlockingQueue`。
- 定位边界写死在头注释：与 `YBlockingQueue`（加锁 MPMC + 阻塞/关闭）、
  `TripleBuffer`（取最新、丢中间帧）互不替代。

### 44. 无锁队列与无锁对象池（`YLockFreeQueue.h`）

```cpp
yy::YMpscQueue<int> q( 1024 );        // Vyukov 有界 MPMC（MPSC 用法即多生产者单消费）
auto pool = yy::YLockFreePool<int>::create( 64 );   // Treiber 栈 freelist + 版本计数防 ABA
auto h = pool->acquire();            // RAII 句柄，池满回退堆分配
```

- `YMpscQueue`：多生产者场景（如 `YMessageBus` 的 `publish()`）的无锁积木；
  `push` 满 / `pop` 空返回 false，永不阻塞；ABA 处理方式写死在头注释。
- `YLockFreePool`：`YObjectPool` 的无锁演进，acquire/release 句柄语义对齐；
  64 位打包头（版本号 + 槽位索引）单字 CAS，任何压栈都推进版本号阻断 ABA。

### 45. 通用对象池（`YObjectPool.h`）

```cpp
auto pool = std::make_shared<yy::YObjectPool<MyFrame>>( 32 );
auto h = pool->acquire();            // RAII 句柄，最后一个引用归零自动还池
h->field = 1;                        // 槽位地址终身稳定
pool->acquire( 1, 2 );               // 带参重建
```

- `reset()` 定制点优先级：`T::reset()` > `*p = T{}` > 析构重建；
  池满回退堆分配（计 fallback），绝不阻塞。
- `YFramePool<T>`（`YFramePool.h`）即基于它的薄封装，公开 API 与行为不变。

### 46. 微基准设施（`bench/yy_bench.h`）

```cpp
YY_BENCH( "spsc.push+pop", 2000000, { q.push(1); int v; q.pop(v); } );
int main( int argc, char** argv ) { return yy::bench::main( argc, argv ); }
```

- 自研约 200 行 runner（不引入 Google Benchmark）：`./yy_bench [--list] [--filter=substr]`；
  每基准输出中位数 / 均值 / min / max / p50 / p95 / p99 / 波动范围（ns/op）与吞吐量（ops/s），
  `DoNotOptimize` 屏障防优化。
- **结果只用于同一机器、相邻提交间的相对比较**，不得作为跨机器 / 跨编译器的绝对结论。
- `bench/bench_main.cpp` 内建 8 项基准：`log.default.submit` / `log.pattern.submit` /
  `spsc_ring_buffer.push+pop` / `blocking_queue.try_push+try_pop` / `mpsc_queue.push+pop` /
  `mpsc_queue.2p1c.total` / `object_pool.acquire+release` / `lockfree_pool.acquire+release`。

### 47. Qt 风格能力补齐批次（2026-12-23 落地）

以下模块补齐了 QtCore 常用类对应的能力，**类名与文件名统一 Y 前缀**：

| 模块 | 头文件 | 对应 QtCore 类 | 核心能力 |
|---|---|---|---|
| 线程封装 | `YThread.h` | QThread | `YThread`：`start(fn)` / 子类化重写 `execute()`、`setPriority(YThreadPriority)`、`setName`、`setAffinity(cpuMask)`、`currentThreadId()` / `threadId()`、`wait/detach/isRunning/isFinished`；优先级 7 级（Idle~TimeCritical） |
| 字节序转换 | `YEndian.h` | QEndian | `YEndian`：主机字节序 <-> 网络（大端）字节序，htons/htonl/ntohs/ntohl 等价封装，纯头文件 |
| 字节数组 | `YByteArray.h` | QByteArray | `YByteArray`：COW 隐式共享 + 写时复制，Qt 风格常用接口；基座 `YSharedDataPointer<T>` |
| 内存 IO 设备 | `YBuffer.h` | QBuffer | `YBuffer`：对 `YByteArray` 的读写视图，`open/read/write/seek/atEnd` + RAII 守卫 |
| 隐式共享指针 | `YSharedDataPointer.h` | QSharedDataPointer | `YSharedDataPointer<T>`：写时复制基座，拷贝 = 共享数据（引用计数 +1），移动 = 转移所有权 |
| 几何 | `YGeometry.h` | QPoint / QSize / QRect / QLine | `YPoint` / `YSize` / `YRect` / `YLine`：坐标、尺寸、矩形（`contains/intersects/intersected/united`）、线段（`length/dx/dy`），`constexpr` 友好 |
| 日期时间分量 | `YDateTime.h` | QDate / QTime / QDateTime | `YDate` / `YTime` / `YDateTime`：分量、加减、字符串与时间戳互转、时区偏移、比较与格式化 |
| 动态库加载 | `YLibrary.h` | QLibrary | `YLibrary`：跨平台 dlopen / LoadLibrary，`load/isLoaded/resolve/unload/errorString` |

> 注意：`YDate`/`YTime`/`YDateTime` 与函数族 `yy::getTimestamp` 等（同处 `YDateTime.h`）并存，互不冲突。

### 48. XML 解析与序列化（`YXml.h` / `yypack_xml.h`）

基于 pugixml v1.16（MIT），实现体经 `src/xml_impl.cpp` 唯一编译进库，调用方只包含声明头。

```cpp
#include "yy/YXml.h"

yy::XmlDocument doc;
std::string err;
if ( !yy::xmlParse( "<device id=\"1\"><name>cam0</name></device>", doc, &err ) )
    { std::cerr << err; return 1; }

// 点路径取值（"a.b.c" 逐级下钻，末段 "@属性" 访问属性）
std::string name;
yy::xmlGetStr( doc, "device.name", name );   // "cam0"
std::string id;
yy::xmlGetStr( doc, "device@id", id );       // "1"
std::string text = yy::xmlDump( doc );       // 序列化回字符串
```

- 别名：`XmlDocument` / `XmlNode` / `XmlAttribute`（pugi DOM 类型直接透出，遍历/建树/写文件全能力可用）；
  非抛式：解析经 `xml_parse_result` 状态码转 `bool + err`，`PUGIXML_NO_EXCEPTIONS` 编译期关闭异常。
- 取值路径仅元素层级，末段支持 `@属性名` 后缀；`xmlGetStr/xmlGetLong/xmlGetDouble/xmlGetBool/xmlValue`。
- 结构体编解码走 `yypack_xml.h`（`yypack::xml_pack::encode(val, root) / decode(text, out, &err)`），
  与 `yypack_json.h` 共用 `YY_PACK_JSON` 宏声明，无需重复声明。

---

## 构建与安装

### 依赖

- CMake ≥ 3.14
- 支持 C++17 的编译器：MSVC 2019+ / GCC 10+ / Clang 12+
- Linux：`pthread`、`rt`（自动链接）
- Windows：`ws2_32`、`Shell32`（自动链接）

### 构建

```bash
cmake -S yytools -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### 构建选项

| 选项                      | 默认值 | 说明                                                                                  |
| ------------------------- | ------ | ------------------------------------------------------------------------------------- |
| `YYTOOLS_BUILD_SHARED`  | OFF    | 构建动态库（默认静态 `libyytools.a`；目标名恒为 `yytools`，demo/tests 无需改动）       |
| `BUILD_DEMO`            | OFF    | 构建 demo 示例程序（作为子目录引入 xms 等宿主工程时保持 OFF）                          |
| `BUILD_TESTS`           | OFF    | 构建单元测试                                                                          |
| `BUILD_BENCH`           | OFF    | 构建微基准 `yy_bench`（`--list` / `--filter=`，结果仅用于同机相邻提交相对比较） |
| `YYTOOLS_BUILD_DOC`     | OFF    | 构建 Doxygen 帮助文档（需要本机安装 Doxygen，未安装时自动跳过）                       |
| `YYTOOLS_BUILD_DOC_PDF` | OFF    | 同时生成 PDF 文档（需要本机安装 LaTeX/pdflatex）                                      |

> 库默认 **STATIC**（xms 按静态库链接），不再依赖 `BUILD_SHARED_LIBS`（避免 FORCE 全局缓存变量影响宿主工程其他库）。

### 帮助文档

源码中已包含 Doxygen 风格的注释（`@brief` / `@param` / `@return` 等），可通过 Doxygen 生成 HTML 文档：

```bash
# 需要本机已安装 Doxygen（https://www.doxygen.nl/）
cmake -S yytools -B build -DYYTOOLS_BUILD_DOC=ON
cmake --build build --target docs
# 文档输出：build/docs/doxygen/html/index.html
```

若本机未安装 Doxygen，构建时自动跳过文档生成，不影响库与 demo 的正常编译。

生成 PDF 文档（需要本机安装 LaTeX，如 texlive 或 tectonic）：

```bash
cmake -S yytools -B build -DYYTOOLS_BUILD_DOC=ON -DYYTOOLS_BUILD_DOC_PDF=ON
cmake --build build --target docs
# PDF 输出：build/docs/doxygen/latex/refman.pdf
```

### 安装

```bash
cmake --install build --prefix /usr/local
```

安装后：

- 头文件：`<prefix>/include/yy/*.h`
- 库文件：`<prefix>/lib/libyytools.a`（或 `.so` / `.dll`）
- CMake 包配置：`<prefix>/lib/cmake/yytools/`（`find_package(yytools CONFIG REQUIRED)` → 导入目标 `yy::yytools`）

### 预编译集成包

`scripts/package.sh` 自动产出与 yymw 3rd 集成包一致的目录布局（`include/yy/` + `lib/<platform>/` + `cmake/yytools/`），
支持 `--platform linux-x64|android-arm64|qnx-aarch64` 多平台打包，详见脚本头注释。

---

## 测试

```bash
cd build && ctest --output-on-failure
```

单元测试基于 Catch2（`catch_test/catch/catch.hpp`），`catch_test/CMakeLists.txt` 会为
`catch_test/` 下的每个 `test_*.cpp` 自动生成一个独立可执行文件并注册到 ctest。
覆盖面包括：命令行解析、日志、帧池、循环任务队列、消息总线、共享内存、信号槽、
线程池、定时器、版本比较、字符串（含 HTML/XML/shell 转义）、编码、哈希、
非加密哈希（xxHash/MurmurHash3）、Base64 / Base64url / Base32、枚举字符串映射、
文件加密、内存分配器、文件系统、原子写、文件锁、INI 配置、JSON、URL、
进程控制（含环境变量 / 脱离会话）、进程判活与进程列表、校验和、HMAC、回溯、
阻塞队列、计时器、读写锁与信号量、双缓冲、二进制数据流、文件对象与文件信息、
平台标识信息、流式生产者/消费者缓冲等模块。

> Catch2 为单头文件库，每个测试文件都要重复展开编译，整套单测的构建耗时明显
> 长于库本体。**只关心某个模块时**，用 `scripts/test.sh <模块名>` 只构建并运行该目标：
>
> ```bash
> scripts/test.sh --list          # 列出全部测试目标
> scripts/test.sh base64          # 前缀匹配 test_base64，只构建并运行它
> scripts/test.sh fs json         # 多个模块
> scripts/test.sh --build-only fs # 只构建不运行
> ```

### 运行 demo

demo 是**功能级的可执行验证**，每个 `demo/demo_*.cpp` 对应一个可执行程序，
输出会自证正确（标准测试向量、往返一致性、跨进程数据一致性等）：

```bash
# PC 端：配置 + 构建 demo
cmake -S yytools -B build-pc -DBUILD_DEMO=ON -DBUILD_TESTS=ON
cmake --build build-pc -j
# 运行全部 demo（需先构建，输出目录随工程而异）
bash scripts/run_demos.sh build-pc/demo /tmp/yytools_demo_pc   # 若已有该脚本
```

> 注：`scripts/` 当前提供 `test.sh` / `package.sh` / `count.sh`；历史 `temp_scripts/` 中的
> 批量 demo 运行与 Android 推送脚本已归档至 `backup/docs_archive_20261231/yytools双端编译测试报告.md` 第六章。

覆盖的 demo（49 个）：

| 分类        | demo                                                                                                                                                                                                                                   |
| ----------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 基础工具    | `demo_small_tools` `demo_string` `demo_escape` `demo_enum_str` `demo_datatime` `demo_url` `demo_tree`                                                                                                                    |
| 编码 / 加密 | `demo_encoding` `demo_hash_base64` `demo_hash_fast` `demo_aes`                                                                                                                                                                 |
| 配置 / 数据 | `demo_settings` `demo_json` `demo_csv` `demo_cache` `demo_rate_limit` `demo_data_stream`                                                                                                                                   |
| 文件系统    | `demo_fs` `demo_fs_ext` `demo_fs_watcher` `demo_mapped_file` `demo_daemon` `demo_sys_info` `demo_file`                                                                                                                   |
| 并发        | `demo_task_thread_pool` `demo_timer` `demo_loop_task_queue` `demo_message_bus` `demo_signal_slot` `demo_triple_buffer` `demo_double_buffer` `demo_sync` `demo_stream_buffer`                                         |
| IPC / 进程  | `demo_share_memory` `demo_process`                                                                                                                                                                                                 |
| 平台信息    | `demo_platform_info`                                                                                                                                                                                                                 |
| 其它        | `demo_cmd_line` `demo_flag` `demo_flag_field` `demo_debug_log` `demo_exception` `demo_memory` `demo_backtrace` `demo_standalone_struct_out_str` `demo_standalone_serialize` `demo_yypack_all`  |

### 跨平台验证状态

| 平台                         | 状态                                    | 说明                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| ---------------------------- | --------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Linux x86-64 (GCC 13)        | ✅ 已验证                               | 0 error / 0 warning，49 个 demo 全部通过，82 个单测全绿（2026-12-23 命名统一批次后全量回归通过）                                                                                                                                                                                                                                                                                                                                                                                                                                |
| Android arm64-v8a (NDK r27d) | ✅ 已验证（截至 2026-12-16 flag 批次）  | 0 error / 0 warning，43 个 demo 全部通过，40 个单测 0 失败（`test_yy_share_memory` 的 SysV 用例无 shmget，平台内跳过但进程正常退出）（实机 Android 16）。2026-12-11 新增的 6 个模块（`data_stream` / `double_buffer` / `file` / `stream_buffer` / `sync` / `member_reflect`）已完成实机回归；期间修复 NDK libc++ 下 `vector<bool>` 写路径代理引用导致的编译失败。`flag` 模块（DEF_FIELD 批次）已完成 Android 实机回归：`test_flag` 50 断言、`test_flag_field` 60 断言全绿，`demo_flag_field` 解析正常。2026-12-23 命名统一批次（Y 前缀）已交叉编译通过，实机回归待下次批次 |
| Windows (MSVC)               | ⚠️ 仅编译报告                         | 历史编译报告已归档至 `backup/docs_archive_20261231/Windows平台MSVC编译测试报告.md`，尚未在 MSVC 侧做实机回归                                                                                                                                                                                                                                                                                                                                                                                                              |
| Windows x86 (MinGW i686)     | ✅ 已验证（2026-12-16 flag 批次）       | mingw 交叉编译（静态链接 PE32）→ 拷到 Win10 Pro 实机执行：`test_flag` 50 断言、`test_flag_field` 60 断言全绿，`demo_flag_field` 解析正常。注意：与 MSVC 实机回归是两回事，MSVC 侧仍只有编译报告                                                                                                                                                                                                                                                                                                                        |
| QNX 7.1 (aarch64)            | ⚠️ 仅交叉编译（2026-12-16 flag 批次） | 用 QNX 7.1 SDP（`cmake/qnx-aarch64.toolchain.cmake`）交叉编译 **195/195 目标 0 error / 0 warning**；期间修复 4 处平台缺口（`process.cpp` 的 `pipe2`/`environ`、顶层 CMake 的 `_C2` 前缀头作用域、`iconv`/`socket` 链接库）。无目标机，未实机运行。2026-12-23 命名统一批次（Y 前缀）已交叉编译通过，实机回归待下次批次                                                                                                                                                                                                                |

详见 `docs/yytools已实现模块.md` §五（历史双端报告已归档至 `backup/docs_archive_20261231/`）。

---

## 参与贡献

1. Fork 本仓库
2. 新建 `Feat_xxx` 分支
3. 提交代码（建议先跑 `tools/format_all.py` 统一格式）
4. 命名约定：类型名大写驼峰且 **Y 开头**（`YTaskThreadPool`），文件名与类同名（`YTaskThreadPool.h`），
   函数名小写驼峰（`pushBack`），宏名全大写（`YY_API`）
5. 新建 Pull Request

---

## 许可证

Copyright (c) 2023, Wang Yongliang (youyuanshanren@163.com)

---

## 第三方组件与许可证

本库引入以下第三方代码，许可证声明如下：

| 组件          | 版本    | 许可证     | 位置                                                                                            | 用途                                                                   |
| ------------- | ------- | ---------- | ----------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| nlohmann/json | v3.11.3 | MIT        | `libyytools/include/yy/3rd/nlohmann/nlohmann/json.hpp`（许可证全文见 `libyytools/include/yy/3rd/nlohmann/LICENSE.MIT`） | JSON 解析/生成，`include/yy/YJson.h` 为其非抛式适配层；CBOR 编解码见 `include/yy/YCbor.h` |
| toml++        | v3.4.0  | MIT        | `libyytools/include/yy/3rd/tomlplusplus/tomlpp/toml.hpp`（许可证全文见 `libyytools/include/yy/3rd/tomlplusplus/LICENSE`） | TOML 解析/序列化，`include/yy/YToml.h` 直接透出 toml++ 原生接口（`TOML_EXCEPTIONS=0` 非抛式） |
| pugixml       | v1.16   | MIT        | `libyytools/include/yy/3rd/pugixml/`（pugixml.hpp / pugiconfig.hpp / pugixml.cpp，许可证全文见 `libyytools/include/yy/3rd/pugixml/LICENSE.md`） | XML 解析/序列化，`include/yy/YXml.h` 适配层；实现体经 `src/xml_impl.cpp` 唯一编译进库（`PUGIXML_NO_EXCEPTIONS`） |
| xpack         | v1.0.6  | Apache-2.0 | `include/yy/yypack/`（许可证全文见 `libyytools/include/yy/3rd/xpack/LICENSE`）                            | JSON 编解码内核移植改名为 `yypack/`：宏展开、FLAG/别名、编解码器模板 |

nlohmann/json 版权声明：

```
MIT License

Copyright (c) 2013-2022 Niels Lohmann and contributors.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
```

xpack 版权声明：

```
Copyright (C) 2021 Duowan Inc. All rights reserved.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
```

---

## 打赏 / 赞助

如果这个项目对你有帮助，欢迎扫码支持：

![赞赏码](赞赏码.jpg)
