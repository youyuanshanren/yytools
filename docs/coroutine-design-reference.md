# 协程库实现参考：coost、libgo 与 libco 深度对比

> 基于 `/mnt/hdd_data/05-git/coost`（v4.0.0，MIT）与 `/mnt/hdd_data/05-git/libgo`（v3.0.0，MIT）的源码分析，libco（腾讯微信，MIT）基于公开设计分析。
> 目标：为 yytools 中自研协程库提供设计参考。三库均**不依赖 C++20**，纯 C++17 + 手写汇编上下文切换。
> yytools 定位：**跨平台通用基础组件**（嵌入式 + 桌面），覆盖 Linux / Android / QNX / Win。

---

## 一、总体架构对比

| 维度 | coost | libgo | libco（腾讯） |
|------|-------|-------|--------------|
| 上下文切换 | 自研汇编 `context.S`（x86/x64/arm/arm64/mips/riscv） | 移植 boost.context 的 `fcontext` | 自研 x86_64/arm64 汇编（`coctx_swap`） |
| 调度模型 | 每 Sched 线程一个 epoll 事件循环 | Scheduler + N 个 Processer + Dispatcher 线程 | 每 CPU 核一个调度线程，协程创建时绑定线程 |
| 协程创建 | `go(closure)`，栈从固定池分配 | `go - lambda` 运算符链，栈按需 malloc | `co_create` C API |
| 栈管理 | **固定大小栈池**（8 个 × 1MB），切换时 save/restore | **每 Task 独立栈** + guard page | **每协程独立栈（默认 64KB）+ 栈缓存池** |
| 网络 IO | 显式 `add_io_event(fd, ev)` | **hook 层**拦截 libc 调用 | **hook 层**符号插桩替换（约 20 个系统调用） |
| 同步原语 | mutex / event / wait_group / pool | co_mutex / co_chan / co_condition_variable / co_rwmutex | co_mutex / co_event / co_lock / co_rwmutex |
| 定时器 | `multimap<int64, Coroutine*>` | RoutineSyncTimer，可独立线程 | **哈希时间轮**（hashed timing wheel） |
| 多核扩展 | 多 Sched 线程 + 随机 steal | Dispatcher 线程 + 主动 LoadBalance | 协程绑定创建线程，无跨线程迁移 |
| 跨线程唤醒 | 无（单 Sched 内） | 无 | `co_get_eventfd` + `co_wake`（eventfd） |

### 核心设计取舍

- **coost**：栈池复用是最大亮点——协程数量远大于栈数量时避免大量 mmap/munmap。代价是栈数据在协程切换时 save/restore（`buf` 保存）。
- **libgo**：每 Task 独立栈，无需 save/restore，切换更快；栈内存 = 协程数 × 栈大小。guard page 捕获栈溢出。
- **libco**：独立栈 + 栈缓存池（销毁的栈进池、新协程优先复用），兼顾切换零拷贝与分配开销；IO 靠 hook 零改动。

---

## 二、上下文切换（最核心）

### 2.1 coost：手写汇编 context

**文件**：`coost/src/co/context/context.S`（及各架构变体）

核心是 `tb_context_t`（`uint64_t` 数组，保存寄存器组）+ 两个函数：

```c
// 创建上下文：绑定栈顶 + 入口函数
tb_context_t tb_context_make(void* stack_top, size_t stack_size, void (*fn)(tb_context_from_t));

// 切换：从 ctx_a 跳到 ctx_b，返回时填充 from
tb_context_from_t tb_context_jump(tb_context_t to, void* priv);
```

**切换流程**（coost `Sched::resume`）：
```
resume(co):
  if (co->ctx == null) {                    // 新建协程
      co->ctx = tb_context_make(stack_top, size, main_func);
      from = tb_context_jump(co->ctx, _main_co);  // 跳进协程，main_co 为返回目标
  } else {                                   // 恢复挂起协程
      from = tb_context_jump(co->ctx, _main_co);  // 跳回挂起点
  }
  if (from.priv) {                           // 协程内调用了 yield
      _running->ctx = from.ctx;              // 更新协程的"返回地址"
  } else {                                   // 协程结束
      free_coroutine(_running);
  }
```

**yield**（`Sched::yield`）：
```c
from = tb_context_jump(_main_co->ctx, _running);  // 协程 → 主上下文
((Coroutine*)from.priv)->ctx = from.ctx;          // 更新主上下文记录
```

关键技巧：**`_main_co` 是每个 Sched 的"主上下文"**，所有协程的挂起/恢复都通过它中转。`from.priv` 携带当前协程指针，用于区分"yield 返回"与"协程结束"。

### 2.2 libgo：boost.context fcontext

**文件**：`libgo/libgo/context/fcontext.cpp` + `make_arm64_aapcs_elf_gas.S`

```cpp
// Context 构造：分配栈 + 创建 fcontext
Context(fn_t fn, intptr_t vp, size_t stackSize) {
    stack_ = StackTraits::MallocFunc()(stackSize_);          // 默认 valloc
    ctx_ = libgo_make_fcontext(stack_ + stackSize_, stackSize_, fn_);
    // guard page 保护栈底
    if (protectPage && StackTraits::ProtectStack(stack_, stackSize_, protectPage))
        protectPage_ = protectPage;
}

void SwapIn()  { libgo_jump_fcontext(&GetTlsContext(), ctx_, vp_); }  // 进入协程
void SwapOut() { libgo_jump_fcontext(&ctx_, GetTlsContext(), 0); }    // 挂起协程
```

**TLS 主上下文**：`GetTlsContext()` 返回 `thread_local fcontext_t`，每个线程一个，替代 coost 的 `_main_co`。

**Task 入口**：`Task::StaticRun(intptr_t vp)` 是 fcontext 的入口，通过 vp 拿到 Task 指针，调用 `Task::Run()`。

### 2.3 架构差异总结

| | coost | libgo |
|---|---|---|
| 主上下文存储 | Sched 成员 `_main_co` | thread_local TLS |
| 栈分配 | 池化复用 + save/restore buf | 每 Task 独立 valloc |
| guard page | 无（靠栈池大小约束） | 有（捕获溢出） |
| 汇编来源 | 自研 | boost.context 移植 |

---

## 三、调度器设计

### 3.1 coost：epoll 驱动的事件循环

**核心结构**（`sched.h`）：
```cpp
struct Sched {
    TaskManager _task_mgr;     // new_tasks + ready_tasks（mutex 保护）
    TimerManager _timer_mgr;   // multimap<到期ms, Coroutine*>
    Epoll* _epoll;             // 事件循环驱动
    Coroutine* _running;       // 当前协程
    Coroutine* _main_co;       // 主上下文
    Stack* _stack;             // 栈池（g_stack_num 个）
    uint32 _wait_ms;           // epoll wait 超时
};
```

**loop() 主循环**：
```cpp
while (!_stopped) {
    _epoll->wait(_wait_ms);          // ① 等 IO 事件（_wait_ms = 最近定时器到期时间）
    _epoll->handle_events();         //    触发回调 → add_ready_task

    _task_mgr.get_all_tasks(...);    // ② 取出 new + ready
    for (co : new)   resume(new_coroutine(co));
    for (co : ready) resume(co);

    if (g_sched_num > 1) steal_tasks();  // ③ 从其他 Sched 偷

    _wait_ms = _timer_mgr.check_timeout(_ready_tasks);  // ④ 定时器到期
    for (co : timedout) resume(co);
}
```

**要点**：
- 单线程内**不主动让出**，协程只在 yield/IO/定时器时挂起
- epoll wait 的超时由最近定时器决定，空闲时阻塞在 epoll
- 多核时每个 Sched 独立 loop，steal 是**随机选一个其他 Sched 偷一半 new_tasks**

### 3.2 libgo：Scheduler + Processer + Dispatcher

**三层结构**：
```
Scheduler（全局单例）
  ├── processers_ : Deque<Processer*>    // N 个执行器
  ├── dispatchThread_                      // 负载均衡线程
  └── timer_                               // 定时器

Processer（每线程一个，对应 coost 的 Sched）
  ├── runnableQueue_  : TSQueue<Task>      // 就绪队列（侵入式链表）
  ├── waitQueue_      : TSQueue<Task>      // 挂起队列
  ├── newQueue_       : TSQueue<Task>      // 新任务队列
  ├── gcQueue_        : TSQueue<Task>      // 待回收
  └── cv_ / waiting_                       // 无任务时条件变量等待
```

**Processer::Process() 主循环**：
```cpp
while (!scheduler_->IsStop()) {
    runnableQueue_.front(runningTask_);
    if (!runningTask_) {
        if (AddNewTasks()) ...        // newQueue → runnableQueue
        if (!runningTask_) {
            WaitCondition();          // 真正阻塞（无任务时）
            continue;
        }
    }
    addNewQuota_ = 1;
    while (runningTask_) {
        runningTask_->SwapIn();       // 切换进协程
        switch (state_) {
            case runnable: ...        // yield：重新入队或取 next
            case block:   ...        // 挂起：runningTask_ = nextTask_
            case done:    ...        // 结束：GC + rethrow exception
        }
    }
}
```

**DispatcherThread（libgo 独有）**：
```
1. 计算各 Processer 负载（RunnableSize）
2. 高负载 P 的协程 steal 给空载 P
3. 检测阻塞 P（单协程运行超 cycle_timeout_us）→ steal 走其协程
```

**要点**：
- **无 IO 事件循环**——libgo 靠 hook 层把阻塞 IO 转成协程挂起，Processer 纯粹是协程队列调度
- **work stealing 更主动**：Dispatcher 线程定期均衡，而非 coost 的随机偷
- **addNewQuota_**：每轮只加有限新协程，防止"协程创建协程"死循环

### 3.3 调度模型对比

| | coost | libgo |
|---|---|---|
| 驱动源 | epoll 事件循环 | 纯队列 + 条件变量 |
| 空闲行为 | epoll wait 阻塞 | cv_.wait 阻塞 |
| 多核均衡 | 随机 steal | Dispatcher 主动 LoadBalance |
| 阻塞检测 | 无（协程必须主动 yield） | Mark + cycle_timeout 检测"伪阻塞" |
| 异常处理 | 协程内未捕获异常直接终止 | `eptr_` 保存，done 时 rethrow |

---

## 四、协程生命周期

### 4.1 创建

**coost**：
```cpp
go([]{ ... });                          // go(once_closure)
void go(once_closure&& c) {
    g_mod->add_task(c._p);              // 随机选 Sched 加入 new_tasks
}
// Sched::new_coroutine(c) 分配 Coroutine 对象，id 从 IdGen 取
// resume 时首次 tb_context_make 创建上下文
```

**libgo**：
```cpp
go - []{ ... };                         // 运算符链
__go(file, line) - lambda {
    scheduler_->CreateTask(f, opt_);    // 加入 Processer 的 newQueue
}
// Task 构造：分配 Context（立即 valloc 栈 + make_fcontext）
```

### 4.2 挂起（yield / sleep / IO）

**coost yield**：
```cpp
void yield() { g_sched->yield(); }
// Sched::yield → tb_context_jump(_main_co->ctx, _running)
```

**libgo yield**：
```cpp
#define co_yield Processer::StaticCoYield()
// → proc->CoYield() → tk->SwapOut() → libgo_jump_fcontext(&ctx_, tls, 0)
```

**挂起态管理**：

| | coost | libgo |
|---|---|---|
| 挂起标记 | 隐式（协程不在 _running） | `TaskState::block` 显式状态机 |
| 挂起队列 | 无独立队列（靠 epoll/timer/wtx 各自管理） | `waitQueue_` 统一管理 |
| 恢复入口 | `add_ready_task` → loop 中 resume | `Wakeup` → `runnableQueue_.push` |

### 4.3 恢复

**coost**：`resume(co)` → `Sched::resume` → `tb_context_jump(co->ctx, _main_co)`
**libgo**：`Processer::Process` 循环中 `SwapIn()` → `libgo_jump_fcontext(&tls, ctx_, vp_)`

### 4.4 销毁

**coost**：协程函数返回 → `main_func` 中 `tb_context_jump(ctx, 0)`（priv=0 表示结束）→ `free_coroutine`（归还 id + 释放 Coroutine 对象；栈归还池）
**libgo**：`state_ = done` → `runnableQueue_.erase` → `gcQueue_.push` → 引用计数归零时 `~Task` 释放栈

---

## 五、栈管理（通用库的关键决策）

### 5.1 coost 栈池

```cpp
uint32 g_stack_num = 8;       // 每个 Sched 8 个栈
uint32 g_stack_size = 1MB;    // 每个栈 1MB

// Sched 构造时一次性分配
_stack = zalloc(g_stack_num * sizeof(Stack));

// resume 时取栈
Stack* s = get_stack(co->id);   // co_id & (g_stack_num - 1) 哈希取模
if (s->p == nullptr) {          // 栈未分配
    s->p = valloc(g_stack_size);
    s->top = s->p + g_stack_size;
    s->co = co;                 // 绑定当前协程
}

// 协程切换时 save/restore
if (s->co != co) {
    save_stack(s->co, s);      // 把旧协程栈内容拷到 co->buf
    restore_stack(co, s);       // 把 co->buf 拷回栈
    s->co = co;
}
```

**代价**：每次切换协程都要 memcpy 栈数据（`buf` 保存）。**收益**：N 个协程只需 8 个物理栈，极大节省内存。

### 5.2 libgo 每 Task 独立栈

```cpp
Task(fn, stack_size):
    ctx_(fn, vp, stack_size)   // Context 构造内 valloc + make_fcontext
    // 析构时 vfree
```

无 save/restore，切换零拷贝。但协程数 = 栈数，内存 = 协程数 × 栈大小。

### 5.3 libco 独立栈 + 栈缓存池

```c
// co_create 时
co = malloc(sizeof(co_t));
co->stack = co_stack_cache_alloc(size);   // 优先从缓存池拿，池空才 mmap
// 协程销毁时
co_stack_cache_free(co->stack);           // 进缓存池而非 munmap
```

**切换零拷贝 + 分配走池**，两种收益兼得。栈大小默认 64KB（比 libgo 的 1MB 小得多）。

### 5.4 对 yytools 的最终结论（通用库定位）

yytools 是**跨平台通用基础组件**（嵌入式 + 桌面），不是嵌入式专用，因此**采纳 libco 方案**：

- **每协程独立栈**：切换零拷贝，无 save/restore 开销；调试栈信息完整（桌面调试器友好）
- **栈缓存池**：协程销毁时栈进池，新协程优先复用，避免高频创建/销毁的 mmap 抖动
- **栈大小可配**：默认 64KB（嵌入式可调到 4-16KB，桌面可调到 1MB）
- **guard page 保护**：栈底 mprotect 不可读，栈溢出触发 SIGSEGV 而非静默踩内存

这样嵌入式（内存敏感）与桌面（调试友好）场景代码路径统一，无需"大协程走独立栈"的分支逻辑。

---

## 六、同步原语

### 6.1 coost 的 PImpl + 引用计数模式

所有原语（mutex/event/wait_group/pool）统一模式：
```cpp
struct mutex_impl {
    _mutex _m;            // 底层系统锁（保护 _wq）
    co::clist _wq;        // 等待队列（存 Coroutine*）
    uint32 _refn;         // 引用计数（支持拷贝语义）
    uint32 _lock;         // 协程锁标志
};

// 协程内 lock：try_lock 失败 → _wq.push(running) → yield
// 非协程 lock：退化为 std::mutex + condition_variable
```

**关键技巧**：
- `offsetof(Coroutine, wtx) == offsetof(Waitx, co)` —— Coroutine 前几个字节恰好是 Waitx，直接复用协程对象做等待节点，零分配
- 超时等待：分配独立 Waitx（`co::alloc`），超时后 CAS state 0→2 标记"已超时"，notify 时跳过

### 6.2 libgo 的挂起/唤醒机制

```cpp
SuspendEntry Suspend() {
    tk->state_ = block;
    uint64_t id = ++suspendId_;            // 挂起代次
    runnableQueue_.erase(tk);              // 从就绪队列移除
    waitQueue_.push(tk);                   // 进入等待队列
    return {WeakPtr<Task>(tk), id};
}

bool Wakeup(entry) {
    if (entry.id_ != TaskRefSuspendId(tk)) return false;  // 代次校验防 ABA
    waitQueue_.erase(tk);
    runnableQueue_.push(tk);               // 回到就绪队列
}
```

**SuspendEntry 代次机制**：每次挂起递增 `suspendId_`，唤醒时校验代次匹配，避免"超时回调唤醒已重新挂起的协程"的 ABA 问题。coost 用 `has_timer` + `wtx` state CAS 实现等价语义。

### 6.3 co_mutex（libgo）

```cpp
typedef libgo::Mutex CoMutex;   // 基于 routine_sync::Mutex
// 内部同样用 Suspend/Resume 机制，协程内 lock 即挂起
```

---

## 七、定时器

### 7.1 coost

```cpp
// Sched 持有
multimap<int64, Coroutine*> _timer;   // 到期ms → 协程

// add_timer
timer_id_t add_timer(ms, co) {
    return _timer.emplace_hint(_it, mono_time.ms() + ms, co);
}

// loop 中检查
uint32 check_timeout(res) {
    for (it = begin; it != end; ++it) {
        if (it->first > now_ms) break;
        if (!co->wtx) res.push_back(co);           // 无同步原语，直接恢复
        else if (CAS(w->state, 0, 2)) res.push_back(co);  // 有超时等待，CAS 标记
    }
    erase 已处理的;
    return 下一个到期时间（用于 epoll wait 超时）;
}
```

### 7.2 libgo

```cpp
// RoutineSyncTimer，独立或内嵌
// Suspend(duration) 内部：
tk->schedTimer_->schedule(tk->suspendTimerId_, timepoint, [entry]{ Wakeup(entry); });
```

### 7.3 libco 哈希时间轮

libco 用 **hashed timing wheel**（分层时间轮），不是 multimap：
- 插入 O(1)，到期扫描 O(1)/轮（只扫当前槽）
- 百万级定时器时内存和 CPU 都远优于 multimap 的 O(log n) + 全量遍历

### 7.4 对 yytools 的结论

通用库定时器数量不可控（桌面应用可能有大量 UI 定时器），**采纳 libco 的哈希时间轮**，O(1) 插入/扫描比 multimap 更适合大规模定时器场景。

---

## 八、网络 IO 集成（最大架构分歧）

### 8.1 coost：显式注册

```cpp
// 协程内
add_io_event(fd, ev_read);    // 注册到 epoll
// IO 就绪时 epoll 回调 → add_ready_task(co)
del_io_event(fd);             // 注销
```

**特点**：用户需手动管理 IO 事件生命周期，代码侵入性强，但行为透明可控。

### 8.2 libgo：hook 拦截

```cpp
// hook.h 声明所有 libc 函数指针
extern connect_t connect_f;
extern read_t read_f;
extern recv_t recv_f;
extern sleep_t sleep_f;
// ... pipe/socket/accept/poll/select/epoll_wait 全拦截

// initHook() 用 dlopen/dlsym 或链接时符号替换
// connect 未就绪 → Suspend + 注册 epoll → 返回 EAGAIN
// read 返回 EAGAIN → Suspend + 注册 epoll
// sleep/usleep/nanosleep → Suspend + 定时器
```

**特点**：用户代码**零改动**——普通 `connect/read/sleep` 调用自动协程化。但：
- 需要符号级 hook（`LD_PRELOAD` 或链接顺序技巧），部署复杂
- 拦截所有线程还是仅协程线程需精细控制
- 与其他库（如 asio）共存时易冲突

### 8.3 libco：hook 的工程化版本

libgo 的 hook 是原型，libco 是生产级：
- **仅 hook 协程线程内的调用**：`co_is_in_coro()` 判空，非协程线程走原生 libc
- **hook 粒度可控**：`co_enable_hook_syscall()` 运行时全局开关，而非编译期硬编码
- **hook 覆盖系统调用清单明确**：read/write/connect/send/recv/accept/epoll_wait/sleep/nanosleep 等约 20 个

### 8.4 libco 的 co_poll 抽象（比 coost 裸注册更好）

libco 不直接暴露 epoll，而是封装成 `co_poll(co_event ev[], int timeout)`：
```c
struct co_event { co_t* co; int fd; short events; };
co_poll(events, nev, timeout_ms);  // 挂起当前协程，等 fd 就绪或超时
```
- 一次注册多个 fd 就绪等待，语义清晰
- 超时天然支持（timeout 参数），不用 coost 的"add_timer + yield + timeout() 三步"
- 比 coost 的 `add_io_event` + `del_io_event` 手动管理更简洁

### 8.5 对 yytools 的结论

- **默认显式注册**：`co_poll` 语义（一次注册多 fd、天然超时），但实现走显式注册而非 hook——透明可控，QNX 无部署风险
- **hook 可选增强**：运行时开关 + `co_is_in_coro()` 线程判空（抄 libco 工程化设计），桌面场景可开（零改动改造存量同步代码），嵌入式/与第三方库共存时关
- **不做编译期硬拦截**（libgo 风格）：QNX 的 libc 链接模型与 glibc 不同，dlsym 符号插桩不可靠，hook 可能静默失效（"协程化没生效、还是阻塞"），这种 bug 极难排查

---

## 九、其他值得借鉴的细节

### 9.1 coost 的 `on_stack`

```cpp
bool on_stack(const void* p) {
    Stack* s = get_stack(_running->id);
    return s->p <= (char*)p && (char*)p < s->top;
}
```
用于判断指针是否在当前协程栈上——实现**协程局部存储**（CLS）的基础。

### 9.2 libgo 的协程局部存储

```cpp
// co_local_storage.h
#define CLS(type, ...)   // 线程本地 + 协程切换时保存/恢复
#define CLS_REF(type)
```
协程切换时把 TLS 数据存到 Task 的 Anys 容器，恢复时还原。

### 9.3 异常处理

coost：协程内未捕获异常 → 协程静默终止（`main_func` 直接 return）。**libgo 更好**：`eptr_` 保存异常指针，done 时 rethrow，让创建者感知失败。**自研库应采纳 libgo 方案**。

### 9.4 libgo 的 `addNewQuota_` 防死循环

每轮调度只允许加 1 个新协程（`addNewQuota_ = 1`），防止"协程 A 创建协程 B，B 又创建 A"的无限新建。coost/libco 均无此保护，**自研库必须采纳**。

### 9.5 coost 的 `once_closure` 零分配

```cpp
static_assert(std::is_trivially_destructible_v<once_closure>);
g_mod->add_task(c._p);   // 直接传 _p，无堆分配
```
闭包为平凡可析构，`go(closure)` 无需分配。libgo 用 `std::function`（有堆分配）。

### 9.6 libco 的 guard page

协程栈底 mprotect 不可读，栈溢出触发 SIGSEGV 而非静默踩内存；配合 `co_info()` 打印协程栈信息，调试友好。**自研库必须采纳**。

---

## 十、嵌入式场景：协程值不值得上

### 10.1 性能收益的真实来源

协程上下文切换约 5-20ns（汇编级），vs 线程切换约 1-3μs（含内核态）。但嵌入式协程的真实收益**不是切换速度**，而是：

1. **消除阻塞开销**：传统线程等 IO/定时器时阻塞，协程让出 CPU 继续跑别的逻辑。对单核 MCU/小 CPU，这是"CPU 利用率"的提升，不是单次操作变快
2. **省内存**：线程栈 4-8KB/个，协程栈 512B-1KB/个（栈池方案更低）。资源受限设备上能多承载几十倍并发任务
3. **消除回调地狱**：异步逻辑代码结构线性化，调试栈清晰

**反面**：如果任务是"中断驱动 + 状态机"或纯轮询，协程几乎没有性能收益——状态机本来就是"手动协程"。

### 10.2 代码风格风险（真实存在）

| 风险点 | 表现 | 缓解 |
|--------|------|------|
| 隐式挂起 | 函数内某行可能让出，执行流不连续 | 严格约定"协程函数内禁止持锁跨挂起点" |
| 栈生命周期 | 局部变量跨挂起后失效（协程切换栈被复用） | 协程内局部变量必须放协程栈，不能依赖调用者栈 |
| 重入/ABA | 超时回调唤醒已重新挂起的协程 | 挂起代次校验（libgo 的 SuspendEntry 方案） |
| 调试困难 | 挂起点打断单步调试 | 调试器支持有限，需靠日志 |

传统代码的确定性（线性执行、局部变量生命周期清晰）在嵌入式"出了问题要现场抓 bug"的场景是实打实的优势。

### 10.3 决策标准

**值得上**：
- 网络/通信密集型（多路 socket、协议解析）——回调嵌套 3 层以上时收益明显
- 单 CPU 要承载大量并发任务（传感器采集 + 协议栈 + UI + 日志）
- 已有线程方案因内存/上下文切换抖动不达标

**不值得上**：
- 纯中断驱动、轮询型任务
- 协程数量少（<10）、无复杂异步逻辑
- 团队对协程不熟、代码 review 能力不足——**出错成本 > 性能收益**

**一句话**：协程解决的是"异步逻辑的代码组织问题"，不是"计算性能问题"。没有多路异步并发的真实痛点，别为了协程而协程。

---

## 十一、平台部署结论（Android / QNX / Linux ARM）

### 11.1 直接编译使用可行性

| 库 | IO 方式 | Android arm64 | QNX aarch64 | Linux ARM |
|---|---|---|---|---|
| **coost** | 显式注册（`add_io_event`），无 hook | ✅ 已实测全过 | ✅ 无 hook 依赖，风险最低 | ✅ 有 arm64/arm 汇编 |
| libgo | hook 拦截 libc | ⚠️ 可用但 bionic 符号行为差异 | ❌ **高风险**：QNX 动态链接模型与 glibc 不同，dlsym 符号插桩不可靠 | ✅ 可用 |
| libco | hook 符号插桩 | ⚠️ 可用 | ❌ **高风险**：LD_PRELOAD 式拦截针对 glibc/musl，QNX libc 不适配 | ✅ 可用 |

**QNX 是分水岭**：libgo/libco 的 hook 层依赖 glibc/musl 的动态符号插桩机制，QNX 的 libc 链接模型不同，hook 可能静默失效（表现为"协程化没生效、还是阻塞"），这种 bug 极难排查。coost 的显式注册与 libc 无关，QNX 上行为确定。

### 11.2 短期方案：直接编译 coost

三平台（Android/QNX/Linux ARM）**直接用 coost**，或 vendor 进 yytools：
- Android：NDK r27d + android-21 已验证（unitest + 协程专项全过）
- QNX：用现有 `qnx-aarch64.toolchain.cmake`，需验证三点——① `context.S` 用 QCC 汇编编译（QCC 基于 clang，GNU AS 语法兼容）；② CMake 的 `Threads::Threads` + `dl` 在 QNX 链接正常；③ epoll 后端（QNX 7.x 支持 epoll，libyynet 已验证过）
- Linux ARM：arm64/arm 汇编齐备，直接编

### 11.3 长期方案：yytools 自研协程组件

以 coost 的架构为骨架（无 hook 显式注册 + 多 Sched steal），吸收 libco 的 `co_poll` 语义、哈希时间轮、栈缓存池、guard page，加上 libgo 的挂起代次/防死循环配额/异常 rethrow——这样 yytools 协程组件在四平台（含 Win）行为一致，QNX 上无部署风险。

---

## 十二、yytools 协程库设计建议

### 12.1 推荐架构

```
libyycoro/
├── context/          # 自研汇编（或直接移植 boost.context）
│   ├── context.S     # x86/x64/arm/arm64
│   └── context.h
├── scheduler/
│   ├── scheduler.h   # 全局管理器（创建/销毁/统计）
│   ├── processer.h   # 每线程执行器（借鉴 libgo Processer）
│   └── dispatcher.h  # 可选：负载均衡线程（借鉴 libgo Dispatcher）
├── task/
│   └── task.h        # 协程对象（借鉴 libgo Task + coost Coroutine 混合）
├── sync/
│   ├── co_mutex.h    # 协程互斥锁
│   ├── co_event.h    # 事件
│   └── co_wait_group.h
├── timer/
│   └── timer.h       # 哈希时间轮（借鉴 libco）
├── netio/
│   ├── co_poll.h     # 显式 IO 注册（默认，libco 语义）
│   └── hook.h        # 可选 hook 层（默认关，libco 工程化设计）
└── pool/
    └── stack_cache.h # 栈缓存池（借鉴 libco，独立栈 + 池化分配）
```

### 12.2 关键决策点（通用库定位）

| 决策 | 推荐 | 理由 |
|------|------|------|
| 上下文实现 | 移植 boost.context | 成熟、跨平台、已验证；自研汇编仅作为学习 |
| 栈管理 | 独立栈 + 栈缓存池（libco 方案） | 切换零拷贝 + 分配走池，嵌入式/桌面代码路径统一 |
| 调度模型 | Processer 队列 + 可选 Dispatcher | 比 coost 纯 epoll 更灵活，比 libgo 少一个 hook 依赖 |
| IO 集成 | co_poll 显式注册默认 + hook 可选 | 透明可控，QNX 无部署风险；hook 抄 libco 工程化（运行时开关 + 线程判空） |
| 定时器 | 哈希时间轮（libco） | O(1) 插入/扫描，适合大规模定时器 |
| 同步原语 | co_mutex/event/wait_group + chan | 覆盖主要场景 |
| 异常处理 | eptr_ + done 时 rethrow | 采纳 libgo 方案 |
| 防死循环 | addNewQuota | 采纳 libgo 方案 |
| guard page | 栈底 mprotect | 采纳 libco 方案，栈溢出捕获 |
| 协程局部存储 | 基于 on_stack + TLS 保存 | 借鉴两者 |
| API 风格 | libgo 运算符链 | C++ 库自然风格，与 yytools 现有组件一致 |

### 12.3 API 风格建议

采用 **libgo 的运算符链**风格（更符合 C++ 习惯）：
```cpp
go - []{ ... };                        // 创建协程
go_stack(64 * 1024) - []{ ... };       // 指定栈大小
go_sched(&my_sched) - []{ ... };       // 指定调度器

co_yield;                              // 让出
co_sleep(100);                         // 协程内 sleep
co_wait(event);                        // 等事件
```

对比 coost 的函数式 API（`go(closure)`、`yield()`、`sleep(ms)`），运算符链在链式配置时更优雅。

### 12.4 测试策略（基于本次验证经验）

- **Linux x86_64**：全量单元测试 + 集成测试（coost 验证：unitest + co/os/tcp 全过）
- **Android arm64**：NDK r27d 交叉编译 + adb 设备实测（coost 验证：unitest + 协程专项全过）
- **QNX aarch64**：至少验证编译通过（QCC 汇编兼容性 + 链接正常），无运行时验证条件
- **栈溢出测试**：guard page 捕获（libco 方案）
- **ABA 测试**：挂起代次校验（libgo SuspendEntry 方案）
- **多核 steal 测试**：多 Sched 协程迁移正确性

---

## 附录：三库协程切换性能基准

三库均提供 benchmark（`coost/benchmark/`、`libgo/test/bench/`），含 context switch 速度测试。建议自研库实现后跑同等基准对比：
- 上下文切换：< 10ns/次（空转 yield）
- 栈切换（含 save/restore）：coost 栈池在大协程数下反而更快（避免 mmap）
- 创建开销：libgo 独立栈创建更慢（valloc），coost 栈池创建更快（复用），libco 栈缓存池居中（池命中零 mmap）

---

*文档基于源码静态分析，未做运行时性能实测。实现时建议以三库源码为直接参考。*
