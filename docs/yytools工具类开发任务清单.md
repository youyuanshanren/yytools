# yytools 实用工具类开发任务清单（树形）

> 来源：基于《Qt与coost实用工具类汇总.md》中罗列的 **P0 ~ P1-1** 内容，结合既定的 **5 条决策** 重新梳理。
> 用途：供审核。每个任务标注优先级、依赖、关键接口与验收标准。
> 勾选约定：`[ ]` 未开始，`[x]` 已完成。

---

## 〇、既定决策（定调，先读）

1. **JSON**：直接引入 **nlohmann/json**（单头文件库，MIT），并在代码/许可证处声明其 MIT 许可。
2. **字符串**：**不新增字符串类**。提供 Qt 式丰富字符串功能（查找/拼接/分割等），还有关键一个工具，就是获取编码方式和转码方式，貌似标准c++有bug，这个需要验证一下，**传入传出一律用标准 `std::string`**。
3. **内存分配**：参考 **coost** 高性能内存分配（`co/mem.h` + `co/stl.h`），封装可挂到标准 **STL 容器** 的分配器。另外可以参考一下微软的内存池，据说性能强大，是否适用于linux，安卓。
4. **加密**：实现常用加密 **md5 / base64 / sha**，并新增**整文件加密**，自封装**分段**流式处理。
5. **文件系统**：**参考 coost**（`co/fs.h` / `co/os.h` / `co/path.h`）和qt

---

## 一、任务树总览

```
yytools 实用工具类开发
│
├── P0-1 语言级小工具（纯头文件，成本极低）
│   ├── P0-1.1 scope_guard / defer
│   ├── P0-1.2 随机数
│   ├── P0-1.3 UUID
│   ├── P0-1.4 位图 bit_array
│   └── P0-1.5 版本号比较增强
│
├── P0-2 字符串工具集（决策 2：基于 std::string，不新增类）
│   ├── P0-2.1 查找 / 判断（find、contains、starts/endsWith）
│   ├── P0-2.2 拼接 / 替换（join、replace、fmt）
│   ├── P0-2.3 分割（split 扩展、多分隔符、limit）
│   ├── P0-2.4 数值/格式转换（toInt/toDouble、format、字节↔hex）
│   ├── P0-2.5 修剪与填充（trim、pad、大小写）
│   └── P0-2.6 编码检测与转换（决策 2 补充：获取编码方式 + 转码，规避标准 C++ 的坑）
│
├── P0-3 加密与编码族（决策 4）
│   ├── P0-3.1 哈希：md5 / sha1 / sha256（流式接口）
│   ├── P0-3.2 编码：base64（编/解）、hex（字节↔串）
│   ├── P0-3.3 HMAC（HMAC-SHA256，可选）
│   └── P0-3.4 整文件加密（自封装分段流式，决策 4 新增）
│
├── P0-4 内存分配器（决策 3，新增）
│   ├── P0-4.1 底层分配接口（alloc/free/realloc，对齐模型）
│   ├── P0-4.2 STL 分配器 yy::stl_allocator
│   └── P0-4.3 别名容器（可选：yy::vector/deque/map）
│
├── P0-5 持久化三件套（原 P0-3）
│   ├── P0-5.1 ini_settings（QSettings 风格）
│   ├── P0-5.2 atomic_save_file（QSaveFile 风格）
│   └── P0-5.3 lock_file（QLockFile 风格）
│
├── P1-1 文件系统（决策 5：完全参考 coost和qt）
│   ├── P1-1.1 file（五模式打开 + RAII）
│   ├── P1-1.2 dir（目录迭代）
│   ├── P1-1.3 路径/目录操作（mkdir -p、rm -r、mv、symlink）
│   ├── P1-1.4 path 工具（拼接/规范化/扩展名）
│   ├── P1-1.5 系统信息（env/homedir/exepath/pid，参考 co/os.h）
│   └──	补充：文件锁，临时文件，临时目录，获取文件信息，
│
└── P1-2 JSON（决策 1：直接引入 nlohmann/json）
    ├── P1-2.1 引入 nlohmann/json 到 3rd
    ├── P1-2.2 许可证声明
    └── P1-2.3 适配层（异常封装 + 集成消息总线/配置）
```

---

## 二、任务明细

### P0-1 语言级小工具（优先级：P0，成本极低，纯头文件，合计 < 500 行）

依赖：无。建议最先做，被其他模块广泛复用。

#### P0-1.1 scope_guard / defer `[x]`

- **目标**：作用域退出执行（RAII defer），消除 goto / 重复清理代码。
- **接口**：`yy::scope_guard(fn)`、`yy::defer(fn)`，兼容 `co::defer` / `QScopeGuard`。
- **验收**：demo 演示正常/异常路径退出均执行；catch 单测覆盖。

#### P0-1.2 随机数 `[x]`

- **目标**：统一封装随机数，可播种、线程安全。
- **接口**：`yy::rand`（参考 `co/rand.h` / `QRandomGenerator`）。
- **验收**：单测校验可复现性与范围；多线程并发安全。

#### P0-1.3 UUID `[x]`

- **目标**：生成 UUID（会话 ID、报文去重）。
- **接口**：`yy::uuid_generate()`（v4），参考 `QUuid` / `co::uuid`。
- **验收**：单测校验格式与唯一性（批量生成不重复）。

#### P0-1.4 位图 bit_array `[x]`

- **目标**：位标志集合、点表管理。
- **接口**：`yy::BitArray`（set/test/count/resize），参考 `QBitArray`。
- **验收**：单测覆盖置位/清位/计数/越界。

#### P0-1.5 版本号比较增强 `[x]`

- **目标**：yytools `version.h` 目前只有取版本，增加比较能力。
- **接口**：`yy::Version::compare("1.2.3", "1.10.0")`，参考 `QVersionNumber`。
- **验收**：单测覆盖多段、缺段、前导零等用例。

---

### P0-2 字符串工具集（优先级：P0，决策 2）

**约束**：**不新增字符串类**，全部基于 `std::string` 封装函数/轻量 helper；传入传出一律 `std::string`。
**注意**：yytools 已有 `string.h`（`StringSplit` / `GetFileBaseName`），本任务为**扩展增强**，避免重复建设。

依赖：无（可与 P0-1 并行）。

#### P0-2.1 查找 / 判断 `[x]`

- **接口**：`contains`、`startsWith` / `endsWith`、`indexOf` / `lastIndexOf`、`find` / `rfind` 便捷封装。
- **验收**：单测覆盖空串、子串在头/尾/不存在等边界。

#### P0-2.2 拼接 / 替换 `[x]`

- **接口**：`join`（容器→串）、`replace`（全部/按位置）、`sprintf`/fmt 风格格式化。
- **验收**：单测覆盖多段拼接、重复替换。

#### P0-2.3 分割 `[x]`

- **接口**：`split` 扩展（已有基础版），新增多分隔符、`limit`（最多切 N 段）、`split_keep`（保留分隔符）。
- **验收**：单测覆盖连续分隔符、空段、limit。

#### P0-2.4 数值/格式转换 `[x]`

- **接口**：`toInt` / `toDouble`（含失败返回值）、数值→串格式化、字节 ↔ hex 串（与 P0-3.2 联动）。
- **验收**：单测覆盖合法/非法输入、边界值。

#### P0-2.5 修剪与填充 `[x]`

- **接口**：`trim`（空白/指定字符）、`pad`（左/右补齐）、大小写转换。
- **验收**：单测覆盖全空白、已对齐等边界。

#### P0-2.6 编码检测与转换 `[x]`（决策 2 补充，新增）

- **目标**：获取文本编码方式并支持互相转码。**验证结论：标准 C++ 确有此坑**——`std::codecvt` / `std::wstring_convert` 自 **C++17 起已废弃（deprecated）**，且标准库只提供 UTF-8/UTF-16/UCS 系列互转，**不支持 GBK 等本地码页**，因此完全规避，自行封装。
- **接口**（`encoding.h` / `encoding.cpp`）：
  - `TextEncoding detect(data, len)` / `detect_file(path)`：BOM 嗅探 + UTF-8 严格校验 + GBK 双字节启发式；
  - `convert(in, out, from, to)`：UTF8↔GBK、UTF8↔UTF16LE/BE、Latin1↔UTF8；Linux/QNX 用 iconv、Windows 用 MultiByteToWideChar（GBK=936）；Android（bionic 无 iconv）暂不支持 GBK/UTF-16，返回 false 并注明。
- **验收**：单测覆盖 GBK "中文测试"↔UTF8 往返一致、BOM 样本检测正确。

---

### P0-3 加密与编码族（优先级：P0，决策 4）

依赖：无。coost `co/md5.h` / `co/sha256.h` / `co/base64.h` 为 MIT，可直接抽源码。

#### P0-3.1 哈希：md5 / sha1 / sha256 `[x]`

- **目标**：常用哈希，流式接口（`addData → result`，抄 `QCryptographicHash`）。
- **接口**：`yy::md5` / `yy::sha1` / `yy::sha256`（单段与流式）。
- **验收**：单测用标准测试向量校验（如空串 md5、sha256 已知值）。

#### P0-3.2 编码：base64 / hex `[x]`

- **接口**：`yy::base64_encode` / `yy::base64_decode`（含带换行/不带）、`yy::hex_encode` / `yy::hex_decode`。
- **验收**：单测覆盖往返一致性、非法输入。

#### P0-3.3 HMAC（可选） `[ ]`

- **目标**：安全通信报文签名。
- **接口**：`yy::hmac_sha256(key, data)`，参考 `QMessageAuthenticationCode`。
- **验收**：单测用 RFC 标准向量校验。

#### P0-3.4 整文件加密（自封装分段，决策 4 新增） `[x]`

- **目标**：对**整个文件**加密/解密，**自封装分段**，流式处理大文件，内存占用可控。
- **关键设计**：
  - 分段读取（固定块大小，如 64KB）→ 逐块加解密 → 流式写出，避免整文件载入内存；
  - 接口预留算法参数（先落 md5/sha 校验 + 分块封装，后续可接 AES 等）；
  - 支持进度回调、分块大小可配。
- **接口**：`yy::FileCipher::encrypt(in, out, opts)` / `decrypt(...)`。
- **验收**：demo 对大文件（>100MB）加解密往返一致；内存峰值不随文件线性增长；单测覆盖空文件、单块、多块。

---

### P0-4 内存分配器（优先级：P0，决策 3，新增）

依赖：无。参考 coost `co/mem.h` / `co/stl.h`。

#### P0-4.1 底层分配接口 `[x]`

- **目标**：封装高性能分配原语。
- **接口**：参考 `co::alloc(n, align)` / `co::free(p, n)` / `co::realloc(p, o, n)`；对齐模型（2 的幂，`g_max_align=256`）、页对齐 `valloc/vfree` 可选。
- **验收**：单测覆盖对齐、分配/释放配对、realloc。

#### P0-4.2 STL 分配器 `[x]`

- **目标**：可挂到标准 STL 容器的分配器。
- **接口**：`yy::stl_allocator<T>`，参考 `co::stl_allocator<T>`，满足 `std::allocator` 要求，支持 `vector/deque/list/map/set/hash_map` 等。
- **验收**：单测用 `yy::stl_allocator` 构造各类容器，验证扩容、嵌套容器、与默认分配器等价的正确性。

#### P0-4.3 别名容器（可选） `[x]`

- **目标**：提供 `yy::vector<T>` / `yy::deque<T>` / `yy::map<K,V>` 等别名，默认使用 `yy::stl_allocator`。
- **验收**：demo 对比默认分配器性能；单测验证别名容器行为。

#### P0-4.4 评估：微软内存池（决策 3 补充） `[x]`

- **评估对象**：mimalloc（微软研究院开源内存分配器）。
- **结论**：**适用于 Linux 与 Android**——MIT 许可，官方支持 Windows / Linux / macOS / Android（API 21+），可静态编译为独立库，多线程与碎片化场景性能优于 glibc malloc；QNX 无官方支持，需自行适配（暂不做）。
- **落地方式**：当前 `memory.h` 的 `yy::alloc/free/realloc` 接口已按"后端可替换"设计（默认直通系统分配器 + 对齐封装），后续如需可把 mimalloc 作为**可选编译后端**接入，上层代码零改动。暂不引入，避免新增第三方依赖。

---

### P0-5 持久化三件套（优先级：P0，原 P0-3）

**依赖**：**P1-1 文件系统**（atomic rename、临时文件、目录操作）。建议在 P1-1 完成后（或并行推进文件系统接口）。

#### P0-5.1 ini_settings（QSettings 风格） `[x]`

- **接口**：分组式 key-value，INI 格式；支持 section、默认值、int/string/bool 读写。
- **验收**：demo 写配置→重开读取一致；单测覆盖类型转换、默认值。

#### P0-5.2 atomic_save_file（QSaveFile 风格） `[x]`

- **目标**：事务式写入（临时文件 → 原子 rename），防写坏。
- **接口**：`yy::SaveFile`（写临时、`commit()` 原子替换）。
- **验收**：单测模拟写中断，验证原文件不损坏；demo 覆盖正常提交。

#### P0-5.3 lock_file（QLockFile 风格） `[x]`

- **目标**：跨进程锁，防重复启动、独占设备文件。
- **接口**：`yy::LockFile`（PID + 心跳，陈旧锁自动检测）。
- **验收**：单测覆盖加锁/解锁/陈旧锁抢占；跨进程 demo。

---

### P1-1 文件系统（优先级：P1-1，决策 5：参考 coost 和 Qt 接口设计）

依赖：无。参考 `co/fs.h` / `co/os.h` / `co/path.h` 的接口设计；实现采用 POSIX/Windows 原生 API（**不用 std::filesystem**，规避 QNX libc++8 的兼容问题）。

#### P1-1.1 file（五模式打开 + RAII） `[x]`

- **接口**：参考 `fs::file`，`'r'/'a'/'w'/'m'/'+'` 五种打开模式，read/write/seek，RAII 关闭。
- **验收**：demo 覆盖各模式读写；单测覆盖打开失败、越界读写。

#### P1-1.2 dir（目录迭代） `[x]`

- **接口**：参考 `fs::dir`，迭代器遍历目录。
- **验收**：单测遍历临时目录，校验条目顺序与数量。

#### P1-1.3 路径/目录操作 `[x]`

- **接口**：`mkdir -p`、`rm -r`、`mv`、`symlink`、`mtime`、`fsize`。
- **验收**：单测覆盖多级目录创建、递归删除、移动、符号链接。

#### P1-1.4 path 工具 `[x]`

- **接口**：路径拼接、规范化、扩展名/文件名处理，参考 `co/path.h`。
- **验收**：单测覆盖相对/绝对路径、多级 `..` 规范化。

#### P1-1.5 系统信息（参考 co/os.h） `[x]`

- **接口**：`env` / `homedir` / `cwd` / `exepath` / `exedir` / `exename` / `pid` / `cpunum` / `pagesize`。
- **验收**：demo 打印系统信息；单测校验非空、合理值。

#### P1-1.6 补充项：文件锁 / 临时文件 / 临时目录 / 文件信息 `[x]`

- **文件锁**：`yy::LockFile`（`lock_file.h/.cpp`，与 P0-5.3 同一实现：O_EXCL + PID 存活检测 + mtime 心跳超时抢占）。
- **临时文件/目录**：`fs::temp_file` / `fs::temp_dir`（mkstemp/mkdtemp）+ RAII `fs::TempDir` / `fs::TempFile`（析构自动清理）。
- **文件信息**：`fs::get_info(path)` 返回 `StatInfo { exist, is_dir, is_file, size, mtime_sec }`。
- **验收**：单测覆盖（test_fs / test_lock_file），均使用 TempDir 隔离测试目录。

---

### P1-2 JSON（优先级：P1-2，决策 1：直接引入 nlohmann/json）

依赖：无强依赖。**选型已定：直接引入 nlohmann/json**，不再做自研/rapidjson 选型。

#### P1-2.1 引入 nlohmann/json 到 3rd `[x]`

- **目标**：单头文件库落位 `3rd/` 目录，纳入构建。
- **验收**：demo 能 include 并解析/生成 JSON；构建无告警（按项目告警策略）。

#### P1-2.2 许可证声明 `[x]`

- **目标**：在代码/许可证处声明 nlohmann/json 的 **MIT** 许可（决策 1 明确要求）。
- **验收**：许可证文件/README 含 nlohmann/json MIT 声明及版权。

#### P1-2.3 适配层（异常封装 + 集成） `[x]`

- **目标**：nlohmann 抛异常，按 yytools 风格封装，避免异常外泄；与**消息总线 payload**、**配置读写**集成。
- **接口**：非抛式解析封装、`yy::json` 便捷别名/工具。
- **验收**：单测覆盖非法 JSON 的容错；demo 演示配置读写 + 消息总线 JSON 消息。

---

## 三、依赖与建议排序

| 顺序 | 任务                    | 依赖                                   |
| ---- | ----------------------- | -------------------------------------- |
| 1    | P0-1 语言级小工具       | 无                                     |
| 2    | P0-2 字符串工具集       | 无（与 P0-1 可并行）                   |
| 3    | P0-3 加密与编码族       | 无                                     |
| 4    | P0-4 内存分配器         | 无                                     |
| 5    | **P1-1 文件系统** | 无（**建议先做**，为持久化铺路） |
| 6    | P0-5 持久化三件套       | **依赖 P1-1 文件系统**           |
| 7    | P1-2 JSON               | 无强依赖，可穿插                       |

> 说明：P0-5 依赖 P1-1，故文件系统排在持久化之前；其余 P0 项互相独立，可按人力并行。

---

## 四、通用验收标准

- 每个模块配 **demo**（放 `demo/`，`file(GLOB)` 自动纳入构建）+ **catch 单测**（放 `catch_test/`）。
- 跨平台：Windows / Linux 均需构建通过并验证核心路径。
- 遵循 yytools 现有风格：`YY_API` 导出、`yyWarning/yyError` 日志、Pimpl 或头文件实现保持一致。
- 引入的第三方源码（coost 抽取、nlohmann/json）**保留原许可证与版权声明**。

---

## 五、实施记录（2026-11-26）

P0-1 ~ P1-2 已全部实现并通过构建验证（P0-3.3 HMAC 未实现，保持待办）。验证结果：
Linux x86-64 全量构建 0 error（仅旧测试既有宏重定义警告）；**12 个新单测全部通过**
（合计 4211 条断言），7 个新 demo 运行正常。

### 新增/修改文件

| 类别 | 文件 |
|---|---|
| P0-1 | `include/yy/scope_guard.h`、`random.h`、`uuid.h`、`bit_array.h`（纯头文件）；`version.h/.cpp`（+compare） |
| P0-2 | `string.h/.cpp`（查找/拼接/分割/修剪/数值转换扩展）；`encoding.h/.cpp`（P0-2.6） |
| P0-3 | `hash.h/.cpp`（md5/sha1/sha256）、`base64.h`、`file_cipher.h/.cpp` |
| P0-4 | `memory.h/.cpp`（alloc/free/realloc + stl_allocator + 别名容器） |
| P0-5 | `settings.h/.cpp`（IniSettings）、`save_file.h/.cpp`、`lock_file.h/.cpp` |
| P1-1 | `fs.h/.cpp`（file/dir/path/temp/StatInfo）、`os.h/.cpp` |
| P1-2 | `third_party/nlohmann/nlohmann/json.hpp`（v3.11.3）+ `LICENSE.MIT`；`include/yy/json.h` 适配层 |
| demo | demo_small_tools / demo_encoding / demo_hash_base64 / demo_memory / demo_fs / demo_settings / demo_json |
| 单测 | test_small_tools / test_string_ext / test_encoding / test_hash / test_base64 / test_file_cipher / test_memory / test_fs / test_save_file / test_lock_file / test_settings / test_json |

### 关键结论与限制

1. **编码转换（决策 2）**：已验证标准 C++ 的坑——`std::codecvt`/`std::wstring_convert` C++17 起废弃且不支持 GBK，已自行封装规避（见 P0-2.6）。Android 暂不支持 GBK/UTF-16 转码（bionic 无 iconv）。
2. **微软内存池（决策 3）**：mimalloc 适用于 Linux/Android（见 P0-4.4 评估），接口已预留后端切换，暂不引入。
3. **文件加密（决策 4）**：`yy::FileCipher` 分段流式（默认 64KB 段），格式含 magic/段大小/原始长度/SHA256 校验；加密算法目前为密钥流 XOR **占位**（预留 `StreamCipher` 接口，后续可注 AES）。
4. **文件系统（决策 5）**：接口参考 coost + Qt，实现用 POSIX/WinAPI，规避 std::filesystem 的 QNX 兼容问题。
5. **Windows / QNX / Android 交叉编译未实机验证**（本环境仅 Linux x86-64），平台分支已按现有代码风格用宏隔离。
6. 待办遗留：P0-3.3 HMAC（可选）。
