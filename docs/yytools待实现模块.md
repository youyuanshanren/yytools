# yytools 待实现模块

> 维护基线：2026-12-09
> 用途：yytools **尚未实现（或未完整实现）** 的能力池，按优先级排序，作为迭代待办。
> 成对文档：《yytools已实现模块.md》。
> 本文件由原《Qt与coost实用工具类汇总.md》《yytools工具类开发任务清单.md》《yytools功能缺口清单.md》三份文档去重合并而来：原 20 余条重复项归并为 **16 个待实现模块 + 5 项配套工作**，已逐条标注来源。

## 维护约定（两份文档必须成对更新）

1. **实现完成后**：把本文件对应条目**整段删除** → 在《yytools已实现模块.md》新增一行/一节，并在其"验证记录"追加结果。
2. **新增需求**：先确认《已实现》里没有，再按优先级插入本文件；同一能力只允许出现一次（禁止再出现"汇总/任务清单/缺口清单"三份各写一遍的情况）。
3. 条目编号 `T-xx` / `P-xx` **不复用**，删除后编号留空，避免交叉引用错乱。
4. 优先级定义：**P0** 近期该做（成本低、收益直接）｜**P1** 有价值，排期做｜**P2** 按需/先评估｜**X** 明确不做。
5. 每一项必须写清"建议接口 + 验收标准"，否则不进本清单（避免只列名词无法验收）。

---

## 一、总览

| 编号 | 模块 | 优先级 | 成本 | 外部依赖 | 来源 |
|---|---|---|---|---|---|
| T-06 | SPSC 无锁环形队列 / 通用对象池 | P1 | 中 | 无（纯头模板） | 缺口清单 P2-9 |
| T-07 | 动态类型容器（QVariant 风格） | P1 | 中 | 无（`std::variant`） | 缺口清单 P2-5 + 汇总文档 QVariant |
| T-08 | Cron 表达式定时调度 | P1 | 中 | 无 | 缺口清单 P2-2 + 汇总文档 co/tasked.h |
| T-09 | zlib / gzip 压缩解压封装 | P1 | 中 | zlib（可选编译） | 缺口清单 P2-3 + 汇总文档 qCompress |
| T-10 | TOML 配置读写 | P1 | 中 | 待定（toml++ / 自研） | 缺口清单 P2-4 |
| T-11 | CBOR 编解码 | P1 | 中高 | 无（自研）或 libcbor | 汇总文档 QCborValue |
| T-12 | 快速子串匹配（预编译模式） | P1 | 低 | 无 | 汇总文档 QByteArrayMatcher |
| T-13 | 读写锁 / 带超时信号量 | P2 | 低 | 无 | 汇总文档 QReadWriteLock / QSemaphore |
| T-14 | 快速浮点转字符串（dtoa） | P2 | 中 | 无 | 汇总文档 co/dtoa.h |
| T-15 | 线程局部错误码约定 | P2 | 低 | 无 | 汇总文档 co/error.h |
| T-16 | 原子操作兼容封装 | P2 | 低 | 无 | 汇总文档 co/atomic.h |
| P-01 | Catch2 单测补齐（17 个模块） | P0 | 中 | Catch2（已内置） | 本文档整理时发现 |
| P-02 | Windows 文件监听分支（ReadDirectoryChangesW） | P1 | 中 | WinAPI | 双端报告 §8.3 / 缺口清单已知取舍 |
| P-03 | QNX 实机回归验证 | P1 | 中 | QNX SDP + 目标机 | 双端报告 §七 |
| P-05 | 模块落地时同步 README / 台账 | P0 | 极低 | 无 | 本文档维护约定 |

---

## 二、P0 明细

> **T-01 ~ T-05 已于 2026-12-09 全部落地**：base64url/base32、HTML/XML/shell 转义、
> 进程判活/进程列表/子进程环境、xxHash/MurmurHash3、枚举↔字符串映射。
> 接口、demo、单测与平台限制见《yytools已实现模块.md》。
> 原 **P-04**（`test_file_cipher` 的 XOR 占位断言）已随 AES-256-CTR 改版自然消解，
> 当前 `catch_test/test_file_cipher.cpp` 只剩"自定义 StreamCipher 注入"这条合法用例。
>
> 当前 P0 剩余工作只有配套项 **P-01**（17 个模块的 Catch2 补齐）与 **P-05**（台账同步纪律）。

---

## 三、P1 明细

### T-06 SPSC 无锁环形队列 / 通用对象池（P1，中）

- **目标**：`TripleBuffer` 只覆盖"取最新"场景，`FramePool` 专用于消息总线；通用定长环形队列与对象池缺位（采集/渲染/日志落盘线程常需）。
- **建议接口**（新头 `ring_buffer.h` / `object_pool.h`）：
  - `SpscRingBuffer<T>`：容量须为 2 的幂，`bool push(T&&)`、`bool pop(T&)`、`size()/capacity()`、cache-line 对齐避免伪共享
  - `ObjectPool<T>`：`acquire()` → RAII 句柄，`release` 归池；可指定预分配块数与 `reset()` 定制点（与 `FramePool` 一致的探测顺序）
- **验收**：多线程压测（百万条）无丢失/无重复/无撕裂；对象池稳态分配次数为 0；与 `FramePool` 的边界在头注释里写清（前者通用、后者绑定 MessageBus 类型路由）。

### T-07 动态类型容器（P1，中）

- **目标**：消息总线 payload、配置项通用载体、跨模块弱类型传参。
- **建议接口**（新头 `value.h`）：
  ```cpp
  yy::Value v = 42;            // variant<nullptr_t,bool,int64_t,double,string,bytes>
  v.is<int64_t>(); v.toInt(); v.toString(); v.type();
  yy::Value::fromJson(j);  j = v.toJson();
  ```
- **验收**：常用类型互转（int↔double↔string）语义明确、溢出返回失败值；`bytes` 与 `string` 区分不混淆；与 `json.h` 双向转换无损（int64 边界、NaN/Inf 需明确策略）。

### T-08 Cron 表达式定时调度（P1，中）

- **目标**：现有 `QueueTimer` / `LoopTaskQueue` 只能固定间隔，缺"每天 03:00""每周一 08:30"这类日历调度。
- **建议接口**（新头 `cron.h`，可挂 `LoopTaskQueue`）：
  - `CronExpr::parse("0 3 * * *")`（5 段：分 时 日 月 周；可选 6 段带秒）
  - `bool next(std::time_t from, std::time_t& out)`，支持 `*`、`*/n`、`a-b`、`a,b`、周/月英文缩写
  - `CronTimer`：内部用 `QueueTimer` 按下次触发点单次投递，触发后重算下次
- **验收**：`0 3 * * *`、`*/5 * * * *`、`0 0 29 2 *`（闰年）、月末 31 日、周 7/0 两种写法；跨时区/DST 行为在注释里明确（按本地时间，DST 跳变按"实际触发最接近的一次"处理）。

### T-09 zlib / gzip 封装（P1，中）

- **目标**：日志归档、报文压缩、OTA 包解包；当前无任何压缩能力。
- **建议接口**（新头 `compress.h`，CMake 开关 `YY_WITH_ZLIB`）：
  - 内存：`gzipCompress(in, out, level)` / `gzipDecompress(in, out)`
  - 文件流式：`gzipCompressFile(src, dst, level, progressCb)` / `gzipDecompressFile(...)`（64KB 分段，内存不随文件增长）
  - 裸 deflate 变体（`zlibCompress/Decompress`）供协议内嵌
- **验收**：与系统 `gzip` / `zcat` 互通；空文件、单块、多块、>100MB 文件往返一致；未启用 zlib 时接口仍存在但返回 false（保持头文件 ABI 稳定）；
  CMake 未找到 zlib 时 `YY_WITH_ZLIB` 自动 OFF 并打印提示。

### T-10 TOML 配置读写（P1，中）

- **目标**：比 INI 强（嵌套表/数组）、比 YAML 轻，工业设备参数文件常见。
- **选型**：优先 **toml++**（MIT，单头 `toml.hpp`，与 nlohmann 的引入方式一致）；若嫌体积则自研只读子集。
- **建议接口**（`toml_settings.h`，手感对齐 `IniSettings`）：`get<T>(table, key, default)`、`set(...)`、`has`、`sections()`、`save()`；非抛式错误（返回 false + err 串）。
- **验收**：覆盖嵌套表、内联表、数组、日期时间、多行字符串；语法错误给出**行号**；与 `IniSettings` 相同的默认值/类型转换语义。

### T-11 CBOR 编解码（P1，中高）

- **目标**：车载/物联网二进制自描述格式，比 JSON 省带宽，诊断与 OTA 元数据常用。
- **建议接口**（`cbor.h`，先做 RFC 8949 子集）：
  - `cborEncode(const yy::Value&, std::string& out)` / `cborDecode(data, yy::Value&)`（依赖 T-07）
  - 或提供独立 `CborItem` 树：uint/int/float/string/bytes/array/map/bool/null
- **验收**：与 Python `cbor2` / cbor.me 编解码互通；嵌套 map/array、大整数、undefined/半精度（可选）行为明确；截断/非法输入返回失败。
- **备注**：若 T-07 未落地，先做独立 `CborItem`，避免互相阻塞。

### T-12 快速子串匹配（P1，低）

- **目标**：大报文/日志批量扫描场景，`contains` 每次从零匹配太慢。
- **建议接口**（扩展 `string.h` 或新头 `string_matcher.h`）：`StringMatcher pat("Content-Length:"); pat.indexIn(text, from)`，内部 Boyer-Moore-Horspool + 256 字节跳表。
- **验收**：随机文本与 `std::string::find` 结果完全一致（含空模式、模式长于文本、重叠出现）；长文本（>10MB）扫描提速可测。

### T-13 读写锁 / 带超时信号量（P2，低）

- **目标**：读多写少场景的 `QReadWriteLock` 等价物；`std::counting_semaphore` 无超时（C++20 才有），且基线是 C++17。
- **建议接口**（新头 `sync.h`）：`yy::ReadWriteLock`（`lockRead/lockWrite/tryLock*/unlock`）、`yy::Semaphore`（`post/wait(timeoutMs)`）。
- **验收**：读写并发正确性（多读并行、写独占）；超时返回 false 且不丢唤醒；Windows 用 `SRWLOCK`、POSIX 用 `pthread_rwlock`。
- **备注**：现有 `mutex + condition_variable` 能满足就不做，避免原语重复。

---

## 四、P2 明细

### T-14 快速浮点转字符串（P2，中）

- **目标**：高频日志/序列化里 `snprintf("%.17g")` 的替代（对标 `co::dtoa`）。
- **建议接口**（`dtoa.h`）：`std::string dtoa(double, int maxDigits = 17)`、`bool dtoaTo(double, char* buf, size_t cap)`。
- **验收**：与 `snprintf("%.17g")` 往返得到同一 double；特殊值 `inf/-inf/nan/-0.0` 输出约定明确；比 `snprintf` 快（给出可复现微基准）。

### T-15 线程局部错误码约定（P2，低）

- **目标**：库内 C 风格接口层与日志联动的轻量错误传递（对标 `co::error()`）。
- **建议接口**（`error_code.h`）：`int lastError()`、`void setError(int, std::string_view msg)`、`std::string lastErrorString()`。
- **验收**：多线程互不干扰（thread_local）；`os/fs/process` 失败路径可选用（渐进接入，不强改现有返回 bool 的 API）。

### T-16 原子操作兼容封装（P2，低）

- **目标**：老工具链/32 位平台缺 `std::atomic` 完整实现的兜底（车载遗留环境）。
- **验收**：在现有 `std::atomic` 可用时零开销直通；不改变 `TripleBuffer` 等既有用点。
- **备注**：**仅在确实遇到老编译器时再做**，否则纯属冗余抽象。

---

## 五、配套工作（非新模块，但影响台账可信度）

### P-01 Catch2 单测补齐（P0）

现状：《已实现》中以下 17 个模块只有 demo 级验证，无单测 ——
`aes.h`、`cache.h`、`csv.h`、`fs_ext.h`、`fs_watcher.h`、`sys_info.h`、`rate_limit.h`、`daemon.h`、`mapped_file.h`、`tree.h`、`triple_buffer.h`、`datatime.h`、`serialize.h`、`struct_out_str.h`、`exception.h`、`fifo.h`、`library_guard.h`。
（`os.h` 已在 P0 批次补上 `test_os_proc`，从本清单移除。）

要求：每个模块至少覆盖"正常路径 + 边界 + 失败路径"，测试目录用 `fs::TempDir` 隔离，不写系统路径；daemon/fifo 这类需跨进程的，用 `Process` 起子进程验证。
完成一项即从本段删除一项；全部完成后删除本条并更新《已实现》表格的单测列。

> 2026-12-09 附带修复：`test_blocking_queue` 的 `mpmc correctness` 用例原来是"先 join 生产者、
> 后启动消费者"，队列容量仅 64，生产者必然填满后永久阻塞，导致整个单测套件卡死。
> 已改为消费者先启动、生产者 join 后再 `close()`。

### P-02 Windows 文件监听分支（P1）

`fs_watcher.cpp` 的 Windows 分支目前 `start()` 返回 false。需用 `ReadDirectoryChangesW` + `OVERLAPPED` 实现（含递归子树、缓冲区拼包、路径还原），行为对齐 inotify 分支（create/modify/delete/rename）。
验收：MSVC 下新建子目录内文件变化可捕获；与 Linux 分支的事件枚举一致。

### P-03 QNX 实机回归（P1）

当前无 SDP 与目标机，全部 QNX 分支（shm / typed memory / 时钟 / 文件监听不可用桩）**未验证**。需在 BSP 环境跑一遍 34 个 demo，结果写入《已实现》"验证记录"与平台矩阵。

### P-05 台账同步纪律（P0）

每次模块落地必须同时：
1. 本文件删除条目；
2. 《已实现》加行 + 补"要点与已知限制"（若有平台限制）；
3. README 的"文件结构 / 功能设计 / demo 清单"同步；
4. 双端报告追加一节验证记录。

---

## 六、已评估但不做 / 由兄弟工程承担

| 项 | 结论 | 原因 |
|---|---|---|
| QtCore 依赖 | **不引入** | LGPL/Commercial 且体量大；只参考接口设计 |
| `std::filesystem` | **不用** | QNX libc++8 兼容问题；文件系统走 POSIX/WinAPI |
| mimalloc 作为默认分配器 | **已评估，暂不引入** | MIT、支持 Linux/Android；`memory.h` 已预留后端切换，接入只改编译开关，上层零改动 |
| 协程调度（co/co.h 风格） | **不做** | 引入即改变整个并发模型，需专项评估；现有线程池 + 定时器 + 循环队列已够用 |
| TCP/UDP/组播/事件循环/ping/SNTP/网卡枚举 | **不做** | 已由 `/mnt/hdd_data/05-git/yynet` 覆盖 |
| 双向本机 IPC（Unix domain socket / 命名管道服务端） | **不做** | yynet 的 `unix_socket.h`；yytools 的 `fifo.h` 只做单向、`ShmFdTransfer` 只传 fd |
| 字节序转换（endian） | **不做** | yynet 的 `endian.h` |
| RPC / JSON-RPC | **不做** | 与 zenoh（zmw）通信栈重叠 |
| 单元测试/基准框架自研 | **不做** | Catch2 已内置；基准用 demo 内自计时 |
| 大而全日志框架 | **不做** | `debug_log.h` 已满足（异步 + 轮转 + 崩溃刷盘） |

---

## 七、建议排期

| 顺序 | 内容 | 说明 |
|---|---|---|
| 1 | P-01（17 个模块的单测补齐） | P-04 已消解；先把既有能力的回归网补上，后续改动才敢动 |
| 2 | ~~T-01 ~ T-05（P0 五项）~~ | ✅ 2026-12-09 已完成，见《已实现》台账 |
| 3 | T-12 + T-13 | 低风险补强，与 P0 同批 |
| 4 | T-07 → T-11（variant 先行，CBOR 依赖它；T-09/T-10 各自独立） | 中成本，逐个配 demo + 单测 |
| 5 | T-06 + T-08 | 并发原语与日历调度，需压测与时间用例 |
| 6 | P-02 / P-03 | 平台补齐，依赖 MSVC 与 QNX 环境 |
| 7 | T-14 ~ T-16 | 按实际性能瓶颈或工具链限制触发，否则不做 |
