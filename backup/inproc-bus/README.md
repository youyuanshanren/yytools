# inproc-bus (ipb)

进程内发布/订阅中间件框架 —— zenoh 的使用体验，单进程跨线程的实现。
通用消息总线，任何组件均可接入；算法模块的灵活"算法流"是典型场景：**输入即订阅，输出即发布，数据全程共享指针零拷贝**。

```
Source ──"frame"──▶ Gain ──"frame/gain"──▶ Stats ──"stats"──▶ Sink
   └─────"frame"──▶ Monitor        ← 同一块内存，零拷贝分发给多个下游
```

## 特性

- **类型擦除**：`Sample = shared_ptr<const void> + type_index`，总线不感知业务类型，订阅端按类型安全还原（详见 [docs/03](docs/03-type-erasure.md)）
- **零拷贝**：投递路径只拷信封（~40B），数据本体一份，引用计数管理生命周期
- **跨线程**：Inline / Queued 两种投递；每个模块自带单线程 Executor，算法回调天然串行、零锁
- **可选模块封装（示例）**：见 `examples/module.hpp`，继承 `ipb::Module`，`input<T>(topic, cb)` / `output<T>(topic)` 声明式接线；不继承也能直接用 Publisher/Subscriber
- **背压**：有界队列，DropOldest / DropNewest / Block 三种溢出策略
- **RAII 生命周期**：句柄析构即退订；stop 排空在途数据
- C++17，仅标准库，无第三方依赖

## 快速开始

```cpp
#include <ipb/ipb.hpp>
#include "module.hpp"  // 示例级 Module 封装，位于 examples/，非核心库

struct Frame { int id; std::vector<float> samples; };

class Gain : public ipb::Module {
public:
    Gain(ipb::Bus& bus) : Module(bus, "gain"), out_(output<Frame>("frame/gain")) {
        input<Frame>("frame", [this](std::shared_ptr<const Frame> f) {
            auto o = std::make_shared<Frame>(*f);
            for (auto& s : o->samples) s *= 2.0f;
            out_.publish(std::move(o));
        });
    }
private:
    ipb::Publisher<Frame> out_;
};

int main() {
    ipb::Bus bus;
    Gain gain(bus);
    gain.start();
    ipb::Publisher<Frame> pub(bus, "frame");
    pub.publish(std::make_shared<Frame>(Frame{1, {1, 2, 3}}));
    // ...
    gain.stop();
}
```

## 构建与运行

```bash
# 方式一：CMake（正常环境）
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build && ctest --test-dir build --output-on-failure

# 方式二：Windows/MSVC 一键脚本（自动定位 VS）
scripts\build.bat          # CMake + Ninja + ctest
scripts\build_cl.bat       # cl 直接编译（CMake 不可用时的后备，本机已验证）
```

网络共享盘上建议 `set IPB_BUILD_DIR=<本地磁盘路径>` 把构建产物放到本地。
运行 `pipeline_demo.exe` 可看到跨线程 + 零拷贝 + 类型拦截的完整演示。

## 文档

| 文档 | 内容 |
|------|------|
| [01-requirements](docs/01-requirements.md) | 需求、目标、非目标、选型 |
| [02-architecture](docs/02-architecture.md) | 总体架构、组件职责、关键决策 |
| [03-type-erasure](docs/03-type-erasure.md) | 类型擦除与零拷贝设计（核心） |
| [04-threading](docs/04-threading.md) | 线程模型、锁策略、背压 |
| [05-module-framework](docs/05-module-framework.md) | Module 基类与算法流接线 |
| [06-api](docs/06-api.md) | API 参考 |
| [07-validation](docs/07-validation.md) | 测试与示例验证记录、本机构建备注 |

## 目录结构

```
include/ipb/    核心头文件（sample/bus/publisher/subscriber/executor）
src/            bus.cpp executor.cpp
examples/       module.hpp/.cpp 示例级 Module 封装；pipeline_demo.cpp 五模块流水线演示
tests/          test_basic.cpp     8 项核心测试
scripts/        build.bat / build_cl.bat
docs/           设计文档
```