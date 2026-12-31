# yytools 双端编译与实机功能验证报告

> 执行日期：2026-12-09
> 代码基线：`yytools` @ `7b2f338`（含工作区未提交改动）
> 验证目标：确认 docs/ 中已登记功能在 **PC(Linux x86-64)** 与 **Android(arm64-v8a)** 两端可编译、可运行、功能行为正确
> 构建标准：**C++17**（全工程统一基线）
>
> **命名说明**：本报告为历史记录（2026-12-09 ~ 2026-12-11 各批次）。文中出现的旧文件名
> （`cmd_line.h` / `debug_log.h` / `data_stream.h` / `member_reflect.h` 等）已于 2026-12-23 命名统一批次
> 改为 Y 前缀（`YCmdLine.h` / `YDebugLog.h` / `yypack_data_stream.h` / `yypack_reflect.h` 等），对照关系见
> 《yytools已实现模块.md》头部的命名说明与《QtCore类能力评估与Y前缀命名方案.md》。
> 历史正文按当时状态保留，未逐一改写；第六章复现命令中的 `temp_scripts/` 已由 `scripts/` 取代
> （单测入口 `scripts/test.sh`，Android 构建脚本已并入 `scripts/package.sh --platform android-arm64`）。

---

## 一、测试环境

| 项 | PC 端 | Android 端 |
|---|---|---|
| 操作系统 | Ubuntu 24.04 (Linux 7.0.0-44-generic) | Android 16 (SDK 36) |
| CPU 架构 | x86-64 | arm64-v8a (aarch64) |
| 编译器 | GCC 13.3.0 | NDK r27d Clang 18 |
| 标准库 | libstdc++ | bionic (libc++) |
| CMake | 3.28.3 | 3.28.3（同一份 CMake） |
| 目标 API | — | android-28 |
| 设备 | 本机 | `d8435e8a01234567`（root shell，Toybox） |
| 工具链 | — | `/home/wangyongliang/android/ndk/android-ndk-r27d` |

---

## 二、验证方法

1. **PC 端**：全量编译静态库 + 动态库 + 全部 demo（`--no-tests`），随后逐个运行 demo 并检查输出内容。
2. **Android 端**：NDK 交叉编译 arm64-v8a 产物 → `adb push` 到 `/data/local/tmp/yytools/` → 逐个运行并检查输出。
3. **判定标准**：不只看进程退出码，**逐项核对 demo 输出的业务内容**（标准测试向量、往返一致性、跨进程数据一致性、平台行为差异）。

> 说明：Catch2 单测按要求不参与本轮编译（Catch2 为单头文件，每个测试文件都需重复展开，编译耗时远超收益），改由 demo 做功能级验证。

---

## 三、结果汇总

| 平台 | 编译 | 错误 | 警告 | demo 通过率 |
|---|---|---|---|---|
| PC (x86-64) | 静态库 + 动态库 + 25 个 demo | **0** | **0** | **25 / 25 PASS** |
| Android (arm64-v8a) | 静态库 + 25 个 demo | **0** | **0** | **25 / 25 PASS** |

### 双端功能对照（关键项）

| 功能点 | PC | Android | 验证结论 |
|---|---|---|---|
| 字符串 / 编码检测 | 正常 | 正常 | UTF-8/GBK/UTF-16LE/ASCII/Latin-1 识别一致 |
| GBK ↔ UTF-8 转码 | 正常 | **明确报不支持** | bionic 无 iconv，库按设计返回失败并给出原因（符合设计） |
| Latin1 ↔ UTF-8 转码 | 正常 | 正常 | 往返一致 |
| MD5/SHA1/SHA256 | 标准向量一致 | 标准向量一致 | 与 RFC/标准测试向量完全吻合 |
| HMAC / Checksum | 正常 | 正常 | — |
| Base64 (RFC 4648) | 正常 | 正常 | 全向量吻合 |
| 整文件加密 FileCipher | 10MB 往返一致 | 正常 | 明文/密文 SHA256 一致，内存占用不随文件线性增长 |
| INI 配置读写 | 正常 | 正常 | — |
| JSON (nlohmann) | 正常 | 正常 | — |
| 原子写文件 / 文件锁 | 正常 | 正常 | — |
| 文件系统 / 路径 | 正常 | 正常 | — |
| 进程控制 (Process) | 正常 | 正常 | **超时机制修复后双端生效** |
| 命名共享内存 (POSIX) | 正常 | **跳过** | Android bionic 无 `shm_open`，库侧未声明该类 |
| 匿名共享内存 | 正常 | 正常 | Android 走 `ASharedMemory_create` |
| 共享内存 FD 传递 | 正常 | 正常 | **修复后双端 SCM_RIGHTS 均可跨进程传递** |
| DMA 共享内存 | 无 dma-heap（预期） | **分配成功** | Android 走 `/dev/dma_heap/system`，成功取得 dmabuf fd |
| System V 共享内存 | 正常 | **跳过** | Android/QNX 无 shmget，已补不可用桩实现 |
| 线程池 / 定时器 / 循环队列 | 正常 | 正常 | — |
| 消息总线 / 信号槽 | 正常 | 正常 | — |
| 三缓冲 / 帧池 / 阻塞队列 | 正常 | 正常 | — |
| 进程内通信 / 序列化 | 正常 | 正常 | — |
| 回溯 / 异常 / 日志 / 调试输出 | 正常 | 正常 | — |
| URL 编解码 / 时间日期 / 树 / 随机数 | 正常 | 正常 | — |

---

## 四、本轮发现并修复的问题

### 1. C++ 标准基线不一致（构建配置）

- **现象**：`demo/CMakeLists.txt` 强制 `CMAKE_CXX_STANDARD 20`，与库本体 C++17 基线（顶层 `CMakeLists.txt`）冲突。
- **影响**：demo 实际在 C++20 下编译，掩盖了代码对 C++20 的隐式依赖；与 xms 等下游工程的 C++17 编译条件不一致。
- **修复**：demo 改为 `cxx_std_17`，与库保持同一基线。C++20 专属代码（`serialize.h` 的 concepts dispatch、`struct_out_str.h` 的 `std::format`）本身已由 `SERIALIZE_CPP20` / `YY_HAS_CXX20` 宏隔离，C++17 下走 fallback 分支。

### 2. 8 处缺失标准头文件（C++17 下暴露）

C++20 下靠其他头文件的间接包含侥幸通过；降到 C++17 后立即编译失败。

| 文件 | 缺失头 |
|---|---|
| `demo/demo_task_thread_pool.cpp`、`demo/demo_timer.cpp` | `<thread>` |
| `catch_test/test_blocking_queue.cpp`、`libyytools/src/crash_exit.cpp`、`libyytools/src/frame_pool.cpp`、`libyytools/src/message_bus.cpp` | `<mutex>` |
| `libyytools/src/frame_pool.cpp`、`libyytools/src/message_bus.cpp` | `<atomic>` |
| `catch_test/test_string_ext.cpp`、`libyytools/src/debug_log.cpp`、`libyytools/src/string.cpp` | `<string_view>` |

- **修复**：逐个补齐，遵循"直接使用即直接包含"原则。

### 3. 进程超时机制完全失效（功能级缺陷，P1）

- **现象**：`Process::run(..., timeoutMs=300)` 执行 `sleep 2` 时，返回 `ok=true, exitCode=0`，耗时 2004ms —— 超时**从未生效**。
- **根因**（`libyytools/src/process.cpp`）：`start()` 用 failPipe 探测 exec 是否成功，设计意图是"exec 成功 → 写端因 `O_CLOEXEC` 自动关闭 → 父进程 `read()` 得到 EOF"。但代码在 exec 前**主动清除了 `failPipe[1]` 的 `O_CLOEXEC`**：
  ```cpp
  int flags = ::fcntl( failPipe[ 1 ], F_GETFD );
  if ( flags >= 0 ) ::fcntl( failPipe[ 1 ], F_SETFD, flags & ~FD_CLOEXEC );
  ```
  于是 exec 成功后写端被子进程继承并保持打开，父进程 `read()` 一直阻塞到**子进程自然退出**才返回 EOF —— `start()` 自身就耗尽了整个执行时间。等 `waitForFinished(timeoutMs)` 拿到控制权时，子进程早已退出，超时分支永远不会进入。
- **修复**：删除清除 `O_CLOEXEC` 的两行。exec 成功时内核自动关闭写端（EOF=成功），exec 失败时 exec 并未发生、fd 依然打开，errno 可正常回传 —— 正是原设计的意图。

### 4. 超时后无法及时返回（进程树未终止）

- **现象**：修好问题 3 后，`run()` 正确返回 `ok=false, exitCode=-1`，但**仍耗时 2002ms**（应约 300ms）。
- **根因**：`kill()` 只杀直接子进程。`sh -c "sleep 2"` 会派生出 `sleep` 孙进程，孙进程继续持有 stdout 管道，`joinReaders()` 阻塞到孙进程退出。
- **修复**：
  - 子进程 fork 后 `setpgid(0, 0)` 成为进程组组长；父进程侧 `setpgid(pid, pid)` 双保险配对；
  - `kill()` / `terminate()` / 析构强杀路径改为 `kill(-pid, SIGKILL/SIGTERM)`，按**进程组**终止整棵进程树（失败时回退杀单进程）。
- **修复后实测**：`run() ok=0 code=-1 elapsed=307ms`，PC 与 Android 双端一致。

### 5. 共享内存 FD 传递静默失败（功能级缺陷，P1）

- **现象**：`demo_share_memory` 的 Fd Transfer 段输出 `[Server] sendFd failed!` / `[Client] recvFd failed!`，但 demo 退出码仍为 0。
- **根因**（`libyytools/src/share_memory.cpp`）：`sendFd()` 把 `msg.msg_controllen` 填成了**控制缓冲区大小**（固定 64 字节），而 Linux 的 `sendmsg` 会校验 controllen 与实际 CMSG 长度是否匹配，偏大直接返回 `EINVAL`：
  ```
  sendmsg(5, {..., msg_controllen=64, ...}) = -1 EINVAL (Invalid argument)
  ```
  （实际所需为 `CMSG_SPACE(sizeof(int))` = 24。注释中"固定 64 字节"的初衷是规避 QNX 的 `CMSG_SPACE` 非整数常量表达式，但**数组大小**与**controllen 取值**是两回事，前者需固定，后者必须精确。）
- **修复**：发送端 `msg_controllen = CMSG_SPACE( sizeof( int ) )`；接收端保持缓冲区大小不变（语义正确）。控制数组仍用固定 64 字节以兼容 QNX。
- **修复后实测**：PC 与 Android 双端 `[Client] got fd=6 data=data passed by SCM_RIGHTS`，子进程退出码 0。

### 6. Android 链接失败：SysvShareMemory 无符号未定义

- **现象**：Android 交叉编译链接期报 6 个 undefined symbol（`yy::SysvShareMemory` 的构造/析构/`init`/`getShmid`/`getKey`/`isCreate`/`release`）。
- **根因**：`share_memory.cpp` 中 System V 共享内存实现整块被 `!defined(__ANDROID__)` 排除（Android bionic 与 QNX 7.1 均无 shmget），但**头文件中 `SysvShareMemory` 的声明是跨平台无条件的**，任何引用该类的调用方都会链接失败。
- **修复**：补充 Android/QNX 的"不可用"桩实现 —— `init()` 恒返回 `nullptr` 并记日志，其余接口返回安全默认值，保证链接通过且行为可预期（调用方按"初始化失败"处理）。同时在 `demo_share_memory.cpp` 中对 Android/QNX 显式跳过该用例并打印原因。

### 7. 编译警告清理（4 处）

- `libyytools/src/fifo.cpp` 2 处 `write()` 返回值未检查：管道写失败（EPIPE / 缓冲区阻塞）会被静默吞掉，调用方误判"发送成功"。**修复**：检查返回值，失败记日志并返回 `false`。
- `libyytools/src/process.cpp` 2 处 `(void)::write(...)`：GCC 对 `warn_unused_result` 属性的函数**不接受 `(void)` 强转**，仍报 `-Wunused-result`。**修复**：显式接收返回值到局部变量后再 `static_cast<void>`。

---

## 五、已知平台限制（非缺陷，属设计约束）

| 限制 | 平台 | 说明 |
|---|---|---|
| 无 GBK / UTF-16 转码 | Android | bionic 无 iconv，库侧明确报错并说明原因；PC 走 iconv 正常 |
| 无 POSIX 命名共享内存 | Android | bionic 未实现 `shm_open`；改用 `ASharedMemory_create`（匿名共享内存） |
| 无 System V 共享内存 | Android / QNX | 无 shmget/shmat；已提供不可用桩实现 |
| `demo_struct_out_str` 无输出 | 全平台（C++17） | `struct_out_str.h` 为 C++20 专属（concepts + `std::format`），C++17 下 `STR_STRU` 退化为 no-op，属预期行为 |
| `demo_struct_out_str` 的 `XPACK_EXT_STR` | 全平台（C++17） | 同上，字段声明宏退化为空操作 |

---

## 六、复现方式

```bash
# PC 端：全量编译（库 + demo，跳过 Catch2）
bash /mnt/hdd_data/05-git/temp_scripts/build_yytools_pc.sh --clean --no-tests -j 4

# PC 端：运行全部 demo
bash /mnt/hdd_data/05-git/temp_scripts/run_demos.sh \
     /mnt/hdd_data/05-git/yytools/build-pc/shared/demo /tmp/yytools_demo_pc

# Android 端：NDK 交叉编译（arm64-v8a / API 28）
bash /mnt/hdd_data/05-git/temp_scripts/build_yytools_android.sh --clean --no-tests -j 4

# Android 端：推送设备并运行全部 demo
bash /mnt/hdd_data/05-git/temp_scripts/deploy_android.sh d8435e8a01234567
```

新增脚本说明：

| 脚本 | 用途 |
|---|---|
| `temp_scripts/build_yytools_android.sh` | Android NDK 交叉编译（`--clean/--debug/--shared/--no-tests/--no-demo/-j`） |
| `temp_scripts/run_demos.sh` | 批量运行 demo 并汇总 PASS/FAIL（含 15s 超时保护） |
| `temp_scripts/deploy_android.sh` | adb push + 逐个运行 + 日志回传汇总 |

---

## 七、结论

1. yytools 当前已实现功能在 **PC 与 Android 两端均可编译（0 error / 0 warning）并正常运行（25/25 demo PASS）**。
2. 本轮验证暴露并修复了 **3 个真实功能级缺陷**（进程超时失效、超时后无法及时返回、共享内存 FD 传递静默失败）与 **3 个构建/链接级问题**（C++ 标准基线不一致、缺失标准头文件、Android SysV 无符号未定义），另清理 4 处编译警告。
3. 至此 `docs/yytools工具类开发任务清单.md` 中"Windows / QNX / Android 交叉编译未实机验证"的结论已部分更新 —— **Android 端已完成实机验证**；QNX 端因当前无 QNX 目标机与 SDP 环境，仍未验证。
4. 后续建议：按 `docs/yytools功能缺口清单.md` 的 P1 列表推进（mmap、FileSystemWatcher、递归 walk/copyTree、CSV、LRU/TTL 缓存、令牌桶、daemonize、chmod/access 等），并为 Android 端补一份可在设备上跑的 smoke 用例集。

---

## 八、P1 批次补齐（2026-12-09 续）

> 本章记录 `docs/yytools功能缺口清单.md` 中 P1 全部 12 项的落地与验证结果。

### 8.1 交付内容

| # | 缺口项 | 新增文件 | 说明 |
| --- | --- | --- | --- |
| 1 | AES 真实加密 | `aes.h` / `aes.cpp` | 自研 AES-128/192/256 + CTR / CFB-128，不引第三方密码库 |
| 2 | 内存映射文件 mmap | `mapped_file.h` / `mapped_file.cpp` | RAII，析构自动 `munmap` / `UnmapViewOfFile` |
| 3 | 文件系统监听 | `fs_watcher.h` / `fs_watcher.cpp` | inotify 实现，递归 watch |
| 4 | 递归遍历 + 通配符 | `fs_ext.h` / `fs_ext.cpp` | `walkDir` / `matchPattern` / `glob` |
| 5 | 目录递归复制 | `fs_ext.h` / `fs_ext.cpp` | `copyTree` |
| 6 | 标准路径定位 | `sys_info.h` / `sys_info.cpp` | XDG / APPDATA / Android 私有目录 |
| 7 | 内存与磁盘信息 | `sys_info.h` / `sys_info.cpp` | `memInfo` / `diskFree` |
| 8 | CSV 读写 | `csv.h` / `csv.cpp` | 引号 / 转义 / 字段内换行 |
| 9 | LRU / TTL 缓存 | `cache.h` | 纯头模板 |
| 10 | 令牌桶限流器 | `rate_limit.h` | 纯头模板，内部加锁 |
| 11 | 守护进程化 | `daemon.h` / `daemon.cpp` | double-fork + setsid + pidfile |
| 12 | 文件权限读写 | `fs_ext.h` / `fs_ext.cpp` + `fs.h` | `chmod` / `access` / `StatInfo::mode` |

同步改造：`file_cipher` 内建算法由"密钥流 XOR 占位"升级为 **AES-256-CTR**，
文件头由 `YYFC1`（50 字节）升级为 `YYFC2`（66 字节，新增随机 IV 字段），
旧格式仍可解密。

### 8.2 双端验证结果

| 平台 | 编译 | demo | 结果 |
| --- | --- | --- | --- |
| PC (x86-64, GCC 13) | 0 error / 0 warning | 34 个 | **34 / 34 PASS** |
| Android (arm64-v8a, NDK r27d) | 0 error / 0 warning | 34 个 | **34 / 34 PASS**（实机 Android 16） |

关键验证点：

- **AES**：三个 FIPS-197 官方测试向量（AES-128/192/256）在 PC 与设备上均完全吻合，
  解密可还原明文；CTR / CFB 往返一致；同 iv 结果可复现、换 iv 结果不同；
  非法密钥长度被拒绝。
- **FileCipher**：10MB 文件加解密后明文与密文 SHA256 一致（设备端同为
  `35df4a3e…dc111a63`），往返一致。
- **FileSystemWatcher**：设备上捕获到 create / modify / delete 事件，
  且新建子目录后自动补注册 watch，子目录内变化同样被捕获。
- **CSV**：含逗号 / 引号 / 字段内换行 / 中文 / emoji 的内容往返完全一致。
- **LRU / TTL**：淘汰顺序正确；TTL 过期后 `get` 返回 `nullptr`。
- **令牌桶**：rate=20/s 时 1 秒内通过 20 次。
- **daemonize**：pidfile 内容与实际 pid 一致，`kill(pid,0)` 存活校验通过。
- **chmod / access**：`chmod 0755` 后 `access(Execute)` 由 false 变 true。
- **copyTree / glob / walkDir**：复制内容逐字节一致；`**` 跨目录、`*` 不跨 `/`。

### 8.3 设计取舍与已知限制

1. **AES 的 S 盒程序化生成**：不硬编码 256 字节常量表，而是用
   GF(2⁸) 求逆 + 仿射变换推导，从根本上消除表格抄写错误；
   正确性由 FIPS-197 官方向量背书。
2. **CFB 加解密拆分**：`aesCfbEncrypt` / `aesCfbDecrypt` 是两个函数 ——
   CFB 的反馈寄存器在加解密两侧都装**密文**，与 CTR 的"同一函数对称"语义不同，
   不能合并实现。CTR 仍是单一对称函数。
3. **FileSystemWatcher 的 Windows 分支尚未实现**（`ReadDirectoryChangesW` 未落地），
   QNX 无 inotify；两端 `start()` 返回 false 并记录日志。
   Linux / Android 为完整可用实现。
4. **daemonize 在 Windows 不支持**，返回 false 并提示改用服务控制管理器。
5. **`StatInfo::mode`** 在 Windows 上由只读 / 可写属性映射为 0400 / 0200，
   无 Unix 式执行位语义。
6. ~~**Catch2 单测本轮未同步更新**~~（**已于 P0 批次消解**，见第九章 9.3）：
   `catch_test/test_file_cipher.cpp` 里已无"XOR 占位实现"断言，只剩
   "自定义 StreamCipher 注入"这条合法用例，其余断言基于 `kHeaderSize` / `kMagic`
   常量随格式升级自动跟随。

---

## 九、P0 批次补齐（2026-12-09 续）

> 本章记录《yytools待实现模块.md》P0 五项（T-01 ~ T-05）的落地与验证结果。

### 9.1 交付内容

| # | 待实现项 | 落地位置 | 说明 |
| --- | --- | --- | --- |
| T-01 | base64url / base32 | `base64.h`（扩展） | `base64UrlEncode/Decode`（`-`/`_`，默认无填充）、`base32Encode/Decode`（`A-Z2-7`，默认带填充） |
| T-02 | HTML / XML / shell 转义 | `string.h` / `string.cpp` | `htmlEscape/Unescape`、`xmlEscape/Unescape`（控符过滤）、`shellQuote`、`shellEscape(ShellFlavor)` |
| T-03 | 进程判活 / 进程列表 / 子进程环境 | `os.h` / `os.cpp`、`process.h` / `process.cpp` | `isProcessAlive`、`listProcesses`；`setEnvironment` / `clearEnvironment` / `setWorkingDir` / `startDetached` |
| T-04 | 非加密哈希 | `hash_fast.h`（新增，纯头文件） | `xxHash32/64`（一次性 + 流式）、`murmurHash3_x86_32`、`murmurHash3_x64_128` |
| T-05 | 枚举 ↔ 字符串映射 | `enum_str.h`（新增，纯头文件） | `YY_ENUM_DEFINE` 宏 + `enumToString` / `stringToEnum` / `enumFromString` / `enumCount` |

配套新增：`catch_test/test_os_proc.cpp`、`test_hash_fast.cpp`、`test_enum_str.cpp`；
`demo/demo_escape.cpp`、`demo_hash_fast.cpp`、`demo_enum_str.cpp`；
并扩展 `test_base64` / `test_string_ext` / `test_process` 与 `demo_hash_base64` / `demo_process` / `demo_sys_info`。

### 9.2 双端验证结果

| 平台 | 编译 | demo | 单测 |
| --- | --- | --- | --- |
| PC (x86-64, GCC 13) | 0 error / 0 warning | 37 个 | **37 / 37 PASS**，单测 **34 / 34 全绿** |
| Android (arm64-v8a, NDK r27d) | 0 error / 0 warning | 37 个 | **37 / 37 PASS**，单测 **0 失败**（33 通过 + `test_yy_share_memory` 平台跳过，实机 Android 16） |

关键验证点：

- **base64url / base32**：RFC 4648 §10 官方向量逐条吻合（`f` → `Zg` / `MY======`，
  `foobar` → `Zm9vYmFy` / `MZXW6YTBOI======`）；`0xFB 0xFF 0xBF` 在标准字母表下为
  `+/+/`、url 字母表下为 `-_-_`；base32 严格拒绝长度 %8 ∈ {1,3,6}、填充数非
  0/1/3/4/6、以及**尾部填充位非 0**（`MZ======` 被拒）；解码忽略大小写。
- **转义**：`<script>alert(1)</script>` 转义后不含 `<`/`>`；`"a'b"`、
  `$(rm -rf /)`、反引号、换行等 9 个注入样例经 `sh -c 'printf %s <quoted>'`
  处理后**原样回显**（PC 与设备一致）；XML 转义丢弃除 `\t\n\r` 外的控制字符，
  `&#1;` 这类非法实体整体丢弃。
- **进程判活 / 列表**：自身 pid 判活为 true；`0` / `-1` / 不存在 pid 为 false；
  子进程运行中为 true，被 kill 并回收后为 false；`listProcesses()` 包含自身且
  `cmdline` 非空，双端结果一致（设备上同样能看到 system / init 等条目）。
- **子进程环境**：`setEnvironment` 生效（`echo $FOO` 回读 `bar baz`），父进程环境不变；
  `clearEnvironment` + 单项设置后只保留该变量；`ProcessOptions::environment` 与
  累积设置叠加；`setWorkingDir` 生效；`startDetached` 通过 double-fork 派生的子进程
  在父进程返回后仍写出标记文件。
- **hash_fast**：空串 `xxHash32 = 0x02CC5D05`、`xxHash64 = 0xEF46DB3751D8E999`；
  其余向量与独立 Python 参考实现逐条一致，`MurmurHash3("foo")` 同时与 mmh3 官方输出
  `0xF6A5C420` / `(16316970633193145697, 9128664383759220103)` 吻合；
  1~40 字节分块与逐字节流式结果都等于一次性结果；PC 单线程 64MB 实测
  xxHash32 ≈ 2.5 GB/s、xxHash64 ≈ 6.2 GB/s、MurmurHash3-32 ≈ 1.8 GB/s。
- **enum_str**：全部注册值往返一致；未注册值返回 `""` / `nullopt`；
  1 条与 32 条两种边界均正确；同一枚举在两个编译单元中取到的 `toString`
  指针相同（无 ODR 冲突）。

### 9.3 附带修复

1. **`test_blocking_queue` 的 mpmc 用例死锁**（既有缺陷）：原写法先 `join` 生产者、
   之后才启动消费者，而队列容量只有 64，生产者填满后永久阻塞，导致整个单测套件卡死。
   改为消费者先启动、生产者 `join` 后再 `close()`，现跑通 10132 条断言。
2. **`test_encoding` 在 Android 上误跑 iconv 用例**：bionic 无 iconv，GBK / UTF-16
   转码按设计返回 false。已用 `#if !defined(__ANDROID__)` 守卫两个跨码页用例，
   Android 端由 2 失败转为 5 条用例全通过（PC 端仍跑 7 条）。
3. **`test_yy_share_memory` 在 Android 上必然失败**：该用例在自建 `main` 里先建
   System V 共享段，而 Android 的 `SysvShareMemory` 是"init 恒返回 nullptr"的桩，
   于是 `main` 在跑 Catch2 之前就返回 -1。已在 `main` 开头对
   `__ANDROID__ / __QNX__` 做平台跳过并打印原因（`exit 0`），PC 端仍跑完整 3 条用例。

### 9.4 已知限制

1. **Windows 分支未实机验证**：进程列表（Toolhelp32 + `QueryFullProcessImageNameA`）、
   环境块拼装、`DETACHED_PROCESS` 均为按文档实现，MSVC 侧需后续回归。
2. **QNX 未验证**：`listProcesses` 依赖 `/proc`，`clearEnvironment` 在非
   `__linux__` 平台走"置空 environ"分支。
3. **base32 为严格模式**：尾部填充位必须为 0（RFC 4648 要求），不兼容个别宽松实现。
4. **hash_fast 属非加密哈希**，不可用于完整性校验或密码学场景。
5. **`startDetached` 无法回报 exec 失败**（不等待子进程），返回 true 仅代表派生成功。

---

## 十、2026-12-11 后续批次（PC 端验证，Android 未回归）

> 本章补记 2026-12-11 之后的三批改动。**均只在 PC（GCC 13.3）完成编译与单测验证，
> Android / Windows / QNX 未实机回归**；Android 侧仍停留在第九章的 37 demo / 34 单测状态。

### 10.1 交付内容

| 批次 | 内容 | demo / 单测 |
|---|---|---|
| Qt 风格能力补齐 | `sync.h`（ReadWriteLock / Semaphore）、`double_buffer.h`、`data_stream.h`、`file.h`、`sys_info.h`（SysInfo）、`stream_buffer.h`、`member_reflect.h` | 6 demo + 6 单测 |
| 启动参数 flag | `cmd_line.h` 扩展（`-k=v` / `-k v` / `--` / 值内 `=` / `args()/flags()` / 无副作用 `operator[]`）+ `flag.h` / `flag.cpp`（`DEF_xxx + FLG_xxx`） | `demo_flag`、`test_flag` |
| P-01 批次 1 | `test_aes` / `test_cache` / `test_csv` / `test_fs_ext` / `test_rate_limit` / `test_tree` / `test_triple_buffer` / `test_datatime` | 8 个单测 |

### 10.2 验证结果（PC / GCC 13.3）

| 批次 | 结果 |
|---|---|
| Qt 风格能力补齐 | 库 0 error / 0 warning；6 个新单测全绿（1812 断言）；全量 40/40 单测通过；demo 全量编译通过（当时记录 42/42，仓库实际目标 43，见《已实现》§五注） |
| 启动参数 flag | 库 0 error / 0 warning；`test_flag` 7 用例 / 50 断言；全量 **41/41** 单测通过；`demo_flag` / `demo_cmd_line` 手工验证通过 |
| P-01 批次 1 | 库 0 error / 0 warning；新增 8 个单测（AES 4、cache 5、csv 3、fs_ext 4、rate_limit 5、tree 3、triple_buffer 3、datatime 3）；全量 **49/49** 单测通过；`test_triple_buffer` 并发用例重复 20 次 0 失败；44/44 demo 编译通过 |

### 10.3 本批发现并修复的问题

1. **`TripleBuffer` 的索引不是原子变量**：原实现直接 `std::swap` 三个 `uint8_t`，跨线程读写是数据竞争；
   且没有新数据时重复 `read()` 会在两帧之间来回跳。已改为「私有读写索引 + 共享原子状态
   （中间索引 + 新数据标志）」，写侧 release CAS、读侧 acquire CAS。
2. **`getMilliSecondsCount()` 注释错误**：实现用 `steady_clock`，是单调毫秒而非 Unix 纪元毫秒；
   已修正注释（`lock_file` 的超时逻辑依赖的正是单调语义）。
3. **`CmdLineParser` 解析缺陷**：空格分隔值被当成裸参数、`--k=a=b` 被静默丢弃、`--k=` 被赋成 `"1"`、
   `operator[]` 查询会插入空项、字符串构造把分隔符本身当 token。已在 flag 批次一并修正。

### 10.4 未回归项（下次双端/三端验证时补跑）

- Android：`flag`、P-01 批次 1 的 8 个单测、Qt 批次后的全量 demo/单测。
- Windows / MSVC：`flag`、P-01 批次 1、`TripleBuffer` 新实现（纯标准 C++17，预计可编译）。
- QNX：仍无 SDP 与目标机，全部 QNX 分支未验证（见《待实现》P-03 / P-06）。
