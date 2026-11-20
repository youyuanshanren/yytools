# 06 · API 参考

命名空间 `ipb`， umbrella 头 `#include <ipb/ipb.hpp>`。

## Sample（sample.hpp）

| 接口 | 说明 |
|------|------|
| `static Sample wrap<T>(shared_ptr<const T>)` | 类型擦除封装，零拷贝 |
| `shared_ptr<const T> as<T>() const` | 类型校验+还原；不符返回 nullptr |
| `const type_index& type() const` | 携带的类型标签 |
| `const void* raw() const` | 数据地址（调试/零拷贝验证） |
| `long use_count() const` | 共享份数 |
| `explicit operator bool() const` | 是否持有数据 |
| `uint64_t seq; time_point stamp;` | Publisher 自动填充的元数据 |

辅助：`template<class T, class... Args> Sample make_sample(Args&&...)` —— make_shared + wrap 一步完成。

## Bus（bus.hpp）

| 接口 | 说明 |
|------|------|
| `Bus()` / `~Bus()` | 构造/析构（析构自动 stop） |
| `void publish(const string& topic, Sample)` | 类型擦除发布入口（Publisher<T> 内部调用；桥接/转发可直接用） |
| `void stop()` | 清路由表，之后 publish 计入 no_subscriber 丢弃 |
| `size_t subscriber_count(topic) const` | 当前订阅数 |
| `Stats stats() const` | `{published, delivered, no_subscriber, type_mismatch, callback_errors}` 累计计数 |
| `void note_callback_error()` | 回调异常计数入口（订阅端边界捕获后调用） |

Bus 不可拷贝不可移动；必须比所有端点长寿。

## Publisher\<T\>（publisher.hpp）

| 接口 | 说明 |
|------|------|
| `Publisher(Bus&, string topic)` | 绑定 topic |
| `Publisher()` | 空句柄，可后续赋值（模块成员声明用） |
| `void publish(shared_ptr<const T>)` | 填 seq/stamp → wrap → Bus::publish |
| `const string& topic() const` | |

拷贝/移动廉价（内部只存 Bus* + topic + 原子序号）。

## Subscriber\<T\>（subscriber.hpp）

| 接口 | 说明 |
|------|------|
| `Subscriber(Bus&, topic, Callback)` | Inline：回调在发布线程执行 |
| `Subscriber(Bus&, topic, Callback, Executor&)` | Queued：回调在 Executor 线程执行 |
| `Callback = function<void(shared_ptr<const T>)>` | 类型不符的样本不会进入回调 |
| `uint64_t mismatch_count() const` | 类型不匹配丢弃数（接线排错） |
| 析构 | 自动从 Bus 注销 |

不可拷贝，可移动。

## Executor（executor.hpp）

| 接口 | 说明 |
|------|------|
| `Executor(string name, size_t capacity = 1024, Overflow = DropOldest)` | |
| `void start()` / `void stop(bool drain = true)` | drain=true 排空队列后 join；false 丢弃未执行任务；析构自动 stop |
| `bool post(function<void()>)` | 入队；满/已停止按策略处理，返回是否接收 |
| `size_t pending() const` / `uint64_t dropped() const` / `uint64_t failed() const` | 观测：待执行/溢出丢弃/回调异常 |
| `enum class Overflow { DropOldest, DropNewest, Block }` | Block 禁止用于自驱动 post（死锁） |

## Module（examples/module.hpp，示例级封装，非核心库）

见 [05-module-framework.md](05-module-framework.md)。要点：

- `input<T>(topic, cb)`：订阅并自动 Queued 到本模块 Executor；
- `output<T>(topic)`：返回 `Publisher<T>`；
- `start()/stop()` 幂等；显式 `stop()` 排空在途任务，析构路径只丢弃未执行任务；
- `onStart()/onStop()` 虚函数钩子，均在模块线程外调用（start/stop 调用者线程），
  需要模块线程上下文时用 `executor().post()`。

## 构建

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/pipeline_demo
```

MSVC 下需先 `vcvars64.bat`（或用 VS 开发者命令行）；`scripts/build.bat` 提供一键脚本。
CMake 不可用时（如本机缓存文件被安全软件拦截，见 [07-validation.md](07-validation.md)），
用 `scripts/build_cl.bat` 直接 cl 编译。网络盘上建议设置 `IPB_BUILD_DIR` 指向本地磁盘。