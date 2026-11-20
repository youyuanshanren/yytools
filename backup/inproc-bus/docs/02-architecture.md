# 02 · 总体架构

## 组件图

```
┌─────────────────────────────── 进程 ───────────────────────────────┐
│                                                                    │
│  Module A (线程A)          Module B (线程B)         Module C (线程C) │
│  ┌──────────────┐         ┌──────────────┐        ┌──────────────┐ │
│  │ Executor     │         │ Executor     │        │ Executor     │ │
│  │ (任务队列+   │         │              │        │              │ │
│  │  单工作线程) │         │              │        │              │ │
│  └──▲───────┬───┘         └──▲───────┬───┘        └──▲───────────┘ │
│     │input  │output          │input  │output          │input        │
│  Subscriber<T> Publisher<T>  ...     ...             ...           │
│     │           │                                                  │
│  ═══╪═══════════╪═══════════════════════════════════════════════   │
│     ▼           ▼                                                  │
│  ┌──────────────────────── Bus（总线）─────────────────────────┐   │
│  │  topic → [subscriber...] 路由表 (shared_mutex 保护)          │   │
│  │  publish(topic, Sample)：查表 → 逐个投递（锁外执行）          │   │
│  └──────────────────────────────────────────────────────────────┘   │
│                                                                    │
│  Sample = { shared_ptr<const void> data, type_index type, seq, ts }│
│  —— 数据本体只在堆上有一份，Sample 拷贝只是引用计数 +1              │
└────────────────────────────────────────────────────────────────────┘
```

图中 Module 只是典型用法：**模块层是可选的**，任何组件（监控、日志、界面、桥接等）
都可以不继承 Module，直接用端点层的 Publisher/Subscriber 接入总线。

## 分层职责

| 层 | 组件 | 职责 | 文件 |
|----|------|------|------|
| 数据层 | `Sample` | 类型擦除的共享指针信封：携带数据指针 + 类型信息 + 元数据 | `include/ipb/sample.hpp` |
| 路由层 | `Bus` | topic 注册表、发布路由、订阅生命周期管理 | `bus.hpp/.cpp` |
| 端点层 | `Publisher<T>` / `Subscriber<T>` | 类型安全的发布/订阅句柄，RAII | `publisher.hpp` / `subscriber.hpp` |
| 执行层 | `Executor` | 有界任务队列 + 单工作线程，溢出策略 | `executor.hpp/.cpp` |
| 模块层（可选，示例级） | `Module` | 便捷封装，算法模块常用：输入=订阅→本模块 Executor；输出=Publisher；核心 pub/sub 不依赖本层 | `examples/module.hpp/.cpp` |

## 一次发布的完整路径

```
Publisher<Frame>::publish(shared_ptr<const Frame>)
  → Sample::wrap<Frame>(ptr)          // 类型擦除：ptr 转 shared_ptr<const void>，记录 typeid(Frame)
  → Bus::publish("frame", sample)
      1. shared_lock 查路由表，拷贝该 topic 的订阅者列表（weak_ptr）
      2. 解锁                                  ← 关键：投递在锁外，允许回调内再发布/订阅
      3. 对每个订阅者：
         - Inline 模式：直接在发布线程调用 deliver(sample)
         - Queued 模式：sample 入订阅方 Executor 队列（只拷贝信封，不拷贝数据）
  → Subscriber<Frame>::deliver
      1. sample.as<Frame>() 校验 type_index，不符则丢弃并计数
      2. static_pointer_cast 还原 shared_ptr<const Frame>
      3. 回调业务函数（Queued 模式下在订阅方 Executor 线程执行）
```

**零拷贝保证**：整条路径上只有 `Sample` 信封（约 40 字节）在拷贝，数据本体自始至终一份，
靠 `shared_ptr` 引用计数管理生命周期，最后一个使用者释放时自动析构。

## 关键设计决策

| 决策 | 选择 | 理由 | 备选与否决原因 |
|------|------|------|----------------|
| 类型擦除 | `shared_ptr<const void>` + `type_index` | 零额外分配、可精确校验类型、可还原 shared_ptr | `std::any`：多一层封装且 any_cast 语义受限；裸 `void*`：无生命周期管理；公共基类 `IData`：侵入数据类型 |
| 数据可变性 | 只传 `shared_ptr<const T>` | 多订阅者并发读同一块内存，const 保证无数据竞争 | 可变共享：需要每订阅者深拷贝或 COW，违背零拷贝初衷（见 03 文档"可变数据"节） |
| 路由表锁 | `std::shared_mutex`，投递在锁外 | 发布高频读多写少；锁外投递避免回调再入死锁 | 全程持锁：回调里 publish/unsubscribe 会死锁或阻塞所有发布 |
| 模块线程模型 | 每模块一个 Executor（单线程） | 算法回调天然串行，模块内无需加锁；模块间并行 | 全局线程池：回调可能并发进入同一模块，算法代码要自己保线程安全 |
| 订阅队列 | 有界 + DropOldest 默认 | 实时流场景宁可丢旧帧不可阻塞上游 | 无界队列：下游卡死会拖垮全进程内存 |
| 订阅句柄 | `weak_ptr` 存路由表 + RAII 句柄 | 订阅者析构自动失效，发布端无需感知 | 裸指针：悬垂风险 |

## 生命周期与停止顺序

1. `Module::stop()`：先注销全部输入订阅（不再有新任务入队）→ `onStop()` → Executor 排空剩余任务后退出线程；
2. `Bus::stop()`：清空路由表；此后 publish 为无操作（返回丢弃计数）；
3. 析构顺序约束：**Bus 必须比所有 Publisher/Subscriber/Module 活得久**（ demo 中 Bus 在 main 栈最外层，天然满足）。

## 扩展预留（不在本期实现）

- topic 通配符 / 前缀匹配：路由表换成 trie 即可，端点接口不变；
- 共享线程池 Executor：多个轻模块共用 N 线程，`Module` 构造可注入外部 Executor；
- 与 zenoh 桥接：写一个 BridgeModule，订阅进程内 topic 后序列化发 zenoh，反向亦然——类型擦除的 Sample 是唯一需要序列化的边界；
- 统计/追踪：Bus 已有 publish/deliver/drop 计数，可扩展每 topic 延迟直方图。