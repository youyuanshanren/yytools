#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ipb/bus.hpp"
#include "ipb/executor.hpp"
#include "ipb/publisher.hpp"
#include "ipb/subscriber.hpp"

namespace ipb {

// 示例代码（不属于核心库）：模块基类，面向算法流场景的可选便捷封装。
// 核心发布/订阅（Bus/Publisher/Subscriber）是通用设施，任何组件都可
// 直接接入总线，不必继承本类；本文件仅演示"输入即订阅、输出即发布"的写法。
// 所有输入回调都在本模块自己的 executor 线程上串行执行，
// 因此模块内部状态无需加锁。
// 请在派生类对象仍存活时显式调用 stop()；析构函数只丢弃未执行任务
// 而不排空（此时派生类成员已经析构，再跑回调就是悬垂访问）。
class Module {
public:
    Module(Bus& bus, std::string name, std::size_t queueCapacity = 1024);
    virtual ~Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    void start();
    void stop();
    const std::string& name() const { return name_; }

protected:
    template <class T>
    void input(const std::string& topic,
               std::function<void(std::shared_ptr<const T>)> cb) {
        auto sub = std::make_shared<Subscriber<T>>(bus_, topic, std::move(cb), executor_);
        subs_.push_back(std::static_pointer_cast<void>(sub));
    }

    template <class T>
    Publisher<T> output(const std::string& topic) {
        return Publisher<T>(bus_, topic);
    }

    virtual void onStart() {}
    virtual void onStop() {}

    Executor& executor() { return executor_; }
    Bus& bus() { return bus_; }

private:
    void shutdown(bool drain);

    Bus& bus_;
    std::string name_;
    Executor executor_;
    std::vector<std::shared_ptr<void>> subs_;
    bool started_ = false;
    bool stopped_ = false;
};

}  // namespace ipb