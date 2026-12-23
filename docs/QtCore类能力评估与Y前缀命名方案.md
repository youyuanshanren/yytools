# QtCore 工具类移植评估 与 Y 前缀命名方案（拍板精简版）

> 基线日期：2026-12-23
> 权威类清单：`/opt/Qt/6.11.2/gcc_64/include/QtCore/*.h`（Qt 6.11 本地头文件，与 6.12 官方 `qtcore-module.html` 一致）
> 三方对比：**QtCore**（参照）｜ **coost**（`/mnt/hdd_data/05-git/coost`）｜ **yytools**（本库）
> 本文档已按需求方 2026-12-23 拍板的 7 条结论精简重写，删除已明确"不做"的分类。
> **命名说明**：表中 yytools 现状列的头文件名已同步为 2026-12-23 命名统一后的新名（`YTaskThreadPool.h` 等）；
> P1 / P2 裁决列为拍板时点的评估结论，实际落地状态以《yytools已实现模块.md》为准。

---

## 〇、需求方拍板结论（7 条，本文档所有裁决以此为准）

| # | 结论 | 对本文档的影响 |
|---|---|---|
| D1 | QtCore 中**元对象系统 / 模型视图 / 动画 / 数学算法 / 事件循环 / 容器**一律**不做** | 这些分类从总表删除，只在"§八 明确不做"集中列出 |
| D2 | yytools 当前自用、用户少，**不担心改名/重命名的更新成本** | 命名硬改（路线 A）可行；旧类直接改 Y 前缀，不同步保留 typedef |
| D3 | 封装**新线程库**：参考 QThread 设计理念但要有区别（std::thread 不支持线程优先级、线程 ID API 不统一） | 新增 P1 条目 `YThread` |
| D4 | **自研字符串类（SSO 优化）预留待观察**：参考 Facebook fbstring 思路（两个 long long 存 15 字节，最后一字节存长度） | 新增 P2 条目 `YString`，**暂不实现**，仅在接口设计预留 |
| D5 | **字节序转换（大端小端）属于基础组件，收回 yytools**，不再完全归 yynet | 从 yynet 的 [endian.h](file:///mnt/hdd_data/05-git/yynet/libyynet/include/yynet/endian.h) 迁入 yytools |
| D6 | 未来 **yynet / yymw 默认依赖 yytools**（线程、队列、日志等通用工具），不再在 yynet/yymw 重复造轮子 | 影响架构定位：yytools 是"底层基础设施库" |
| D7 | **命名风格全面统一**：类名大写 Y 开头（如 `YTaskThreadPool`），**文件名同步改成同名**（`YTaskThreadPool.h` → `YTaskThreadPool.h`），参考 Qt 风格 | 命名方案从"渐进迁移"升级为"一次性硬改" |

---

## 一、现状盘点（精简后）

### 1.1 点名缺口核实表（需求方 2026-12-23 提出的清单）

| 点名需求 | QtCore 对应 | yytools 现状 | coost 现状 | 结论 |
|---|---|---|---|---|
| 连续内存 buffer + 隐式共享 | QBuffer / QByteArray | 无 | `co::string`（COW） | **P1 YByteArray**（参考 coost 实现） |
| 二维坐标 | QPoint / QPointF | 无 | 无 | **P1 YPoint** |
| 三维坐标 | QtCore 无（在 QtGui） | 无 | 无 | **P3 YVector3D** |
| 颜色 RGB | QRgb / QColor | 无 | 无 | **P3 YRgb** |
| Calendar / 日历 | QCalendar / QDate / QDateTime | 只有函数级时间戳（YDateTime.h） | `xx::Now` / `MonoTime`（仅函数） | **P1 YDateTime** |
| 加载第三方 dll/so | QLibrary | 无 | 无 | **P1 YLibrary** |
| Rect / QSize | QRect / QRectF / QSize / QSizeF | 无 | 无 | **P1 YRect / YSize** |
| 正则表达式 | QRegularExpression | 无 | 无 | **P2 YRegex**（触发式） |
| 临时文件/目录 | QTemporaryDir / QTemporaryFile | **已有**：`fs::tempFile/tempDir` + RAII | `fs::tmpdir` | **✓ 已实现** |

### 1.2 已实现模块里 Qt 对应物速查（避免重复造轮子）

| yytools 现状 | QtCore 对应 |
|---|---|
| `yy::File` / `yy::YFileInfo` | QFile / QFileInfo |
| `fs::walkDir` / `fs::glob` | QDirIterator / QDir::entryList |
| `yy::YFileSystemWatcher` | QFileSystemWatcher |
| `yy::YMappedFile` | （Qt 无等价类，本库领先） |
| `yy::YSaveFile` | QSaveFile |
| `yy::YLockFile` | QLockFile |
| `yy::YProcess` | QProcess |
| `os::stdPath` / `os::memInfo` / `os::diskFree` | QStandardPaths / QStorageInfo |
| `yy::YSysInfo` | QSysInfo / QOperatingSystemVersion |
| `yy::DataStream` | QDataStream |
| `yy::YUrl` / `YUrl::parseQuery` | QUrl / QUrlQuery |
| `yy::YIniSettings` / `yy::YTomlSettings` | QSettings |
| `cborEncode/cborDecode` | QCborValue / QCborStreamReader |
| `jsonParse/jsonDump` | QJsonDocument / QJsonObject |
| `yy::YUuid` | QUuid |
| `yy::YVersion` | QVersionNumber |
| `yy::YSemaphore` / `yy::YReadWriteLock` | QSemaphore / QReadWriteLock |
| `yy::YQueueTimer` | QTimer |
| `yy::YSignal`/`YConnection` | QObject 信号槽（无 moc 版） |
| `yy::YScopeGuard` / `yy::defer` | QScopeGuard |
| `yy::YRandom` | QRandomGenerator |
| `yy::YBitArray` | QBitArray |
| `yy::YStringMatcher` | QByteArrayMatcher |

---

## 二、QtCore 类 × coost × yytools 三方覆盖总表（仅保留"可能做"的）

> 列含义：
> - **coost 实现**：✅ 有 ｜ ⚠️ 部分/替代 ｜ ❌ 无
> - **yytools 实现**：✅ 有（含对应头文件）｜ ⚠️ 部分 ｜ ❌ 无
> - **裁决**：**P1 本批做** ｜ **P2 触发式/预留** ｜ **P3 低优先** ｜ **✓ 已实现**

### 2.1 字符串与字节块

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QByteArray / QByteArrayView | 字节数组 + COW | ⚠️ `co::string` | ❌ | **P1 YByteArray**（参考 coost `co::string`） |
| QBuffer | 内存 IO 设备 | ❌ | ❌ | **P1 YBuffer**（随 YByteArray 附带） |
| QString / QStringView | 字符串抽象（COW） | ⚠️ `co::string` | ❌ | **P2 YString**（SSO 优化，预留待观察，参考 fbstring） |
| QChar | Unicode 字符 | ❌ | ❌ | **P3** |
| QStringConverter | 编码转换 | ⚠️ `co::iconv` | ✅ `YEncoding.h` | **✓ 已实现** |
| QStringList | 字符串列表 | ❌ | ❌ | **P3**（`vector<string>` + join/split 已够用） |
| QByteArrayMatcher | 字节流模式匹配 | ❌ | ✅ `YStringMatcher` | **✓ 已实现** |

### 2.2 时间日期

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QDateTime / QDate / QTime | 日期时间分量类 | ⚠️ `xx::Now` / `MonoTime`（仅函数） | ⚠️ `YDateTime.h`（仅函数级时间戳） | **P1 YDateTime** |
| QCalendar | 日历抽象 | ❌ | ❌ | **P2**（触发式） |
| QTimeZone | 时区抽象 | ❌ | ❌ | **P2**（QNX 时区数据缺失） |
| QElapsedTimer | 单调计时器 | ⚠️ `MonoTime::ms()` | ✅ `YStopWatch.h` + `getMilliSecondsCount` | **✓ 已实现** |
| QBasicTimer / QTimer | 事件循环定时器 | ❌ | ✅ `YQueueTimer` / `YLoopTaskQueue` | **✓ 已实现** |
| QDeadlineTimer | 截止时间 | ❌ | ❌ | **P3** |

### 2.3 几何（QtCore 内）

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QPoint / QPointF | 二维坐标 | ❌ | ❌ | **P1 YPoint** |
| QSize / QSizeF | 尺寸 | ❌ | ❌ | **P1 YSize** |
| QRect / QRectF | 矩形 | ❌ | ❌ | **P1 YRect** |
| QLine / QLineF | 线段 | ❌ | ❌ | **P1 YLine** |
| QMargins | 边距 | ❌ | ❌ | **P3** |

### 2.4 进程与 IPC

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QProcess | 子进程 | ❌ | ✅ `YProcess.h` | **✓ 已实现** |
| QSharedMemory | 共享内存 | ❌ | ✅ `YShareMemory.h` 族 | **✓ 已实现** |
| QSystemSemaphore | 系统信号量 | ❌ | ✅ `YSemaphore`（线程级） | **✓ 已实现** |
| QLibrary | 动态库加载 | ❌ | ❌ | **P1 YLibrary** |
| QPluginLoader / QPlugin | 插件框架 | ❌ | ❌ | **P2**（YLibrary 落地后再做） |

### 2.5 并发与线程（**D3 重点**）

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| **QThread** | **线程封装**（优先级/ID/事件循环） | ⚠️ `co::thread` | ❌（直接 std::thread） | **P1 YThread**（参考 QThread 但有区别，见 §三） |
| QThreadPool / QRunnable | 线程池 | ⚠️ `co::pool`（协程池） | ✅ `YTaskThreadPool` / `YDynamicThreadPool` | **✓ 已实现** |
| QMutex | 互斥锁 | ⚠️ `co::mutex` | ❌（std::mutex） | **P3**（暂不封装） |
| QReadWriteLock | 读写锁 | ❌ | ✅ `YReadWriteLock` | **✓ 已实现** |
| QSemaphore | 信号量 | ⚠️ `co::event` | ✅ `YSemaphore` | **✓ 已实现** |
| QWaitCondition | 条件变量 | ⚠️ `co::event` / `co::wait_group` | ⚠️ `YBlockingQueue` 内部 | **P3**（暂不单独封装） |
| QFuture / QPromise / QFutureWatcher | 异步 future | ❌ | ❌ | **P3** |
| QThreadStorage | 线程本地存储 | ⚠️ `__thread` | ❌ | **P3** |

### 2.6 文件系统

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QFile / QFileInfo | 文件 IO / 信息 | ⚠️ `co::fs::file` | ✅ `YFile.h` | **✓ 已实现** |
| QDir / QDirIterator | 目录遍历 | ⚠️ `co::fs::dir` | ✅ `YFs.h` / `YFsExt.h` | **✓ 已实现** |
| QSaveFile / QLockFile | 原子写 / 文件锁 | ❌ | ✅ `YSaveFile.h` / `YLockFile.h` | **✓ 已实现** |
| QTemporaryFile / QTemporaryDir | 临时文件/目录 | ⚠️ `fs::tmpdir` | ✅ `YFs.h` | **✓ 已实现** |
| QFileSystemWatcher | 文件监听 | ❌ | ✅ `YFileSystemWatcher.h` | **✓ 已实现** |
| QStorageInfo / QStandardPaths | 磁盘 / 标准路径 | ❌ | ✅ `os::diskFree` / `os::stdPath` | **✓ 已实现** |

### 2.7 数据格式（JSON / CBOR / 序列化）

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QJsonDocument / QJsonObject / QJsonArray | JSON | ⚠️ `co::json` | ✅ `YJson.h`（nlohmann） | **✓ 已实现** |
| QCborValue / QCborStreamReader | CBOR | ❌ | ✅ `YCbor.h` | **✓ 已实现** |
| QDataStream | 二进制数据流 | ❌ | ✅ `DataStream` | **✓ 已实现** |
| QTextStream | 文本流 | ⚠️ `co::print` | ⚠️ `YString.h` + `YDtoa.h` | **P3** |
| QUrl / QUrlQuery | URL | ❌ | ✅ `YUrl.h` | **✓ 已实现** |

### 2.8 平台信息与系统

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QSysInfo / QOperatingSystemVersion | 系统信息 | ⚠️ `os::cpunum` | ✅ `YSysInfo` | **✓ 已实现** |
| QProcessEnvironment | 进程环境 | ⚠️ `os::env` | ✅ `YProcess.h` 的 `setEnvironment` | **✓ 已实现** |
| **QEndian** | **字节序转换** | ⚠️ `co::byte_order` | ❌（当前归 yynet [endian.h](file:///mnt/hdd_data/05-git/yynet/libyynet/include/yynet/endian.h)） | **P1 YEndian**（D5 拍板收回 yytools） |

### 2.9 调试与日志

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QLoggingCategory / QDebug | 日志 | ⚠️ `co::log` | ✅ `YDebugLog.h` | **✓ 已实现** |
| QException / QAssert | 异常/断言 | ⚠️ `co::assert` | ✅ `YException.h` / `YBacktrace.h` | **✓ 已实现** |
| QTestSupportCore | 测试 | ⚠️ `co::unitest` | ✅ Catch2 | **✓ 已实现** |

### 2.10 命令行与配置

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QCommandLineParser | 命令行 | ⚠️ `co::flag` | ✅ `YCmdLine.h` / `YFlag.h` | **✓ 已实现** |
| QSettings | 配置 | ❌ | ✅ `YSettings.h` / `YTomlSettings.h` | **✓ 已实现** |

### 2.11 加密与哈希

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QCryptographicHash | 哈希 | ⚠️ `co::md5` / `co::sha256` | ✅ `YHash.h` | **✓ 已实现** |
| QMessageAuthenticationCode | HMAC | ❌ | ✅ `YHmac` | **✓ 已实现** |
| QUuid | UUID | ❌ | ✅ `YUuid.h` | **✓ 已实现** |
| QVersionNumber | 版本号 | ❌ | ✅ `YVersion.h` | **✓ 已实现** |
| QRegularExpression | 正则 | ❌ | ❌ | **P2 YRegex**（触发式，届时评估 PCRE2） |

### 2.12 MIME 与其它

| QtCore 类 | 功能 | coost | yytools | 裁决 |
|---|---|---|---|---|
| QMimeDatabase / QMimeType | MIME | ❌ | ❌ | **P3** |
| QTranslator / QTextBoundaryFinder | 国际化 | ❌ | ❌ | **X 不做**（业务层） |

---

## 三、新线程库 YThread 设计草案（D3 拍板）

### 3.1 std::thread 的痛点（D3 描述）

| 痛点 | 说明 |
|---|---|
| 无法设置线程优先级 | `std::thread` 无 API 设置 nice 值 / SCHED_FIFO / QNX 线程优先级 |
| 线程 ID API 不统一 | Linux `pthread_self()` / Windows `GetCurrentThreadId()` / QNX 与 Linux 相同但 Android 有差异 |
| 无法设置线程名 | std::thread 无 `pthread_setname_np` 跨平台封装 |
| 无法绑定 CPU 核心 | 无 `pthread_setaffinity_np` 跨平台封装 |

### 3.2 YThread 设计理念（参考 QThread 但有区别）

| 维度 | QThread | YThread（建议） |
|---|---|---|
| 启动方式 | `QThread::run()` 子类化 | **两种都支持**：① 传入 `std::function<void()>` 启动；② 子类化重写 `execute()` |
| 优先级 | `QThread::Priority` 枚举 | **保留**：`YThreadPriority`（Idle/Lowest/Low/Normal/High/Highest/TimeCritical） |
| 线程 ID | `QThread::currentThreadId()` 跨平台封装 | **保留**：`YThread::currentThreadId()` 返回 uint64 |
| 线程名 | `QThread::setObjectName()`（Qt 5.10+） | **保留**：`YThread::setName()`，跨平台封装 `pthread_setname_np` / `SetThreadDescription` |
| CPU 亲和 | 无（需 QSocketNotifier 配合） | **新增**：`YThread::setAffinity(cpu_mask)` 跨平台封装 `pthread_setaffinity_np` / `SetThreadAffinityMask` |
| 事件循环 | QThread 自带 `exec()` 事件循环 | **不做**：yytools 不做事件循环（yynet 承担）；YThread 只承担"裸线程 + 属性设置" |
| 与线程池关系 | QThread 是底层，QThreadPool 是上层 | YThread 是底层，`YTaskThreadPool` / `YDynamicThreadPool` 是上层（已实现，可复用 YThread 替代 std::thread） |

### 3.3 跨平台要点

| 平台 | 优先级 API | 线程名 API | CPU 亲和 API |
|---|---|---|---|
| Linux / Android | `setpriority(PRIO_PROCESS, tid, nice)` | `pthread_setname_np(pthread_t, name)` | `pthread_setaffinity_np` |
| Windows | `SetThreadPriority` | `SetThreadDescription`（Win10 1607+） | `SetThreadAffinityMask` |
| QNX | `ThreadCtl(_NTO_SET_PRIORITY)` | `pthread_setname_np` | `ThreadCtl(_NTO_SET_RUNSTACK)` 或 `pthread_setaffinity_np`（QNX 7.1 支持） |

---

## 四、命名硬改方案（D2 + D7 拍板）

### 4.1 命名规则（拍板）

1. **类名 = `Y` 前缀 + PascalCase**：`YFile`、`YProcess`、`YTaskThreadPool`、`YDateTime`、`YPoint`
2. **文件名 = 类名 + `.h`**：`File.h` → `YFile.h`、`YTaskThreadPool.h` → `YTaskThreadPool.h`、`YDateTime.h` → `YDateTime.h`
3. **命名空间**：仍为 `namespace yy`（与库名 `yytools` 一致）
4. **宏前缀**：`YY_API` / `YY_ENUM_DEFINE` 保持双 Y（避免与 Y 类名混淆）
5. **路径**：`include/yy/YFile.h`（目录名 `yy/` 不变，只改文件名）

### 4.2 硬改名对照表（旧 → 新）

> D2 已拍板"不担心更新成本"，**旧名直接删除**，不保留 typedef 兼容。

| 旧头文件 | 旧类名 | 新头文件 | 新类名 |
|---|---|---|---|
| `YScopeGuard.h` | `yy::scope_guard` / `yy::defer` | `YScopeGuard.h` | `yy::YScopeGuard` / `yy::defer`（函数不改名） |
| `YRandom.h` | `yy::YRandom` | `YRandom.h` | `yy::YRandom` |
| `YUuid.h` | `yy::YUuid` | `YUuid.h` | `yy::YUuid` |
| `YBitArray.h` | `yy::YBitArray` | `YBitArray.h` | `yy::YBitArray` |
| `YVersion.h` | `yy::YVersion` | `YVersion.h` | `yy::YVersion` |
| `YMemory.h` | `YMemory::alloc/free/...` | `YMemory.h` | 函数不改名 |
| `YCache.h` | `yy::YLruCache` / `yy::YTtlCache` | `YCache.h` | `yy::YLruCache` / `yy::YTtlCache` |
| `YRateLimit.h` | `yy::YTokenBucket` | `YRateLimit.h` | `yy::YTokenBucket` |
| `YChecksum.h` | `YChecksum::crc32/...` | `YChecksum.h` | 函数不改名 |
| `YStopWatch.h` | （RAII 计时） | `YStopWatch.h` | （类名待定） |
| `YLibraryGuard.h` | `yy::LibraryGuard` | `YLibraryGuard.h` | `yy::LibraryGuard`（类名未加前缀，仅头文件改名） |
| `YEnumStr.h` | `YY_ENUM_DEFINE` 宏 | `YEnumStr.h` | 宏不改名 |
| `YString.h` | `yy::YStringMatcher` | `YString.h` ⚠️ 冲突 | 见 §四.4 冲突处理 |
| `YEncoding.h` | （函数族） | `YEncoding.h` | 函数不改名 |
| `YHash.h` | `yy::YMd5/YSha1/YSha256/YHmac` | `YHash.h` | `yy::YMd5` / `yy::YSha1` / `yy::YSha256` / `yy::YHmac` |
| `YHashFast.h` | `yy::xxHash32/...` | `YHashFast.h` | 函数不改名 |
| `YAes.h` | （函数族） | `YAes.h` | 函数不改名 |
| `YFileCipher.h` | `yy::YFileCipher` | `YFileCipher.h` | `yy::YFileCipher` |
| `YBase64.h` | （函数族） | `YBase64.h` | 函数不改名 |
| `YSettings.h` | `yy::YIniSettings` | `YSettings.h` | `yy::YIniSettings` |
| `YTomlSettings.h` | `yy::YTomlSettings` | `YTomlSettings.h` | `yy::YTomlSettings` |
| `YJson.h` | （函数族） | `YJson.h` | 函数不改名 |
| `YCbor.h` | （函数族） | `YCbor.h` | 函数不改名 |
| `YDtoa.h` | `yy::dtoa` | `YDtoa.h` | 函数不改名 |
| `YCsv.h` | （函数族） | `YCsv.h` | 函数不改名 |
| `YUrl.h` | `yy::Url` | `YUrl.h` | `yy::YUrl` |
| `YFs.h` | `yy::fs::file/dir/...` | `YFs.h` | 命名空间 `yy::fs` 保留 |
| `YFsExt.h` | （函数族） | `YFsExt.h` | 命名空间 `yy::fs` 保留 |
| `YFileSystemWatcher.h` | `yy::YFileSystemWatcher` | `YFileSystemWatcher.h` | `yy::YFileSystemWatcher` |
| `YMappedFile.h` | `yy::YMappedFile` | `YMappedFile.h` | `yy::YMappedFile` |
| `YSaveFile.h` | `yy::YSaveFile` | `YSaveFile.h` | `yy::YSaveFile` |
| `YLockFile.h` | `yy::YLockFile` | `YLockFile.h` | `yy::YLockFile` |
| `YFile.h` | `yy::File` / `yy::YFileInfo` | `YFile.h` | `yy::YFile` / `yy::YFileInfo` |
| `YOs.h` | `yy::env/...` | `YOs.h` | 命名空间 `yy::os` 保留 |
| `YSysInfo.h` | `yy::YSysInfo` / `os::*` | `YSysInfo.h` | `yy::YSysInfo` |
| `YDaemon.h` | `YDaemon::daemonize` | `YDaemon.h` | 函数不改名 |
| `YProcess.h` | `yy::YProcess` | `YProcess.h` | `yy::YProcess` |
| `YShareMemory.h` | （族） | `YShareMemory.h` | `yy::YPosixShareMemory` 等 |
| `YFifo.h` | `yy::CFifoWrite` / `yy::CFifoRead` | `YFifo.h` | `yy::CFifoWrite` / `yy::CFifoRead`（类名未加前缀） |
| `YMsgQueue.h` | `yy::MsgQueue` | `YMsgQueue.h` | `yy::MsgQueue`（类名未加前缀） |
| `YTaskThreadPool.h` | `yy::YTaskThreadPool` | `YTaskThreadPool.h` | `yy::YTaskThreadPool` |
| `YDynamicThreadPool.h` | `yy::YDynamicThreadPool` | `YDynamicThreadPool.h` | `yy::YDynamicThreadPool` |
| `YTimer.h` | `yy::YQueueTimer` | `YTimer.h` | `yy::YQueueTimer` |
| `YLoopTaskQueue.h` | `yy::YLoopTaskQueue` | `YLoopTaskQueue.h` | `yy::YLoopTaskQueue` |
| `YBlockingQueue.h` | （模板类） | `YBlockingQueue.h` | `yy::YBlockingQueue` |
| `YMessageBus.h` | `yy::YMessageBus` | `YMessageBus.h` | `yy::YMessageBus` |
| `YFramePool.h` | `yy::YFramePool` | `YFramePool.h` | `yy::YFramePool` |
| `YSignalSlot.h` | `yy::Signal` / `yy::Receiver` / `yy::Connection` | `YSignalSlot.h` | `yy::YSignal` / `yy::YReceiver` / `yy::YConnection` |
| `YTripleBuffer.h` | `yy::TripleBuffer` | `YTripleBuffer.h` | `yy::TripleBuffer`（类名未加前缀，仅头文件改名） |
| `YTree.h` | `yy::YTreeNode` | `YTree.h` | `yy::YTreeNode` |
| `YSync.h` | `yy::YReadWriteLock` / `yy::Semaphore` | `YSync.h` | `yy::YReadWriteLock` / `yy::YSemaphore` |
| `double_buffer.h` | `yy::DoubleBuffer` | `YDoubleBuffer.h` | `yy::DoubleBuffer`（类名未加前缀，仅头文件改名） |
| `YStreamBuffer.h` | `yy::StreamBuffer` | `YStreamBuffer.h` | `yy::StreamBuffer`（类名未加前缀） |
| `YRingBuffer.h` | `yy::SpscRingBuffer` | `YRingBuffer.h` | `yy::SpscRingBuffer`（类名未加前缀） |
| `YLockFreeQueue.h` | `yy::YMpscQueue` / `yy::YLockFreePool` | `YLockFreeQueue.h` | `yy::YMpscQueue` / `yy::YLockFreePool` |
| `YObjectPool.h` | `yy::YObjectPool` | `YObjectPool.h` | `yy::YObjectPool` |
| `YDebugLog.h` | `yy::YMessageLogger` | `YDebugLog.h` | `yy::YMessageLogger` |
| `YBacktrace.h` | （函数族） | `YBacktrace.h` | 函数不改名 |
| `YException.h` | `YException::processCatchException` | `YException.h` | 函数不改名 |
| `YCmdLine.h` | `yy::YCmdLineParser` | `YCmdLine.h` | `yy::YCmdLineParser` |
| `YFlag.h` | `DEF_xxx` 宏 | `YFlag.h` | 宏不改名 |
| `YDateTime.h` | （函数族） | `YDateTime.h` ⚠️ 与新类 YDateTime 冲突 | 见 §四.4 |

### 4.3 新增类（直接用 Y 前缀）

| 新头文件 | 新类 | 批次 |
|---|---|---|
| `YGeometry.h` | `YPoint<T>` / `YSize<T>` / `YRect<T>` / `YLine<T>` | 批次 1 |
| `YDateTime.h` | `YDateTime` / `YDate` / `YTime` | 批次 1 |
| `YLibrary.h` | `YLibrary` | 批次 1 |
| `YThread.h` | `YThread` | 批次 1 |
| `YEndian.h` | `YEndian`（从 yynet 迁入） | 批次 1 |
| `YSharedDataPointer.h` | `YSharedDataPointer<T>` | 批次 2 |
| `YByteArray.h` | `YByteArray` | 批次 2 |
| `YBuffer.h` | `YBuffer` | 批次 2 |
| `YRegex.h` | `YRegex` | 批次 3（触发式） |
| `YTimeZone.h` | `YTimeZone` | 批次 3（触发式） |
| `YString.h` | `YString`（SSO 优化） | **预留待观察（D4）** |

### 4.4 命名冲突处理

| 冲突 | 处理 |
|---|---|
| `YString.h`（现有字符串函数族） vs `YString`（未来 SSO 字符串类） | **现有 `YString.h` 改名为 `YStringUtil.h`**（函数族保留）；未来 `YString.h` 留给 SSO 字符串类 |
| `YDateTime.h`（现有函数族） vs `YDateTime`（新类） | **现有 `YDateTime.h` 改名为 `YDateTimeUtil.h`**（函数族保留）；`YDateTime.h` 留给新类 |
| `YSignalSlot.h` 的 `yy::YSignal` vs C 信号 `SIGINT` | 命名空间隔离（`yy::YSignal`），无冲突 |
| `YFile.h` vs 系统 `<YFile.h>` | `include/yy/YFile.h` 路径明确，无冲突 |

---

## 五、库改名 YYCore 评估（D6 补充定位）

### 5.1 D6 拍板后的定位变化

> yynet / yymw 未来默认依赖 yytools，**yytools 是底层基础设施库**（线程/队列/日志/字节块/几何/时间等通用工具）。

### 5.2 改名 YYCore 的再评估

| 项 | 旧评估 | D6 后的新评估 |
|---|---|---|
| 库名 target | 不改 | **可考虑改**：yytools 的"tools"语义已不能覆盖"底层基础设施库"的定位；改名为 `yycore`（CMake target）更贴切 |
| include 路径 | `yy/` 不变 | `yy/` 不变（目录名与库名解耦） |
| 命名空间 | `namespace yy` 不变 | `namespace yy` 不变 |
| 输出产物 | `libyytools.a/so` | 可选改为 `libyycore.a/so` |

**建议**：
1. **CMake target 可改名为 `yycore`**（与 QtCore 命名对齐，且体现"基础设施库"定位）。
2. **include 目录保持 `yy/`**（避免下游 `#include "yy/xxx.h"` 全部改动）。
3. **命名空间保持 `namespace yy`**。
4. **输出产物可选**：若改 target 名为 `yycore`，产物自动变成 `libyycore.a/so`。

---

## 六、推荐落地批次（拍板版）

### 批次 0：命名硬改（**前置，1~2 天**）

- 把 §四.2 表里的旧头文件全部改名 + 类名加 Y 前缀
- 批量更新 49 demo + 74 单测的 `#include` 路径
- 双端回归（Linux x86_64 + Android arm64）
- **D2 已拍板"不担心更新成本"，同步保留 typedef 不做**

### 批次 1：基础组件补齐（**P1，5~8 天**）

| 新头文件 | 新类 | 行数估算 |
|---|---|---|
| `YGeometry.h` | `YPoint<T>` / `YSize<T>` / `YRect<T>` / `YLine<T>` | ~350 |
| `YDateTime.h` | `YDateTime` / `YDate` / `YTime` | ~500 |
| `YLibrary.h` | `YLibrary` | ~200 |
| `YThread.h` | `YThread`（优先级/线程名/CPU 亲和） | ~300 |
| `YEndian.h` | `YEndian`（从 yynet 迁入） | ~100 |
| **合计** | | ~1450 |

每类配套 Catch2 单测 + demo，按现有规范走（Linux x86_64 + Android arm64 双端验证，QNX 仅编译）。

### 批次 2：隐式共享字节块（**P1，4~6 天**）

| 新头文件 | 新类 | 行数估算 |
|---|---|---|
| `YSharedDataPointer.h` | `YSharedDataPointer<T>`（参考 coost `co::shared`） | ~150 |
| `YByteArray.h` | `YByteArray`（COW，参考 coost `co::string`） | ~500 |
| `YBuffer.h` | `YBuffer`（YByteArray 的 IO 适配） | ~150 |
| **合计** | | ~800 |

### 批次 3：触发式预留（**P2**）

| 新头文件 | 新类 | 触发条件 |
|---|---|---|
| `YRegex.h` | `YRegex` | 真有正则需求时（届时评估 PCRE2 系统库） |
| `YTimeZone.h` | `YTimeZone` | 跨时区业务需求时 |
| `YString.h` | `YString`（SSO 优化，参考 fbstring） | **D4 预留待观察**：先观察 YByteArray 实际使用反馈，再决定是否做 SSO 字符串 |

---

## 七、架构定位（D6 拍板）

### 7.1 依赖关系（未来形态）

```
┌─────────────────────────────────────────┐
│  业务应用（xms 等）                       │
└────────────┬────────────────────────────┘
             │
┌────────────▼────────────────────────────┐
│  yymw（消息中间件）                      │
│  - 共享内存 / zenoh 后端                 │
│  - 依赖：yycore                          │
└────────────┬────────────────────────────┘
             │
┌────────────▼────────────────────────────┐
│  yynet（网络栈）                         │
│  - TCP/UDP/事件循环/ping/SNTP/网卡枚举   │
│  - 依赖：yycore                          │
└────────────┬────────────────────────────┘
             │
┌────────────▼────────────────────────────┐
│  yycore（基础设施库，原 yytools）        │
│  - 线程（YThread）/ 队列 / 日志          │
│  - 字节块（YByteArray）/ 几何 / 时间     │
│  - 字节序（YEndian）/ 文件系统 / 加密    │
└─────────────────────────────────────────┘
```

### 7.2 迁移原则

1. **yynet / yymw 里的通用工具逐步迁回 yycore**：
   - yynet 的 `endian.h` → yycore 的 `YEndian.h`（批次 1 落地）
   - yynet / yymw 里若有重复的线程封装、队列、日志工具，后续逐步迁回 yycore
2. **yynet / yymw 只保留"网络栈 / 消息中间件"本职**：
   - yynet：TCP/UDP/事件循环/ping/SNTP/网卡枚举（不迁）
   - yymw：共享内存/zenoh 后端（不迁）

---

## 八、明确不做（D1 拍板，集中列出）

> 以下 QtCore 分类**一律不做**，从总表删除。

| 分类 | 涉及 QtCore 类 | 不做原因 |
|---|---|---|
| 元对象系统 | QObject / QMetaObject / QMetaType / QMetaProperty / QEvent / QEventLoop / QCoreApplication / QAbstractEventDispatcher / QSocketNotifier | yytools 不做事件循环（yynet 承担）；引入 moc = 引入 Qt |
| 模型视图 | QAbstractItemModel / QAbstractProxyModel / QSortFilterProxyModel / QStringListModel / QItemSelectionModel / QRangeModel 等 | 非核心库职责（GUI 层） |
| 动画/缓动 | QAbstractAnimation / QVariantAnimation / QPropertyAnimation / QEasingCurve / QTimeline 等 | 非核心库职责（GUI 层） |
| 数学算法 | QMath / qMin / qMax / QFloat16 / QEndian ⚠️（D5 已收回） | 大部分 STL 已覆盖；QEndian 例外（见 §2.8） |
| 事件循环 | QEventLoop / QAbstractEventDispatcher / QTimer（⚠️ YQueueTimer 已实现无事件循环版） | yynet 承担 |
| 容器 | QList / QVector / QHash / QMap / QSet / QStack / QQueue / QVarLengthArray | 用 STL 已够用，不自研容器 |

### 保留做的（与"不做"边界）

| 类 | 与"不做"边界 |
|---|---|
| QTimer | **已做**：`YQueueTimer` / `YLoopTaskQueue`（无事件循环版，挂线程池） |
| QEndian | **P1 做**：D5 拍板从 yynet 迁入 yycore |
| QFuture / QPromise | **P3 暂不做**：触发式（async/future 场景明确时再做） |

---

## 九、待拍板决策点（剩余）

| # | 决策点 | 建议 |
|---|---|---|
| D8 | CMake target 是否改名为 `yycore`（D6 定位升级后） | **建议改**（与 QtCore 对齐，体现基础设施定位）；include 目录保持 `yy/` 不变 |
| D9 | 批次 0 命名硬改是否立即启动 | **建议启动**（D2 已拍板不担心成本，前置工作） |
| D10 | YString（SSO 字符串）预留期多久再评估 | **建议先做 YByteArray，观察 2~3 个真实使用场景后再决定 YString 是否启动** |
| D11 | YThread 的 CPU 亲和是否在 QNX 7.1 实机验证 | **批次 1 仅编译验证**，QNX 实机验证走 P-01 配套 |

