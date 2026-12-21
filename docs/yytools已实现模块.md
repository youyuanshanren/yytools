# yytools 已实现模块台账

> 维护基线：2026-12-18（最近一次全量回归见「五、验证记录」；本轮已按源码复核规模统计）
> 用途：yytools **已落地能力**的唯一台账 —— 模块 / 头文件 / 核心能力 / demo / 单测 / 平台限制。
> 成对文档：《yytools待实现模块.md》。

## 维护约定（两份文档必须成对更新）

1. **实现一个模块**：从《待实现》删掉该条目 → 在本文件对应分类表格里**加一行**；有平台限制或设计取舍的，在"三、要点与已知限制"补一条。
2. **修正 / 移除一项能力**：同步改本文件对应行，不留"幽灵模块"；被移除的若仍有价值，转回《待实现》。
3. 表格里每一行都必须能在 `libyytools/include/yy/` 找到对应头文件；`demo` / `单测` 列写 `—` 表示暂无。
4. 平台列只写**已验证的事实**：未实机验证的写"未验证"，不写"支持"。
5. 每轮批次落地后，在"五、验证记录"追加一条（日期 / 结果 / 报告链接）。

## 规模统计

| 项 | 数量 | 说明 |
|---|---|---|
| 公开头文件 | 81 | 顶层 `libyytools/include/yy/*.h` 66 个 + `yypack/` 12 个 + `standalone/` 3 个 |
| 实现源文件 | 38 | `libyytools/src/*.cpp`（含内部私有头） |
| demo | 49 | `demo/demo_*.cpp` |
| Catch2 单测 | 55 | `catch_test/test_*.cpp`（每个独立可执行） |
| 第三方依赖 | 2 | nlohmann/json v3.11.3（MIT，单头文件）；xpack（Apache-2.0，单头文件，已移植改名为 `yypack/`） |

---

## 一、模块台账

### 1. 语言级小工具

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 作用域守卫 | `scope_guard.h` | `yy::scope_guard` / `yy::defer`，退出时执行清理，替代 goto | demo_small_tools | test_small_tools |
| 随机数 | `random.h` | `yy::Random`（mt19937_64，可播种）、`threadRandom()`、`randU32/U64/Range/Double/Bool`、`secureRandomBytes` | demo_small_tools | test_small_tools |
| UUID | `uuid.h` | UUID v4 生成与格式校验 | demo_small_tools | test_small_tools |
| 位图 | `bit_array.h` | `yy::BitArray`：set / test / count / resize | demo_small_tools | test_small_tools |
| 版本比较 | `version.h` | `yy::Version` 四段版本解析 + `< > ==` 比较（`1.2.3` vs `1.10.0`） | demo_small_tools | test_yy_version |
| 内存分配 | `memory.h` | `alloc/free/realloc/zalloc`（对齐封装）、`stl_allocator<T>`、`yy_vector/yy_map/yy_deque/...` 别名容器 | demo_memory | test_memory |
| LRU / TTL 缓存 | `cache.h` | `LruCache`（命中提升、缩容淘汰）、`TtlCache`（惰性过期 + `purgeExpired`）；纯头模板、**非线程安全** | demo_cache | test_cache |
| 令牌桶限流 | `rate_limit.h` | `yy::TokenBucket`（rate / capacity / tryAcquire / acquire），内部加锁线程安全 | demo_rate_limit | test_rate_limit |
| 校验和 | `checksum.h` | CRC32、CRC16-CCITT-FALSE、CRC16-Modbus、Adler-32；一次性 + 流式 | — | test_checksum |
| 计时器 | `stop_watch.h` | RAII 作用域计时 | — | test_stop_watch |
| 库生命周期 | `library_guard.h` | `yy::LibraryGuard`：main 栈上构造初始化、析构按序释放（定时器 → 线程池 → 日志刷盘） | demo_small_tools | — |
| 枚举字符串映射 | `enum_str.h` | `YY_ENUM_DEFINE(Name, (A,1), (B,2) ...)` 一条宏生成 `enum class` + `EnumTraits` 特化；`enumToString` / `stringToEnum` / `enumFromString` / `enumCount`；未注册值返回 `""` / `nullopt`，纯头文件、多 TU 无 ODR 问题 | demo_enum_str | test_enum_str |
| 基础设施 | `export.h` / `global_macro.h` / `platform_compat.h` | `YY_API` 导出（静态/动态双分支）、Pimpl / 禁拷贝宏、平台兼容宏与 `NOMINMAX` 兜底 | — | — |

### 2. 字符串与编码

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 字符串工具 | `string.h` | 查找（contains / startsWith / endsWith / indexOf / lastIndexOf）、`replaceAll`、`join`、`split`（多分隔符 / limit）、`trim*`、`padLeft/Right`、`toLower/Upper`、`toInt/toDouble`、`stringSplit`、`getFileBaseName`、`getSelfProcessName`；**转义**：`htmlEscape/Unescape`、`xmlEscape/Unescape`（控符过滤）、`shellQuote`、`shellEscape(ShellFlavor)` | demo_string / demo_escape | test_string_ext |
| 编码检测与转换 | `encoding.h` | BOM 嗅探 + UTF-8 严格校验 + GBK 启发式；UTF8↔GBK、UTF8↔UTF16LE/BE、Latin1↔UTF8 | demo_encoding | test_encoding |

### 3. 加密与编码

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 哈希 | `hash.h` | `Md5` / `Sha1` / `Sha256` 流式接口（`update → final/hex`）+ `Hmac<Hasher>`（`HmacMd5/HmacSha1/HmacSha256`） | demo_hash_base64 | test_hash / test_hmac |
| 非加密哈希 | `hash_fast.h` | `xxHash32/64`（一次性 + `XxHash32/64` 流式，结果恒等）、`murmurHash3_x86_32`、`murmurHash3_x64_128`；纯头文件，按 LE 读取跨平台一致；仅用于哈希表/分片/幂等键 | demo_hash_fast | test_hash_fast |
| AES | `aes.h` | 自研 AES-128/192/256（FIPS-197），`aesEncryptBlock`、`aesCtrCrypt`、`aesCfbEncrypt/Decrypt`、`aesRandomIv` | demo_aes | test_aes |
| 整文件加解密 | `file_cipher.h` | `yy::FileCipher`：固定分段流式（默认 64KB）、AES-256-CTR、文件头 `YYFC2` 含随机 IV 与 SHA256 校验，兼容旧 `YYFC1` | — | test_file_cipher |
| Base64 / Hex | `base64.h` | RFC 4648 base64 编解码（含换行变体）、hex 编解码；**base64url**（`-`/`_`，默认无填充）与 **base32**（`A-Z2-7`，默认带填充）编解码，严格校验填充布局/长度/尾部填充位 | demo_hash_base64 | test_base64 |

### 4. 配置与数据格式

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| INI 配置 | `settings.h` | `yy::IniSettings`：section 分组、默认值、int/bool/string 类型读写 | demo_settings | test_settings |
| JSON | `json.h` | nlohmann 非抛式适配：`jsonParse` / `jsonDump` / `jsonFind`（路径取值）/ `jsonGet` / `jsonValue` | demo_json | test_json |
| CSV | `csv.h` | `csvRead` / `csvWrite` / `csvParseLine`：引号、双引号转义、字段内换行、CRLF/LF | demo_csv | test_csv |
| 独立序列化 | `standalone/serialize.h` | 独立单文件，结构体 ↔ 字符串/JSON/XML，自动适配 C++03/14/17/20 | demo_standalone_serialize | — |
| 独立结构体打印 | `standalone/struct_out_str.h` | 独立单文件，`XPACK_EXT_STR` + `STR_STRU`（C++20 输出，C++17 fallback） | demo_standalone_struct_out_str | — |
| 成员反射 | `yypack_reflect.h` | `YY_PACK_REFLECT(Type, member...)` 类外声明反射成员（≤30 个），生成 `yy::YYReflectTraits<T>`；同一份声明供 DataStream、结构体打印与 JSON 隐式吸收复用；纯 C++17 | demo_data_stream、demo_struct_str | test_data_stream、test_struct_str |
| URL | `url.h` | `parseUrl` / `urlToString` / `urlEncode` / `urlDecode` / `buildQuery` / `parseQuery` | demo_url | test_url |
| 二进制数据流 | `yypack_data_stream.h` | `yy::DataStream`（类 QDataStream）：**流级**连续读写 `<<obj >>obj`、字节序（大端默认/小端）、协议版本 + 流头、状态码与错误串；覆盖全套 STL 容器、`YY_PACK_REFLECT` 声明的自定义结构体及任意嵌套 | demo_data_stream | test_data_stream |
| 结构体打印 | `yypack_struct_str.h` | 纯 C++17：`YY_STRUCT_STR` / `yy::structToStr`，支持嵌套、数组、第三方结构体 | demo_struct_str | test_struct_str |
| JSON 编解码 | `yypack_json.h`（+ `yypack/`） | 基于 nlohmann/json 的 `YY_PACK_JSON`：O/X/M/A/AF/I/B/C/E 分组，OE/M/EN/SL FLAG，别名/继承/位域/自定义编解码，非抛式 `yypack::json_pack` | demo_yypack_json | test_yypack_json |
| TEXT 族 | `yypack_text.h` | `YY_PACK_TEXT`（裸成员）/ `YY_PACK_TEXT_MEMBER`（O+C 分组）；`yy::text::toString` 可读值、`yy::text::toDeclaration` 代码声明；成员级自定义格式化 `C(func, member)` | demo_yypack_text | test_yypack_text |
| PRINT 族 | `yypack_print.h` | `YY_PACK_PRINT`（裸成员）/ `YY_PACK_PRINT_MEMBER`（O+C 分组）；生成 `operator<<` 单行紧凑打印 | demo_yypack_text | test_yypack_text |
| BUFFER 族 | `yypack_buffer.h` | `YY_PACK_BUFFER` / `YY_PACK_BUFFER_MEMBER`；指定内存区二进制读写 `yy::buffer::write/read`、`yy::BufferWriter/BufferReader` | demo_yypack_binary | test_yypack_binary |
| STREAM 族 | `yypack_stream.h` | `YY_PACK_STREAM` / `YY_PACK_STREAM_MEMBER`；`yy::DataStream` 流式序列化、落盘与文件 API | demo_yypack_binary | test_yypack_binary |
| 容器扩展 | `yypack_fields.h` | `YY_PACK_AS_SEQUENCE` / `YY_PACK_AS_ASSOC` / `YY_PACK_AS_TEXT` / `YY_PACK_AS_BYTES`：把 Qt `QList`/`QMap`/`QString`/`QByteArray` 等类容器接入序列化，**不依赖 Qt**（仅生成 trait 特化） | — | test_yypack_container_ext |

### 5. 文件系统

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 文件 / 目录基础 | `fs.h` | `fs::file`（r/a/w/m/+ 五模式 RAII）、`fs::dir` 迭代、`mkdir -p / rm -r / mv / symlink / mtime / fsize`、`tempFile/tempDir` + RAII `TempDir/TempFile`、`getInfo` → `StatInfo{exist,isDir,isFile,size,mtime,mode}`、`modeToString` | demo_fs | test_fs |
| 遍历 / 通配符 / 复制 | `fs_ext.h` | `walkDir`（深度、跳过隐藏、最大深度）、`matchPattern`、`glob`（`**` 跨目录）、`copyTree`、`chmod`、`access` | demo_fs_ext | test_fs_ext |
| 文件监听 | `fs_watcher.h` | `yy::FileSystemWatcher`：inotify，递归注册子目录，`poll(timeout)` / `run()`，回调同步触发 | demo_fs_watcher | — |
| 内存映射 | `mapped_file.h` | `yy::MappedFile`：只读 / 读写映射、`flush()`、RAII 自动 munmap、移动语义 | demo_mapped_file | — |
| 原子写文件 | `save_file.h` | `yy::SaveFile`：写临时文件 → `commit()` 原子 rename，防写坏 | demo_settings | test_save_file |
| 跨进程文件锁 | `lock_file.h` | `yy::LockFile`：O_EXCL + PID 存活检测 + mtime 心跳，陈旧锁自动抢占 | demo_settings | test_lock_file |
| 文件对象 / 文件信息 | `file.h` | `yy::File`（类 QFile）：绑定路径 + `readAll/readLine/writeLine/seek/size/pos/flush/atEnd/errorString`，`FileMode` 可组合；`yy::FileInfo`（类 QFileInfo）：绑定路径，`exists/isDir/isFile/size/lastModified/baseName/completeBaseName/suffix/completeSuffix/absolutePath/canonicalPath`；底层复用 `yy::fs` | demo_file | test_file |

### 6. 系统 / 进程 / IPC

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 系统信息 | `os.h` | `env / homedir / cwd / exepath / exedir / exename / pid / cpunum / pagesize / sleep`；**进程**：`isProcessAlive`（僵尸按已退出处理）、`listProcesses` → `ProcEntry{pid,ppid,name,cmdline}`（/proc 或 Toolhelp32） | demo_sys_info | test_os_proc |
| 资源与标准路径 | `sys_info.h` | `os::memInfo()`（含进程 RSS / swap）、`os::diskFree(path)`、`os::stdPath(StdPath)`（XDG / APPDATA / Android 私有目录） | demo_sys_info | — |
| 平台标识信息 | `sys_info.h` | `yy::SysInfo`（类 QSysInfo，全静态）：`kernelType/kernelVersion/productType/productVersion/prettyProductName/machineUniqueId/hostName/currentCpuArchitecture/buildAbi` | demo_platform_info | test_sysinfo |
| 守护进程化 | `daemon.h` | `yy::daemonize(DaemonOptions)`：double-fork + setsid + chdir + umask + stdio 重定向 + pidfile | demo_daemon | — |
| 子进程 | `process.h` | `yy::Process`：start / 管道捕获 stdout+stderr / `waitForFinished(timeout)` / `terminate` / `kill`（**按进程组终止整棵树**）；`setEnvironment` / `clearEnvironment` / `setWorkingDir`（只影响子进程）、`startDetached`（POSIX double-fork / Windows `DETACHED_PROCESS`） | demo_process | test_process |
| 共享内存 | `share_memory.h` | `PosixShareMemory` / `SysvShareMemory` / `AnonymousShareMemory` / `DmaShareMemory`（dma-heap、QNX typed memory）/ `ShmFdTransfer`（SCM_RIGHTS 传 fd） | demo_share_memory | test_yy_share_memory |
| 命名管道 | `fifo.h` | `CFifoWrite` / `CFifoRead`：**单向** FIFO / Windows 命名管道，读端独立线程 | — | — |

### 7. 并发与线程

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 任务线程池 | `task_thread_pool.h` | `pushBack/pushFront`、`startRun(n)`、`tryStop/waitStop`、`clearTask`、`getDefaultQueue()` 全局默认池 | demo_task_thread_pool | test_yy_task_thread_pool |
| 队列定时器 | `timer.h` | `yy::QueueTimer`：单次 / 周期，到期投递线程池；`laterWorkOnce(task, ms)` | demo_timer | test_yy_timer |
| 循环任务队列 | `loop_task_queue.h` | `yy::LoopTaskQueue`：常驻任务单线程轮询、每任务独立最小间隔、动态增删 | demo_loop_task_queue | test_yy_loop_task_queue |
| 阻塞队列 | `blocking_queue.h` | 生产者-消费者阻塞队列（带关闭语义） | — | test_blocking_queue |
| 消息总线 | `message_bus.h` | topic 路由、零拷贝扇出、每订阅串行 FIFO、丢帧背压（DropOldest/Newest）、统计快照、回调可重入 | demo_message_bus | test_yy_message_bus |
| 帧池 | `frame_pool.h` | `FramePool<T>` + 侵入式 `Frame<T>` 句柄：定长帧归零即回收，稳态 0 分配 | demo_message_bus | test_yy_frame_pool |
| 信号槽 | `signal_slot.h` | `yy::Signal` / `Receiver` / `Connection`：Direct / Queued / BlockingQueued / Auto，Receiver 析构自动断连 | demo_signal_slot | test_yy_signal_slot |
| 无锁三缓冲 | `triple_buffer.h` | `TripleBuffer<T>`：写 / 读各自私有索引 + 共享原子状态（中间缓冲索引 + 新数据标志）；无新数据时重复 `read()` 返回同一帧，有新数据时取最新（中间帧丢弃） | demo_triple_buffer | test_triple_buffer |
| 多叉树 | `tree.h` | `TreeNode<Key,Value>`：shared_ptr 节点 + 前序迭代器 | demo_tree | test_tree |
| 读写锁 / 信号量 | `sync.h` | `yy::ReadWriteLock`：多读单写，`lockRead/lockWrite/tryLock*For(timeout)` + RAII 守卫（底层 `std::shared_timed_mutex`）；`yy::Semaphore`：计数信号量，`acquire/tryAcquire/acquireFor/release(n)/available` | demo_sync | test_sync |
| 双缓冲 | `double_buffer.h` | `yy::DoubleBuffer<T>`：2 槽位单写单读交接，**不丢帧**（写者提交前等读者用完）、读写可流水线重叠；与 `TripleBuffer`（取最新、丢中间帧）语义互补 | demo_double_buffer | test_double_buffer |
| 流式缓冲 | `stream_buffer.h` | `yy::StreamBuffer<T>`：固定槽位（稳态零分配）+ 双水位流控的生产者/消费者缓冲，`waitWritable/tryWrite/write/read/tryRead/close`；`produceFileChunks()` 把大文件按块读入缓冲 | demo_stream_buffer | test_stream_buffer |

### 8. 日志 / 调试 / 诊断

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 分级日志 | `debug_log.h` | `MessageLogger` / `MessageLoggerCtrl`：9 级、控制台彩色 / 文件 / 回调、异步线程、轮转（大小/序号/日期）、崩溃信号刷盘、`yyInfo` 等宏 | demo_debug_log | test_yy_debug_log / test_yy_savelog |
| 轻量调试输出 | `standalone/debug_simple.h` | 独立单文件控制台调试打印（线程 ID 已内联，无主库依赖） | — | test_yy_simple_debug |
| 调用栈回溯 | `backtrace.h` | 崩溃现场符号化回溯 | demo_backtrace | test_backtrace |
| 异常处理 | `exception.h` | `processCatchException()`：分类打印 logic/runtime/system_error、bad_alloc | demo_exception | — |
| 崩溃清理 | `src/crash_exit.h`（内部） | `atexit` + POSIX 信号回调，按注册顺序清理（刷日志、释放共享内存） | — | — |

### 9. 其它

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 命令行解析 | `cmd_line.h` | `yy::CmdLineParser`：`-k=v` / `--k=v` / `-k v` / `--k v` 四种写法；布尔裸开关与显式值；`--` 后全部为位置参数；值内允许 `=`；`has/find/size/str/cmdLine/getArg/args/flags`；`operator[]` 查询无副作用；`getSysCmdline()` | demo_cmd_line | test_yy_cmd_line |
| 启动参数 flag | `flag.h` | coost 风格声明式宏：`DEF_bool / DEF_int32 / DEF_int64 / DEF_uint32 / DEF_uint64 / DEF_double / DEF_string` 展开出 `FLG_xxx`，默认值与说明写在声明处；**模板版 `DEF_FIELD`**：绑定结构体成员（类型自动推导 bool/8~64 位整数含 char/float/double/std::string），默认值取自结构体初始化，**支持不限个数的别名**；`flag::parse`（失败返回 false + err，不退出）、`flag::helpText()`、`flag::args()`；不做配置文件/子命令/环境变量/单位后缀 | demo_flag / demo_flag_field | test_flag / test_flag_field |
| 日期时间 | `datatime.h` | `getTimestamp/getCurrentTimestamp`、毫秒/分钟计数、`setSystemTime`、`getWriteReadTimeSecondCount` | demo_datatime | test_datatime |

---

## 二、平台支持矩阵

| 能力 | Linux | Android | Windows | QNX |
|---|---|---|---|---|
| 库本体（C++17） | 已验证 | 已验证（arm64-v8a / API 28，Android 16 实机） | MSVC 编译通过（0 error/0 warning） | 未验证（无 SDP / 目标机） |
| 命名共享内存 `PosixShareMemory` | 可用 | 不可用（bionic 无 `shm_open`） | 不可用 | 可用 |
| 匿名共享内存 | `memfd_create` | `ASharedMemory_create` | 无名文件映射 | `shm_open` + 立即 unlink |
| DMA 共享内存 | dma-heap（需设备节点） | `/dev/dma_heap/system` | 不支持 | typed memory |
| System V 共享内存 | 可用 | 不可用（桩：init 返回 nullptr） | 命名文件映射实现 | 不可用（桩） |
| 编码转 GBK / UTF-16 | iconv | 不可用（bionic 无 iconv，明确返回 false） | WinAPI（UTF-16 自行拼装码元） | iconv |
| 文件监听 | inotify | inotify | **分支未实现**（`start()` 返回 false） | 无 inotify（返回 false） |
| 守护进程化 | 支持 | 支持（POSIX） | 不支持（返回 false） | 支持（POSIX） |
| 文件权限 / 执行位 | 完整 | 完整 | 仅只读/可写映射（0400/0200） | 完整 |
| 进程判活 / 进程列表 | 已验证（`kill` + `/proc`） | 已验证（实机，`/proc`） | 已实现（`OpenProcess` / Toolhelp32），未实机验证 | `/proc`，未验证 |
| 子进程环境 / 脱离会话 | 已验证（`clearenv`+`setenv` / double-fork） | 已验证（实机） | 已实现（环境块 / `DETACHED_PROCESS`），未实机验证 | 未验证 |
| 读写锁 / 信号量 / 双缓冲 / 流式缓冲 | 已验证（`std::shared_timed_mutex` + `condition_variable`） | 未验证（纯标准 C++17，预计可用） | 未验证（纯标准 C++17，预计可用） | 未验证 |
| 二进制数据流 | 已验证 | 未验证（纯标准 C++17，预计可用） | 未验证（纯标准 C++17，预计可用） | 未验证 |
| 文件对象 / 文件信息 | 已验证 | 未验证（POSIX 路径，预计可用） | 未验证（WinAPI 路径；`canonicalPath` 需实机验证） | 未验证 |
| 平台标识信息 | 已验证 | 未验证（`/etc/os-release` 与 `__ANDROID_API__` 路径，需实机验证） | 未验证（注册表 `MachineGuid` 路径，需实机验证） | 未验证 |

---

## 三、要点与已知限制（按模块）

1. **内存分配器**：`yy::alloc/free` 默认直通系统分配器 + 对齐封装，接口按"后端可替换"设计；mimalloc 后端**已评估但未引入**（见《yytools待实现模块.md》"已评估/暂不引入"）。
2. **编码转换**：标准 C++ 的 `std::codecvt` / `std::wstring_convert` 自 C++17 起废弃且不支持 GBK/本地码页，故完全自研规避，**不新增字符串类，进出统一 `std::string`**。
3. **AES**：S 盒由 GF(2⁸) 求逆 + 仿射变换**程序化生成**，不硬编码常量表，正确性由 FIPS-197 官方向量背书；CFB 加解密必须拆成两个函数（反馈寄存器两侧都装密文），CTR 仍为单一对称函数。
4. **FileCipher**：分段 CTR 计数器起点由 `SHA256(IV ‖ 段序号)` 派生，段间 keystream 独立；相同密钥加密相同明文得到不同密文（随机 IV）；可通过 `FileCipherOptions::cipher` 注入自定义 `StreamCipher`。
5. **MessageBus**：每订阅有界队列 + 丢弃式背压（不提供 Block，避免回调内重入死锁）；`close()` 不可在工作线程回调内调用；帧池形态与 `subscribe<T>` 形态不匹配时走 `type_mismatch` 通道，不触发回调。
6. **FramePool**：池满时形态 A 回退普通堆分配、形态 B 扩槽位（上限 4096），都不阻塞不丢帧；`pool_fallback > 0` 说明在途帧超过 `pool_capacity`。
7. **FileSystemWatcher**：回调在 `poll()` / `run()` 的调用线程**同步触发**，需要后台监听时自行起线程；遍历不跟随符号链接进子目录（避免环路）。
8. **fs / fs_ext**：基于 POSIX / WinAPI 原生 API 实现，**刻意不用 `std::filesystem`**（规避 QNX libc++8 兼容问题）；`copyTree` 不跟随符号链接。
9. **Process**：子进程 fork 后 `setpgid(0,0)` 成为进程组组长，超时 `kill(-pid, SIGKILL)` 终止整棵进程树；`start()` 依赖 failPipe 的 `O_CLOEXEC` 语义（exec 成功即 EOF），**不要清除该标志**。
10. **ShareMemory**：`sendFd()` 的 `msg_controllen` 必须精确等于 `CMSG_SPACE(sizeof(int))`（偏大会 `EINVAL`）；控制数组大小仍固定 64 字节以兼容 QNX。
11. **IniSettings / SaveFile / LockFile**：写入走"临时文件 + 原子 rename"；`LockFile` 用 PID 存活检测 + mtime 心跳判定陈旧锁，**只在本机有意义**（跨机不适用）。
12. **standalone/struct_out_str**：独立单文件打印工具保持原兼容行为（C++20 完整输出，C++17 下 `STR_STRU` / `XPACK_EXT_STR` 退化为 no-op）；主目录新打印头 `yypack_struct_str.h` 为纯 C++17 实现，不再有此退化。
13. **fifo.h 是单向管道**；双向本机控制流请用兄弟工程 yynet 的 `unix_socket`。
14. **序列化 / 结构体打印 / 三缓冲 / 树 / datatime** 等模块暂未纳入 Catch2，回归依赖 demo。
15. **Base64url / Base32**：编码默认分别为"无填充 / 带填充"；解码为严格模式（base32 要求尾部填充位为 0、填充数仅 0/1/3/4/6，字母不区分大小写）。base64url 解码同时接受标准 `+` `/`，便于直接吃标准 base64 输入。解码表改为 **constexpr 编译期生成**（`base64_detail::DecodeTable`），不再使用"函数内静态表 + 运行时懒初始化"，多线程首次解码也安全。
16. **转义与转码是两件事**：`string.h` 的 html/xml/shell 转义只处理注入语义，字符集转换仍归 `encoding.h`；`xmlEscape` 会丢弃 XML 1.0 非法控制字符，`xmlUnescape` 对解出的非法实体字符整体丢弃。Windows shell 转义无法屏蔽 cmd 延迟展开（`!VAR!`），需调用方禁用 delayed expansion。
17. **hash_fast 是非加密哈希**：仅用于哈希表 / 分片 / 幂等键，完整性校验请用 `hash.h`；xxHash 的流式类与一次性函数结果恒等，`digest()` 不修改状态；MurmurHash3 只提供一次性接口。
18. **enum_str**：`YY_ENUM_DEFINE` 必须在全局作用域展开（特化 `yy::EnumTraits`），条目上限 32 个，名字区分大小写；映射表放在内联成员函数的静态数组里，多编译单元共享同一份。
19. **进程判活**：POSIX 用 `kill(pid,0)`（EPERM 视为存活），Linux/Android 额外读 `/proc/<pid>/stat` 把僵尸（Z/X）判为已退出；pid 复用无法区分，需结合启动时间等判据。**startDetached 不等待子进程，exec 失败无法回报**，返回 true 只代表派生成功。
20. **ReadWriteLock / Semaphore**：`yy::ReadWriteLock` 底层复用 `std::shared_timed_mutex`（**不是** `std::shared_mutex`，因为标准库那个没有超时获取），不自研读写锁算法；因此**不保证写者优先**，读持续涌入时写者可能被延迟。**陷阱**：POSIX 规定「已持写锁的线程再取同锁的读锁」是错误用法（EDEADLK），在 Linux(glibc) 上表现为**立即失败且耗时 0ms**，而非等待超时 —— 带超时语义必须用**另一个线程**持锁来验证。`yy::Semaphore` 因 C++17 基线无 `std::counting_semaphore`，用 `mutex + condition_variable` 自研。
21. **DoubleBuffer vs TripleBuffer**：两者**语义不同，不是替代关系**。`TripleBuffer` 是「取最新」（latest-wins，连写两帧时**中间帧被丢弃**），写者**永不阻塞**；`DoubleBuffer` 是「**不丢帧**」，写者提交新帧前必须等读者用完上一帧（会被反压），但读写可流水线重叠。选型：渲染/预览用前者，逐帧消费/录像用后者。
22. **DataStream vs standalone/serialize.h**：两者定位不同。`standalone/serialize.h` 是**对象级**独立单文件（一次一个结构体 → JSON/XML/二进制包，C++03/14/17/20 多分支兼容）；`yypack_data_stream.h` 是**流级**（往一条字节流连续写多个对象，带字节序与版本，容器覆盖更全）。`DataStream` 默认**大端**（与 QDataStream 一致）；读取容器长度前缀时有 `maxElementCount` 上限（默认 16M）防御伪造数据撑爆内存。
23. **File / FileInfo**：`yy::File` / `yy::FileInfo` 是 `yy::fs` 的**增量层**，底层完全复用 `fs::file` 与 `fs::getInfo`，**未重复实现 fopen/stat**。命名派生严格对齐 Qt 语义（`baseName` 去全部后缀、`completeBaseName` 只去最后一个、`suffix` 最后一个、`completeSuffix` 全部）。所有 I/O 均为**二进制**（不做换行符转换），`readLine()` 会去掉行尾 `\r\n`。本批为 `fs::file` 补了 `position()` 与 `flush()` 两个原语。
24. **StreamBuffer**：固定槽位、**稳态零分配**（对比 `BlockingQueue` 用 `std::deque` 运行期仍分配节点），双水位流控（低水位唤醒生产者、槽位占满则阻塞生产者）。**不丢帧** —— 与 `MessageBus` 的 DropOldest/DropNewest 背压策略相反。`close()` 后已入队元素仍可读完，取空后 `read` 返回 false（与 `BlockingQueue` 关闭语义一致）。支持多生产者 + 多消费者。
25. **命令行解析 / flag 宏**：`CmdLineParser` 支持 `-k=v`、`-k v`、`--` 与值内 `=`；`-8` 这类负数按位置参数处理；`operator[]` 改为返回 `const std::string&`，查询不存在的 key **不再插入空项**（原实现会让随后的 `has()` 变成 true）。`flag.h` 的 `DEF_xxx` 只能写在 `.cpp`（会定义全局变量 `FLG_xxx`），默认值与说明只写声明处；`flag::parse()` 失败返回 false + `err`、库内不 `exit`；`-` 与 `--` 等价。2026-12-16 新增模板版 `DEF_FIELD`：绑定结构体成员、类型自动推导、支持不限个数别名（`-p` 与 `--port` 等价，主名优先），注册表 `FlagInfo::type` 用 `unsigned char` 承载 `FieldKind`（120~131）——x86-64 上 `char` 默认 signed，128+ 的值会被 GCC 静默丢弃 switch case 标签（仅警告），导致 double/string 类型解析恒失败；配置文件 / 子命令 / 环境变量 / 单位后缀刻意不做。
26. **TripleBuffer 的并发语义**：写 / 读线程各持有私有索引，唯一共享的是原子 `_state`（低 2 位为中间缓冲索引，第 3 位为「有新数据」标志）。写侧先写数据，再用 release CAS 发布；读侧仅在有新数据时用 acquire CAS 换入最新缓冲。因此**没有新写入时重复 `read()` 返回同一帧**（不会在两帧之间来回跳），模型是**单写单读（SPSC）**，多写或多读需调用方串行化。另：`getMilliSecondsCount()` 用 `steady_clock`，是**单调毫秒计数**而非 Unix 纪元毫秒（超时/耗时用它，墙钟时间用 `getCurrentTimestamp()`）。

---

## 四、设计决策记录（定调，改动需评审）

| # | 决策 | 结论 |
|---|---|---|
| 1 | JSON | 直接引入 **nlohmann/json**（MIT，单头文件），`json.h` 做非抛式适配，不做自研/rapidjson 选型 |
| 2 | 字符串 | **不新增字符串类**，全部基于 `std::string` / `std::string_view` 封装函数；编码检测与转码单独放 `encoding.h` |
| 3 | 内存 | `stl_allocator` 可挂标准容器；mimalloc 仅作可选后端评估，暂不引依赖 |
| 4 | 加密 | 自研 AES-128/192/256 + CTR/CFB，不引第三方密码库；整文件加密自分段流式 |
| 5 | 文件系统 | 接口参考 coost `fs.h` / `os.h` / `path.h` 与 Qt，实现用 POSIX/WinAPI，**不用 std::filesystem** |
| 6 | Qt | **不引入 QtCore 依赖**（LGPL/Commercial 且体量大），只参考接口设计 |
| 7 | 网络 | 不做网络栈、事件循环、字节序、unix socket —— 由 yynet 承担 |

### 许可证备注

| 来源 | 许可证 | 结论 |
|---|---|---|
| QtCore | LGPL-3.0 / Commercial | **只参考接口设计，不复制实现，不引入 Qt 依赖** |
| coost | MIT | 思路/接口可借鉴，抽源码时保留版权声明 |
| nlohmann/json v3.11.3 | MIT | 已引入 `third_party/nlohmann/`，声明见 README 与 `LICENSE.MIT` |
| xpack（xyz347/xpack） | Apache-2.0 | `yypack/` 9 个头文件移植自 xpack，已引入 `third_party/xpack/`，完整许可文本见 `third_party/xpack/LICENSE`，各文件头保留原始版权与许可声明 |
| 自研（AES / 哈希 / 编解码 / 缓存 / 限流 / CSV 等） | 随本库 | 无第三方依赖 |

---

## 五、验证记录

| 日期 | 范围 | 结果 | 报告 |
|---|---|---|---|
| 2026-11-26 | P0-1 ~ P1-2 首批模块（语言级/字符串/加密/内存/持久化/文件系统/JSON） | Linux 全量 0 error；12 个新单测通过（4211 断言） | 原《yytools工具类开发任务清单.md》§五（已并入本文） |
| 2026-11-27 | Windows / MSVC | 库 + 21 demo + 24 单测全生成，**0 error / 0 warning**，24/24 单测通过 | 《Windows平台MSVC编译测试报告.md》 |
| 2026-12-09 | PC + Android（P1 批次 12 项：AES / mmap / watcher / walk+glob / copyTree / stdPath / mem+disk / CSV / LRU-TTL / 令牌桶 / daemonize / chmod） | 双端 **0 error / 0 warning**，34/34 demo PASS；修复 3 个功能级缺陷（进程超时失效、超时后返回慢、fd 传递失败） | 《yytools双端编译测试报告.md》 |
| 2026-12-09 | **P0 批次**（T-01 ~ T-05：base64url/base32、HTML/XML/shell 转义、进程判活/进程列表、子进程环境+脱离会话、xxHash/MurmurHash3、枚举↔字符串） | PC：**34/34 单测全绿**（新增 `test_os_proc` / `test_hash_fast` / `test_enum_str`）、**37/37 demo 通过**；Android（arm64-v8a / Android 16 实机）：交叉编译 0 error / 0 warning，**37/37 demo PASS、34 个单测 0 失败**（33 通过 + `test_yy_share_memory` 因无 System V 共享内存按平台跳过）；顺带修复 `test_blocking_queue` mpmc 死锁、`test_encoding` 的 Android iconv 用例、`test_yy_share_memory` 的 Android 平台守卫 | 本文件 §五 |
| 2026-12-11 | **Qt 风格能力补齐批次**（`sync.h` 读写锁+信号量、`double_buffer.h` 双缓冲、`data_stream.h` 二进制数据流、`file.h` 文件对象+文件信息、`sys_info.h` 的 `yy::SysInfo`、`stream_buffer.h` 流式生产者/消费者缓冲） | PC（GCC 13.3）：库 **0 error / 0 warning**，**6 个新单测全绿**（38 + 522 + 68 + 93 + 1076 + 15 = 1812 断言）、**6 个新 demo 全部 PASS**；**全量回归：40/40 单测通过、42/42 demo 通过**（含全部既有模块，无回归）。顺带为 `fs::file` 补 `position()` / `flush()`；修正 `FileInfo::completeSuffix` 的多级后缀取点规则（改为第一个点） | 本文件 §五 |
| 2026-12-11 | **启动参数 flag 批次**（`cmd_line.h` 扩展 + `flag.h` / `src/flag.cpp`） | PC（GCC 13.3）：库 **0 error / 0 warning**，新增 `test_flag`（7 用例 / 50 断言）全绿；**全量 41/41 单测通过**；`demo_flag` / `demo_cmd_line` 手工验证通过（默认值、四种写法、`--`、未知参数、`--help`）。顺带修正 `demo_cmd_line` 的 Test 4/5（原 Test 5 因首 token 被当程序名而输出 age=1）与字符串构造的空格分词缺陷 | 本文件 §五 |
| 2026-12-11 | **P-01 单测补齐批次 1**（`test_aes` / `test_cache` / `test_csv` / `test_fs_ext` / `test_rate_limit` / `test_tree` / `test_triple_buffer` / `test_datatime`） | PC（GCC 13.3）：库 **0 error / 0 warning**；新增 8 个单测（AES 4 用例、cache 5、csv 3、fs_ext 4、rate_limit 5、tree 3、triple_buffer 3、datatime 3）；**全量 49/49 单测通过**，`test_triple_buffer` 并发用例重复 20 次 0 失败。顺带修正 `TripleBuffer` 的并发实现（共享原子状态 + 新数据标志，重复 `read()` 不再回跳）与 `getMilliSecondsCount` 的错误注释（实为单调时钟） | 本文件 §五 |
| 2026-12-18 | **yypack 反射/打印/JSON 编解码批次**（`yypack_reflect.h` / `yypack_data_stream.h` / `yypack_struct_str.h` / `yypack_json.h` + `yypack/`；`serialize.h`、`struct_out_str.h` 归档 `standalone/`） | PC（GCC 13.3）：**全量 52/52 单测通过**；新增 `test_yypack_json`（106 断言）、`test_struct_str` 全绿，相关 5 个 demo 全部 PASS；Android（NDK r27d）/ QNX 7.1 / Win32（MinGW i686）新单测与相关 demo 交叉编译通过；`standalone/serialize.h` 修复 C++03 下 `nullptr` 编译问题并在 C++03/11/14/17/20 通过单文件独立编译 |
| 2026-12-16 | **模板版 flag 批次**（`flag.h` / `src/flag.cpp` 新增 `DEF_FIELD` + `FieldRegistrar`，绑定结构体成员、类型推导、不限个数别名） | PC（GCC 13.3）：`test_flag` 50 断言 + `test_flag_field` 60 断言全绿（help 文本改 coost 风格 `-port,-p [int, default=X]`，`test_flag` 相应断言更新）；**Android 实机**（NDK r27d arm64-v8a，Android 16）：交叉编译 0 error / 0 warning，`test_flag` / `test_flag_field` / `demo_flag_field` 真机执行全绿；**Win10 实机**（mingw i686 交叉静态 PE32 → Win10 Pro 执行）：`test_flag` / `test_flag_field` / `demo_flag_field` 全绿；**QNX 7.1 SDP aarch64 交叉编译**：195/195 目标 0 error / 0 warning（修复 `process.cpp` 的 `pipe2`/`environ` 平台缺口、顶层 CMake `_C2` 前缀头作用域、`iconv`/`socket` 链接库）。期间修复 `FlagInfo::type` 用 signed `char` 承载 `FieldKind`（120~131）导致 GCC 静默丢弃 switch case、double/string 解析恒失败的问题 | 本文件 §五 |

> 注（2026-12-11 复核）：上表「Qt 风格能力补齐批次」那行记的"42/42 demo"与当时仓库实际
> 可执行目标数 **43**（42 个 `demo_*.cpp` + `serialize_demo.cpp`）不一致；新增 `demo_flag`
> 后为 **44**。需下次全量复跑确认后修正原记录。

复现命令见《yytools双端编译测试报告.md》第六章。

---

## 六、单测覆盖缺口（已实现但无 Catch2）

> 这些模块目前只有 demo 级验证，改动时需人工跑 demo。补齐计划见《yytools待实现模块.md》"配套项"。

`fs_watcher.h`、`sys_info.h`（仅 `os::memInfo/diskFree/stdPath` 未覆盖，`SysInfo` 已有 `test_sysinfo`）、`daemon.h`、`mapped_file.h`、`standalone/serialize.h`、`standalone/struct_out_str.h`、`exception.h`、`fifo.h`、`library_guard.h`。

> 计数：**8 个完整缺口 + 1 个部分缺口**（`sys_info.h`）。`yypack_reflect.h` 由 `test_data_stream` / `test_struct_str` / `test_yypack_json` 覆盖，不在缺口内。
> 2026-12-11 已补：`test_aes` / `test_cache` / `test_csv` / `test_fs_ext` / `test_rate_limit` / `test_tree` / `test_triple_buffer` / `test_datatime`（8 个模块，从本清单移除）。

> `os.h` 已随 P0 批次补上 `test_os_proc`（进程判活 / 进程列表），从本清单移除。
> 原 P-04 记录的"`test_file_cipher` 需随 AES-CTR 调整 XOR 占位断言"已确认消解：
> 现文件里只剩"自定义 StreamCipher 注入"这条合法用例，断言与 AES-256-CTR 一致。
