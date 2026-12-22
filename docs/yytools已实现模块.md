# yytools 已实现模块台账

> 维护基线：2026-12-21（最近一次全量回归见「五、验证记录」；本轮按源码复核规模统计）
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
| 公开头文件 | 94 | 顶层 `libyytools/include/yy/*.h` 76 个（含 `xml.h`、`yypack_xml.h`）+ `yypack/` 15 个 + `standalone/` 3 个 |
| 实现源文件 | 42 | `libyytools/src/*.cpp`（含内部私有头；`toml_settings.cpp` / `xml_impl.cpp`——pugixml 实现体唯一编译单元） |
| demo | 49 | `demo/demo_*.cpp` |
| Catch2 单测 | 74 | `catch_test/test_*.cpp`（含 `test_xml` / `test_yypack_xml`） |
| 第三方依赖 | 4 | nlohmann/json v3.11.3（MIT，单头文件）；toml++ v3.4.0（MIT，单头文件）；pugixml v1.16（MIT，一 h 一 cpp，实现体经 `src/xml_impl.cpp` 编入库）；xpack（Apache-2.0，单头文件，已移植改名为 `yypack/`） |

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
| 库生命周期 | `library_guard.h` | `yy::LibraryGuard`：main 栈上构造初始化、析构按序释放（定时器 → 线程池 → 日志刷盘） | demo_small_tools | test_library_guard |
| 枚举字符串映射 | `enum_str.h` | `YY_ENUM_DEFINE(Name, (A,1), (B,2) ...)` 一条宏生成 `enum class` + `EnumTraits` 特化；`enumToString` / `stringToEnum` / `enumFromString` / `enumCount`；未注册值返回 `""` / `nullopt`，纯头文件、多 TU 无 ODR 问题 | demo_enum_str | test_enum_str |
| 基础设施 | `export.h` / `global_macro.h` / `platform_compat.h` | `YY_API` 导出（静态/动态双分支）、Pimpl / 禁拷贝宏、平台兼容宏与 `NOMINMAX` 兜底 | — | — |

### 2. 字符串与编码

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 字符串工具 | `string.h` | 查找（contains / startsWith / endsWith / indexOf / lastIndexOf）、`replaceAll`、`join`、`split`（多分隔符 / limit）、`trim*`、`padLeft/Right`、`toLower/Upper`、`toInt/toDouble`、`stringSplit`、`getFileBaseName`、`getSelfProcessName`；**转义**：`htmlEscape/Unescape`、`xmlEscape/Unescape`（控符过滤）、`shellQuote`、`shellEscape(ShellFlavor)`；**快速匹配**：`yy::StringMatcher`（Boyer-Moore-Horspool 预编译跳表，与 `std::string::find` 逐位置一致） | demo_string / demo_escape | test_string_ext |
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
| TOML 配置 | `toml_settings.h` | `yy::TomlSettings`：toml++ v3.4.0（MIT，vendored）非抛式适配，接口对齐 `IniSettings`（section.key / get/set / save 原子写）；语法错误带行号；`TOML_EXCEPTIONS=0` 编译期关异常 | — | test_toml_settings |
| JSON | `json.h` | nlohmann 非抛式适配：`jsonParse` / `jsonDump` / `jsonFind`（路径取值）/ `jsonGet` / `jsonValue` | demo_json | test_json |
| CBOR | `cbor.h` | `yy::cborEncode` / `yy::cborDecode`：nlohmann 内置 `to_cbor/from_cbor` 非抛式封装（严格模式，尾随多余字节判失败）；与 Python `cbor2` 互通；**float16 / 超 2^53 大整数策略**：JSON 载体下不做特殊处理，超大整数调用方需自行字符串化 | — | test_cbor |
| 浮点转字符串 | `dtoa.h` | `yy::dtoa(double/float)`：现代平台转发 `std::to_chars`（最短往返），QNX GCC 8.3 回退 `snprintf("%.17g")`；inf/nan 不抛异常 | — | test_dtoa |
| CSV | `csv.h` | `csvRead` / `csvWrite` / `csvParseLine`：引号、双引号转义、字段内换行、CRLF/LF | demo_csv | test_csv |
| 独立序列化 | `standalone/serialize.h` | 独立单文件，结构体 ↔ 字符串/JSON/XML，自动适配 C++03/14/17/20 | demo_standalone_serialize | test_serialize_standalone |
| 独立结构体打印 | `standalone/struct_out_str.h` | 独立单文件，`XPACK_EXT_STR` + `STR_STRU`（C++20 输出，C++17 fallback） | demo_standalone_struct_out_str | test_struct_out_str（C++17 下验证 no-op 退化行为） |
| 成员反射 | `yypack_reflect.h` | `YY_PACK_REFLECT(Type, member...)` 类外声明反射成员（≤30 个），生成 `yy::YYReflectTraits<T>`；同一份声明供 DataStream、结构体打印与 JSON 隐式吸收复用；纯 C++17 | demo_data_stream、demo_struct_str | test_data_stream、test_struct_str |
| URL | `url.h` | `parseUrl` / `urlToString` / `urlEncode` / `urlDecode` / `buildQuery` / `parseQuery` | demo_url | test_url |
| 二进制数据流 | `yypack_data_stream.h` | `yy::DataStream`（类 QDataStream）：**流级**连续读写 `<<obj >>obj`、字节序（大端默认/小端）、协议版本 + 流头、状态码与错误串；覆盖全套 STL 容器、`YY_PACK_REFLECT` 声明的自定义结构体及任意嵌套 | demo_data_stream | test_data_stream |
| 结构体打印 | `yypack_struct_str.h` | 纯 C++17：`YY_STRUCT_STR` / `yy::structToStr`，支持嵌套、数组、第三方结构体 | demo_struct_str | test_struct_str |
| JSON 编解码 | `yypack_json.h`（+ `yypack/`） | 基于 nlohmann/json 的 `YY_PACK_JSON`：O/X/M/A/AF/I/B/C/E 分组，OE/M/EN/SL FLAG，别名/继承/位域/自定义编解码，非抛式 `yypack::json_pack` | demo_yypack_json | test_yypack_json |
| XML 编解码 | `yypack_xml.h`（+ `yypack/`） | 基于 pugixml 的 `YY_PACK_JSON` XML 后端（与 JSON 共用宏声明）：ATTR/XML_CONTENT FLAG，`xml:vl@elem` 数组元素标签、`sbs` 平铺、`cdata` 别名；`encode(val, root)` 单根，非抛式 `yypack::xml_pack` | — | test_yypack_xml |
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
| 文件监听 | `fs_watcher.h` | `yy::FileSystemWatcher`：Linux/Android inotify（递归注册子目录）；Windows `ReadDirectoryChangesW` + `OVERLAPPED`（递归子树、缓冲区拼包、路径还原，失败回落轮询）；QNX 及其余平台轮询实现（readdir + mtime/size 比对，rename 合并为 delete+create，`setPollIntervalMs()` 可配）；`poll(timeout)` / `run()`，回调同步触发，50ms 事件去抖 | demo_fs_watcher | test_fs_watcher |
| 内存映射 | `mapped_file.h` | `yy::MappedFile`：只读 / 读写映射、`flush()`、RAII 自动 munmap、移动语义 | demo_mapped_file | test_mapped_file |
| 原子写文件 | `save_file.h` | `yy::SaveFile`：写临时文件 → `commit()` 原子 rename，防写坏 | demo_settings | test_save_file |
| 跨进程文件锁 | `lock_file.h` | `yy::LockFile`：O_EXCL + PID 存活检测 + mtime 心跳，陈旧锁自动抢占 | demo_settings | test_lock_file |
| 文件对象 / 文件信息 | `file.h` | `yy::File`（类 QFile）：绑定路径 + `readAll/readLine/writeLine/seek/size/pos/flush/atEnd/errorString`，`FileMode` 可组合；`yy::FileInfo`（类 QFileInfo）：绑定路径，`exists/isDir/isFile/size/lastModified/baseName/completeBaseName/suffix/completeSuffix/absolutePath/canonicalPath`；底层复用 `yy::fs` | demo_file | test_file |

### 6. 系统 / 进程 / IPC

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 系统信息 | `os.h` | `env / homedir / cwd / exepath / exedir / exename / pid / cpunum / pagesize / sleep`；**进程**：`isProcessAlive`（僵尸按已退出处理）、`listProcesses` → `ProcEntry{pid,ppid,name,cmdline}`（/proc 或 Toolhelp32） | demo_sys_info | test_os_proc |
| 资源与标准路径 | `sys_info.h` | `os::memInfo()`（含进程 RSS / swap）、`os::diskFree(path)`、`os::stdPath(StdPath)`（XDG / APPDATA / Android 私有目录） | demo_sys_info | test_sysinfo |
| 平台标识信息 | `sys_info.h` | `yy::SysInfo`（类 QSysInfo，全静态）：`kernelType/kernelVersion/productType/productVersion/prettyProductName/machineUniqueId/hostName/currentCpuArchitecture/buildAbi` | demo_platform_info | test_sysinfo |
| 守护进程化 | `daemon.h` | `yy::daemonize(DaemonOptions)`：double-fork + setsid + chdir + umask + stdio 重定向 + pidfile | demo_daemon | test_daemon |
| 子进程 | `process.h` | `yy::Process`：start / 管道捕获 stdout+stderr / `waitForFinished(timeout)` / `terminate` / `kill`（**按进程组终止整棵树**）；`setEnvironment` / `clearEnvironment` / `setWorkingDir`（只影响子进程）、`startDetached`（POSIX double-fork / Windows `DETACHED_PROCESS`） | demo_process | test_process |
| 共享内存 | `share_memory.h` | `PosixShareMemory` / `SysvShareMemory` / `AnonymousShareMemory` / `DmaShareMemory`（dma-heap、QNX typed memory）/ `ShmFdTransfer`（SCM_RIGHTS 传 fd） | demo_share_memory | test_yy_share_memory |
| 命名管道 | `fifo.h` | `CFifoWrite` / `CFifoRead`：**单向** FIFO / Windows 命名管道，读端独立线程 | — | test_fifo |
| 消息队列 | `msg_queue.h` | `yy::MsgQueue`：跨平台带边界报文 IPC；Linux 优先 POSIX mqueue（失败自动回退 SysV）、Android 仅 SysV（内核禁用时 init=false 优雅降级）、QNX 仅 POSIX mqueue、Windows stub；`send/trySend/recv/tryRecv` 阻塞/非阻塞双模式 + `setCapacity`（仅 SysV 后端可调） | — | test_msg_queue |

### 7. 并发与线程

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 任务线程池 | `task_thread_pool.h` | `pushBack/pushFront`、`startRun(n)`、`tryStop/waitStop`、`clearTask`、`getDefaultQueue()` 全局默认池；有界队列 + 5 种饱和策略（`SaturationPolicy`）、`getStats()` 运行统计、`shutdown/shutdownNow/awaitTermination` 两层关闭语义 | demo_task_thread_pool | test_yy_task_thread_pool |
| 动态线程池 | `dynamic_thread_pool.h` | `yy::DynamicThreadPool`：core/max 线程数模型、队列占用超阈值自动扩容、空闲超过 keep_alive 自动缩容回 core、有界队列 + 饱和策略、扩缩容全程任务不丢不重 | — | test_dynamic_thread_pool |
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
| SPSC 无锁环形队列 | `ring_buffer.h` | `yy::SpscRingBuffer<T>`：单生产者单消费者、定长、无锁、永不阻塞；容量取整到 2 的幂；读写游标各占独立 cache line（`alignas(64)` + `static_assert` 偏移断言防伪共享）；push 满返回 false（不覆盖旧数据）、pop 空返回 false | — | test_ring_buffer |
| 无锁队列 | `lockfree_queue.h` | `yy::MpscQueue<T>`：Vyukov 有界 MPMC（多生产者多消费者均安全，MPSC 即多生产者单消费用法）；push 满 / pop 空返回 false；游标单调推进无 ABA 形态 | — | test_lockfree_queue |
| 无锁对象池 | `lockfree_queue.h` | `yy::LockFreePool<T>`：Treiber 栈 freelist + 64 位打包头（版本号+槽位索引）单字 CAS 防 ABA；acquire/release RAII 句柄语义与 `ObjectPool` 对齐（池满回退堆分配计 fallback） | — | test_lockfree_queue |
| 通用对象池 | `object_pool.h` | `yy::ObjectPool<T>`：RAII 句柄、槽位地址终身稳定、`reset()` 定制点（`T::reset()` > `*p = T{}` > 析构重建）、池满回退与统计、稳态 0 分配；`FramePool<T>`（`frame_pool.h`）改为其薄封装，公开 API 不变 | — | test_object_pool（另有 test_yy_frame_pool 回归不修改通过） |

### 8. 日志 / 调试 / 诊断

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 分级日志 | `debug_log.h` | `MessageLogger` / `MessageLoggerCtrl`：9 级、控制台彩色 / 文件 / 回调、异步线程、轮转（大小/序号/日期）、崩溃信号刷盘、`yyInfo` 等宏；**spdlog 风格 pattern**：`setPattern()` 一次性编译成片段数组（占位符 `%Y %m %d %H %M %S %e %l %L %t %n %s %# %! %v %^…%$`、`%%` 字面量、未知占位符原样输出只告警一次），未设置时输出与历史版本逐字节一致 | demo_debug_log | test_yy_debug_log / test_yy_savelog / test_yy_log_pattern |
| 轻量调试输出 | `standalone/debug_simple.h` | 独立单文件控制台调试打印（线程 ID 已内联，无主库依赖） | — | test_yy_simple_debug |
| 调用栈回溯 | `backtrace.h` | 崩溃现场符号化回溯 | demo_backtrace | test_backtrace |
| 异常处理 | `exception.h` | `processCatchException()`：分类打印 logic/runtime/system_error、bad_alloc | demo_exception | test_exception |
| 崩溃清理 | `src/crash_exit.h`（内部） | `atexit` + POSIX 信号回调，按注册顺序清理（刷日志、释放共享内存） | — | — |

### 9. 其它

| 模块 | 头文件 | 核心能力 | demo | 单测 |
|---|---|---|---|---|
| 命令行解析 | `cmd_line.h` | `yy::CmdLineParser`：`-k=v` / `--k=v` / `-k v` / `--k v` 四种写法；布尔裸开关与显式值；`--` 后全部为位置参数；值内允许 `=`；`has/find/size/str/cmdLine/getArg/args/flags`；`operator[]` 查询无副作用；`getSysCmdline()` | demo_cmd_line | test_yy_cmd_line |
| 启动参数 flag | `flag.h` | coost 风格声明式宏：`DEF_bool / DEF_int32 / DEF_int64 / DEF_uint32 / DEF_uint64 / DEF_double / DEF_string` 展开出 `FLG_xxx`，默认值与说明写在声明处；**模板版 `DEF_FIELD`**：绑定结构体成员（类型自动推导 bool/8~64 位整数含 char/float/double/std::string），默认值取自结构体初始化，**支持不限个数的别名**；`flag::parse`（失败返回 false + err，不退出）、`flag::helpText()`、`flag::args()`；不做配置文件/子命令/环境变量/单位后缀 | demo_flag / demo_flag_field | test_flag / test_flag_field |
| 日期时间 | `datatime.h` | `getTimestamp/getCurrentTimestamp`、毫秒/分钟计数、`setSystemTime`、`getWriteReadTimeSecondCount` | demo_datatime | test_datatime |
| 微基准设施 | `bench/yy_bench.h` | `yy::bench::run(name, iterations, fn)` + `YY_BENCH` 注册宏：多次采样取中位数 / 均值 / min / max / p50 / p95 / p99 / 波动范围与吞吐量（ops/s），`DoNotOptimize` 防优化屏障；`--list` / `--filter=`；自研约 200 行 runner，不引入 Google Benchmark（结果仅用于同机相邻提交相对比较） | bench/bench_main.cpp（BUILD_BENCH=ON） | — |

---

## 二、平台支持矩阵

| 能力 | Linux | Android | Windows | QNX |
|---|---|---|---|---|
| 库本体（C++17） | 已验证 | 已验证（arm64-v8a / API 28，Android 16 实机） | MSVC 编译通过（0 error/0 warning） | 未验证（无 SDP / 目标机） |
| 命名共享内存 `PosixShareMemory` | 可用 | 不可用（bionic 无 `shm_open`） | 不可用 | 可用 |
| 匿名共享内存 | `memfd_create` | `ASharedMemory_create` | 无名文件映射 | `shm_open` + 立即 unlink |
| DMA 共享内存 | dma-heap（需设备节点） | `/dev/dma_heap/system` | 不支持 | typed memory |
| System V 共享内存 | 可用 | 不可用（桩：init 返回 nullptr） | 命名文件映射实现 | 不可用（桩） |
| 消息队列 `yy::MsgQueue` | 可用（POSIX mq 优先 / SysV 回退，已验证 6/6 单测） | 不可用（运行时 ENOSYS：`CONFIG_SYSVIPC` 未启用；init=false 清晰降级日志） | 不可用（init=false stub，不崩链接） | 可用（POSIX mqueue，编译通过） |
| 编码转 GBK / UTF-16 | iconv | 不可用（bionic 无 iconv，明确返回 false） | WinAPI（UTF-16 自行拼装码元） | iconv |
| 文件监听 | inotify（已验证） | inotify | ReadDirectoryChangesW + OVERLAPPED（代码就绪，待 MSVC 实机验证；失败自动回落轮询） | 轮询实现（readdir + mtime/size 比对，待实机验证） |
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

1. **内存分配器**：`yy::alloc/free` 默认直通系统分配器 + 对齐封装，接口按"后端可替换"设计；mimalloc 后端**已评估但未引入**（见《yytools待实现模块.md》第六章"明确不做"）。
2. **编码转换**：标准 C++ 的 `std::codecvt` / `std::wstring_convert` 自 C++17 起废弃且不支持 GBK/本地码页，故完全自研规避，**不新增字符串类，进出统一 `std::string`**。
3. **AES**：S 盒由 GF(2⁸) 求逆 + 仿射变换**程序化生成**，不硬编码常量表，正确性由 FIPS-197 官方向量背书；CFB 加解密必须拆成两个函数（反馈寄存器两侧都装密文），CTR 仍为单一对称函数。
4. **FileCipher**：分段 CTR 计数器起点由 `SHA256(IV ‖ 段序号)` 派生，段间 keystream 独立；相同密钥加密相同明文得到不同密文（随机 IV）；可通过 `FileCipherOptions::cipher` 注入自定义 `StreamCipher`。
5. **MessageBus**：每订阅有界队列 + 丢弃式背压（不提供 Block，避免回调内重入死锁）；`close()` 不可在工作线程回调内调用；帧池形态与 `subscribe<T>` 形态不匹配时走 `type_mismatch` 通道，不触发回调。
6. **FramePool / ObjectPool**：池满时形态 A 回退普通堆分配、形态 B 扩槽位（上限 4096），都不阻塞不丢帧；`pool_fallback > 0` 说明在途帧超过 `pool_capacity`。T-18 重构后 `FramePool<T>` 是 `yy::ObjectPool<T>`（`object_pool.h`）的薄封装；**继承约束写死**：`ObjectPool<T>` 是唯一带 `enable_shared_from_this` 的层级，`FramePool<T>` 不得再挂第二层（`shared_ptr` 只给一个基类赋 `weak_this`，双层会 `bad_weak_ptr`）。
7. **FileSystemWatcher**：回调在 `poll()` / `run()` 的调用线程**同步触发**，需要后台监听时自行起线程；遍历不跟随符号链接进子目录（避免环路）。Windows `ReadDirectoryChangesW` 打开 / 投递失败时**整体回落轮询**（不返回 false）；轮询实现按快照比对，目录 mtime 随子项变化会误报，已过滤目录的 Modified 事件；编辑器保存常见 modify+rename 连发有 50ms 去抖。
8. **fs / fs_ext**：基于 POSIX / WinAPI 原生 API 实现，**刻意不用 `std::filesystem`**（规避 QNX libc++8 兼容问题）；`copyTree` 不跟随符号链接。
9. **Process**：子进程 fork 后 `setpgid(0,0)` 成为进程组组长，超时 `kill(-pid, SIGKILL)` 终止整棵进程树；`start()` 依赖 failPipe 的 `O_CLOEXEC` 语义（exec 成功即 EOF），**不要清除该标志**。
10. **ShareMemory**：`sendFd()` 的 `msg_controllen` 必须精确等于 `CMSG_SPACE(sizeof(int))`（偏大会 `EINVAL`）；控制数组大小仍固定 64 字节以兼容 QNX。
11. **IniSettings / SaveFile / LockFile**：写入走"临时文件 + 原子 rename"；`LockFile` 用 PID 存活检测 + mtime 心跳判定陈旧锁，**只在本机有意义**（跨机不适用）。
12. **SPSC 环形队列 / 无锁队列**：`SpscRingBuffer` 与 `MpscQueue` 都是"满即失败"契约（丢弃决策交给调用者），与 `BlockingQueue` 的阻塞语义、`TripleBuffer` 的丢帧语义互补不互替；内存序由槽位序号 acquire/release 承担，游标推进用 relaxed CAS。`MpscQueue` 成员初始化顺序有坑：`_mask` 必须声明在 `_cells` 之前（构造列表依赖）。
13. **无锁池 ABA**：`LockFreePool` 的 freelist 头用 64 位打包值（高 32 位版本号 + 低 32 位槽位索引）单字 CAS，任何 push/pop 都推进版本号；ABA 处理方式写死在头注释（T-21 验收项）。
14. **日志 pattern**：pattern 在 `setPattern()` 时一次性编译成片段数组（spdlog 的做法），每条日志只做顺序格式化；颜色区间 `%^…%$` 仅控制台着色（文件输出不含转义码）；只借鉴 spdlog 的实现方式，不引入其依赖。
12. **standalone/struct_out_str**：独立单文件打印工具保持原兼容行为（C++20 完整输出，C++17 下 `STR_STRU` / `XPACK_EXT_STR` 退化为 no-op）；主目录新打印头 `yypack_struct_str.h` 为纯 C++17 实现，不再有此退化。
13. **fifo.h 是单向管道**；双向本机控制流请用兄弟工程 yynet 的 `unix_socket`。
14. **单测覆盖缺口收敛**：`datatime` / `tree` / `triple_buffer` / `struct_str` 等已于 2026-12-11 批次补齐 Catch2；当前剩余缺口清单见"六、单测覆盖缺口"（补齐计划对应《yytools待实现模块.md》P-01）。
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
27. **TaskThreadPool 有界队列与饱和策略**（2026-12-21 升级）：默认 `queue_capacity=0` 无界，行为与旧版完全一致；配置容量后 `pushBack/commit` 队列满时按 `SaturationPolicy` 处理（kCallerRuns 默认 / kBlock / kDiscardOldest / kDiscardNewest / kAbort）。**语义修正**：旧 worker 循环 `while(!flag_stop)` 在停止后存在"已排队任务不被消费"的竞态，现改为**确定性排空**（tryStop 后 worker 把队列执行完才退出），与 `message_bus.cpp` 注释中"waitStop 不排空剩余任务"的旧描述不一致处以现行为准（message_bus 已在 close 里先行等待 inflight 归零再 waitStop，行为兼容）。**注意**：kCallerRuns / kBlock 的饱和路径在**持锁状态**执行任务（与 Java CallerRunsPolicy 一致的取舍，换取无需第二个任务队列），任务体内不得再向同池提交任务，否则死锁；`shutdownNow` 丢弃的 `commit` 任务其 future 以 `broken_promise` 异常呈现，不会永久阻塞。
28. **DynamicThreadPool 与 TaskThreadPool 并存而非合并**：固定大小池保持极简（单 mutex + deque + condition_variable），动态池（core/max + keep_alive 空闲回收）单独成类 —— 线程数模型对锁粒度与 worker 生命周期管理的要求差异太大，folly/tbb/Java 标准库均提供多个池实现。扩容在 pushBack 内联完成（队列占用 ≥ expand_threshold% 且未达 max），缩容由 worker 自判（wait_until(keep_alive) 超时且 total > core 时自行退出）；keep_alive 建议 ≥ 1s 防抖动。`pushFront` 插队语义优先、不受容量约束（这是有意设计：插队本身就是打破队列秩序的操作，再受容量限制会让"紧急任务"在最需要插队时反而进不来）。
29. **MsgQueue 多后端 + 运行时自动回退**（2026-12-21）：编译时按平台选择后端组合，Linux glibc POSIX mqueue + SysV 双编，运行时优先 POSIX（失败自动 SysV）；Android NDK 仅 SysV（无 mqueue.h），内核禁用 CONFIG_SYSVIPC 时 ENOSYS 直接返回 init=false + 清晰日志；QNX 仅 POSIX mqueue（SysV msg API 在 `__NYI` 守卫下不可编译）；Windows 无 SysV/无 POSIX mq → stub（init=false，不崩链接）。POSIX mqueue 内核默认 `msg_max=10` / `msgsize_max=8192`（`/proc/sys/fs/mqueue/`），init 先按请求值提交 `mq_attr`，EINVAL 自动降级到内核默认值再试；POSIX `mq_setattr` 不开放 `maxmsg/msgsize` 修改，`setCapacity()` 仅 SysV 后端有效（调整 `msg_qbytes`，默认 16384）。队列生命周期：POSIX mq 有引用计数（最后一个描述符关闭时内核销毁），SysV 需创建方 IPC_RMID 手动清理——本类统一按"init(create=true) 的进程负责最终清理"语义执行，多进程序列里创建方应最后退出。命名归一：POSIX mqueue 名称强制 `"/"` 开头、中间无 `"/"`；SysV 用 FNV-1a 哈希转 `key_t`（规避 ftok 依赖文件 inode 的缺陷）。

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
| 2026-12-21 | **线程池升级批次**（`task_thread_pool.h` 有界队列+5 种饱和策略+`getStats()` 统计+两层关闭语义；新增 `dynamic_thread_pool.h` DynamicThreadPool：core/max 扩缩容+keep_alive 空闲回收） | PC（GCC 13.3）：库全量构建 0 error；`test_yy_task_thread_pool` 扩至 11 用例（含 10 万并发 commit 计数断言）全绿，新增 `test_dynamic_thread_pool` 8 用例（5000 并发任务不丢不重、扩容/缩容、shutdownNow future 报错）全绿；**全量回归 56/56 单测通过**（含依赖线程池的 timer / message_bus / signal_slot，无回归）。修正旧 worker 循环停止后不排空队列的竞态语义 | 本文件 §五 |
| 2026-12-21 | **P0 批次**（T-20 日志 pattern / T-06 SPSC 无锁环形队列 / T-21 无锁队列+无锁池 / T-18 FramePool 去业务化+ObjectPool / T-17 微基准设施 / P-02 文件监听 Windows+QNX 分支 / P-01 单测补齐（daemon / mapped_file / serialize / struct_out_str / exception / fifo / library_guard / sys_info） / P-05 台账同步） | PC（GCC 13.3）：库全量构建 0 error；新增单测 `test_ring_buffer` / `test_object_pool` / `test_lockfree_queue` / `test_yy_log_pattern` / `test_fs_watcher` / `test_daemon` / `test_mapped_file` / `test_serialize_standalone` / `test_struct_out_str` / `test_exception` / `test_fifo` / `test_library_guard` 全绿（`test_sysinfo` 追加 `os::memInfo/diskFree/stdPath` 用例）；**全量回归 68/68 单测通过**，`test_yy_frame_pool` / `test_yy_debug_log` / `test_yy_savelog` **不修改即通过**（重构无回归）；微基准 `yy_bench`（BUILD_BENCH=ON）跑通：SPSC 3.3ns/op vs 加锁队列 26.9ns/op、无锁池 46ns vs 加锁池 65ns、pattern 日志 1964ns vs 默认 3959ns（同机相对比较）；顺带修复 `CFifoWrite::init` 无条件 remove+重建 FIFO 导致读端阻塞旧 inode、写端恒 ENXIO 的功能缺陷（test_fifo 时序用例抓到）。**Android（NDK arm64-v8a / API 28）交叉编译：库 + 全部 68 个测试 0 error / 0 warning**。Windows 分支（ReadDirectoryChangesW）与 QNX 轮询分支为新增代码，PC 上以行为测试覆盖，实机验证待 MSVC / QNX 环境 | 本文件 §五 |
| 2026-12-21 | **消息队列批次**（新增 `msg_queue.h` / `src/msg_queue.cpp` / `catch_test/test_msg_queue.cpp`） | PC（GCC 13.3）：**全量 ctest 69/69 通过**（新增 test_msg_queue 6 用例 / 444 断言全绿，覆盖：init 失败路径、同进程阻塞回环、trySend/tryRecv 非阻塞语义、多条 FIFO 顺序、fork 跨进程 owner 清理）；Linux 运行时自动走 POSIX mqueue 优先 → SysV 回退（当前 `/proc/sys/fs/mqueue/msg_max=10` 内核上限导致 POSIX 首次 init EINVAL 后自动回退 SysV，**用例逐打印日志验证回退行为**）。Android（NDK r27d arm64-v8a / API 28）：**交叉编译 0 error / 0 warning**；真机运行内核 `CONFIG_SYSVIPC is not set` → `init()` 返回 false + 清晰降级日志，与 SSH 模块缺 libssh2 的降级模式一致。QNX 7.1 aarch64 交叉编译：**构建通过**（POSIX mqueue 后端，SysV 在 `__NYI` 守卫下不可编译；`mq_setflags` / `mq_getflags` 非 POSIX 标准，改用 `mq_timedsend/mq_timedreceive` 零超时实现非阻塞）。Windows stub：编译通过，运行时 init=false | 本文件 §五 |
| 2026-12-22 | **低成本批次**（T-02 CBOR 适配层 `cbor.h` / T-03 `yy::StringMatcher` 并入 `string.h` / T-05 TOML 配置 `toml_settings.h` + vendored toml++ v3.4.0 / T-06 浮点转字符串 `dtoa.h`） | PC（GCC 13.3）：库全量构建 0 error；**全量 ctest 72/72 通过**（新增 `test_cbor` / `test_dtoa` / `test_toml_settings` 全绿，`test_string_ext` 追加 StringMatcher 用例全绿；StringMatcher 与 `std::string::find` 逐位置对比含空模式 / 模式长于文本 / 重叠出现 / 含 `\0` / 5000 字节大文本 136 个采样点全过）；**Python cbor2 互通双向验证**：C++ 编码 CBOR → Python `cbor2.loads` 解出全部字段（含中文 / 负数 / 布尔 / null / 嵌套数组），Python 编码 → C++ `cborDecode` 解出完全一致。**Android（NDK r27d arm64-v8a / API 28）交叉编译**：库 + 全部 72 个测试 0 error / 0 warning。**QNX 7.1 aarch64 交叉编译**：库 + 全部测试构建通过（仅 toml++ 自身 alignment 警告，无 error）。toml++ 走 `TOML_EXCEPTIONS=0` no-exception 模式（parse 返回 `parse_result` 含错误状态），与本库"bool + err 出参"风格一致；`TomlSettings` 用 pimpl 把 48 万行 toml.hpp 隔离在单个 .cpp，消费端 TU 编译时间不受影响 | 本文件 §五 |
| 2026-12-22 | **P-03 配套脚本**（`scripts/count.sh` 一键刷新规模统计） | 对比模式：真实计数（公开头 89 / 实现源 41 / demo 49 / Catch2 单测 72 / 第三方依赖 3）与文档当前值全部一致（5/5 OK）；`--write` 模式幂等（数字已一致时改写前后 diff 为空）；计数口径与《已实现》规模统计表逐行对齐，落地模块后跑一遍即可防漂移 | 本文件 §五 |

> 注（2026-12-21 复核）：上表「Qt 风格能力补齐批次」那行记的"42/42 demo"与当时仓库实际
> 可执行目标数不一致（另有 `serialize_demo.cpp` 等非 `demo_*.cpp` 命名目标）；
> 当前 `demo/` 下 `demo_*.cpp` 实数 **49**（见规模统计表，已与本轮 `ls` 核对一致）。
> 历史行原始记录不改，以规模统计表为准。

复现命令见《yytools双端编译测试报告.md》第六章。

---

## 六、单测覆盖缺口（已实现但无 Catch2）

> 2026-12-21 P-01 批次完成后**本清单已清零**：`fs_watcher.h`（test_fs_watcher）、
> `sys_info.h` 的 `os::memInfo/diskFree/stdPath`（test_sysinfo 追加）、`daemon.h`
> （test_daemon）、`mapped_file.h`（test_mapped_file）、`standalone/serialize.h`
> （test_serialize_standalone）、`standalone/struct_out_str.h`（test_struct_out_str，
> C++17 下验证 no-op 退化行为；C++20 真实输出需 -std=c++20 构建另行验证）、
> `exception.h`（test_exception）、`fifo.h`（test_fifo）、`library_guard.h`
> （test_library_guard）全部补齐。
> 此前批次已补：test_aes / test_cache / test_csv / test_fs_ext / test_rate_limit /
> test_tree / test_triple_buffer / test_datatime（2026-12-11）、test_os_proc（P0 批次）。
> 新增模块 object_pool / ring_buffer / lockfree_queue / debug_log pattern 均随实现
> 同提交带测试落地。