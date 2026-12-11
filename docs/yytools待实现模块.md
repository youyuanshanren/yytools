# yytools 待实现模块

> 维护基线：2026-12-11（**本轮完成待实现项价值评审**，各条目新增「评审意见」；
> 同日完成 **Qt 风格能力补齐批次**（T-13 读写锁/信号量 + 5 项新增需求），见第八章）
> 用途：yytools **尚未实现（或未完整实现）** 的能力池，按优先级排序，作为迭代待办。
> 成对文档：《yytools已实现模块.md》。
> 本文件由原《Qt与coost实用工具类汇总.md》《yytools工具类开发任务清单.md》《yytools功能缺口清单.md》三份文档去重合并而来：原 20 余条重复项归并为待实现模块 + 配套工作，已逐条标注来源。
> **2026-12-11 评审新增**：`T-17`（基准测试设施）、`T-18`（FramePool 去业务化）、`P-06`（QNX 日志落盘缺失）；`T-07`/`T-13`/`T-15`/`T-16` 经评审建议降级或不做。
> **2026-12-11 第二轮**：T-13（读写锁 / 信号量）**已实现并移出本清单**（第一轮"建议不做"的结论被需求方以
> "标准库用起来不直观"为由推翻）；同期新增 `DoubleBuffer` / `yy::SysInfo` / `yy::DataStream` /
> `yy::File`+`yy::FileInfo` / `yy::StreamBuffer` 五个模块，评估过程见第八章。
> **2026-12-11 第三轮（复核）**：按源码逐项复核两份台账，修正 7 处漂移（见第九章）；
> 新增 **T-19 启动参数 flag 宏（coost 风格）** 并**于同日实现**（扩展 `cmd_line.h` + 新增 `flag.h`），
> 已移入《已实现》台账；范围按需求方意见限定为「声明 + 默认值 + 解析 + 帮助」。

## 维护约定（两份文档必须成对更新）

1. **实现完成后**：把本文件对应条目**整段删除** → 在《yytools已实现模块.md》新增一行/一节，并在其"验证记录"追加结果。
2. **新增需求**：先确认《已实现》里没有，再按优先级插入本文件；同一能力只允许出现一次（禁止再出现"汇总/任务清单/缺口清单"三份各写一遍的情况）。
3. 条目编号 `T-xx` / `P-xx` **不复用**，删除后编号留空，避免交叉引用错乱。
4. 优先级定义：**P0** 近期该做（成本低、收益直接）｜**P1** 有价值，排期做｜**P2** 按需/先评估｜**X** 明确不做。
5. 每一项必须写清"建议接口 + 验收标准"，否则不进本清单（避免只列名词无法验收）。
6. **评审意见**：2026-12-11 起，每个条目带 `> **评审意见**` 块，记录「价值判定 + 事实依据 + 修订建议」。
   评审结论若与条目正文冲突，**以评审意见为准**；条目正文的接口/验收需按评审建议同步修订后再开工。
   评审意见不是终稿，落地时把结论回写正文，并更新总览表的「评审结论」列。

---

## 一、总览

| 编号 | 模块 | 优先级 | 成本 | 外部依赖 | 评审结论 | 来源 |
|---|---|---|---|---|---|---|
| P-01 | Catch2 单测补齐（9 个模块，批次 1 已完成 8 个） | P0 | 中 | Catch2（已内置） | **保留 P0（清单第一优先）** | 本文档整理时发现 |
| P-02 | Windows 文件监听分支 | P1 | 中 | WinAPI | **升 P0**（跨平台硬缺口） | 双端报告 §8.3 / 缺口清单已知取舍 |
| P-06 | QNX 日志落盘缺失（`std::filesystem` 依赖） | **P1** | 中 | 无 | **新增**（评审新发现） | 评审新发现 |
| T-08 | Cron 表达式定时调度 | P1 | 中 | 无 | **保留 P1**（最值得做的新能力） | 缺口清单 P2-2 + 汇总文档 co/tasked.h |
| T-11 | CBOR 编解码 | P1 | ~~中高~~ → **低** | 无（**nlohmann 已内置**） | **保留 P1，降成本，去 T-07 依赖** | 汇总文档 QCborValue |
| T-06 | SPSC 无锁环形队列 / 通用对象池 | P1 | 中 | 无（纯头模板） | **拆分**：T-06 保留、T-18 承接对象池 | 缺口清单 P2-9 |
| T-18 | FramePool 去业务化 + 通用 `ObjectPool<T>` | **P1** | 中 | 无 | **新增**（以重构代新增） | 评审新发现 |
| T-17 | 基准测试设施（micro-bench） | **P1** | 低中 | 无 | **新增**（T-12/T-14 验收前提） | 评审新发现 |
| T-07 | 动态类型容器（QVariant 风格） | ~~P1~~ → **X** | — | — | **建议不做**（与 nlohmann/json 三重重复） | 缺口清单 P2-5 + 汇总文档 QVariant |
| T-12 | 快速子串匹配（预编译模式） | P1 | 低 | 无 | **保留 P1**，并入 `string.h` | 汇总文档 QByteArrayMatcher |
| T-10 | TOML 配置读写 | ~~P1~~ → **P2** | 中 | toml++（单头，可 vendored） | **降 P2**，触发式实现 | 缺口清单 P2-4 |
| T-09 | zlib / gzip 压缩解压封装 | ~~P1~~ → **P2** | 中 | zlib（系统库，可选编译） | **降 P2**，依赖策略待定 | 缺口清单 P2-3 + 汇总文档 qCompress |
| T-14 | 快速浮点转字符串（dtoa） | P2 | 中 | 无 | **保留 P2**，限定 QNX/老工具链触发 | 汇总文档 co/dtoa.h |
| T-15 | 线程局部错误码约定 | ~~P2~~ → **X** | — | — | **建议暂不做**（与现有 err 出参风格冲突） | 汇总文档 co/error.h |
| T-16 | 原子操作兼容封装 | ~~P2~~ → **X** | — | — | **建议明确不做**（无使用场景） | 汇总文档 co/atomic.h |
| P-03 | QNX 实机回归验证 | P1 | 中 | QNX SDP + 目标机 | **保留 P1**，改称「验证活动」 | 双端报告 §七 |
| P-05 | 模块落地时同步 README / 台账 | P0 | 极低 | 无 | **保留 P0**，补触发条件 | 本文档维护约定 |

> **条目数说明**：本轮复核后，本文件实有 **待实现模块 9 条**（T-06、T-08、T-09、T-10、T-11、T-12、T-14、T-17、T-18）、
> **明确不做 3 条**（T-07、T-15、T-16）、**配套工作 5 条**（P-01、P-02、P-03、P-05、P-06）。
> 原头部"16 个待实现模块 + 5 项配套工作"的计数已于本轮修正 —— `T-01~T-05` 已于 2026-12-09 落地，`P-04` 已随 AES-CTR 改版消解。
>
> **2026-12-11 第二轮（T-13）已实现并移出本清单** —— 见本文档第八章《Qt 风格能力补齐批次》与《yytools已实现模块.md》。
> 该条目在第一轮评审中曾被判定"建议不做"，第二轮因需求方提出"`std::shared_mutex` 用起来不直观"
> 而**推翻原结论**，本轮已实现并转入台账。
>
> **同期落地的其它能力**（本清单原本未收录，属新增需求）：`DoubleBuffer`（双缓冲）、
> `yy::SysInfo`（类 QSysInfo 平台信息）、`yy::DataStream`（类 QDataStream 流式序列化）、
> `yy::File` / `yy::FileInfo`（类 QFile / QFileInfo）、`yy::StreamBuffer`（流式生产者/消费者缓冲）。
> 评估过程见第八章。

### 1.1 评审维度与判定标准

本轮评审对每一条待实现项按四个维度判定，任一维度不通过即降级或不做：

| 维度 | 判定问题 | 不通过的典型表现 |
|---|---|---|
| **① 需求真实性** | 库自身或宿主工程（xms 系）是否存在**可举出名字的真实调用场景**？ | 只能举出"将来可能有" |
| **② 不可替代性** | 标准库 / 已 vendored 第三方 / 兄弟工程（yynet、zmw）是否已覆盖？ | 覆盖 → 不做，避免原语与语义重复 |
| **③ 跨端一致性成本** | 是否新增外部依赖？是否在某端（QNX / Android / MSVC）有已知坑？ | 引入系统库依赖且三端各配一次 |
| **④ 边际收益成本比** | "实现 + 单测 + demo + 文档"完整成本 vs 收益 | 需要先造基础设施才能验收 |

### 1.2 总体结论（2026-12-11）

1. **本清单真正高价值且低成本的是两类**：**补回归网（P-01）** 与 **补平台硬缺口（P-02、P-06）**。
   这两条共同指向同一件事：让"跨平台工具库"这个定位在四端都成立。其余条目都是锦上添花。

2. **T-07（动态类型容器）建议不做。** 本库已 vendored **nlohmann/json v3.11.3**，它本身就是一个功能完备的动态类型容器，
   能力覆盖 T-07 建议接口的全部条目（含 `int64` 边界处理）。再引入一个 `std::variant` 版 `yy::Value`，
   会让库内同时存在 `yy::json` / `yy::Value` / CSV 行结构**三套弱类型表示**，跨模块转换成本反而上升。

3. **T-11（CBOR）的成本被高估了一个量级。** nlohmann/json v3.11.3 **已内置 CBOR 支持**
   （`json::to_cbor()` / `json::from_cbor()`，见 `third_party/nlohmann/nlohmann/json.hpp:23664`），
   覆盖 RFC 8949 常用子集。因此 **CBOR 不需要自研 `CborItem` 树，也完全不必等 T-07**——
   实现降为约 60~100 行的非抛式适配层。这是本轮评审发现的**最大的一处"高估成本"**。

4. **T-13（读写锁 / 带超时信号量）建议不做 —— 该结论已被第二轮推翻（同日已实现，见第八章），此处仅保留原文备查。** C++17 基线已含 `std::shared_mutex`，
   且**本仓库 `libyytools/src/timer.cpp` 已经在用它**（`std::unique_lock<std::shared_mutex>`）。
   也就是说这个需求在库内**早已被标准库解决**，再加 `yy::ReadWriteLock` 是纯粹的 API 冗余。
   超时信号量用 `std::mutex + std::condition_variable` 即可（`blocking_queue.h` 已示范带超时等待模式）。

5. **T-16（原子操作兼容封装）建议明确不做。** 当前四端工具链（PC GCC 13 / Android Clang 18 / QNX GCC 8.3 / MSVC 19.43）
   的 `std::atomic` 均完整可用，`frame_pool.h`/`triple_buffer.h`/`message_bus.h` 已重度依赖它。
   即使将来遇到 32 位平台缺 `__atomic_*` 符号，正确解法是加 `-latomic` 编译开关，而非自研封装
   ——自研封装无法提供 lock-free 保证，只会把问题藏起来。

6. **验收标准与工程设施不匹配。** T-12、T-14 要求"可复现微基准""提速可测"，
   但工程内**没有任何基准设施**（`scripts/` 只有 `package.sh` / `test.sh`，demo 内自计时无法做同条件对比），
   这两条验收标准目前**不可验证**。→ 新增 **T-17 基准测试设施** 作为其前置。

7. **发现一处跨平台硬缺口（P-02）与一处平台能力缺失（P-06）。**
   `fs_watcher.cpp:26` 用 `#if !defined(_WIN32) && !defined(__QNX__)` 把 Windows 与 QNX 一起挡在实现之外，
   Windows 分支 `start()` 直接返回 false —— 对一个自称跨平台的库，这是功能级空洞。
   同时 `debug_log_save.cpp` 依赖 `std::filesystem`，QNX 上被替换为**空实现 stub**，
   导致 **QNX 上日志落盘与轮转实际不可用**，且**违反了本库"刻意不用 std::filesystem"的自定原则**（见《已实现》要点 8）。

8. **一个跨条目的架构建议**：`frame_pool.h` 已经写全了通用对象池的全部机制，
   却因为绑定 MessageBus 类型路由而无法被"只是想复用对象"的普通诉求直接使用。
   与其新写一个通用池（与 FramePool 形成两套），不如**把 FramePool 去业务化**（新增 T-18）——
   以重构代替新增，顺带消除 `message_bus` 对 `frame_pool` 的耦合。

---

## 二、P0 明细

> **T-01 ~ T-05 已于 2026-12-09 全部落地**：base64url/base32、HTML/XML/shell 转义、
> 进程判活/进程列表/子进程环境、xxHash/MurmurHash3、枚举↔字符串映射。
> 接口、demo、单测与平台限制见《yytools已实现模块.md》。
> 原 **P-04**（`test_file_cipher` 的 XOR 占位断言）已随 AES-256-CTR 改版自然消解，
> 当前 `catch_test/test_file_cipher.cpp` 只剩"自定义 StreamCipher 注入"这条合法用例。
>
> 当前 P0 剩余工作只有配套项 **P-01**（9 个模块的 Catch2 补齐，批次 1 已补 8 个）与 **P-05**（台账同步纪律）。

---

## 三、P1 明细

### T-08 Cron 表达式定时调度（P1，中）

- **目标**：现有 `QueueTimer` / `LoopTaskQueue` 只能固定间隔，缺"每天 03:00""每周一 08:30"这类日历调度。
- **建议接口**（新头 `cron.h`，可挂 `LoopTaskQueue`）：
  - `CronExpr::parse("0 3 * * *")`（5 段：分 时 日 月 周；可选 6 段带秒）
  - `bool next(std::time_t from, std::time_t& out)`，支持 `*`、`*/n`、`a-b`、`a,b`、周/月英文缩写
  - `CronTimer`：内部用 `QueueTimer` 按下次触发点单次投递，触发后重算下次
- **验收**：`0 3 * * *`、`*/5 * * * *`、`0 0 29 2 *`（闰年）、月末 31 日、周 7/0 两种写法；跨时区/DST 行为在注释里明确（按本地时间，DST 跳变按"实际触发最接近的一次"处理）。

> **评审意见**
>
> - **价值判定：保留 P1 —— 本清单里最值得做的新能力。**
> - **依据**：`QueueTimer` 只能固定间隔、`LoopTaskQueue` 是"最小间隔轮询"，两者都表达不了"每天 03:00"。
>   日志切分、日报、证书续期、休眠唤醒、TTL 批量失效——工业/车载场景的高频真实需求。
>   成本约 200 行纯头实现、无外部依赖、`next()` 是纯函数可单测（不需要真等时钟）。
> - **接口修订**：`CronExpr::parse` 用 **`bool + std::string* err`**（与本库 `jsonParse` 等非抛式风格一致），不用异常；
>   额外提供 `describe()` 输出人类可读描述（如"每天 03:00"），便于配置自检与日志。
> - **验收修订（补 4 条，原验收漏掉的关键边界）**：
>   1. **`next()` 的排他性必须写死**：当 `from` 恰好等于某个触发点时，返回的是**下一个**触发点，
>      而不是同一个点 —— 否则 `*/1 * * * *` 会自旋、且同一秒被触发两次。
>   2. **错误信息要带字段名**（如"第 3 段 `31` 不是合法日"），否则配置写错只能靠肉眼猜。
>   3. **DST / 闰秒 / 墙上时钟**：原文只说"按本地时间"，但 `mktime` 在 DST 跳变日会给出非单调结果，
>      建议用 **`localtime_r` + 逐字段回填的"墙上时钟"算法**计算下一次，
>      避免 23:00→01:00 这类重复小时里同一触发点被触发两次。
>   4. **单测不得依赖真实时钟**：直接喂 `std::time_t` 断言 `next()` 返回值（`next()` 必须是纯函数）。

### T-11 CBOR 编解码（P1，~~中高~~ → **低**）

- **目标**：车载/物联网二进制自描述格式，比 JSON 省带宽，诊断与 OTA 元数据常用。
- **建议接口**（`cbor.h`，先做 RFC 8949 子集）：
  - `cborEncode(const yy::Value&, std::string& out)` / `cborDecode(data, yy::Value&)`（~~依赖 T-07~~）
  - ~~或提供独立 `CborItem` 树：uint/int/float/string/bytes/array/map/bool/null~~
- **验收**：与 Python `cbor2` / cbor.me 编解码互通；嵌套 map/array、大整数、undefined/半精度（可选）行为明确；截断/非法输入返回失败。

> **评审意见**
>
> - **价值判定：保留 P1，但成本评级从"中高"改为"低"，并删除对 T-07 的依赖。**
> - **关键发现**：本库已 vendored 的 **nlohmann/json v3.11.3 内置 CBOR 支持**
>   （`json::to_cbor()` / `json::from_cbor()`，`third_party/nlohmann/nlohmann/json.hpp:23664` 附近），
>   覆盖 RFC 8949 常用子集：uint / int / 半精度与双精度浮点 / string / bytes / array / map / bool / null。
> - **因此**：
>   1. **不需要自研 `CborItem` 树**（原文的备选方案作废）；
>   2. **不需要先做 T-07**（T-07 经评审建议不做，见下条）；
>   3. 实现降为约 **60~100 行**的非抛式适配层。
> - **接口修订**：
>   ```cpp
>   bool cborEncode( const yy::json& v, std::string& out, std::string* err = nullptr );
>   bool cborDecode( const std::string& data, yy::json& out, std::string* err = nullptr );
>   ```
>   以 `yy::json` 为唯一中间载体，与 `json.h` 风格一致（非抛式 + err 出参）。
> - **验收修订**：保留"与 Python `cbor2` 互通""截断/非法输入返回 false"；
>   补两条 **CBOR↔JSON 最易静默丢精度的点**必须明确写出行为：
>   ① **半精度浮点（float16）** 的往返精度；② **超过 2^53 的大整数**在 JSON 载体下的表示策略（字符串化还是丢精度）。

### T-06 SPSC 无锁环形队列（P1，中）

- **目标**：`TripleBuffer` 只覆盖"取最新"场景，`FramePool` 专用于消息总线；通用定长环形队列缺位（采集/渲染/日志落盘线程常需）。
- **建议接口**（新头 `ring_buffer.h`）：
  - `SpscRingBuffer<T>`：容量须为 2 的幂，`bool push(T&&)`、`bool pop(T&)`、`size()/capacity()`、cache-line 对齐避免伪共享
- **验收**：多线程压测（百万条）无丢失/无重复/无撕裂。

> **评审意见**
>
> - **价值判定：SPSC 环形队列 —— 有价值，保留 P1；通用对象池 —— 移出本条，转 T-18。**
> - **依据（必须写清，否则容易误判）**：
>   1. `message_bus.h` 每订阅的待处理队列是 `std::mutex strand_mutex` + `std::deque<Sample> pending`
>      （`message_bus.h:104-140`）。**但它不是 SPSC** —— `publish()` 可由任意线程调用，
>      每个订阅面对的是**多生产者**。因此 **`SpscRingBuffer` 不能直接替换它**；
>      想给 MessageBus 去锁需要的是 MPSC 方案（如 Vyukov MPSC 入队），**超出 SPSC 范围**。
>   2. `TripleBuffer` 语义是"取最新一帧"，与"先进先出、不丢帧"的环形队列**不是一回事**，二者都保留。
>   3. `BlockingQueue` 是加锁 + 多生产者多消费者 + 阻塞/超时/关闭语义，
>      `SpscRingBuffer` 是无锁 + 单生产者单消费者 + 永不阻塞。**定位是性能类别不同，不是替代关系**，
>      必须在头注释里写死这条边界（原文只要求写与 `FramePool` 的边界，遗漏了与 `BlockingQueue` 的）。
> - **价值前提（重要）**：SPSC 环形队列在**库内没有现成消费者**（MessageBus 需要 MPSC）。
>   它是对外提供的通用件，价值完全取决于宿主工程是否存在"单生产者→单消费者"场景。
>   **开工前应先确认 xms 侧有此类场景**，否则应降级为 P2（可作为 `yy::` 工具箱里的独立积木，不占本轮排期）。
> - **验收修订**：保留"百万条压测无丢失/重复/撕裂"；补两条
> ① **满/空边界**：满时 `push` 返回 false（不覆盖旧数据）、空时 `pop` 返回 false；
>   ② **伪共享防护要可验证**：写侧与读侧索引必须落在不同 cache line（用 `alignas(64)` + `static_assert` 断言偏移）。

### T-18 FramePool 去业务化 + 通用 `ObjectPool<T>`（P1，中）— **评审新增**

- **目标**：`frame_pool.h` 已经实现了通用对象池的全部机制（槽位地址终身稳定、`reset()` 探测顺序、
  RAII 句柄、池满回退与 `pool_fallback` 统计、池生命周期由 `shared_ptr` 兜底），
  但它**绑定 MessageBus 类型路由**（`yy::Frame<T>` / `acquireFrame<T>()` / `subscribeFrame<T>`），
  导致"我想复用一个 T 对象"这种最朴素的诉求必须先搭一套 MessageBus 才能用。
- **建议接口**（新头 `object_pool.h`）：
  - `yy::ObjectPool<T>`：`acquire()` → RAII 句柄、`release` 归池；可指定预分配块数与 `reset()` 定制点（探测顺序：优先 `T::reset()`，其次 `*p = T{}`，否则析构重建）
  - `yy::FramePool<T>` 改为基于 `ObjectPool<T>` 的**薄封装**，**现有公开 API 与行为保持不变**
- **验收**：
  1. `ObjectPool` 稳态分配次数为 0（用分配计数钩子断言）；
  2. **`test_yy_frame_pool` 现有用例不修改即通过**（保证重构不破坏语义）；
  3. 新增 `test_yy_object_pool` 覆盖：池满回退、`reset()` 定制点优先级、跨线程归还、池先于句柄析构的安全性。

> **评审意见**
>
> - **价值判定：新增，保留 P1。这是"以重构代替新增"的典型条目，优于原 T-06 的"再写一个通用池"。**
> - **依据**：`frame_pool.h` 的头注释已经写明其机制是**通用的**（槽位/探测/回退/生命周期兜底），
>   只是 API 形态被 MessageBus 绑死。原 T-06 的"再写一个 ObjectPool"会产生**两套槽位实现**，
>   后续修 bug 要改两处 —— 这是本轮评审否决原方案的主要理由。
> - **附带收益**：把槽位核心抽出后，`message_bus.h` 对 `frame_pool.h` 的依赖方向更干净，
>   且 `ObjectPool` 可独立用于 `mapped_file` 缓冲、解析器工作区等场景。
> - **风险与前置**：
>   1. 这是**改动公共头文件**的重构，`frame_pool.h` 是导出头（`include/yy/frame_pool.h` 在 `YYTOOLS_HEADERS` 里），
>      需保证 `yy::Frame<T>` 的 ABI 与语义不变（`Frame` 是侵入式计数句柄，布局不能变）；
>   2. **`T-18` 与 `P-01` 有先后依赖**：`test_yy_frame_pool` 当前已存在 ✅，但 `ObjectPool` 的新单测必须随重构**同一次提交**落地，
>      不允许"先重构后补测"；
>   3. 若 QNX 实机（P-03）短期内无法到位，建议把本条**排在 P-03 之后**，避免在未验证平台上改公共 API（见 P-03 评审意见）。

### T-12 快速子串匹配（P1，低）

- **目标**：大报文/日志批量扫描场景，`contains` 每次从零匹配太慢。
- **建议接口**（扩展 `string.h`，~~或新头 `string_matcher.h`~~）：`StringMatcher pat("Content-Length:"); pat.indexIn(text, from)`，内部 Boyer-Moore-Horspool + 256 字节跳表。
- **验收**：随机文本与 `std::string::find` 结果完全一致（含空模式、模式长于文本、重叠出现）；长文本（>10MB）扫描提速可测。

> **评审意见**
>
> - **价值判定：保留 P1（成本极低），但接口位置与验收口径要改。**
> - **依据**：约 100 行纯头实现；`std::string::find` 在 libstdc++/libc++ 已用 memchr + 朴素比较，
>   BMH 跳表在"长模式 + 低字符集"场景确有 2~5x，**但真实收益依赖调用方是否在热路径上批量扫描**。
>   属于"成本极低所以值得做"，而非"收益巨大"。
> - **接口修订**：**并入 `string.h`**（新符号 `yy::StringMatcher`），不新开 `string_matcher.h`。
>   理由：`string.h` 已是字符串工具集，新开头文件会把"字符串工具"拆散，与 `encoding.h` 的既有分工也易混淆。
> - **验收修订（关键：性能部分目前不可验收）**：
>   1. **等价性**（合入门槛）：与 `std::string::find` **逐位置完全一致**，含空模式、模式长于文本、重叠出现、
>      多字节 UTF-8 **不拆码点**（BMH 按字节匹配，模式与文本需同编码）；
>   2. **跳表正确性**（合入门槛）：对模式中每个字符，位移 = 模式长度 - 1 - 该字符最后出现位置；
>   3. **性能对比**（**降级为 T-17 落地后的附加验收，不作为合入门槛**）——
>      原文"长文本 >10MB 扫描提速可测"在无基准设施时不可验证（见 T-17）。
>   4. **边界补充**：模式含 `\0` 时按 `std::string_view` 长度语义处理，**不要按 C 字符串截断**。

### T-17 基准测试设施（P1，低中）— **评审新增**

- **目标**：T-12、T-14 的验收标准都要求"可复现微基准""提速可测"，但工程当前**没有任何基准设施**：
  `scripts/` 只有 `package.sh` / `test.sh`，demo 内自计时无法做同条件对比（无多次迭代取中位数、
  无防止编译器优化掉循环的保护）。没有这套设施，这两条验收标准**不可验证**，评审只能靠感觉。
- **建议接口**：
  - 新增 `bench/` 目录 + `bench/CMakeLists.txt`，`option(BUILD_BENCH "Build micro benchmarks" OFF)`（与 `BUILD_DEMO` / `BUILD_TESTS` 一致的开关风格）；
  - 提供极简 `yy::bench::run(name, iterations, fn)`：输出 **中位数 / min / max / 波动范围**，
    循环内用 `DoNotOptimize` 屏障防止编译器优化掉被测代码；
  - **不引入 Google Benchmark 等外部依赖** —— 与本库既定取舍"单元测试/基准框架自研 → 不做，Catch2 已内置"保持一致
    （见第六章），基准同样应自研且足够轻。
- **验收**：
  1. `--list` 列出全部基准；每个基准输出中位数与波动范围；
  2. **连续两次运行结果偏差 < 5%**（否则说明基准写法有问题，如未防优化、迭代次数过少）；
  3. 至少为 **T-12（子串匹配）** 与 **T-14（浮点转字符串）** 各提供一条基准；
  4. **PC 与 Android 两端都能跑**（沿用现有 demo 的交叉编译 + `adb push` 流程）。

> **评审意见**
>
> - **价值判定：新增，保留 P1。定位是"验收基础设施"，而非"功能"。**
> - **依据**：这是本轮评审中**唯一一条"为其它条目服务"的条目**。T-12 与 T-14 的验收标准
>   已经写了性能要求，却缺少能验证性能的工具 —— 属于**验收标准与工程设施不匹配**。
>   把它排在 T-12 之前，可以避免"实现完了却无法证明更快"。
> - **成本控制**：自研一个 100~200 行的极简 runner 足够，**不引外部基准框架**
>   （本库对第三方依赖的态度是"vendored 单头"，Google Benchmark 不是单头，且带 CMake 集成负担）。
> - **注意**：基准设施是"会被滥用的工具" —— 必须写进 README 贡献指南：
>   基准结果**只用于相对比较**（同一台机器、同一编译器、相邻提交之间），
>   **不得**作为跨机器或跨编译器的绝对结论写进《已实现》台账。

---

## 四、P2 明细

### T-09 zlib / gzip 封装（~~P1~~ → **P2**，中）

- **目标**：日志归档、报文压缩、OTA 包解包；当前无任何压缩能力。
- **建议接口**（新头 `compress.h`，CMake 开关 `YY_WITH_ZLIB`）：
  - 内存：`gzipCompress(in, out, level)` / `gzipDecompress(in, out)`
  - 文件流式：`gzipCompressFile(src, dst, level, progressCb)` / `gzipDecompressFile(...)`（64KB 分段，内存不随文件增长）
  - 裸 deflate 变体（`zlibCompress/Decompress`）供协议内嵌
- **验收**：与系统 `gzip` / `zcat` 互通；空文件、单块、多块、>100MB 文件往返一致；未启用 zlib 时接口仍存在但返回 false（保持头文件 ABI 稳定）；CMake 未找到 zlib 时 `YY_WITH_ZLIB` 自动 OFF 并打印提示。

> **评审意见**
>
> - **价值判定：降为 P2。** 压缩是迟早要用的能力，但**目前没有具体调用方**（宿主工程 xms 侧未提需求），
>   属于"维度①需求真实性"未通过。
> - **依赖成本是真正的阻碍（维度③）**：本库目前**只有 1 个第三方依赖，且是 vendored 单头**（nlohmann/json）。
>   zlib 是**系统库**而非单头文件，会打破现有"third_party 放单头 + 链接系统库"的简洁模型：
>   PC 需系统包、Android NDK 自带 libz、QNX SDP 自带 zlib、**Windows/MSVC 需外部提供（vcpkg 或手工构建）**，
>   是持续维护成本。
> - **建议修订**：
>   1. 保留 `YY_WITH_ZLIB` 开关与"未启用时接口仍存在但返回 false"的 ABI 设计 —— **原文这条很好，保留**；
>   2. **补验收**：CMake 探测顺序须与《已实现》平台矩阵一致，
>      找不到 zlib 时打印**具体探测过的路径**（而不只是 "not found"），否则 MSVC 侧排查成本高；
>   3. **先问一句真实收益**：若目标只是"日志压缩"，
>      用外部命令（`gzip` / `zstd`）或让调用方自带压缩更划算，**不值得为它在库内引系统依赖**；
>   4. **若将来确定要做，建议一并评估 zstd** —— 压缩率更好、且提供**单头 `zstd.h` 可 vendored**，
>      比 zlib 更契合本库"vendored 单头"的依赖模型；届时可把 zlib/zstd 做成同一 `compress.h` 的两个后端。
> - **触发重开条件**：xms 侧出现明确的压缩/归档需求（OTA 包、日志归档、协议内嵌）时直接升 P1。

### T-10 TOML 配置读写（~~P1~~ → **P2**，中）

- **目标**：比 INI 强（嵌套表/数组）、比 YAML 轻，工业设备参数文件常见。
- **选型**：优先 **toml++**（MIT，单头 `toml.hpp`，与 nlohmann 的引入方式一致）；若嫌体积则自研只读子集。
- **建议接口**（`toml_settings.h`，手感对齐 `IniSettings`）：`get<T>(table, key, default)`、`set(...)`、`has`、`sections()`、`save()`；非抛式错误（返回 false + err 串）。
- **验收**：覆盖嵌套表、内联表、数组、日期时间、多行字符串；语法错误给出**行号**；与 `IniSettings` 相同的默认值/类型转换语义。

> **评审意见**
>
> - **价值判定：降为 P2（触发式实现）。**
> - **依据**：本库已有 `IniSettings`（`settings.h`）覆盖"扁平参数"、已有 `json.h` 覆盖"任意嵌套结构"，
>   两类配置需求都已覆盖。TOML 的**增量价值主要是"人可读 + 数组 + 注释"三者的组合**，
>   属于体验提升而非能力缺口（维度①未通过）。
> - **成本对 TOML 有利**：toml++ 是 MIT 单头，与 `third_party/nlohmann` 的引入方式**完全一致**，
>   成本 ≈ 复制头文件 + 加一个 include 目录 + 写适配层 —— 这点比原文档估的"中"更乐观。
> - **但"成本低"不等于"该做"**：新增一种配置格式会**分裂消费方的配置体系**（同一个工程出现 INI/TOML/JSON 三选一），
>   选型问题比实现问题更贵。建议先确认宿主工程是否真有 TOML 需求。
> - **若要做，两条前置**：
>   1. toml++ vendored 到 `third_party/toml/`，并在《已实现》"第三方组件与许可证"里补登记（MIT）；
>   2. **必须提供 `IniSettings` → TOML 的迁移说明**（README 或独立 md），
>      否则只是"多一种写法"而不是"多一种能力"，反而增加维护面。

### T-14 快速浮点转字符串（P2，中）

- **目标**：高频日志/序列化里 `snprintf("%.17g")` 的替代（对标 `co::dtoa`）。
- **建议接口**（`dtoa.h`）：`std::string dtoa(double, int maxDigits = 17)`、`bool dtoaTo(double, char* buf, size_t cap)`。
- **验收**：与 `snprintf("%.17g")` 往返得到同一 double；特殊值 `inf/-inf/nan/-0.0` 输出约定明确；比 `snprintf` 快（给出可复现微基准）。

> **评审意见**
>
> - **价值判定：保留 P2，但把触发条件写死为"平台/工具链相关"，而非"通用性能优化"。**
> - **关键事实**：C++17 基线提供了 `std::to_chars`，其中**浮点 `to_chars` 自 GCC 11 / libc++ 14 / MSVC 19.24 起可用**。
>   本工程四端实际可用性：
>
>   | 平台 | 工具链 | 浮点 `to_chars` |
>   |---|---|---|
>   | PC (Linux x86-64) | GCC 13.3 | ✅ |
>   | Android (arm64-v8a) | NDK r27d / Clang 18 / libc++ 18 | ✅ |
>   | Windows | MSVC 19.43 (VS 2022 17.14) | ✅ |
>   | QNX | SDP GCC 8.3 | ❌ |
>
>   结论：**本模块的真实需求只有 QNX 一端，且是"没有 `to_chars` 时的兜底"**。
>   原文"高频日志里 `snprintf` 的替代"在现代工具链上**不成立** —— `std::to_chars` 本身既更快又更准。
> - **接口修订**：改为**平台条件编译**：`if constexpr` 检测 `std::to_chars` 可用性，
>   **可用平台直接转发 `std::to_chars`（一行）**，仅 QNX/老工具链走自研或 `snprintf` 兜底。
>   这样既拿到 QNX 兜底，又不会在现代平台引入第二套实现与两套行为。
> - **验收修订**：
>   1. "与 `snprintf("%.17g")` 往返得到同一 double" → 改为 **"与 `std::to_chars` 结果逐 bit 一致"**
>      （现代平台上 `to_chars` 才是正确基准，`snprintf` 不是）；
>   2. **原文"比 `snprintf` 快"在现代平台上不可能达成**（`to_chars` 已优于 `snprintf`），
>      该条改为"**在 QNX 上不劣于 `snprintf`**"，并以 T-17 的基准设施作为验证手段；
>   3. 保留特殊值约定：`inf / -inf / nan / -0.0` 的输出格式必须与 `std::to_chars` 对齐或明确写死。

### T-07 动态类型容器（~~P1~~ → **X，建议不做**）

> **原提案（2026-12-09 记录，经评审后判定不做，保留原文以备查）**
>
> - **目标**：消息总线 payload、配置项通用载体、跨模块弱类型传参。
> - **建议接口**（新头 `value.h`）：
>   ```cpp
>   yy::Value v = 42;            // variant<nullptr_t,bool,int64_t,double,string,bytes>
>   v.is<int64_t>(); v.toInt(); v.toString(); v.type();
>   yy::Value::fromJson(j);  j = v.toJson();
>   ```
> - **验收**：常用类型互转（int↔double↔string）语义明确、溢出返回失败值；`bytes` 与 `string` 区分不混淆；与 `json.h` 双向转换无损（int64 边界、NaN/Inf 需明确策略）。

> **评审意见**
>
> - **价值判定：建议不做（降为 X，移入第六章《已评估但不做》）。**
> - **依据 1（不可替代性，维度②）**：本库已 vendored **nlohmann/json v3.11.3**，
>   它本身就是建立在 `std::variant` 之上的**功能完备的动态类型容器**，
>   覆盖 T-07 建议接口的全部条目（含 `int64` 边界、bytes 以 base64 字符串承载）。
>   T-07 等于**在 nlohmann 之上再包一层同名语义的薄壳**。
> - **依据 2（动机与本库现状冲突）**：T-07 的原始动机写的是"消息总线 payload 需要弱类型载体"，
>   但本库 `message_bus.h` 走的是**强类型 topic 路由**（`subscribe<T>`），
>   且《已实现》要点 5 已明确记录设计取舍：
>   帧池形态与 `subscribe<T>` 形态不匹配时**走 `type_mismatch` 通道、不触发回调**。
>   这说明"弱类型 payload"**不是这套总线的能力缺口，而是它的设计选择** —— 前提不成立。
> - **依据 3（边际收益为负）**：库内将同时存在 `yy::json` / `yy::Value` / CSV 行结构**三套弱类型表示**，
>   跨模块转换成本反而上升；且 `yy::Value` 的 `bytes` 与 `string` 区分问题在 JSON 载体上需要额外约定。
> - **替代方案**：T-11 CBOR 直接以 `yy::json` 为中间载体（见 T-11 评审意见），**不引入 `yy::Value`**。
> - **触发重开条件（写死，避免每轮被重提）**：仅当出现
>   "**需要 `std::variant` 强类型联合体、但又不需要 JSON 的可打印性与序列化能力**"的明确场景
>   （例如固件升级包头这类定长二进制结构）时再单开 `variant.h`，
>   并**强制**提供与 `yy::json` 的互转，避免第四套表示。

### T-13 读写锁 / 带超时信号量 —— ✅ **已于 2026-12-11 实现并移出本清单**

> **状态**：`yy::ReadWriteLock` + `yy::Semaphore` 已落地于 `libyytools/include/yy/sync.h`，
> 台账见《yytools已实现模块.md》§一.7。demo：`demo_sync`；单测：`test_sync`。
>
> **第一轮结论已被推翻，保留原文以备查。**
> 第一轮评审判"建议不做"，理由是"C++17 已有 `std::shared_mutex`，自研是 API 冗余"。
> 第二轮（2026-12-11）需求方提出**「标准库的 `shared_mutex` 虽然能实现读写锁的功能，
> 但是用起来不直观」** —— 该理由成立，本轮据此推翻原结论并实现：
>
> - `std::shared_mutex` 读侧要配 `std::shared_lock`、写侧要配 `std::unique_lock`，
>   **两种不同的锁类型**让泛型代码与局部代码都很啰嗦；
> - `std::shared_mutex` **没有超时获取**，需要超时就得自己搭 `condition_variable`；
> - 命名上 `lock_shared/unlock_shared` 也不如 `lockRead/unlockRead` 表意直接。
>
> **实现上的关键取舍（决定了它不是"重复造轮子"）**：
> `yy::ReadWriteLock` 底层**复用 `std::shared_timed_mutex`**（不是 `std::shared_mutex`），
> 不自研读写锁算法 —— 自研要自己处理写者饥饿、读者惊群、不可重入等边界，正确性成本高；
> 本类只做两件事：① 提供更直观的调用形式；② 补齐标准库缺失的「带超时获取」与「RAII 守卫」。
> `yy::Semaphore` 用 `std::mutex + std::condition_variable` 自研，
> 因为 `std::counting_semaphore` 是 C++20 才引入而本库基线是 C++17。
>
> **实现中确认的一个语义陷阱（已写进头文件注释）**：
> POSIX 规定「已持有写锁的线程再获取同一读写锁的读锁」是错误用法（EDEADLK），
> 在 Linux(glibc) 上表现为**立即失败且耗时为 0**，而不是等待超时。
> 因此 `tryLockReadFor()` 的超时语义**必须用另一个线程持写锁来验证**。

### T-15 线程局部错误码约定（~~P2~~ → **X，建议暂不做**）

> **原提案（2026-12-09 记录，经评审后判定暂不做，保留原文以备查）**
>
> - **目标**：库内 C 风格接口层与日志联动的轻量错误传递（对标 `co::error()`）。
> - **建议接口**（`error_code.h`）：`int lastError()`、`void setError(int, std::string_view msg)`、`std::string lastErrorString()`。
> - **验收**：多线程互不干扰（thread_local）；`os/fs/process` 失败路径可选用（渐进接入，不强改现有返回 bool 的 API）。

> **评审意见**
>
> - **价值判定：建议暂不做（降为 X；若将来触发，成本极低，随时可补）。**
> - **依据 1（与本库既定风格冲突）**：本库已经形成了一套**明确且一致**的错误风格 ——
>   **"返回 `bool` + 可选 `std::string* err` 出参"**（`json.h` 的 `jsonParse(text, out, err)`、
>   `settings.h` 的 `load/save`、`process.h`、`save_file.h` 等均如此），
>   且《已实现》文档明确"不改现有返回 bool 的 API"。
>   再引入一套 `thread_local` 全局错误码，会造成**同一库内两套错误约定并存**，
>   调用方不知道该用哪套，评审与维护成本上升。
> - **依据 2（隐式状态是退步）**：当前风格是**显式、无隐藏状态**的；
>   `thread_local` 错误码是**隐式状态**（谁设的？哪一层设的？何时清空？），
>   在多线程 + 异步回调场景里尤其容易误读。
> - **依据 3（成本收益倒挂）**：`thread_local` 字符串还有**每线程 TLS 分配**开销，
>   而收益仅是"少写几个 err 出参"。`thread_local int` + `thread_local std::string` 仅约 30 行，
>   **收益不足以抵消 API 面**。
> - **触发重开条件（写死）**：仅当出现"**需要在调用链深处产生错误、但确实无法通过出参逐层透传**"的真实场景时才做，
>   且**只新增不改造** —— 现有 API 的错误传递方式保持不变。

### T-16 原子操作兼容封装（~~P2~~ → **X，建议明确不做**）

> **原提案（2026-12-09 记录，经评审后判定不做，保留原文以备查）**
>
> - **目标**：老工具链/32 位平台缺 `std::atomic` 完整实现的兜底（车载遗留环境）。
> - **验收**：在现有 `std::atomic` 可用时零开销直通；不改变 `TripleBuffer` 等既有用点。
> - **备注**：**仅在确实遇到老编译器时再做**，否则纯属冗余抽象。

> **评审意见**
>
> - **价值判定：建议明确不做（降为 X，移入第六章）。**
> - **依据 1（无使用场景，维度①）**：当前四端工具链（PC GCC 13.3 / Android NDK r27d Clang 18 /
>   QNX SDP GCC 8.3 / MSVC 19.43）的 `std::atomic` 对所有标量类型均完整可用。
>   `frame_pool.h`、`triple_buffer.h`、`message_bus.h`、`signal_slot.h` 已重度依赖它 —— 这些模块能跑，
>   就证明原子操作在四端都够用。
> - **依据 2（真问题也不是它能解决的）**：32 位平台缺 `__atomic_*` 符号的正确解法是
>   **加 `-latomic` 编译开关**或调整 `-march`，而不是自研一个"原子操作兼容封装"——
>   自研封装**无法提供 lock-free 保证**，只会把链接期问题变成难以诊断的行为差异。
> - **依据 3（维护成本）**：保留它等于每轮评审都要重新论证一次"到底要不要"，却从不产生收益。
>   **建议删除该条**，把结论固化在第六章，避免反复。
> - **若将来真出现老编译器**：正确的最小动作是**加编译开关 + 链接选项**，而不是新增公共头。

---

## 五、配套工作（非新模块，但影响台账可信度）

### P-01 Catch2 单测补齐（P0）

现状：《已实现》中以下 9 个模块仍只有 demo 级验证（或部分覆盖），无完整单测 ——
`fs_watcher.h`、`sys_info.h`（仅 `os::memInfo/diskFree/stdPath`）、`daemon.h`、`mapped_file.h`、`serialize.h`、`struct_out_str.h`、`exception.h`、`fifo.h`、`library_guard.h`。
（`os.h` 已随 P0 批次补上 `test_os_proc`；`aes/cache/csv/fs_ext/rate_limit/tree/triple_buffer/datatime` 已于 2026-12-11 批次 1 补齐，从本清单移除。）

要求：每个模块至少覆盖"正常路径 + 边界 + 失败路径"，测试目录用 `fs::TempDir` 隔离，不写系统路径；daemon/fifo 这类需跨进程的，用 `Process` 起子进程验证。
完成一项即从本段删除一项；全部完成后删除本条并更新《已实现》表格的单测列。

> 2026-12-09 附带修复：`test_blocking_queue` 的 `mpmc correctness` 用例原来是"先 join 生产者、
> 后启动消费者"，队列容量仅 64，生产者必然填满后永久阻塞，导致整个单测套件卡死。
> 已改为消费者先启动、生产者 join 后再 `close()`。

> **评审意见**
>
> - **价值判定：保持 P0 —— 建议提为整个清单的**第一优先级**，排在所有功能项之前。**
> - **依据**：这是清单里**唯一能提升"未来所有改动"安全边际**的条目。
>   当前 8 个完整缺口 + 1 个部分缺口（共 62 个公开头文件，约 **13%**）没有完整 Catch2 覆盖，
>   意味着这部分能力**任何重构都没有回归网** —— 包括本清单里
>   T-06 / T-18 这类要动 `frame_pool.h` / `blocking_queue.h` 的重构。
>   **没有网就动网下面的代码，是本清单当前最大的工程风险。**
> - **补充建议（原文遗漏的执行细节）**：
>   1. **给"补齐"本身定验收标准**：不要停在"完成一项即从本段删除"，
>      每个模块至少要能说出**具体的失败路径用例名**（如 `aes.encryptInvalidKey`），
>      避免出现"只有 happy path 的假补齐"；
>   2. **平台相关用例要能三端跑通或按平台跳过**：参考 `test_yy_share_memory` 的 Android 跳过模式，
>      **不能写成 Linux-only**，否则 Android 端回归会挂；
>   3. **daemon / fifo 等跨进程模块**：用 `yy::Process` 起子进程验证；
>      注意 Windows 下 `startDetached` **不可回报 exec 失败**（见《已实现》要点 19），
>      相关断言在 Windows 上需换成"进程存在性"而非"退出码"；
>   4. **补齐不是一次性工程**：建议把"**改动某模块必须先有/先补单测**"写进 README 贡献指南，
>      否则半年后又会回到"高比例无覆盖"的状态。
> - **与其它条目的依赖关系**：
>   - `T-18`（FramePool 重构）**依赖 `test_yy_frame_pool` 已存在** ✅ 已满足；
>     但 `ObjectPool` 的新单测必须**随重构同一次提交**落地，不允许"先重构后补测"；
>   - `T-12` / `T-14` 的**性能类验收依赖 `T-17`**（基准设施）；
>   - `P-02`（Windows 文件监听）补齐后，`fs_watcher.h` 需同时补 Windows 分支的单测。

### P-02 Windows 文件监听分支（P1 → **P0**）

`fs_watcher.cpp` 的 Windows 分支目前 `start()` 返回 false（实现被 `fs_watcher.cpp:26` 的
`#if !defined(_WIN32) && !defined(__QNX__) && !defined(__QNXNTO__)` 整段挡在实现之外）。
需用 `ReadDirectoryChangesW` + `OVERLAPPED` 实现（含递归子树、缓冲区拼包、路径还原），行为对齐 inotify 分支（create/modify/delete/rename）。
验收：MSVC 下新建子目录内文件变化可捕获；与 Linux 分支的事件枚举一致。

> **评审意见**
>
> - **价值判定：从 P1 提升到 P0，与 P-01 并列。**
> - **依据 1（这是硬缺口，不是可选功能）**：《已实现》平台矩阵把 Windows 列为三大支持平台之一，
>   README 的"跨平台"承诺因此在 Windows 上有一个**功能级空洞**：
>   Windows 下文件监听**完全不可用**（`start()` 返回 false，且不是"能力弱"而是"不工作"）。
>   对一个自称跨平台的工具库，**这比"少一个 Cron"严重得多**。
> - **依据 2（成本认知要修正）**：原文记为"中"成本**偏低**。
>   `ReadDirectoryChangesW` + `OVERLAPPED` 异步实现是**本清单里除 P-01 外最容易出 bug 的一项**：
>   缓冲区大小与 `FILE_NOTIFY_INFORMATION` 边界、`OVERLAPPED` 事件与实际 I/O 分离、
>   `FILE_ACTION_RENAMED_*` 的新旧名字配对语义、目录被删除后的重挂、取消时的 `ERROR_OPERATION_ABORTED` 处理，
>   Windows 文档在这块的坑位很多。
> - **建议（给一条退路，避免卡住整个 P0 队列）**：
>   1. **分两步走**：第一步用**轮询式**（`FindFirstFile` + mtime/size 比对）给 Windows 一个**可用的降级实现**
>      （约 150 行，风险低，可对齐 inotify 分支的 create/modify/delete，rename 合并为 delete+create）；
>      第二步再做 `ReadDirectoryChangesW` 精确事件；
>   2. **一份代码补两个平台**：轮询实现同时可作为 **QNX** 的实现路径
>      （QNX 无 inotify，当前同样是空洞），**QNX 无 inotify 的现状在本文件《已实现》平台矩阵里也标着"返回 false"**；
>   3. 做到第一步后，Windows / QNX 就不再是 `return false` 的空洞，
>      **第二步变成"体验优化"而非"能不能用"**，风险与排期压力都显著下降。
> - **验收补充**：
>   1. 保留"与 Linux 分支的事件枚举一致"；
>   2. **补"事件去抖"**：编辑器保存往往触发 modify+rename 连续事件，
>      需按"路径 + 事件类型"做短时合并，否则上层会被同一次保存刷三次回调；
>   3. **必须检测失败并回落到轮询**：`ReadDirectoryChangesW` 在网络盘、部分虚拟文件系统上不支持，
>      此时**不能返回 false**，要回落到轮询实现；
>   4. 轮询实现需给出**轮询间隔配置项**，避免默认间隔太短导致 CPU 空转。

### P-06 QNX 日志落盘缺失（P1，中）— **评审新增**

- **现状**：`libyytools/src/debug_log_save.cpp` 依赖 **`std::filesystem`**（`#include <filesystem>`、`namespace fs = std::filesystem;`），
  而 QNX libc++ 8 缺 `std::filesystem::filesystem_error` 的 typeinfo，
  导致 `libyytools/CMakeLists.txt` 在 QNX 分支用 `debug_log_save_stub.cpp` 替换它。
  stub 的 `init()` **直接 `return false`**，即 **QNX 上日志落盘与轮转实际不可用**
  （`debug_log_save_stub.cpp` 头注释亦自述"日志文件落盘功能在 QNX 上不可用"）。
- **问题**：这与本库**自定的设计原则直接冲突** —— 《已实现》要点 8 明确写
  "基于 POSIX / WinAPI 原生 API 实现，**刻意不用 `std::filesystem`**（规避 QNX libc++8 兼容问题）"。
  `debug_log_save.cpp` 是**库内唯一违反该原则的文件**，代价是 QNX 端日志能力缺失。
- **建议接口**（改写 `debug_log_save.cpp`，**不新增公共头**）：
  - 用本库已有的 `yy::fs`（`fs.h` 已提供 `mkdir -p` / 文件 RAII / `getInfo` / `mtime`）替换全部 `std::filesystem` 调用；
  - 目录创建 → `yy::fs::makeDirs`；文件存在性与大小 → `yy::fs::getInfo`；轮转重命名 → `yy::fs` 的 rename/mv 能力；
  - 保留 Windows 分支行为不变（Windows 本就可用 `std::filesystem`，但为一致性建议**两端统一走 `yy::fs`**）。
- **验收**：
  1. `grep -rn "std::filesystem" libyytools/src/` **除 `exception.cpp` 的 `#if !defined(__QNX__)` 受保护分支外**结果为空
     （该分支已按平台隔离，QNX 编译单元不含 `<filesystem>`，不属违规；原则被真正执行，而不只是"大部分遵守"）；
  2. QNX 分支**改用真实实现**，`libyytools/CMakeLists.txt` 中的 `debug_log_save_stub.cpp` 可删除；
  3. PC 端日志落盘 + 轮转（按大小 / 按序号 / 按日期）行为与改写前**逐项一致**（现有 `test_yy_savelog` 应不修改即通过）；
  4. Android 端不受影响（bionic 同样无 `std::filesystem` 完整支持，但当前 Android 走的是 Linux 分支，
     说明 Android 端本来就依赖 `debug_log_save.cpp` 的可编译性 —— **需一并回归**）。

> **评审意见**
>
> - **价值判定：新增，保留 P1。修的是一条自相矛盾的原则，并直接补上一个平台的能力缺口。**
> - **优先级理由**：成本中等、无外部依赖；且它是**少数能在 PC 端就推进的 QNX 相关改进** ——
>   P-03 需要外部硬件与许可（长期阻塞），本条不需要。
> - **风险**：改写日志落盘属于**行为敏感区**（崩溃刷盘、轮转边界），
>   必须以现有 `test_yy_savelog` 为回归基准，不允许"顺手重构"。
> - **边界**：本条**只改实现、不动公共头**（`debug_log.h` 的公开 API 保持不变），
>   因此**不受 P-03「QNX 未实机验证」的排期约束**，可与 T-08 / T-11 同批推进。

### P-03 QNX 实机回归（P1）

当前无 SDP 与目标机，全部 QNX 分支（shm / typed memory / 时钟 / 文件监听不可用桩）**未验证**。需在 BSP 环境跑一遍 34 个 demo，结果写入《已实现》"验证记录"与平台矩阵。

> **评审意见**
>
> - **价值判定：保留 P1，但建议在文档里改称「**验证活动**」而非「模块」，并标注「外部资源依赖」。**
> - **依据 1（排期诚实性）**：它不是代码任务，而是"需要一个 SDP 许可 + 一台 QNX 目标机"的**环境依赖型验证**。
>   把它与 P-01 / T-08 混排在同一批次里，会让排期看起来比实际可控。
>   建议在总览表加「依赖」列标注"需硬件/许可"，并在排期表中**单独成行**，不与代码任务争抢同一批次。
> - **依据 2（它是"风险闸门"，不是"待办"）**：QNX 是三端之一，且 QNX 分支**全部未验证** ——
>   意味着库在 QNX 上"能编译"但"行为未知"。这意味着：
>   **在 QNX 实机到位前，任何影响公共 API 的改动都有风险**
>   （T-18 若动 `frame_pool.h`，T-06 若动并发原语，QNX 侧同样受影响）。
> - **据此给出的排期建议**：
>   - 若近期**无 QNX 环境** → 优先做"**不碰公共 API 的加法**"：
>     **T-08（Cron）、T-11（CBOR 适配）、T-17（bench）、P-06（日志落盘改写）**；
>     把 **T-18 / T-06 这类重构排到 P-03 之后**；
>   - 若近期**有 QNX 环境** → 先做 P-03，因为后续所有重构都值得在真机上验证。
> - **已知未验证项建议单独记录（比"跑一遍 demo"更值得优先解决）**：
>   1. `platform/qnx/qnx_gpp_fix.h` 用 `-include` 强制预展开 `yvals.h` 再 `#undef _C2`，
>      这是**绕开 QNX SDP 与 libstdc++ 头文件冲突的临时手段**，属需要长期维护的技术债，
>      建议在《已实现》"要点与已知限制"中明确记为**技术债**（目前未记录）；
>   2. QNX 上日志落盘不可用 → 已单列为 **P-06**；
>   3. QNX 上文件监听不可用 → 已并入 **P-02** 的轮询实现路线；
>   4. `debug_log_save.cpp` / `debug_log_save_stub.cpp` 的注释引用的 **`3rd/README.md` 在本仓库不存在**
>      （`third_party/` 下只有 `nlohmann/`），疑在宿主工程 xms 侧 —— 属文档指针失效，建议在 P-05 里一并修正。

### P-05 台账同步纪律（P0）

每次模块落地必须同时：
1. 本文件删除条目；
2. 《已实现》加行 + 补"要点与已知限制"（若有平台限制）；
3. README 的"文件结构 / 功能设计 / demo 清单"同步；
4. 双端报告追加一节验证记录。

> **评审意见**
>
> - **价值判定：保持 P0，但补一条"可执行性"要求 —— 原文四条方向对，缺的是"什么时候做"。**
> - **补充建议**：
>   1. **触发条件写死**：模块合并进主干的那**一次提交**必须同时完成台账更新。
>      建议直接在仓库加**提交钩子**（pre-commit 检查台账是否同步），或把"台账已更新"列入 PR 检查项 ——
>      否则这条约定会退化成"想起来才做"。
>   2. **规模统计应自动核对，不手填**：《已实现》的"规模统计"
>      （公开头文件 **55** / 实现源文件 **36** / demo **37** / 单测 **34**）
>      本轮已与实际文件**逐项核对一致 ✅**，但这类数字在新增/删除文件时极易失同步。
>      建议加一个 `scripts/count.sh`（或 `cmake --build` 后的脚本）一键刷新，避免手填漂移。
>   3. **条目数同步（本轮已修正）**：本文件原头部"16 个待实现模块 + 5 项配套工作"与实际条目数**不一致**
>      （`T-01~T-05` 已于 2026-12-09 落地、`P-04` 已消解，但计数未改）。
>      本轮评审已一并修正，并请在后续增删条目时同步更新总览计数。
>   4. **评审意见要回写正文**：评审意见是"决策记录"，条目正文是"施工图"。
>      落地时应把评审结论回写进正文（接口/验收），否则下次读文档的人会拿到两套说法。

---

## 六、已评估但不做 / 由兄弟工程承担

| 项 | 结论 | 原因 |
|---|---|---|
| QtCore 依赖 | **不引入** | LGPL/Commercial 且体量大；只参考接口设计 |
| `std::filesystem` | **不用** | QNX libc++8 兼容问题；文件系统走 POSIX/WinAPI。<br>**2026-12-11 补充**：`debug_log_save.cpp` 是库内唯一违规文件 → 转 **P-06** 改写 |
| mimalloc 作为默认分配器 | **已评估，暂不引入** | MIT、支持 Linux/Android；`memory.h` 已预留后端切换，接入只改编译开关，上层零改动 |
| 协程调度（co/co.h 风格） | **不做** | 引入即改变整个并发模型，需专项评估；现有线程池 + 定时器 + 循环队列已够用 |
| TCP/UDP/组播/事件循环/ping/SNTP/网卡枚举 | **不做** | 已由 `/mnt/hdd_data/05-git/yynet` 覆盖 |
| 双向本机 IPC（Unix domain socket / 命名管道服务端） | **不做** | yynet 的 `unix_socket.h`；yytools 的 `fifo.h` 只做单向、`ShmFdTransfer` 只传 fd |
| 字节序转换（endian） | **不做** | yynet 的 `endian.h` |
| RPC / JSON-RPC | **不做** | 与 zenoh（zmw）通信栈重叠 |
| 单元测试/基准框架自研 | **不做** | Catch2 已内置；基准用 demo 内自计时<br>**2026-12-11 修订**：基准部分改为**自研极简 `bench/` runner**（不引外部基准框架）→ 转 **T-17** |
| 大而全日志框架 | **不做** | `debug_log.h` 已满足（异步 + 轮转 + 崩溃刷盘） |
| **T-07 动态类型容器（QVariant 风格）** | **建议不做** | **2026-12-11 评审**：nlohmann/json v3.11.3 已是完备动态类型容器；<br>且"消息总线需要弱类型 payload"与 `message_bus.h` 的**强类型 topic 路由**设计冲突；<br>再加会形成三套弱类型表示，跨模块转换成本反升 |
| **T-15 线程局部错误码** | **建议暂不做** | **2026-12-11 评审**：本库已有"返回 bool + `std::string* err` 出参"的一致风格，<br>再加 `thread_local` 全局错误码会形成两套约定并存（隐式状态 vs 显式无状态） |
| **T-16 原子操作兼容封装** | **建议明确不做** | **2026-12-11 评审**：四端工具链 `std::atomic` 均完整可用；<br>真问题（32 位缺 `__atomic_*`）应加 `-latomic` 而非自研封装 |

---

## 七、建议排期（2026-12-11 第三轮复核后修订）

> 排序原则：**先补回归网 → 再补平台硬缺口 → 再做纯加法的新能力 → 重构类放最后（且需 QNX 实机背书）**。

| 顺序 | 内容 | 说明 |
|---|---|---|
| 1 | **P-01**（9 个模块的单测补齐，已完成 8 个） | 清单第一优先：给后续所有改动装上回归网。P-04 已消解 |
| 2 | **P-02**（文件监听：Windows + QNX 轮询降级 → 再上 `ReadDirectoryChangesW`） | 补跨平台硬缺口；建议**分两步**，先轮询让两端可用 |
| 3 | **P-06**（QNX 日志落盘改写，去 `std::filesystem`） | 修一条自相矛盾的原则；PC 端即可推进，无需 QNX 环境 |
| 4 | **T-17**（基准测试设施） | T-12 / T-14 性能验收的前置，越早建越省事 |
| 5 | **T-11**（CBOR 非抛式适配，nlohmann 已内置） | 成本已降到 60~100 行，且不依赖任何被否决项 |
| 6 | **T-08**（Cron 表达式调度） | 本清单**最值得做的新能力**；`next()` 纯函数好测 |
| 7 | **T-12**（子串匹配，并入 `string.h`） | 成本极低；性能验收挂在 T-17 上 |
| 8 | **T-18**（FramePool 去业务化 → `ObjectPool<T>`） | **以重构代新增**；动公共头，**建议排在 P-03 之后** |
| 9 | **T-06**（SPSC 无锁环形队列） | 与 `BlockingQueue`/`TripleBuffer` 定位不同；<br>**开工前先确认宿主工程有单生产者场景**，否则降 P2 |
| 10 | **T-10**（TOML）/ **T-09**（zlib） | 触发式：等宿主工程出现真实需求再启动（详见各条评审意见） |
| 11 | **T-14**（dtoa） | 限定 QNX/老工具链触发；现代平台直接转发 `std::to_chars` |
| 12 | **P-03**（QNX 实机回归，**需外部资源**） | 单独成批；完成后可解锁 T-18 / T-06 这类重构 |
| — | ~~T-07 / T-15 / T-16~~ | **评审结论：不做**，见第六章（T-13 已实现，不在此列） |

### 7.1 被否决项的"复活条件"（避免每轮重复讨论）

| 条目 | 复活条件 |
|---|---|
| T-07 动态类型容器 | 需要 `std::variant` 强类型联合体、但不需要 JSON 的可打印性/序列化能力（如固件升级包头等定长二进制结构）；复活时必须同时提供与 `yy::json` 的互转 |
| T-15 线程局部错误码 | 需要在调用链深处产生错误、且确实无法通过 err 出参逐层透传 |
| T-16 原子操作兼容 | 出现**实测**不支持 `std::atomic` 的老编译器；且解法优先用 `-latomic` 编译开关，而非自研封装 |
| T-09 zlib | xms 侧出现明确的压缩/归档需求；届时建议一并评估 zstd（单头可 vendored，更契合本库依赖模型） |
| T-10 TOML | xms 侧出现明确的 TOML 配置需求；届时须提供 `IniSettings` → TOML 迁移说明 |

---

## 八、2026-12-11 批次：Qt 风格能力补齐（需求评审与决策记录）

> 本章记录需求方在 2026-12-11 提出的 7 项需求的**评估过程与结论**。
> 其中 6 项已实现并转入《yytools已实现模块.md》台账，1 项判定"已有等价能力，无需新增"。
> 保留本章的原因：① 记录"为什么不新增"，避免下轮重复讨论；
> ② 记录 T-13 的结论翻转过程；③ 记录实现中发现的语义陷阱。

### 8.1 需求 → 现状核对 → 结论

| # | 需求 | 库内现状核对 | 结论 |
|---|---|---|---|
| 1 | 读写锁 | `std::shared_mutex` 可实现，但**调用形态不直观**（读写要配两种锁类型）、**无超时获取** | **实现** `yy::ReadWriteLock`（`sync.h`） |
| 2 | 信号量 | C++17 基线**确实没有** `std::counting_semaphore`（C++20 才有）；库内只有 `BlockingQueue` 这类队列，没有独立计数信号量 | **实现** `yy::Semaphore`（`sync.h`） |
| 3 | 双缓冲 | **已有 `yy::TripleBuffer`**（`triple_buffer.h`），但语义是「取最新」，**会丢中间帧**；与「不丢帧」的双缓冲**不是一回事** | **实现** `yy::DoubleBuffer`（`double_buffer.h`），两者并存 |
| 4 | 类 QSysInfo 系统信息 | `os.h` / `sys_info.h` 有 env/pid/cwd/cpu 数/内存/磁盘/标准路径，但**没有任何平台身份信息**（内核类型、版本、架构、机器唯一标识） | **实现** `yy::SysInfo`（`sys_info.h`） |
| 5 | 类 QDataStream 序列化 | 已有 `serialize.h`（xpack 风格，4333 行），但它是**对象级**的（一次一个对象），且容器只覆盖 `vector`/`map`/`string`；**无流式连续读写、无字节序、无版本、缺大部分 STL 容器** | **实现** `yy::DataStream`（`data_stream.h`），**不改 `serialize.h`** |
| 6 | 类 QFile / QFileInfo | `fs.h` 有 `fs::file` 低层句柄 + 一堆**自由函数**路径查询；**缺** `readAll/readLine/writeLine/flush`、**缺绑定路径的信息对象**（baseName/suffix/absolutePath 等） | **实现** `yy::File` + `yy::FileInfo`（`file.h`），作为 `fs.h` 的**增量层** |
| 7 | 大文件流式生产者/消费者 | `blocking_queue.h` 是 `std::deque` + mutex，**无水位控制**、**稳态有分配**、读写接口不分角色 | **实现** `yy::StreamBuffer`（`stream_buffer.h`） |

### 8.2 逐项评估要点

**需求 1 —— 读写锁：做，但不自研算法。**
第一轮评审曾判定"建议不做"（理由：标准库已覆盖）。本轮需求方提出"用起来不直观"，
该理由成立（`std::shared_lock` / `std::unique_lock` 两种锁类型 + 无超时），
因此**推翻原结论**。但实现上仍然**不自己写读写锁算法** ——
底层用 `std::shared_timed_mutex`（比 `shared_mutex` 多出带超时获取），
本类只做「更直观的命名」+「带超时」+「RAII 守卫」三件事。
这样既满足了易用性诉求，又不引入自研读写锁的公平性/饥饿/不可重入 bug。

**需求 2 —— 信号量：做，标准库确实没有。**
C++17 基线下 `std::counting_semaphore` 不可用（`std::counting_semaphore` 是 C++20）。
用 `std::mutex + std::condition_variable` 实现，与 `blocking_queue.h` 风格一致。
与 `BlockingQueue` 的边界：信号量是**纯计数令牌**（N 个资源），不承载数据。

**需求 3 —— 双缓冲：做，与 TripleBuffer 并存而非替换。**
这是本批次最容易混淆的一项，两者语义不同、都不是对方的替代品：

| | `TripleBuffer`（既有） | `DoubleBuffer`（新增） |
|---|---|---|
| 槽位数 | 3（写/空闲/读） | 2 |
| 语义 | **取最新**（latest-wins），连写两帧时**中间帧被丢弃** | **不丢帧**，写者提交前必须等读者用完上一帧 |
| 写者 | **永不阻塞**，不管读跟不跟得上 | 会被**反压**（阻塞），但不丢数据 |
| 适用 | 渲染/预览/状态快照（丢中间帧无所谓） | 逐帧消费/录像/大文件顺序处理（每帧都要处理到） |
| 流水线 | — | 写第 N+1 帧与读第 N 帧可**并行** |

**需求 4 —— QSysInfo：做，补的是一整类空白。**
库内原有的 `os.h` / `sys_info.h` 给的是**动态资源数值**（pid、cwd、内存、磁盘），
`SysInfo` 给的是**平台身份**（"我现在跑在什么系统上、什么版本、什么架构、这台机器是谁"）。
这两类信息在跨平台工程（车载/工控/Android 设备）的日志与上报里都是必备字段，
而库内此前一个接口都没有。实现为**全静态类**，与 QSysInfo 调用形态一致。

**需求 5 —— QDataStream：做，但必须新开头文件而不是改 `serialize.h`。**
两者定位不同，不是替代关系：

| | `serialize.h`（既有） | `DataStream`（新增） |
|---|---|---|
| 层级 | **对象级**：把一个结构体存成 JSON/XML/二进制包 | **流级**：往一条字节流里连续写多个对象 |
| 形态 | `write(obj, buffer)` / `read(obj, buffer)`，一次一个对象 | `<<obj >>obj` 连续使用，中间不需重定边界 |
| 容器覆盖 | `vector` / `map` / `string` | 上述 + `list`/`deque`/`set`/`unordered_*`/`array`/`pair`/`tuple`/`optional`/`variant` 及任意嵌套 |
| 字节序/版本 | 无 | 有（默认大端，与 QDataStream 一致） |

**为什么新开 `data_stream.h`**：`serialize.h` 是 xpack 移植代码，带
`SERIALIZE_CPP03/14/17/20` 多分支兼容逻辑，改动会污染其跨版本兼容承诺。
新头只吃本库基线 C++17，边界干净。

**需求 6 —— QFile/QFileInfo：做，且严格定位为 `fs.h` 的增量层。**
底层**完全复用** `yy::fs`（`fs::file` 句柄、`fs::getInfo` 路径信息、`fs::` 路径工具），
不重复实现 `fopen`/`stat`。新增的价值集中在**调用形态**：
`fs.h` 的自由函数风格在写简单脚本时啰嗦（每次都要重新传路径），
`FileInfo` 把"存在？多大？什么时候改的？是目录还是文件？baseName 是什么？"聚成一个对象。
命名派生严格对齐 Qt 语义（`baseName` 去全部后缀、`completeBaseName` 只去最后一个、
`suffix` 最后一个、`completeSuffix` 全部）。
**同时给 `fs::file` 补了 `position()` 与 `flush()` 两个原语**（新 `File` 需要，且本身是既有缺口）。

**需求 7 —— 流式生产者/消费者：做，这是本批次最贴合实战需求的一项。**
需求描述的语义被拆成三条设计约束：

1. **固定槽位、稳态零分配** —— 槽位构造时一次性分配，运行期不再向堆申请。
   对比 `BlockingQueue` 用 `std::deque`，运行期仍会分配节点；大文件分块读取时
   这一点直接决定分配抖动是否消失。
2. **双水位流控** —— 低水位（空闲槽达到该值 → 生产者被唤醒）、高水位（槽位占满 → 生产者阻塞背压）。
   典型生产循环是「先 `waitWritable` 等水位，再 `tryWrite` 尽量填满」。
3. **生产者/消费者语义分离** —— 写侧接口与读侧接口职责清晰，不会误用。

与 `BlockingQueue` / `DoubleBuffer` / `MessageBus` 的边界：
`BlockingQueue` 是通用队列（动态分配、无水位）；`DoubleBuffer` 只有 2 槽位、交接单帧；
`MessageBus` 的背压策略是 DropOldest/DropNewest（**会丢帧**）；
`StreamBuffer` **不丢帧**，满了就阻塞生产者。

另附 `produceFileChunks()` 便捷函数：把大文件按块读进缓冲区，
即需求描述的"生产者读取文件的一部分"的标准实现。

### 8.3 实现中确认的语义陷阱（已写进头文件注释）

**POSIX 读写锁的"写锁持有者再取读锁"是错误用法。**
实测（Linux/glibc）：**同一个线程**持有写锁时调用 `try_lock_shared_for(120ms)`，
会**立即返回 false、耗时 0ms**，而不是等待 120ms —— 这是 POSIX 规定的 EDEADLK 行为，不是 bug。
因此带超时语义**必须用另一个线程持写锁来验证**。
该结论已写入 `sync.h` 头文件注释，避免后续使用者踩坑。

### 8.4 本批次交付清单

| 模块 | 头文件 | demo | 单测 |
|---|---|---|---|
| 读写锁 + 信号量 | `yy/sync.h` | `demo_sync` | `test_sync` |
| 双缓冲 | `yy/double_buffer.h` | `demo_double_buffer` | `test_double_buffer` |
| 平台信息 | `yy/sys_info.h`（新增 `yy::SysInfo`） | `demo_platform_info` | `test_sysinfo` |
| 二进制数据流 | `yy/data_stream.h` | `demo_data_stream` | `test_data_stream` |
| 文件对象 + 文件信息 | `yy/file.h` | `demo_file` | `test_file` |
| 流式生产者/消费者缓冲 | `yy/stream_buffer.h` | `demo_stream_buffer` | `test_stream_buffer` |

> **附带改动**：`fs::file` 新增 `position()` 与 `flush()`（新 `File` 类需要，本身也是既有缺口）。

---

## 九、2026-12-11 第三轮复核（文档 ↔ 代码一致性）

> 复核方式：逐项对照 `libyytools/include/yy/`、`libyytools/src/`、`demo/`、`catch_test/` 与两份台账，
> 不依赖文档自述。结论：**大方向准确，但有 7 处漂移**，已就地修正。

### 9.1 已修正的漂移

| # | 文档原写法 | 实际情况 | 处理 |
|---|---|---|---|
| 1 | 《已实现》规模统计"公开头文件 **60**" | `ls libyytools/include/yy/*.h` = **61**，漏登 `member_reflect.h`（上一提交新增） | 改为 61，并在 §一.4 补一行 |
| 2 | 《已实现》维护基线 2026-12-09 | 已有 2026-12-11 的验证记录 | 基线改为 2026-12-11 |
| 3 | 《待实现》头部"待实现模块 **8** 条" | 原表实列 9 条（T-19 实现后仍为 9 条） | 改为 9 条并同步清单 |
| 4 | 《待实现》§六把 **T-13** 列为"建议不做" | T-13 已于同日实现（`sync.h`），§四、§八 均已记录 | 删除 §六 的 T-13 行 |
| 5 | 《待实现》§1.2 第 4 点仍称 T-13"建议不做" | 结论已被第二轮推翻 | 加注"已被推翻，见 §八" |
| 6 | 《已实现》§五 记"42/42 demo" | demo 可执行目标实际 **43**（42 个 `demo_*.cpp` + `serialize_demo.cpp`） | 加注待复跑确认，不改原断言 |
| 7 | P-06 验收"`grep std::filesystem` 结果为空" | `exception.cpp:57` 有 `<filesystem>`，但被 `#if !defined(__QNX__) && !defined(YY_NO_FILESYSTEM)` 隔离，QNX 编译单元不含它 | 验收改为"除该受保护分支外为空" |

### 9.2 复核确认：仍然待实现（有源码证据）

- **P-02**：`fs_watcher.cpp:26` 的 `#if !defined(_WIN32) && !defined(__QNX__) && !defined(__QNXNTO__)`
  把 Windows 与 QNX 一起排除；非 inotify 分支 `start()` 直接 `return false`（`fs_watcher.cpp:410-414`）。
- **P-06**：`debug_log_save.cpp:16` 仍 `#include <filesystem>`、`:25` `namespace fs = std::filesystem;`；
  QNX 仍用 `debug_log_save_stub.cpp`（`libyytools/CMakeLists.txt:49`）。
- **T-06 / T-08 / T-11 / T-12 / T-14 / T-17 / T-18**：`include/yy/` 下无
  `ring_buffer.h` / `cron.h` / `cbor.h` / `dtoa.h` / `object_pool.h`，
  `string.h` 无 `StringMatcher`，仓库无 `bench/`。
- **P-01**：17 项中 **16 项**仍无 Catch2；`sys_info.h` 仅 `SysInfo` 部分由 `test_sysinfo` 覆盖
  （`os::memInfo/diskFree/stdPath` 仍无）。

### 9.3 复核确认：已落地

- **T-13**：`sync.h` 的 `ReadWriteLock` / `Semaphore`，`demo_sync` + `test_sync` 均在仓库中。
- **T-01 ~ T-05**：base64url/base32、HTML/XML/shell 转义、进程判活/列表、xxHash/MurmurHash3、
  枚举字符串映射，对应头文件与单测均存在。
- **Qt 风格批次 6 项**（§八）：`sync.h` / `double_buffer.h` / `data_stream.h` / `file.h` /
  `sys_info.h`（`SysInfo`）/ `stream_buffer.h`，6 个 demo + 6 个单测均存在。
- **T-19**：`flag.h` + `src/flag.cpp`（`DEF_bool/int32/int64/uint32/uint64/double/string` + `FLG_xxx`），
  并在 `cmd_line.h` 上扩展空格分隔值 / `--` / 值内 `=` / `args()/flags()`；`demo_flag` + `test_flag`。
- **成员反射**：`member_reflect.h` 已实现，由 `test_data_stream` 覆盖，本轮补入台账。

### 9.4 启动参数一节的结论（对需求方意见的回应）

需求方明确：**"程序启动参数的默认值和解析方式，参考 coost 的简易宏封装即可，不要过度复杂。"**
复核后确认该判断成立，并已按此实现（**在既有 `CmdLineParser` 上扩展，不另写一套解析器**）：
`cmd_line.h` 补齐空格分隔值 / `--` / 值内 `=` / `args()/flags()`，`flag.h` 只做 `DEF_xxx + FLG_xxx` 宏层。
范围与边界：

1. 当前 `CmdLineParser` 的默认值只能写在调用点，参数一多必然出现默认值漂移；
2. coost 的 `DEF_xxx(name, default, help) + FLG_name` 已足够覆盖「默认值 + 解析 + 帮助」三件事；
3. **不引入**配置文件覆盖、子命令、环境变量、别名、单位后缀 —— 这些在本库已有承载
   （`IniSettings` / `json.h` / `getenv`），塞进 flag 只会把 200 行变成 800 行；
4. 唯一有意偏离 coost 的点：解析失败**返回 false + err**，不 `exit`，以便单测。
