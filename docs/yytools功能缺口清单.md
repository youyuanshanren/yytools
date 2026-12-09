# yytools 功能缺口清单

> 生成日期：2026-12-09
> 范围：`/mnt/hdd_data/05-git/yytools`（通用 C++ 工具库）
> 对照基线：Qt 工具类、coost、自研车载/工控项目的常用诉求
> 目的：梳理当前缺失的常用功能，作为后续迭代的待办池。
> 维护约定：已落地的功能直接从本文档删除，以代码与单测为准。

---

## 一、当前已覆盖能力（基线，无需重复建设）

在梳理缺口前，先明确 yytools **已经具备**的常用能力，避免重复列入：

| 类别 | 已实现内容 |
|---|---|
| 字符串 | 分割/合并/trim/大小写/数值转换/格式化占位符替换等（`string.h`） |
| 编码 | GBK/UTF-8 互转（`encoding.h`） |
| 哈希 | md5 / sha1 / sha256 / HMAC / 校验和（`hash.h`、`checksum.h`） |
| 编解码 | base64 / hex（`base64.h`） |
| 加密 | **自研 AES-128/192/256 + CTR/CFB 流式模式**（`aes.h`）；整文件流式加解密已切换到 AES-CTR（`file_cipher.h`） |
| 配置 | INI 读写（`settings.h`） |
| 文件 | 原子写文件（`save_file.h`）、跨进程文件锁（`lock_file.h`）、**内存映射文件 mmap（`mapped_file.h`）** |
| 文件系统 | 文件/目录/路径/临时文件目录（`fs.h`）；**递归遍历 walkDir、通配符 glob、目录递归复制 copyTree、chmod/access 权限（`fs_ext.h`）**；**文件监听 FileSystemWatcher（`fs_watcher.h`）** |
| 系统 | 环境变量/家目录/可执行路径/pid/CPU 核数/页大小/睡眠（`os.h`）；**内存信息 / 磁盘剩余空间 / 标准路径定位（`sys_info.h`）**；**守护进程化 daemonize + pidfile（`daemon.h`）** |
| 进程 | 子进程启动 / 输出捕获 / 超时控制（`process.h`） |
| JSON | nlohmann 适配（`json.h`） |
| 内存 | stl_allocator 分配器封装（`memory.h`） |
| 并发 | 线程池、定时器、循环任务队列、消息总线、信号槽、阻塞队列（`task_thread_pool.h` / `timer.h` / `loop_task_queue.h` / `message_bus.h` / `signal_slot.h` / `blocking_queue.h`） |
| 限流 | **令牌桶限流器（`rate_limit.h`）** |
| 缓存 | **LRU 缓存 / TTL 缓存（`cache.h`）** |
| 数据 | **CSV 读写（`csv.h`）** |
| IPC | 共享内存（多平台+DMA+fd 传递）、单向命名管道（`share_memory.h` / `fifo.h`） |
| 其他 | 序列化、无锁三缓冲、树、UUID、位图、随机数（mt19937）、scope_guard、版本比较、异常、日志、调试输出、调用栈回溯、URL 编解码、计时器 |

---

## 二、待实现功能清单

> P1 批次（12 项：真实 AES、mmap、FileSystemWatcher、递归遍历与通配符、copyTree、
> 标准路径定位、内存与磁盘信息、CSV、LRU/TTL 缓存、令牌桶、daemonize、chmod/access）
> 已于 2026-12-09 全部落地，本轮从本文档移除，详见
> `yytools双端编译测试报告.md` 与 README 的"功能设计"章节。

### P2 — 按需补强，成本偏高或需第三方

| # | 功能 | 缺口说明 | 建议接口要点 | 依赖/备注 |
|---|---|---|---|---|
| 1 | **base64url / base32** | 有标准 base64，缺 URL 安全变体与 base32（TOTP/二维码场景） | `base64UrlEncode/Decode`、`base32Encode/Decode` | 纯算法 |
| 2 | **Cron 表达式定时器** | `timer`/`loop_task_queue` 支持固定间隔，缺"每天 03:00""每周一"调度 | 解析 cron 表达式 + 计算下次触发点 | 纯算法，可挂到 `loop_task_queue` |
| 3 | **zlib gzip 压缩/解压封装** | 无。日志归档、报文压缩 | `gzipCompress/Decompress` | 依赖 zlib，做成可选编译模块 |
| 4 | **TOML 配置** | 有 INI/JSON，缺 TOML（比 INI 强、比 YAML 轻） | 适配层 | 引入 toml++ 或自研解析 |
| 5 | **动态类型容器 variant 便捷封装（QVariant 风格）** | 无公开 `any`/`variant` 工具。消息总线 payload、配置项通用载体需要 | 基于 `std::variant` + 转换表简化常用类型互转 | C++17 可做 |
| 6 | **枚举 ↔ 字符串双向映射** | 无。日志/配置里枚举可读性差，手写 switch 繁琐 | 宏 + 注册表，`enumToString`/`stringToEnum` | 纯头模板 |
| 7 | **进程存活检测 / 进程列表** | `LockFile` 内部用 `kill(pid,0)` 判活但未公开；缺列进程 | `isProcessAlive(pid)`、`listProcesses()` | `/proc` 遍历 / `CreateToolhelp32Snapshot` |
| 8 | **快速非加密哈希（xxHash / MurmurHash）** | 无。哈希表加速、数据分片一致性哈希 | `xxhash32/64`、`murmurHash` | 纯算法；coost 的 murmur 为 MIT 可抽取 |
| 9 | **SPSC 无锁环形缓冲 / 通用对象池** | 有 `TripleBuffer`（特定场景）和 `FramePool`（消息总线专用），缺通用定长环形队列与通用对象池模板 | `SpscRingBuffer<T>`、`ObjectPool<T>` | 纯头模板 |
| 10 | **HTML / XML / shell 转义** | `encoding` 做的是字符集转码，不是注入转义 | `htmlEscape`/`xmlEscape`/`shellEscape` | 纯字符串处理 |

---

## 三、不属于 yytools 缺口（已在兄弟工程 yynet 覆盖）

下列功能已在 `/mnt/hdd_data/05-git/yynet` 实现，yytools 无需重复建设，需要时链接 yynet 即可：

- 字节序转换 / endian：`yynet/include/yynet/endian.h`
- 本机 IPC 双向流（Unix domain socket / 命名管道）：`yynet/include/yynet/unix_socket.h`
- 网络通信、事件循环（Epoll/Poll/Select）、ping、SNTP、网卡枚举、TCP/UDP server-client、组播/广播：均在 yynet

> 说明：yytools 的 `fifo.h` 是**单向**命名管道，`ShmFdTransfer` 只管传 fd；控制流双向通道走 yynet 的 `unix_socket`，两者互补不冲突。

---

## 四、验证记录

> 本章节记录待办池的构建与单测基线验证结果，随实现进度更新。

### 2026-12-09 —— P1 批次落地

P1 的 12 项全部实现并完成双端验证，PC 与 Android 均 **0 error / 0 warning**，
新增 9 个 demo 全部运行通过。

| 缺口项 | 落地模块 | 关键验证点 |
| --- | --- | --- |
| AES 真实加密 | `aes.h` / `aes.cpp` | **FIPS-197 官方测试向量**（AES-128/192/256 密文与解密还原全部吻合）；S 盒由 GF(2⁸) 求逆 + 仿射变换程序化生成，不硬编码常量表 |
| 整文件加密接入 | `file_cipher.h` / `file_cipher.cpp` | 内建算法由"密钥流 XOR 占位"换成 **AES-256-CTR**，文件头升级为 `YYFC2`（含随机 IV），旧格式 `YYFC1` 仍可解密 |
| mmap | `mapped_file.h` | 写映射 → flush → 只读映射读回逐字节一致；移动语义正确 |
| FileSystemWatcher | `fs_watcher.h` | inotify 捕获 create/modify/delete；**新建子目录自动补注册 watch**，子目录内变化可捕获 |
| 递归遍历 / 通配符 | `fs_ext.h` | walkDir 深度优先回调；glob 的 `**` 跨目录、`*` 不跨 `/` |
| copyTree | `fs_ext.h` | 递归复制后文件内容与源一致；`overwrite=false` 保留旧内容 |
| 标准路径定位 | `sys_info.h` | XDG 变量生效（`~/.config` / `~/.local/share` / `~/.cache`） |
| 内存 / 磁盘信息 | `sys_info.h` | `diskFree` 与 `df -h` 结果一致；RSS 取自 `/proc/self/statm` |
| CSV | `csv.h` | 含逗号 / 引号 / 字段内换行 / 中文 / emoji 的内容**往返完全一致** |
| LRU / TTL 缓存 | `cache.h` | LRU 淘汰顺序正确；TTL 过期后 `get` 返回 `nullptr`，`purgeExpired` 可清扫 |
| 令牌桶限流 | `rate_limit.h` | rate=20/s 时 1 秒内通过 20 次；桶取空后拒绝；内部加锁线程安全 |
| daemonize | `daemon.h` | double-fork 后脱离终端，pidfile 内容与实际 pid 一致，存活校验通过 |
| chmod / access | `fs_ext.h` / `fs.h` | `chmod 0755` 后 `access(Execute)` 由 false 变 true；`StatInfo::mode` 可读 |

> 已知取舍：
> - CFB 模式的加解密**不是同一个函数**（反馈寄存器两侧都装密文），已拆分为
>   `aesCfbEncrypt` / `aesCfbDecrypt`；CTR 仍是单一对称函数。
> - `FileSystemWatcher` 的 Windows 分支（ReadDirectoryChangesW）尚未实现，
>   QNX 无 inotify —— 两端 `start()` 返回 false 并记录日志；
>   Linux / Android 为完整可用实现。
> - `daemonize` 在 Windows 上不支持，返回 false 并提示改用服务控制管理器。
> - `catch_test/` 下的 Catch2 单测本轮未同步更新（按约定由使用方统一修改），
>   其中 `test_file_cipher.cpp` 里"验证 XOR 占位实现"的断言需相应调整。
