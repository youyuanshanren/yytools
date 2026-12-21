# yytools 待实现模块

> 维护基线：2026-12-21 第二轮（P0 批次落地后收敛；本轮落地 T-20 / T-06 / T-21 / T-18 / T-17 / P-02）
> 用途：yytools **尚未实现（或未完整实现）** 的能力池。成对文档：《yytools已实现模块.md》。
> 本文件 2026-12-21 重写：去掉历史评审长文与多轮叙事（需要时查 git 历史），统一收敛为"总览表 + 紧凑条目"。

## 维护约定

- **实现完成后**：本文件删除对应条目 → 《已实现》加行 + 验证记录 + README 同步。
- **新增需求**：先查《已实现》确认没有，再按优先级插入；同一能力只允许出现一次。
- 编号 `T-xx` / `P-xx` 不复用，删除后编号留空。
- 优先级：**P1** 有价值待排 ｜ **P2** 按需/触发式 ｜ **X** 明确不做。（P0 已于 2026-12-21 清零）
- 每项必须写"建议接口 + 验收标准"，否则不进清单。

---

## 一、总览

| 编号 | 模块 | 优先级 | 成本 | 外部依赖 | 备注 |
|---|---|---|---|---|---|
| P-05 | 台账同步纪律 | 常态 | 极低 | 无 | 每次落地必做（已固化为常态纪律，不再作为批次任务） |
| T-08 | Cron 表达式定时调度 | P1 | 中 | 无 | |
| T-11 | CBOR 编解码适配层 | P1 | 低 | 无 | nlohmann 已内置 to_cbor/from_cbor |
| T-12 | 快速子串匹配 `yy::StringMatcher` | P1 | 低 | 无 | 并入 `string.h` |
| P-06 | QNX 日志落盘改写（去 `std::filesystem`） | P1 | 中 | 无 | PC 端即可推进 |
| P-03 | QNX 实机回归 | P1 | 中 | SDP + 目标机 | 外部资源依赖，单独成批 |
| T-09 | zlib / gzip 压缩封装 | P2 | 中 | zlib（系统库） | 触发式；届时评估 zstd |
| T-10 | TOML 配置读写 | P2 | 低 | toml++（单头可 vendored） | 触发式 |
| T-14 | 快速浮点转字符串 dtoa | P2 | 低 | 无 | 仅 QNX / 老工具链触发 |

> 需求方 2026-12-21 点名的「**信号量**」**已实现**（`yy::Semaphore`，`sync.h`，`demo_sync` / `test_sync`），不进本清单。
> 本轮（2026-12-21）需求方点名 P0 已全部落地：T-20 / T-06 / T-21 / T-18 / T-17 / P-02（连同配套 P-01 单测补齐与 P-05 台账同步），见《已实现》验证记录。
>
> 计数：**待实现 6 条**（T-08 / T-09 / T-10 / T-11 / T-12 / T-14）+ **配套工作 2 条**（P-03 / P-06）+ **常态纪律 1 条**（P-05）。

---

## 二、P1 明细

### T-08 Cron 表达式定时调度（P1，中）

- **目标**：现有 `QueueTimer` / `LoopTaskQueue` 只能固定间隔，缺"每天 03:00""每周一 08:30"日历调度。
- **建议接口**（新头 `cron.h`，可挂 `LoopTaskQueue`）：
  - `CronExpr::parse("0 3 * * *", &err)`：**bool + err 出参**（非抛式，错误信息带字段名）；5 段（分 时 日 月 周），支持 `*`、`*/n`、`a-b`、`a,b`、周/月英文缩写；另提供 `describe()` 人类可读描述
  - `bool next(std::time_t from, std::time_t& out)`：**纯函数**，`from` 恰为触发点时返回**下一个**触发点（排他，防自旋/重复触发）；用 `localtime_r` + 逐字段回填的"墙上时钟"算法处理 DST 跳变
  - `CronTimer`：内部用 `QueueTimer` 按下次触发点单次投递，触发后重算
- **验收**：`0 3 * * *`、`*/5 * * * *`、`0 0 29 2 *`（闰年）、月末 31 日、周 7/0 两种写法；单测直接喂 `std::time_t` 断言 `next()`，不依赖真实时钟；DST 行为在注释明确。

### T-11 CBOR 编解码适配层（P1，低）

- **目标**：车载/物联网二进制自描述格式。**nlohmann/json v3.11.3 已内置** `to_cbor()` / `from_cbor()`，本条只是非抛式适配层（约 60~100 行），不自研 CborItem 树。
- **建议接口**（`cbor.h`）：
  - `bool cborEncode(const yy::json& v, std::string& out, std::string* err = nullptr)`
  - `bool cborDecode(const std::string& data, yy::json& out, std::string* err = nullptr)`
- **验收**：与 Python `cbor2` 互通；截断/非法输入返回 false；**半精度浮点（float16）往返精度**与**超 2^53 大整数**在 JSON 载体下的表示策略（字符串化还是丢精度）必须明确写出。

### T-12 快速子串匹配 `yy::StringMatcher`（P1，低）

- **目标**：大报文/日志批量扫描，Boyer-Moore-Horspool + 256 字节跳表替代 `std::string::find` 的逐次朴素匹配。
- **建议接口**：**并入 `string.h`**（不新开头文件）：`yy::StringMatcher pat("Content-Length:"); pat.indexIn(text, from)`
- **验收**：
  - **合入门槛**：与 `std::string::find` 结果**逐位置完全一致**（含空模式、模式长于文本、重叠出现、UTF-8 不拆码点）；模式含 `\0` 按 `string_view` 长度语义处理
  - 跳表正确性：每个字符位移 = 模式长度 - 1 - 该字符最后出现位置
  - 性能对比**挂 T-17**（不作合入门槛）

### P-06 QNX 日志落盘改写（P1，中）

- **现状**：`debug_log_save.cpp` 依赖 `std::filesystem`，QNX 上被替换为 stub（`init()` 直接返回 false）→ **QNX 日志落盘与轮转实际不可用**，且违反本库"刻意不用 `std::filesystem`"的自定原则。
- **方案**：用本库 `yy::fs` 改写（`makeDirs` / `getInfo` / rename），**不新增公共头**，Windows 分支一并统一走 `yy::fs`。
- **验收**：
  - `grep -rn "std::filesystem" libyytools/src/` 除 `exception.cpp` 的 `#if !defined(__QNX__)` 受保护分支外为空
  - QNX 分支改用真实实现，`debug_log_save_stub.cpp` 可删除
  - PC 端日志落盘 + 轮转行为与改写前逐项一致（现有 `test_yy_savelog` 不修改即通过）；Android 端一并回归

---

## 三、P2 明细（触发式）

| 编号 | 模块 | 触发条件 | 要点 |
|---|---|---|---|
| T-09 | zlib / gzip 封装（`compress.h`，`YY_WITH_ZLIB` 开关） | xms 侧出现明确压缩/归档需求 | 未启用时接口存在但返回 false；届时一并评估 zstd（单头可 vendored，更契合依赖模型） |
| T-10 | TOML 配置（toml++ vendored，`toml_settings.h`） | xms 侧出现明确 TOML 需求 | 必须提供 `IniSettings` → TOML 迁移说明；语法错误带行号 |
| T-14 | 快速浮点转字符串 dtoa | 仅 QNX / 老 GCC（无浮点 `std::to_chars`）触发 | 现代平台直接转发 `std::to_chars`；基准挂 T-17；"QNX 上不劣于 snprintf" |

---

## 四、配套工作（非新模块，影响台账可信度）

### P-03 QNX 实机回归（P1，外部资源依赖）

- 无 SDP 与目标机，全部 QNX 分支未实机验证。需在 BSP 环境跑全部 demo，结果写入《已实现》验证记录与平台矩阵。
- **风险闸门**：QNX 实机到位前，T-18 / T-21 若动公共头需自知风险；`platform/qnx/qnx_gpp_fix.h` 的 `-include` 强制预展开属技术债，应在《已实现》明确记录。

### P-05 台账同步纪律（常态纪律）

- 模块合入主干的那一次提交必须同时完成：本文件删条目、《已实现》加行、README 同步、验证记录追加。
- 规模统计数字易漂移，建议加 `scripts/count.sh` 一键刷新。
- ~~修正遗留文档指针：`debug_log_save*.cpp` 注释引用的 `3rd/README.md` 在本仓库不存在~~（本轮已清理，见《已实现》验证记录）。

---

## 六、明确不做（含复活条件）

| 项 | 结论 | 原因 / 复活条件 |
|---|---|---|
| QtCore 依赖 | 不引入 | LGPL/Commercial 且体量大；只参考接口设计 |
| `std::filesystem` | 不用 | QNX libc++8 兼容问题；文件系统走 POSIX/WinAPI（唯一违规文件 `debug_log_save.cpp` → P-06 改写） |
| mimalloc 默认分配器 | 暂不引入 | MIT、Linux/Android 可用；`memory.h` 已预留后端切换，接入只改编译开关 |
| 协程调度（co/co.h 风格） | 不做 | 改变整个并发模型；现有线程池 + 定时器 + 循环队列够用 |
| TCP/UDP/组播/事件循环/ping/SNTP/网卡枚举 | 不做 | 由兄弟工程 `/mnt/hdd_data/05-git/yynet` 覆盖 |
| 双向本机 IPC（unix socket / 命名管道服务端） | 不做 | yynet 的 `unix_socket.h`；`fifo.h` 只做单向、`ShmFdTransfer` 只传 fd |
| 字节序转换（endian） | 不做 | yynet 的 `endian.h` |
| RPC / JSON-RPC | 不做 | 与 zenoh（zmw）通信栈重叠 |
| 大而全日志框架 | 不做 | 改造既有 `debug_log.h`（T-20），不引入 spdlog/新框架 |
| **T-07** 动态类型容器（QVariant 风格） | 不做 | nlohmann/json 已是完备动态类型容器；MessageBus 是强类型 topic 路由（弱类型 payload 非其缺口）；复活条件：需要 `std::variant` 强类型联合体但不需要 JSON 可打印性（如定长二进制包头），且必须提供与 `yy::json` 互转 |
| **T-15** 线程局部错误码 | 暂不做 | 与本库"返回 bool + err 出参"风格冲突（隐式状态 vs 显式无状态）；复活条件：调用链深处产生错误且确实无法出参透传，且只新增不改造 |
| **T-16** 原子操作兼容封装 | 不做 | 四端工具链 `std::atomic` 完整可用；真出现 32 位缺 `__atomic_*` 时正确解法是 `-latomic`，非自研封装 |
