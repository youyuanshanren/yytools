# 04 · 线程模型与背压

## 两种投递模式

| 模式 | 回调执行线程 | 适用 |
|------|--------------|------|
| `Inline` | 发布者线程（publish 调用内同步执行） | 轻量观测、日志、同线程流水线；延迟最低 |
| `Queued` | 订阅方 Executor 的工作线程 | 算法模块（默认）；发布与计算解耦，模块间并行 |

`Subscriber<T>` 构造时不传 Executor 即 Inline；传入 `Executor&` 即 Queued。
`Module::input<T>()` 自动使用本模块 Executor，因此**同一模块的所有输入回调串行执行**，
算法代码不需要任何锁；不同模块之间完全并行。

## 发布路径的锁策略

```cpp
void Bus::publish(topic, sample) {
    std::vector<std::weak_ptr<SubscriptionBase>> targets;
    { std::shared_lock lk(mutex_);  targets = 查表拷贝; }   // 读锁，只拷句柄
    for (auto& w : targets)
        if (auto s = w.lock()) s->deliver(sample);          // 锁外投递
}
```

- 读多写少 → `shared_mutex`，多个发布者可并发查表；
- **锁外投递**是硬规则：回调内可以再 publish（级联流水线）、可以 unsubscribe、可以创建新订阅，
  都不会死锁；
- 代价：投递瞬间订阅者列表是快照，刚注销的订阅可能再收到最多一条在途样本
  （`deliver` 内检查 `active` 标志兜底；Queued 模式下 Executor 已 stop 则 post 失败丢弃）。

## Executor：有界队列 + 单工作线程

```
post(task) ──▶ [ mutex + condvar + deque<Task> ] ──▶ worker 线程逐个执行
                     capacity（默认 1024）
```

溢出策略（构造时选择）：

| 策略 | 行为 | 场景 |
|------|------|------|
| `DropOldest`（默认） | 队满丢最旧任务，dropped 计数 +1 | 实时流：宁丢旧帧不阻塞上游 |
| `DropNewest` | 队满拒收新任务 | 保序且旧数据更有价值 |
| `Block` | post 阻塞直到有空位 | 离线批处理，不允许丢数据 |

**Block 的死锁警告**：若模块回调内向自己的 Executor post（自驱动循环）且队列满，
Block 会自己等自己 → 死锁。自驱动场景必须用 Drop* 策略或无界语义（容量给大）。
文档与代码注释均标注此约束。

停止语义：`stop()` 置 closed → 唤醒 worker → **排空剩余任务**后线程退出；
stop 之后 post 一律失败返回 false。析构自动 stop。
析构路径使用 `stop(false)`：**丢弃**未执行任务，因为此时派生类成员已析构，
继续执行捕获 `this` 的回调就是 UAF；需要处理尾帧时必须显式 `stop()`。

回调异常在投递边界被捕获并计入 `Bus::Stats::callback_errors` / `Executor::failed()`，
不会穿出 `publish()`，也不会终止 worker 线程。

## 背压全景

```
Source ──publish──▶ [Gain 队列 1024] ──▶ Gain ──publish──▶ [Stats 队列 1024] ──▶ Stats
```

- 下游慢 → 下游队列满 → 按策略丢弃（默认丢最旧），**上游永不被拖住**（Drop* 模式）；
- 每个 Executor 暴露 `pending()` / `dropped()`，Bus 暴露发布/投递/无订阅者丢弃计数，
  可接监控模块做运行时观测；
- 数据生命周期与队列解耦：被丢弃的 Sample 析构即释放引用，不会泄漏。

## 线程清单（demo 为例）

| 线程 | 执行内容 |
|------|----------|
| main | 组装、start/stop、等待 |
| Source-worker | 生成帧 + publish（Inline 投递到下游队列，微秒级） |
| Gain-worker | onFrame 变换 + publish |
| Stats-worker | onFrame 统计 + publish |
| Sink-worker / Monitor-worker | 打印/校验 |

publish 本身只做"查表 + 入队"，重计算全部在订阅方线程，发布者线程占用极小。

## 内存序与可见性

- 数据可见性由 Executor 队列的 mutex（happens-before）保证：发布线程写数据 → 锁内入队 →
  worker 锁内出队 → 读数据，无需额外 fence；
- Inline 模式回调与发布同线程，天然有序；
- `shared_ptr` 控制块引用计数为原子操作，跨线程增减安全；
- `active`、计数器用 `std::atomic`。