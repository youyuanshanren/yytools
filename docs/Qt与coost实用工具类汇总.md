# Qt Core 与 coost 实用工具类汇总

> 目的：为 yytools 规划下一批实用工具类。对照 yytools 现有能力筛选，只收录
> **yytools 尚未覆盖、跨平台、无重依赖（或可选依赖）、适合嵌入车载/工控类项目** 的工具。
> 结论先行：每个条目标注优先级（P0 立刻值得做 / P1 有价值 / P2 按需）。
>
> 原则说明：
> - **不建议直接引入 QtCore 依赖**（Qt 庞大且许可证为 LGPL/Commercial），
>   推荐做法是**参考其接口设计，用 std/C++20 自研轻量版**，与 yytools 现有风格统一。
> - **coost 为 MIT 许可**，可选择性地抽取单个源文件进 libyytools（其工具类基本零依赖，
>   抽取成本低），或整体编译为独立库链接。
> - coost 条目均对照 [4.0.1 版本](https://github.com/idealvin/coost) 的实际头文件核实过。

---

## 一、yytools 现有能力对照（避免重复建设）

| yytools 已有 | 对应 Qt/coost | 状态 |
|---|---|---|
| cmd_line | QCommandLineParser / co::flag | 已覆盖 |
| datatime / timer | QDateTime / QElapsedTimer / co::time | 已覆盖（可对照增强） |
| debug_log | QLoggingCategory / co::log | 已覆盖（可借鉴功能点） |
| message_bus / signal_slot | Qt 信号槽 | 已覆盖 |
| serialize | QDataStream | 已覆盖（可对照增强） |
| string | QString / co::string | 已覆盖（可对照增强） |
| task_thread_pool / loop_task_queue | QThreadPool / co::tasked | 已覆盖（定时任务调度见下） |
| share_memory | QSharedMemory | 自研且更强（多平台/dma/fd 传递） |
| fifo / frame_pool / tree / triple_buffer / struct_out_str / exception / version | — | 无对标或已足够 |

---

## 二、QtCore 中值得参考的工具类

### 2.1 数据格式与编码（P0）

| Qt 类 | 功能 | 引入价值 |
|---|---|---|
| **QJsonValue / QJsonObject / QJsonDocument** | JSON 解析/生成/流式构建 | **yytools 目前没有 JSON 能力**，这是最大空白。配置读写、消息总线 payload、与上位机/云端交互都依赖它。建议自研或引入单头文件库（nlohmann/json、rapidjson），接口参考 Qt 的流式 API |
| **QCryptographicHash** | MD5 / SHA-1 / SHA-256 / SHA-3 流式哈希 | 固件校验、文件完整性、去重。流式接口（addData → result）设计值得抄 |
| **QMessageAuthenticationCode** | HMAC（HMAC-SHA256 等） | 安全通信报文签名 |
| **QUrl / QUrlQuery** | URL 解析、query 编解码、百分号编码 | 设备连接串（如 `mqtt://host:port?tls=1`）解析很方便 |
| qCompress / qUncompress | zlib 压缩/解压字节流 | 日志归档、报文压缩；依赖 zlib，做成可选模块 |
| **QCborValue / QCborMap** | CBOR 编解码 | 车载/物联网二进制自描述格式，比 JSON 省带宽，诊断与 OTA 场景常用 |
| QByteArrayMatcher / QStringMatcher | 预编译的快速子串匹配 | 大报文协议解析场景提速 |

### 2.2 文件与持久化（P0）

| Qt 类 | 功能 | 引入价值 |
|---|---|---|
| **QSettings** | 分组式 key-value 持久化配置（INI / 注册表），自动类型转换 | 设备参数掉电保存的标准做法；支持按 section 组织、默认值、类型读写 |
| **QSaveFile** | 事务式文件写入（写临时文件 → 原子 rename） | 防止写配置写到一半断电导致文件损坏，配合 QSettings 使用 |
| **QLockFile** | 跨进程锁文件（含陈旧锁自动检测） | 防程序重复启动、独占串口/设备文件，实现小巧（PID + 心跳检测） |
| **QTemporaryDir / QTemporaryFile** | 唯一命名临时文件/目录，析构自动清理 | OTA 升级包解包、日志转储 |
| QStandardPaths | 标准目录定位（可执行目录、配置目录、数据目录） | 替代硬编码路径；实现即 `readlink(/proc/self/exe)` 一类系统调用 |

### 2.3 进程与 IPC（P1）

| Qt 类 | 功能 | 引入价值 |
|---|---|---|
| **QProcess** | 子进程启动/管理，stdout/stderr 管道化读取，超时终止 | 调用外部工具（tcpdump、iperf、自升级脚本）；比 `system()` 安全可控 |
| **QLocalSocket / QLocalServer** | 本机 IPC（Unix domain socket / 命名管道统一封装） | 与新加的 `ShmFdTransfer` 互补——一个完整的本机双向通信通道，可承载 fd 传递之外的控制流 |
| QProcessEnvironment | 进程环境变量读写 | 启动子进程时定制环境 |

### 2.4 文件系统监听（P1）

| Qt 类 | 功能 | 引入价值 |
|---|---|---|
| **QFileSystemWatcher** | 文件/目录变更监听（Linux inotify / Windows ReadDirectoryChangesW） | 配置热加载、U 盘插拔检测、日志轮转触发 |

### 2.5 语言级小工具（P0，实现成本极低）

| Qt 类/coost 同类 | 功能 | 引入价值 |
|---|---|---|
| **QScopeGuard** / co::defer | 作用域退出执行（RAII defer） | `auto g = qScopeGuard([&]{ ... })`；几十行实现，立刻消除大量 goto/重复清理代码。**性价比最高** |
| QVariant | 动态类型容器（int/string/bytes/…自动判别转换） | 消息总线 payload、配置项的通用载体；C++20 可用 std::variant + 自定义转换简化实现 |
| QUuid / co::uuid | UUID 生成 | 会话 ID、报文去重 |
| QBitArray | 位图数组 | 位标志集合、点表管理 |
| QRandomGenerator | 安全、可播种的随机数 | 统一封装 rand()/std::mt19937，隐式全局实例线程安全 |
| QVersionNumber | 语义化版本解析与**比较** | yytools version.h 目前只有取版本；增加 `compare(1.2.3, 1.10.0)` 这类比较能力 |
| QOverload / QScopeGuard 等 | 语法糖 | C++20 下多数已被 std 覆盖，不必单独做 |

### 2.6 并发原语补充（P2）

| Qt 类 | 功能 | 引入价值 |
|---|---|---|
| QSemaphore / QWaitCondition / QReadWriteLock | 计数信号量、条件等待、读写锁 | std 已有大部分；仅 QReadWriteLock（读多写少场景）和"带超时的信号量"值得补 |
| QThreadStorage | 线程局部存储 | `thread_local` 已覆盖，跳过 |
| QEventLoop / QSocketNotifier | 事件循环 / fd 就绪通知 | 若未来做统一事件循环再考虑 |

### 2.7 日志增强参考（不动现有 debug_log，只借鉴）

- `QLoggingCategory`：按模块开关日志级别（`qt.network.*` 式过滤），可在 debug_log 上加 category 概念。
- co::log 的**崩溃时自动打印调用栈**（backtrace）能力，与 yytools 的 CrashExit 天然契合。

---

## 三、coost 中值得引入的工具（已按 4.0.1 头文件核实）

### 3.1 P0：小而美，可直接抽源码（MIT）

| coost 头 | 内容 | 引入价值 |
|---|---|---|
| **co/defer.h** | `co::defer` 作用域延迟执行 | 与 QScopeGuard 同类，源码仅几十行 |
| **co/fs.h** | `fs::file`（`'r'/'a'/'w'/'m'/'+'` 五种打开模式）、`fs::dir`（迭代器遍历目录）、`fs::mkdir -p / rm -r / mv / symlink / mtime / fsize` | yytools 缺文件系统工具；接口极简洁，跨平台实现可整段借鉴 |
| **co/os.h** | `os::env / homedir / cwd / exepath / exedir / exename / pid / cpunum / pagesize / signal / system` | 一站式系统信息查询，配合 QStandardPaths 的思路 |
| **co/path.h** | 路径拼接、规范化、扩展名处理 | 与 fs 配套 |
| **co/time.h** | `co::now`（ns/us/ms + `%Y-%m-%d %H:%M:%S` 格式化）、`co::mono_time`（单调时钟）、`co::timer`（restart/ns/us/ms）、`co::sleep` | 与 yytools datatime/timer 对照：**单调时钟基准的耗时统计**值得合并进 timer |
| **co/md5.h / co/sha256.h / co/base64.h** | 哈希与编码 | 与 Qt QCryptographicHash 对照；MIT 源码可直接抽取，无依赖 |
| **co/dtoa.h / co/byte_order.h / co/murmur_hash.h** | 高性能浮点转字符串、字节序转换、MurmurHash | murmur_hash 可用于 hash map 加速、数据分片；byte_order 处理网络字节序报文很实用 |
| **co/rand.h** | 随机数封装 | 同 QRandomGenerator |
| **co/error.h** | 线程局部错误码（`co::error()`） | 简洁的错误传递约定，适合 C 风格接口的库内层 |

### 3.2 P1：功能件，建议参考设计后自研或整体引入

| coost 头 | 内容 | 引入价值 |
|---|---|---|
| **co/json.h** | `json::any` 流式 JSON（`x.get("a").as_int()` 链式取值），官方数据：解析速度超 rapidjson | JSON 主力候选之一；接口风格比 nlohmann 更"嵌入式友好"（无异常、轻量） |
| **co/tasked.h** | 定时/延时任务调度器：按间隔、按次数、单次延时执行回调 | 与 task_thread_pool 互补——**周期性任务**（每 5s 上报心跳）目前 yytools 只有 loop_task_queue 能勉强实现 |
| **co/flag.h** | 命令行与配置文件统一解析（`DEF_bool/DEF_int/DEF_string` 声明式定义） | 与 cmd_line 对照：其"声明式 + 配置文件"模式值得借鉴 |
| **co/atomic.h** | 原子操作封装（兼容老编译器/平台） | 车载老工具链场景有用 |
| **co/thread.h** | `co::thread_id()`（缓存）、`co::sync_event`（跨线程 Event，notify/wait 带超时） | sync_event 是 std::condition_variable 的易用封装 |
| **co/closure.h** | 闭包封装 | signal_slot/message_bus 内部可参考 |

### 3.3 P2：大件，按项目需要再评估

| coost 头 | 内容 | 说明 |
|---|---|---|
| co/co.h + 协程调度 | go 风格协程、wait_group、co mutex | 引入即改变整个并发模型，需要专项评估 |
| co/sock.h / co/tcp.h / co/rpc.h | 协程网络库 + JSON RPC | 与现有 zenow（zmw）通信栈重叠，不建议 |
| co/log.h | 超高性能日志 + 崩溃栈 | debug_log 已够用，只借鉴崩溃栈实现 |
| co/unitest.h / co/benchmark.h | 单测/基准框架 | catch_test 已有 catch，不动 |

---

## 四、建议落地顺序（Roadmap）

| 阶段 | 内容 | 成本 |
|---|---|---|
| **P0-1 语言级** | scope_guard（defer）、random、uuid、bit_array、version 比较 | 极低，纯头文件，合计 < 500 行 |
| **P0-2 编码与哈希** | md5、sha256、base64、crc32、hex、url 编解码 | 低（coost MIT 源码可抽） |
| **P0-3 持久化三件套** | ini_settings（QSettings 风格）+ atomic_save_file（QSaveFile）+ lock_file（QLockFile） | 中，配套 demo + catch 用例 |
| **P1-1 文件系统** | fs 工具族（file/dir/mkdir -p/rm -r）+ path 工具 | 中 |
| **P1-2 JSON** | 选型：自研 co::Json 风格 / 引入 nlohmann（异常需封装）/ rapidjson（模板较重） | 中偏高 |
| **P1-3 周期任务** | timed_scheduler（co::tasked 风格，间隔/次数/延时） | 中 |
| **P1-4 进程与 IPC** | process（QProcess 风格）+ local_socket/QLocalServer | 偏高 |
| **P2** | fs_watcher（inotify/ReadDirectoryChangesW）、CBOR、zlib 封装、QVariant 式 variant | 按需 |

---

## 五、许可证备注

| 来源 | 许可证 | 结论 |
|---|---|---|
| QtCore | LGPL-3.0 / Commercial | **只参考接口设计，不复制实现，不引入 Qt 依赖** |
| coost | MIT | 可直接抽取源码进 libyytools（保留版权声明） |
| nlohmann/json（备选） | MIT | 若 JSON 选型引入 |
