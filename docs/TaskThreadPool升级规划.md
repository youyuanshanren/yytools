# TaskThreadPool 能力升级规划

> 创建日期：2026-12-21
> 适用范围：`libyytools/include/yy/task_thread_pool.h` + `libyytools/src/task_thread_pool.cpp`
> 定位说明：本文档记录从**固定大小工作线程池**（当前实现）升级为**通用线程池组件**的演进路径，
> 包括设计缺口、生产特性补齐和进阶优化。当前实现保持不动，所有改进作为独立阶段逐步落地。

---

## 一、当前实现定位

### 1.1 它是什么

当前 `TaskThreadPool` 属于线程池家族中最基础的一类：**固定大小工作线程池（Fixed-size Worker Pool）**。

核心参数只有一个：`threadNum`（在 `startRun()` 或构造时指定）。线程一旦创建数量就不再变化，所有 worker 共享一个无界 FIFO 任务队列。

### 1.2 它已经覆盖的特性

| 特性 | 实现方式 | 评价 |
|---|---|---|
| 固定数量 worker | `std::vector<std::thread>` + `std::mutex` + `std::condition_variable` | ✅ 标准范式 |
| pushBack / pushFront | `std::deque<TaskWork>` 头尾入队 | ✅ 满足常见需求 |
| commit + future | `std::packaged_task` + `std::bind` | ✅ 易用性好 |
| 停止时同步退化 | `isStop()` 为 true 时 commit 直接执行 | ✅ **亮点设计**，优雅退出的关键 |
| tryStop / waitStop 双层语义 | tryStop 置标志，waitStop join 线程 | ✅ 清晰 |
| 析构自动 waitStop | DATA_STRUCT_UNIQUE + 析构链 | ✅ 安全 |
| 任务异常保护 | worker 循环外层 `try { ... } catch(...) { 打日志 + goto BEGIN }` | ✅ 已实现（**之前分析时误判**） |
| 默认线程池单例 | `static TaskThreadPool* pool = new TaskThreadPool(1);` | ✅ 避免静态析构顺序问题 |
| getTaskNum / isTaskEmpty / isRunning / isStop | 状态查询 | ✅ 基本可观测 |

### 1.3 它的适用场景

当前实现**完全配得上"线程池"这个名字**。它特别适合：

- **嵌入式 / 单机工具**：任务量可预估，不会出现突发的超高负载
- **库内部后台任务**：如定时器回调、日志落盘、异步 I/O 收尾
- **任务生命周期短、数量可控**：线程创建销毁开销不可接受，但又不需要动态伸缩

实际上 Java 的 `Executors.newFixedThreadPool()`、Go 早期的 goroutine pool 都是这个模型。很多生产系统只用这个版本就够了——因为行为可预测、无隐藏开销。

### 1.4 它不适合的场景

- **高并发 / 突发流量**：线程数固定，高峰时队列积压
- **长任务与短任务混合**：长任务占满 worker，短任务排队延迟不可控
- **需要优先级调度**：pushFront 的破坏性插队语义太弱
- **生命周期长、资源敏感**：无界队列可能导致 OOM

---

## 二、升级方向总览

线程池的设计空间围绕三个核心维度展开，每一项升级都是在这三个维度上做选择：

```
                     ┌─ 固定大小 (fixed)          ← 当前实现
                     ├─ 可缓存 (cached)           ── 来任务就开新线程，空闲回收
  线程数策略 ─────────┼─ 核心+最大 (core/max)     ── Java ThreadPoolExecutor 完整形态
                     ├─ 分层 (hierarchical)       ── fork-join / work-stealing
                     └─ 单线程 (single)           ── 串行化保证
                     
  队列策略 ───────────┼─ 无界 FIFO  ← 当前实现
                     ├─ 有界 FIFO
                     ├─ 优先级队列
                     └─ 工作窃取 (per-thread deque)
                     
  饱和策略 ───────────┼─ 阻塞等待
                     ├─ 调用者执行 (caller-runs)
                     ├─ 静默丢弃
                     └─ 抛异常
```

### 升级优先级分层

| 层级 | 性质 | 改进项 | 落地成本 | 风险 |
|---|---|---|---|---|
| **第一层：设计缺口** | 不加就是 bug 级风险 | 有界队列 + 饱和策略、worker 状态监控 | 中 | 低 |
| **第二层：生产特性** | 强烈建议补齐 | 动态线程数（core/max）+ 空闲回收、优雅关闭两层语义 | 中高 | 中 |
| **第三层：进阶优化** | 按场景可选 | 优先级队列、工作窃取、线程属性自定义 | 高 | 中高 |

---

## 三、第一层：设计缺口（P0，近期该做）

### 3.1 有界任务队列 + 饱和策略

**问题**：当前 `task_queue` 是 `std::deque`，没有容量上限。如果任务产出速度 > 消费速度，队列无限增长，最终 OOM。对于一个通用组件来说，这是不可接受的隐患——使用方不知道自己会踩这个坑。

**建议实现**：

```cpp
enum class SaturationPolicy {
    kCallerRuns,   // 调用线程自己执行任务（提供背压）
    kBlock,        // 阻塞等待队列有空位
    kDiscardOldest, // 丢弃队列中最老的任务
    kDiscardNewest, // 丢弃当前提交的任务
    kAbort         // 抛异常或返回错误码
};

struct ThreadPoolConfig {
    uint32_t core_threads   = 1;       // 核心线程数（始终保持）
    uint32_t max_threads    = 1;       // 最大线程数（上限）
    uint32_t queue_capacity = 0;       // 0 = 无界；>0 = 有界
    SaturationPolicy policy = SaturationPolicy::kCallerRuns;
    std::chrono::milliseconds keep_alive{0}; // 空闲超时，0 = 不回收
};
```

**关键行为**：`pushBack` 在队列满时按 `SaturationPolicy` 处理，而不是无限入队。`commit` 模板也需要感知饱和策略——比如 `kCallerRuns` 时直接在调用线程执行（类似当前 `isStop()` 的退化行为）。

**验收标准**：
1. 队列满时按配置策略处理，有单元测试覆盖 5 种策略 × 队列容量边界
2. 默认值保持向后兼容（`queue_capacity = 0` 即无界，`policy = kCallerRuns` 在无界下不触发）

### 3.2 Worker 状态与统计接口

**问题**：当前只有 `getTaskNum()` 查看队列深度，无法知道活跃 worker 数、已完成任务数、worker 是否在执行/等待。缺少这些数据就无法实现动态伸缩策略。

**建议新增接口**：

```cpp
struct ThreadPoolStats {
    uint32_t queue_depth;       // 当前队列中待执行任务数
    uint32_t active_workers;    // 正在执行任务的 worker 数
    uint32_t total_workers;     // 总 worker 数
    uint64_t tasks_completed;   // 累计完成任务数
    uint64_t tasks_submitted;   // 累计提交任务数
    uint64_t tasks_saturated;   // 累计被饱和策略处理的任务数
};

ThreadPoolStats getStats() const;
```

**实现思路**：在 `TaskThreadPoolData` 中增加 `std::atomic<uint64_t>` 计数器，worker 循环入口递增 active，出口递减并递增 completed。

**验收标准**：
1. 计数器在多线程下无数据竞争（使用 `std::atomic`）
2. 高并发下计数器开销可忽略（基准测试：10万次 task 提交的计数 overhead < 5%）

---

## 四、第二层：生产特性（P1，排期做）

### 4.1 动态线程数（Core/Max 模型）+ 空闲回收

**问题**：固定线程数的问题是"闲时浪费、忙时不够"。一个自适应线程池应该：

- 任务积压超过一定阈值时，创建新 worker（直到 `max_threads`）
- worker 空闲超过 `keep_alive` 时长后自动退出（降到 `core_threads`）

**建议实现**：

```
任务提交 → active_workers < core_threads? 直接交给空闲 worker
         → queue 满 且 total_workers < max_threads? 创建新 worker
         → 队列满 且 total_workers 已达 max? 饱和策略处理

worker 循环 → 取任务前带超时 wait_for(keep_alive)
           → 超时且 total_workers > core_threads? 退出线程
```

**注意事项**：
- 线程创建有成本（~10-50μs），扩容不能太激进，建议设一个连续积压触发阈值（如队列 > 80% 容量持续 100ms 才扩）
- 缩容要防止"刚退出又要创建"的抖动，`keep_alive` 建议最小值 1 秒
- `startRun(threadNum)` 语义需要重新定义：是设 core 还是 max？建议新接口分开，旧接口保持兼容

**验收标准**：
1. 有界队列满载时 worker 能自动扩到 max_threads
2. 空闲超过 keep_alive 后多余 worker 自动退出
3. 扩容/缩容过程中任务不丢失、不重复执行

### 4.2 优雅关闭的两层语义

**问题**：当前 `waitStop()` 是"跑完队列里所有任务再停"，`tryStop()` 是"标记停止，当前任务跑完不再接新的"。但缺少一个 `shutdownNow()` 语义——**清空队列 + 标记停止**，用于进程紧急退出时不想再等积压任务完成的场景。

**建议新增接口**：

```cpp
void shutdown();     // 等同当前 tryStop：标记停止，等队列跑完
void shutdownNow();  // 标记停止 + 清空队列，不等积压任务
bool awaitTermination(std::chrono::milliseconds timeout); // 带超时等待
```

**验收标准**：
1. `shutdownNow()` 后立即清空队列，返回前未执行的任务数
2. 正在执行中的任务不受影响（安全退出）
3. `awaitTermination` 超时返回 false，正常退出返回 true

### 4.3 Worker 异常后的状态上报

**问题**：当前 worker 的异常处理是"打日志 + goto 重启"，但**重启后 worker 的状态对调用方不可见**。调用方无法知道"有多少 worker 经历过异常重启"、"异常频率如何"。对于生产环境来说，这会掩盖系统性问题（比如某个提交的任务逻辑本身就有 bug，每次执行都 crash）。

**建议补充**：

```cpp
struct ThreadPoolStats {
    // ... 之前的字段
    uint64_t worker_restarts;     // worker 因异常重启次数
    uint64_t exceptions_caught;   // 捕获到的异常总数
    std::string last_exception;   // 最近一次异常的描述（截断）
};
```

**验收标准**：
1. worker 重启时递增计数，异常信息安全拷贝到 stats（注意加锁或用无锁环形缓冲）
2. `last_exception` 超过一定长度（如 512 字节）截断，避免大对象拷贝

---

## 五、第三层：进阶优化（P2，按场景可选）

### 5.1 优先级队列（替换 pushFront）

**问题**：当前 `pushFront` 是破坏性插队——直接打乱 FIFO 顺序。一个正经的优先级队列应该用 `std::priority_queue` 配合 `Task { int priority; uint64_t seq; TaskWork work; }`，priority 相同时按 seq 保序（严格弱序）。

**建议新增接口**：

```cpp
void pushWithPriority(TaskWork&& task, int priority = 0);
// priority 越大越先执行；相同 priority 保 FIFO 顺序
```

**注意**：优先级队列与工作窃取（5.2）同时存在时需要设计两层调度——全局优先级队列 + 每 worker 本地 deque 窃取。

### 5.2 工作窃取（Work Stealing）

每个 worker 线程有自己的双端队列（`std::deque`），本地 worker 从头部取任务，空闲 worker 从尾部窃取。好处：

- 天然避免一个全局大锁（每个 worker 锁自己的小队列）
- 负载不均时自动平衡
- 递归任务场景（一个任务里又 commit 新任务）特别好用

缺点：实现复杂度明显上升，且对任务粒度有要求——任务太细粒度时窃取开销反而大。

**实现参考**：tbb、folly、Go goroutine scheduler 都用了这个模型。核心是 `std::deque` 的 head 端只有 owner 自己操作（基本无锁），tail 端允许其他 worker 用 CAS 窃取。

### 5.3 线程属性自定义

```cpp
struct ThreadAttributes {
    std::string name;                  // pthread_setname_np，调试时 top -H 一眼认出
    size_t stack_size = 0;             // 0 = 系统默认；嵌入式/Android 上可设 512KB
    int cpu_affinity = -1;             // -1 = 不绑核；实时场景可绑定
    int nice = 0;                      // 调度优先级（Linux）
};
```

**跨平台注意**：`pthread_setname_np` 在 Linux/QNX 可用，Windows 需要 `SetThreadDescription`（Win10 1607+），Android bionic 也支持。`pthread_setaffinity_np` 在 Android NDK 也可用。

### 5.4 批量任务 + 依赖调度

支持一个任务完成后触发下一个（相当于轻量级 continuation），或者多个任务全部完成后触发聚合。这超出了传统线程池的范畴，更像是一个极简版的 async graph。

**建议**：不在线程池层面做，用 `std::future/std::when_all` 在调用方实现即可。除非有明确的递归任务高频场景才考虑内建。

---

## 六、明确不做的事项

| 事项 | 不做理由 |
|---|---|
| **中断正在执行的任务**（Thread.interrupt 语义） | C++ 没有标准的线程中断机制，强行实现需要合作式取消标记，对用户侵入太大 |
| **每 worker 独立队列的多队列模型** | 当前单全局队列 + 条件变量已经足够，多队列只在 work stealing 场景下有价值 |
| **定时任务 / Cron 调度** | 已有 `yy::Timer` 模块，职责分离，线程池不应该重复造轮子 |
| **线程池热插拔配置** | 动态修改 core/max/queue_capacity 会引入大量锁竞争和状态一致性问题，建议构造时一次性指定 |

---

## 七、演进路线建议

建议**不要**直接在当前类上大改，而是按以下方式演进：

```
阶段 1：在当前 TaskThreadPool 上做最小修补（3.1 有界队列 + 3.2 stats）
        → 改动集中，向后兼容，不破坏现有调用方
        → 预计 1-2 天完成

阶段 2：新增 DynamicThreadPool 类（第二层特性）
        → 独立类，不影响现有 TaskThreadPool
        → 实现 core/max/keep_alive/shutdownNow
        → 预计 3-5 天完成 + 单测

阶段 3：按需引入 work stealing / 优先级队列
        → 评估收益再决定，不要默认加
```

**为什么用两个类而不是一个类用配置参数切换**：线程数模型对队列策略、锁粒度、调度逻辑的要求差异太大——固定大小池可以用单一 `mutex + deque + condition_variable`，动态池需要管理 worker 生命周期、处理扩容缩容竞争、可能还要拆成多个条件变量。硬塞一个类里会让每条路径都带着不必要的复杂度。

folly、boost、tbb、Java 标准库都是提供多个线程池实现，而不是一个"万能线程池"。保持 `TaskThreadPool` 作为极简固定大小池存在，**新增 `DynamicThreadPool`** 作为通用组件，是最干净的演进方式。
