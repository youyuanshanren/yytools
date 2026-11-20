# 03 · 类型擦除与零拷贝设计

## 问题

总线要转发任意类型的数据（帧、特征、状态、自定义结构体……），但总线代码不能依赖这些类型。
同时数据必须以共享指针传递，避免拷贝。这就是"用标准接口弱化类型"的核心。

## 方案：Sample = 共享指针信封 + 运行时类型标签

```cpp
class Sample {
    std::shared_ptr<const void> data_;   // 数据本体（擦除类型）
    std::type_index type_;               // 原始类型标签 typeid(T)
public:
    uint64_t seq = 0;                    // 发布序号（Publisher 填充）
    std::chrono::steady_clock::time_point stamp{};

    template<class T>
    static Sample wrap(std::shared_ptr<const T> p);   // 发布端：擦除

    template<class T>
    std::shared_ptr<const T> as() const;              // 订阅端：校验并还原，类型不符返回 nullptr

    const std::type_index& type() const;
    const void* raw() const;      // 观测用：数据地址（验证零拷贝）
    long use_count() const;       // 观测用：当前共享份数
};
```

### 擦除（发布端）

```cpp
template<class T>
Sample Sample::wrap(std::shared_ptr<const T> p) {
    Sample s;
    s.type_ = std::type_index(typeid(T));
    s.data_ = std::static_pointer_cast<const void>(std::move(p)); // 无拷贝，控制块共享
    return s;
}
```

### 还原（订阅端）

```cpp
template<class T>
std::shared_ptr<const T> Sample::as() const {
    if (type_ != std::type_index(typeid(T))) return nullptr;      // 运行时类型校验
    return std::static_pointer_cast<const T>(data_);              // 校验通过后 static_cast 安全
}
```

## 为什么这样选

| 备选 | 问题 |
|------|------|
| `std::any`（内装 `shared_ptr<const T>`） | 可行，但 any 自身多一层类型擦除封装；`any_cast` 必须精确匹配且无法统一观测 `use_count/raw`；元数据(seq/ts)无处安放 |
| 裸 `void*` + 手动引用计数 | 生命周期全靠约定，跨线程极易悬垂/泄漏 |
| 公共基类 `struct IData { virtual ~IData(); }` | 侵入所有数据类型；`dynamic_cast` 依赖 RTTI 且更慢；无法携带非继承体系类型 |
| `shared_ptr<const void>` + `type_index`（本方案） | 标准库设施、零额外堆分配、精确类型校验、shared_ptr 原子引用计数天然跨线程安全 |

注意点：
- `typeid(T)` 会剥离引用和 cv 限定，`wrap<const Frame>` 与 `wrap<Frame>` 标签一致；
- 类型校验是**精确匹配**（不做派生类转换），这是有意为之：订阅端声明什么类型就收到什么类型，行为可预测；
- 同一进程内 `type_index` 比较可靠；跨 DLL 边界时 MSVC 的 typeid 比较基于名字字符串，也成立，但本期不涉及。

## 零拷贝与并发安全

1. **一份数据**：`wrap` 之后所有 Sample 副本共享同一控制块；投递 N 个订阅者 = N 次引用计数原子 +1，数据 0 次拷贝。
2. **const 即线程安全**：只允许 `shared_ptr<const T>` 上总线。多个模块在不同线程同时读同一块内存，无写竞争，不需要锁。
3. **生命周期自动**：最后一个持有者（可能是最慢的订阅者）析构时数据才释放；发布端早就返回也不影响。
4. **验证手段**：demo 中打印 `sample.raw()`（地址）与 `use_count()`——Source/Gain/Monitor 看到同一地址、use_count>1 即为零拷贝实证。

## 可变数据怎么办（约定，不在框架内强制）

算法变换（如 Gain）需要产出新数据时的标准姿势：

```cpp
void onFrame(std::shared_ptr<const Frame> in) {
    auto out = std::make_shared<Frame>(*in);   // 业务语义上的"新数据"，显式拷贝一次
    mutate(*out);
    pub_.publish(std::move(out));              // 新数据继续零拷贝流转
}
```

- 变换产生新数据 → 拷贝发生在**算法语义需要**的地方，而不是传输层；
- 若确需原地修改且独占（`in.use_count() == 1`），可用 `const_pointer_cast` 去 const——但这是危险后门，
  一旦判断失误就是跨线程数据竞争。**框架默认不允许，文档明确不推荐**；
- 大缓冲区场景建议数据类型内部持有 `shared_ptr<const Buffer>`，变换时只换元数据、共享缓冲。

## 类型不匹配策略

订阅 `Subscriber<A>` 挂在发布 `B` 的 topic 上：`as<A>()` 返回 nullptr → 丢弃该样本，
订阅句柄内 `mismatch_count` +1（可查询，用于接线排错）。不抛异常、不崩溃、不影响其他订阅者。