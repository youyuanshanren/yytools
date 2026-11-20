# 05 · 算法模块框架与算法流

> 定位：核心发布/订阅（Bus/Publisher/Subscriber）是通用设施，任何组件可直接使用（见 [06-api](06-api.md)）。
> `Module` 只是面向算法流场景的**可选便捷封装**，提供"输入即订阅、输出即发布 + 单线程免锁"的便利，并非接入总线的必经之路。
> 实现位于 `examples/module.hpp/.cpp`，属示例代码，**不编入核心库**；使用时随示例一起编译即可。

## Module 基类

算法模块可继承 `ipb::Module`，获得统一骨架：

```cpp
class Module {
public:
    Module(Bus& bus, std::string name, size_t queueCapacity = 1024);
    virtual ~Module();                       // 兜底停止：丢弃未执行任务（不排空）
    void start();                            // 启动 Executor + onStart()
    void stop();                             // 注销订阅 + onStop() + 排空队列

protected:
    // 输入 = 订阅：回调自动进入本模块单线程 Executor
    template<class T>
    void input(const std::string& topic,
               std::function<void(std::shared_ptr<const T>)> cb);

    // 输出 = 发布：返回类型安全句柄
    template<class T>
    Publisher<T> output(const std::string& topic);

    virtual void onStart() {}                // 自驱动模块在这里 post 生产任务
    virtual void onStop()  {}

    Executor& executor();                    // 可 post 任意任务（定时、自检等）
    Bus& bus();
};
```

约定：

- `input/output` 在构造函数里声明（接线期），`onStart` 里开始活动（运行期）；
- 模块成员变量只被本模块 Executor 线程访问 → **算法代码零锁**；
- 模块不知道对端存在，只认识 topic 字符串。

## 写一个算法模块（完整示例）

```cpp
struct Frame { int id; std::vector<float> samples; };
struct Stats { int id; double mean; };

class GainModule : public ipb::Module {
public:
    GainModule(ipb::Bus& bus, float gain)
        : Module(bus, "gain"), gain_(gain) {
        input<Frame>("frame", [this](std::shared_ptr<const Frame> f) {
            onFrame(std::move(f));
        });
        out_ = output<Frame>("frame/gain");
    }
private:
    void onFrame(std::shared_ptr<const Frame> f) {
        auto o = std::make_shared<Frame>(*f);
        for (auto& s : o->samples) s *= gain_;
        out_.publish(std::move(o));
    }
    float gain_;
    ipb::Publisher<Frame> out_{nullptr, ""};   // 见 API 文档：Publisher 可默认构造后赋值
};
```

## 算法流 = topic 接线

重组流水线不需要改任何模块代码，只改 topic：

```
直线流:   Source("frame") → Gain("frame"→"frame/gain") → Stats("frame/gain"→"stats") → Sink("stats")

分支流:   Source("frame") ─┬→ Gain(...)
                           └→ Monitor("frame")          # 加一个模块订阅同一 topic 即可

汇聚流:   CamA("frame/a") ─┬→ Fusion("frame/a","frame/b" → "fused")
          CamB("frame/b") ─┘                              # 一个模块声明多个 input

改道:     把 Gain 的输出 topic 从 "frame/gain" 改成 "stats" 的输入 topic，Stats 直接吃原始帧
```

进一步可以把接线做成配置（JSON/表格：模块名、类型、输入 topic 列表、输出 topic 列表），
运行时按配置实例化模块——框架接口已支持，配置加载器不在本期范围。

## 自驱动模块（Source）

没有输入的模块用 `executor().post()` 自己驱动自己：

```cpp
void onStart() override {
    executor().post([this]{ produce(); });
}
void produce() {
    if (stopped_) return;
    auto f = std::make_shared<Frame>(...);
    out_.publish(f);                          // f 与下游共享同一内存
    if (++count_ < total_)
        executor().post([this]{ produce(); }); // 尾递归式 post，队列占用恒为 1
}
```

注意：自驱动 post 必须用 Drop* 溢出策略（Block 会自锁，见 04 文档）。

## 停止顺序（重要）

`Pipeline` 场景建议**从源到汇**依次 stop：

```cpp
source.stop();   // 不再产新数据
gain.stop();     // 排空在途帧
stats.stop();
sink.stop();     // 最后停止，保证统计完整
bus.stop();
```

每个 `stop()` 内部：先注销输入订阅（掐断新任务来源）→ `onStop()` → Executor 排空 → 线程 join。
因此按源→汇顺序停止时，在途数据会被完整处理完，不丢尾帧。
