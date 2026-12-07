# yytools

一个跨平台（Windows / Linux）的 C++20 基础工具库，把常用的小功能（日志、命令行解析、字符串、日期时间、线程池、循环任务队列、定时器、共享内存、FIFO、序列化、树、无锁三缓冲、进程内消息总线、结构化打印、版本比较、异常处理等）封装成可直接复用的模块。

#### 特性

- **跨平台**：同一套 API，Windows 与 Linux 自动切换底层实现（共享内存、FIFO、线程 ID、进程路径等）。
- **C++20**：使用 `std::filesystem`、`std::shared_mutex`、`std::atomic`、`std::chrono`、`std::format` 友好的 API。
- **Pimpl 风格**：头文件稳定、二进制兼容；对外接口与实现解耦。
- **异步日志 + 文件轮转**：独立的日志线程，支持按大小/日期/序号轮转，支持控制台彩色输出。
- **线程安全**：线程池、定时器、共享内存、FIFO 均考虑了并发场景。
- **无锁三缓冲**：适用于"写线程高频更新、读线程按需取最新"的场景（渲染/采集）。
- **进程内消息总线**：单主对象 topic 路由，零拷贝扇出、每订阅串行 FIFO、回调可重入，工作线程池复用 `TaskThreadPool`。
- **信号槽**：纯头文件实现（C++17+），支持 Direct / Queued / BlockingQueued / Auto，复用 `TaskThreadPool` 投递，`Receiver` 析构自动断连。
- **序列化**：头文件实现，支持 C++03 / C++14 / C++17 / C++20 自动检测。

---

## 文件结构

```
yytools/
├── CMakeLists.txt              # 顶层 CMake：控制构建选项、子目录
├── README.md                   # 本文件
├── .clang-format               # 代码风格配置
├── .gitignore
│
├── libyytools/                 # 核心库
│   ├── CMakeLists.txt          # 库构建配置
│   ├── include/yy/             # 公共头文件（对外 API）
│   │   ├── cmd_line.h          # 命令行参数解析
│   │   ├── datatime.h          # 日期时间 / 时间戳
│   │   ├── debug_log.h         # 分级日志（控制台 + 文件）
│   │   ├── debug_simple.h      # 轻量级调试打印（无文件落盘）
│   │   ├── exception.h         # 异常分类与统一处理
│   │   ├── export.h            # 导出宏（YY_API）
│   │   ├── fifo.h              # 命名管道（FIFO）读写
│   │   ├── frame_pool.h        # 帧槽位池 + 侵入式计数句柄（MessageBus 的定长帧复用）
│   │   ├── global_macro.h      # 通用宏（类型转换、Pimpl 宏、禁用拷贝等）
│   │   ├── library_guard.h     # 库生命周期保护类（RAII：构造初始化 / 析构按序释放）
│   │   ├── loop_task_queue.h   # 循环任务队列（常驻周期任务）
│   │   ├── message_bus.h       # 进程内消息总线（topic 路由 + 异步回调）
│   │   ├── serialize.h         # 序列化（类 xpack 风格，支持 C++03~C++20）
│   │   ├── share_memory.h      # 共享内存（POSIX / SysV / Windows FileMapping）
│   │   ├── signal_slot.h       # 信号槽（Direct / Queued / BlockingQueued / Auto）
│   │   ├── string.h            # 字符串工具（分割、路径、转义等）
│   │   ├── struct_out_str.h    # 结构体 → 字符串（XPACK_EXT_STR）
│   │   ├── task_thread_pool.h  # 任务线程池
│   │   ├── timer.h             # 队列定时器（单次 / 周期）
│   │   ├── tree.h              # 多叉树（迭代器遍历）
│   │   ├── triple_buffer.h     # 无锁三缓冲（读写分离）
│   │   └── version.h           # 版本号比较
│   │
│   ├── src/                    # 库实现（全部 .cpp + 内部私有 .h）
│   │   ├── cmd_line.cpp
│   │   ├── crash_exit.cpp/h    # 崩溃 / 正常退出时的清理回调（信号 + atexit）
│   │   ├── datatime.cpp
│   │   ├── debug_log.cpp
│   │   ├── debug_log_save.cpp/h       # 日志文件落盘 + 轮转实现
│   │   ├── debug_log_save_stub.cpp    # QNX 用空实现（无 std::filesystem）
│   │   ├── encoding.cpp
│   │   ├── exception.cpp
│   │   ├── fifo.cpp
│   │   ├── file_cipher.cpp
│   │   ├── frame_pool.cpp
│   │   ├── fs.cpp
│   │   ├── hash.cpp
│   │   ├── library_guard.cpp
│   │   ├── lock_file.cpp
│   │   ├── loop_task_queue.cpp
│   │   ├── memory.cpp
│   │   ├── message_bus.cpp
│   │   ├── os.cpp
│   │   ├── save_file.cpp
│   │   ├── settings.cpp
│   │   ├── share_memory.cpp
│   │   ├── string.cpp
│   │   ├── task_thread_pool.cpp
│   │   ├── timer.cpp
│   │   └── version.cpp
│   └── platform/qnx/qnx_gpp_fix.h     # QNX <yvals.h> _C2 宏冲突修复
│
├── catch_test/                 # 单元测试（Catch2）
│   ├── catch/catch.hpp         # Catch2 单头文件
│   ├── CMakeLists.txt          # 自动为每个 test_*.cpp 生成独立可执行文件
│   ├── test_yy_cmd_line.cpp
│   ├── test_yy_debug_log.cpp
│   ├── test_yy_frame_pool.cpp
│   ├── test_yy_loop_task_queue.cpp
│   ├── test_yy_message_bus.cpp
│   ├── test_yy_savelog.cpp
│   ├── test_yy_share_memory.cpp
│   ├── test_yy_signal_slot.cpp
│   ├── test_yy_simple_debug.cpp
│   ├── test_yy_task_thread_pool.cpp
│   ├── test_yy_timer.cpp
│   └── test_yy_version.cpp
│
├── demo/                       # 示例程序（每个 demo_*.cpp 对应一个可执行）
│   ├── CMakeLists.txt
│   ├── demo_cmd_line.cpp
│   ├── demo_datatime.cpp
│   ├── demo_debug_log.cpp
│   ├── demo_exception.cpp
│   ├── demo_loop_task_queue.cpp
│   ├── demo_message_bus.cpp
│   ├── demo_signal_slot.cpp
│   ├── demo_string.cpp
│   ├── demo_struct_out_str.cpp
│   ├── demo_task_thread_pool.cpp
│   ├── demo_timer.cpp
│   ├── demo_tree.cpp
│   ├── demo_triple_buffer.cpp
│   └── serialize_demo.cpp
│
├── tools/                      # 辅助脚本
│   ├── format_all.py           # 批量 clang-format
│   ├── search_chinese_literal.py
│   ├── clang-format.exe
│   ├── cmake-format.exe / .json
│   └── .clang-format
```

---

## 功能设计

### 1. 命令行解析 `yy::CmdLineParser`（`cmd_line.h`）

将命令行参数解析成 `key=value` 形式，支持：

- 从 `argc/argv`、字符串列表、或单字符串构造
- `has(opt)`、`size()`、`str()`、`cmdLine()` 等查询接口
- `getSysCmdline()`：从 `/proc/<pid>/cmdline`（Linux）或 `CommandLineToArgvW`（Windows）获取系统命令行

### 2. 日期时间 `yy::datatime`（`datatime.h`）

- `getTimestamp(time_point, type)`：格式化到秒 / 毫秒 / 微秒
- `getCurrentTimestamp(format)`：自定义 `strftime` 格式
- `getMilliSecondsCount()`、`getCurrentTimeMinuteCount()`：单调 / 日历时间计数
- `setSystemTime(...)`：设置系统时间（Linux 需要 root）
- `getWriteReadTimeSecondCount(path)`：获取文件修改时间

### 3. 分级日志 `yy::MessageLogger` / `MessageLoggerCtrl`（`debug_log.h`）

- 9 个等级：`Fatal / Critica / Error / Warning / Notice / Info / Debug / Trace`
- 输出目标：控制台（带 ANSI 颜色）、文件、用户回调（可组合）
- 异步写入：默认由独立工作线程处理；`setSyncType()` 切换为同步
- 文件轮转：按固定名 / 序号 / 日期 / 日期时间四种命名策略；支持最大文件大小与最大文件数
- 崩溃保护：注册 `SIGTERM / SIGSEGV / SIGABRT` 等信号，退出前刷盘
- 宏：`yyFatal / yyCritica / yyError / yyWarning / yyNotice / yyInfo / yyDebug / yyTrace`，自动注入文件名、行号、函数名

### 4. 轻量调试打印 `debug_simple.h`

不写文件、只输出到控制台，适合临时调试。

### 5. 异常处理 `yy::exception`（`exception.h`）

- 统一捕获：`processCatchException()` 分类打印 `std::logic_error / runtime_error / system_error / bad_alloc` 等
- 跨编译器：MSVC / GCC / Clang 的异常信息均能正确输出

### 6. 任务线程池 `yy::TaskThreadPool`（`task_thread_pool.h`）

- `pushBack / pushFront`：入队任务
- `startRun(n)`：启动 n 个工作线程
- `tryStop()`：请求停止（不等待）
- `waitStop()`：请求停止并 join
- `clearTask()`：清空任务队列
- `getDefaultQueue()`：全局默认单线程池（供日志、定时器等内部使用）
- 生命周期：默认池对象有意泄漏、不 delete（定时器和 atexit 处理函数可能在静态析构之后仍推送任务）；
  工作线程由 `yy::LibraryGuard` 析构时统一 join（见 §20）

### 7. 队列定时器 `yy::QueueTimer`（`timer.h`）

- 单次 / 周期两种模式
- 可绑定回调 `TimerTask`
- 内部由 `TimerSystem` 单例管理，按时间排序的多重映射触发
- `laterWorkOnce(task, ms)`：静态便捷方法，执行一次后自动释放

### 8. 共享内存（参考 zmw/zshm 多平台 shm 设计）

- `PosixShareMemory`：基于 `shm_open + mmap` 的命名段（Linux/QNX；Android 无 shm_open）。
  attach 方只解除映射不 unlink（只有创建方删除名字）；attach 方以实际段大小为准，只允许增长不缩段
- `SysvShareMemory`：基于 `shmget + shmat`（Linux/Android）或 `CreateFileMapping`（Windows，以 key 派生命名）
- `AnonymousShareMemory`：匿名段——Linux `memfd_create`、Android `ASharedMemory_create`（API < 26 自动 dlopen 兼容）、
  QNX `shm_open` 后立即 `shm_unlink`、Windows 无名文件映射；段随最后一个 fd/映射关闭由内核回收；
  跨进程用 `getFd()` + `initFromFd()` 配合 fd 传递
- `DmaShareMemory`：DMA 段——Linux/Android 从 dma-heap 堆节点分配 dmabuf（`init(size, device)`，默认
  `/dev/dma_heap/system`，dmabuf fd 可直接交 Vulkan/EGL/V4L2/DSP 零拷贝）、QNX typed memory
  （`init(size, "/dev/mem/ram/contig-4M")`，`posix_typed_mem_open + MAP_PHYS` 物理连续内存，对端按同一 path
  各自 mmap 即共享，无需传 fd）、`initFromFd()` 接管 gralloc/AHardwareBuffer/V4L2 导出的外部 fd；Windows 不支持
- `ShmFdTransfer`：跨进程 fd 传递（AF_UNIX + SCM_RIGHTS），用于匿名段 / DMA 段这类没有全局名字的共享内存；
  地址 `"@name"` 为抽象 socket，`"/path/sock"` 为文件系统 socket
- 自动注册 `CrashExit` 回调，进程异常退出时释放映射

### 9. 命名管道 `CFifoWrite / CFifoRead`（`fifo.h`）

- Linux：POSIX FIFO（`mkfifo + open`）
- Windows：命名管道（`CreateNamedPipe / CreateFile`）
- 读端独立线程轮询，写端非阻塞
- 析构时发送 `@exit` 标记

### 10. 字符串工具 `yy::string`（`string.h`）

- `stringSplit` / `stringSplitChar`：按分隔符拆分
- `getFileBaseName`：取路径中的文件名
- `getSelfProcessName`：获取当前进程可执行文件名（Windows `GetModuleFileName` / Linux `/proc/self/exe`）

### 11. 序列化 `serialize.h`

- 类 `xpack` 风格，支持结构体 ↔ 字符串 / JSON / XML 等
- 自动检测编译器版本，兼容 C++03 / C++14 / C++17 / C++20

### 12. 结构体打印 `XPACK_EXT_STR`（`struct_out_str.h`）

一行宏把任意结构体转成可读字符串，支持嵌套结构、数组、第三方结构体。

### 13. 多叉树 `TreeNode<Key, Value>`（`tree.h`）

- `shared_ptr` 节点管理
- 提供前序遍历迭代器，可直接 `for (auto node : *root)`

### 14. 无锁三缓冲 `TripleBuffer<T>`（`triple_buffer.h`）

- 三个预分配缓冲：写缓冲 / 空闲缓冲 / 读缓冲
- 通过 `atomic` 交换指针完成读写切换，零锁竞争
- 适合"写线程高频更新、读线程按需取最新"的场景

### 15. 版本比较 `yy::Version`（`version.h`）

- 支持 `major.minor.patch.build` 四段版本
- 重载 `< > ==`，便于比较

### 16. 崩溃清理 `CrashExit`（`crash_exit.h`）

- 注册 `atexit` 与 POSIX 信号回调
- 进程退出（正常或异常）时按注册顺序执行清理任务
- 用于日志刷盘、共享内存释放等

### 17. 进程内消息总线 `yy::MessageBus`（`message_bus.h`）

设计参照 nng / nanomsg / zenoh：调用者只面对一个 `MessageBus` 主对象，订阅写回调即可，句柄析构自动退订。

```cpp
#include "yy/message_bus.h"

yy::MessageBus::Options opts;
opts.workers = 2;                       // 工作线程数（复用 TaskThreadPool）
yy::MessageBus bus( opts );             // 主对象，可创建多个，互相隔离

// 订阅：回调在工作线程异步执行，句柄析构 / reset() 即退订
auto sub = bus.subscribe<int>( "sensor", []( std::shared_ptr<const int> v ) {
    // 处理 *v ...
} );

bus.emplace<int>( "sensor", 42 );       // 就地构造并发布
bus.publish( "sensor", std::make_shared<const int>( 43 ) );  // 零拷贝发布

bus.unsubscribe( sub );                 // 退订单个订阅（等价于 sub.reset()）
bus.unsubscribe( "sensor" );            // 按 topic 批量退订，返回注销的订阅数

bus.close();                            // 排空在途任务后停止（析构自动调用）
```

核心保证：

- **线程安全、可重入**：所有公开 API 可在任意线程调用，回调内可以再发布、再订阅、退订
- **每订阅串行 FIFO**：同一订阅的回调按发布顺序串行执行（strand）；不同订阅可并行
- **零拷贝扇出**：消息本体为 `shared_ptr<const void>` + `type_index`，同一 topic 的所有订阅者共享同一份数据
- **类型安全**：类型不匹配的订阅不触发回调，只累加 `mismatch` 计数
- **异常隔离**：回调异常在边界截获，只累加 `callback_errors`，不影响其他订阅
- **背压丢弃**：每订阅待处理队列有界（`Options::queue_capacity`），满时按 `Overflow::DropOldest / DropNewest` 丢弃（不提供 Block，避免回调内重入死锁）

配置与统计：

- `Options`：`workers`（工作线程数，默认 1）、`queue_capacity`（每订阅队列上限，默认 1024）、`overflow`（丢弃策略，默认 DropOldest）
- `Stats`：`published / delivered / no_subscriber / type_mismatch / callback_errors / dropped`，经 `bus.stats()` 获取快照
- `Subscription`：RAII 句柄，可移动不可复制；`mismatchCount()` 查询本订阅类型不匹配次数

退订方式（均幂等、线程安全，可在回调内调用）：

- 句柄 `reset()` / 析构：RAII 自动退订
- `bus.unsubscribe( sub )`：按句柄退订，与 `subscribe` 对称的便捷入口
- `bus.unsubscribe( topic )`：按 topic 批量退订全部订阅，无需逐个跟踪句柄；退订后对应句柄仍非空但不再接收消息，其 `reset()`/析构依然安全

生命周期约定：

- `Subscription` 句柄可安全地比 `MessageBus` 活得久（内部 `weak_ptr` 兜底）
- `close()` / 析构会排空在途任务并停止工作线程，幂等；**不可在工作线程的回调内调用**
- `close()` 与 `publish()` 并发调用时，边界消息可能被丢弃

#### 帧池：定长帧的自动复用（`frame_pool.h`）

算法流里帧结构固定、每帧尺寸固定，若每帧 `make_shared` 就是高频「申请 + 释放」。Bus 按类型持有一个 `FramePool<T>`：槽位地址终身稳定，引用归零后就地回收复用（不跑析构），`std::vector` / `cv::Mat` 等成员的 capacity 跨帧保留。

```cpp
yy::MessageBus::Options opts;
opts.queue_capacity = 2;          // 实时链路建议 1~2，配合 DropOldest 天然「只处理最新帧」
opts.pool_capacity = 32;          // 0 = 自动按 queue_capacity 推算
opts.enable_frame_pool = true;    // false 则 acquire / emplace 完全退回 make_shared
yy::MessageBus bus( opts );

// 形态 A（默认，API 零破坏）：取池帧，返回普通 shared_ptr，回调签名不变
auto f = bus.acquire<ImageFrame>();
f->id = 1;
bus.publish( "raw", std::shared_ptr<const ImageFrame>( std::move( f ) ) );
// bus.emplace<ImageFrame>( "raw", ... ) 同样自动走池，调用方无感

// 形态 B（热点单跳，稳态 0 分配）：自研侵入式计数句柄，不申请控制块
auto g = bus.acquireFrame<ImageFrame>();
g.writable().id = 2;                     // 仅发布前使用（内部断言 ref==1）
bus.publish( "raw", std::move( g ) );    // publish( topic, Frame<T> ) 重载
auto sub = bus.subscribeFrame<ImageFrame>( "raw", []( ImageFrame h ) {
    // h->id 只读视图；拷贝仅原子 +1，最后一次析构才归池
} );

auto ps = bus.poolStats<ImageFrame>();  // capacity / slots / inUse / recycled / fallback
```

回收定制点（编译期探测，无需注册）：

1. `T::reset()` —— 最优，就地清空，容器 capacity 保留
2. `*p = T{}` —— 无 `reset()` 但可默认构造 + 可赋值，同样不跑析构
3. 析构 + placement new —— 兜底，复用槽位内存但不保留成员 buffer

语义与边界：

- **发布即移交**：`acquire` 得到的可变帧发布后不得再改写（多个订阅者共享同一 const 视图）；publish 后 `reset()` 本地引用只是让它尽早归池，晚归不会出错
- 回收点 = 最后一个引用消失（含各订阅待处理队列里的副本），因此不会出现帧内容被下一帧覆盖的撕裂
- 池满时：形态 A 回退普通堆分配，形态 B 扩槽位并永久保留（上限 4096），两者均计入 `pool_fallback`；既不阻塞也不丢帧，最坏退化为改造前的行为
- `pool_fallback` 持续大于 0 说明在途帧数超过 `pool_capacity`，据此调大容量即可
- 析构顺序安全：回收 deleter / `Frame<T>` 持有池的强引用，池内存存活到最后一帧释放
- 形态不匹配（池化帧发布给 `subscribe<T>` 的 shared_ptr 订阅者，或反之）复用既有 `type_mismatch` 通道，不触发回调
- 极限微基准（单线程、空载荷、帧间隔 0）下加锁空闲栈未必比 glibc tcache 更快；池的收益是**每帧分配次数 2 → 1 → 0、内存高水位恒定、内部 buffer 跨帧复用、无分配器抖动与碎片**，见 `demo/demo_message_bus.cpp` Test 6

### 18. 循环任务队列 `yy::LoopTaskQueue`（`loop_task_queue.h`）

`TaskThreadPool` 的任务执行一次即移除；`LoopTaskQueue` 的任务注册后**常驻**，由一个专用循环线程按注册顺序反复轮询执行，适合心跳、周期采集、轮询检查等需要一直执行的场景。

```cpp
#include "yy/loop_task_queue.h"

yy::LoopTaskQueue queue;                        // 每圈最小休眠 1ms（可构造时指定）
auto hb   = queue.addTask( [] { /* 心跳 */ }, 200 );  // 最小间隔 200ms
auto tick = queue.addTask( [] { /* 快速任务 */ } );   // 间隔 0 = 每圈都执行
queue.start();

queue.removeTask( tick );                       // 运行中动态移除，返回是否找到
queue.stop();                                   // 跑完当前任务后退出（析构自动调用）
```

核心语义：

- **单线程轮询**：任务间天然串行，单个慢任务会拖慢整圈；需要并行隔离时用 `QueueTimer` + 线程池
- **每任务独立间隔**：`intervalms` 为两次执行的最小间隔；执行耗时超过间隔时下一圈立即执行，不补发积压
- **动态增删**：`addTask` / `removeTask` 线程安全，可在任务回调内调用（含自删除）；正在执行的任务当次跑完，之后不再执行
- **异常隔离**：任务异常在边界截获，只累加 `errors`，不影响其他任务
- **统计**：`stats()` 返回 `executed`（成功执行次数）/ `errors`（异常次数）快照

与相近模块的分工：

| 模块 | 定位 |
| --- | --- |
| `TaskThreadPool` | 一次性任务，执行完即移除，多线程并行 |
| `QueueTimer` | 每任务一个对象、独立计时，到期投递到线程池（可并行） |
| `LoopTaskQueue` | 集中注册常驻任务，单线程串行轮询，按 id 动态增删 |

生命周期约定：

- 构造后不自动启动，需 `start()`；`start()` / `stop()` 均幂等，`stop()` 后可再次 `start()`
- `stop()` / 析构会等待当前任务执行完成后退出；**不可在任务回调内调用**（会 join 自身）

### 19. 信号槽 `yy::Signal` / `yy::Receiver`（`signal_slot.h`）

纯头文件的轻量信号槽（C++17 及以上），不依赖 Qt / Boost，线程投递复用 `TaskThreadPool`。

```cpp
#include "yy/signal_slot.h"

yy::Signal<int, std::string> sig;
auto conn = sig.connect( []( int ) { /* 直连 */ } );                 // Auto：未绑定队列时同步
sig.connect( &obj, &Obj::onValue, yy::ConnectionType::Queued );      // 默认线程池异步
sig.emit( 1, "hi" );
conn.disconnect();
```

- 连接类型：`Direct`（同步）、`Queued`（异步）、`BlockingQueued`（异步并等待槽完成）、`Auto`（绑定队列时异步，否则同步）。
- 队列选择优先级：`connect` 显式线程池 > `Receiver` 绑定队列 > `TaskThreadPool::getDefaultQueue()`；队列已停止时退化为 Direct。
- `Receiver` 析构时释放存活令牌，emit 与排队任务执行前均跳过其槽并自动清理连接；`Connection` 可显式 `disconnect()`（析构不自动断连）。
- 槽参数可少于信号参数（取前 N 个），不兼容类型编译期报错。
- emit 先拷贝连接快照再调用，槽内 connect / disconnect 不死锁；公开方法线程安全。
- 槽函数对象按值复制，内部可变状态不跨 emit 累积（需共享状态请捕获 `shared_ptr`）；`BlockingQueued` 槽异常传播到 emit 调用线程，`Queued` 槽异常由线程池兜底。
- `BlockingQueued` 在槽所属线程池的工作线程内 emit 会死锁，需使用方规避。

### 20. 库生命周期保护 `yy::LibraryGuard`（`library_guard.h`）

在 `main` 栈上创建一个实例即可完成库的初始化与释放，调用时机随作用域自动确定：

```cpp
int main()
{
    yy::LibraryGuard guard;  // 构造 = 初始化库公共资源
    ...
    return 0;                // 析构 = 按确定顺序释放
}
```

- 构造（init）：日志默认配置（全局分类 / 级别）；预先创建默认线程池。
- 析构（shutdown，幂等）：停止全局定时器系统（晚到任务的源头）→ 停止并 join
  默认线程池全部工作线程 → 冲刷日志缓冲。
- 析构发生在 `main` 内、所有其它栈对象之前，释放顺序确定；`main` 返回后的
  静态析构不受其管辖，由泄漏的默认池兜底（晚到任务只入队、不崩溃）。
- 不创建 `LibraryGuard` 时行为与旧版一致：资源惰性创建、有意泄漏，无崩溃风险。

---

## 构建与安装

### 依赖

- CMake ≥ 3.14
- 支持 C++20 的编译器：MSVC 2019+ / GCC 10+ / Clang 12+
- Linux：`pthread`、`rt`（自动链接）
- Windows：`ws2_32`、`Shell32`（自动链接）

### 构建

```bash
cmake -S yytools -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### 构建选项

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | ON | 构建动态库（OFF 则构建静态库） |
| `BUILD_DEMO` | ON | 构建 demo 示例程序 |
| `BUILD_TESTS` | ON | 构建单元测试 |

### 安装

```bash
cmake --install build --prefix /usr/local
```

安装后：

- 头文件：`<prefix>/include/yy/*.h`
- 库文件：`<prefix>/lib/libyytools.so`（或 `.a` / `.dll`）

---

## 测试

```bash
cd build
ctest --output-on-failure
```

当前测试覆盖：

- `test_yy_cmd_line`：命令行解析
- `test_yy_debug_log`：控制台日志
- `test_yy_frame_pool`：帧槽位池（槽位复用 / 回退与扩容 / buffer capacity 保留 / 零分配 / 越界保活等 11 个用例）
- `test_yy_loop_task_queue`：循环任务队列（周期执行 / 间隔 / 动态增删 / 异常隔离 / stop 语义等 8 个用例）
- `test_yy_message_bus`：消息总线（收发 / 扇出 / 串行 FIFO / 重入 / 溢出 / close 排空 / 便捷退订 / 帧池接入 / 注册表并发等 22 个用例）
- `test_yy_savelog`：日志文件落盘 + 轮转
- `test_yy_share_memory`：共享内存读写
- `test_yy_signal_slot`：信号槽（直连 / 排队 / 阻塞排队 / 线程亲和性 / 析构自动断连 / 异常不死锁等 12 个用例）
- `test_yy_simple_debug`：轻量调试打印
- `test_yy_task_thread_pool`：线程池
- `test_yy_timer`：定时器
- `test_yy_version`：版本比较

### 运行 demo

```bash
# 例如
./build/demo/demo_timer
./build/demo/demo_tree
./build/demo/serialize_demo
```

---

## 参与贡献

1. Fork 本仓库
2. 新建 `Feat_xxx` 分支
3. 提交代码（建议先跑 `tools/format_all.py` 统一格式）
4. 命名约定：类型名大写驼峰（`TaskThreadPool`）、函数名小写驼峰（`pushBack`）、
   宏名全大写（`YY_API`）
5. 新建 Pull Request

---

## 许可证

Copyright (c) 2023, Wang Yongliang (youyuanshanren@163.com)

---

## 第三方组件与许可证

本库引入以下第三方代码，许可证声明如下：

| 组件 | 版本 | 许可证 | 位置 | 用途 |
|---|---|---|---|---|
| nlohmann/json | v3.11.3 | MIT | `third_party/nlohmann/nlohmann/json.hpp`（许可证全文见 `third_party/nlohmann/LICENSE.MIT`） | JSON 解析/生成，`include/yy/json.h` 为其非抛式适配层 |

nlohmann/json 版权声明：

```
MIT License

Copyright (c) 2013-2022 Niels Lohmann and contributors.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
```
