#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "ipb/bus.hpp"
#include "ipb/executor.hpp"
#include "ipb/sample.hpp"

namespace ipb {

template <class T>
class Subscriber
{
public:
    using Callback = std::function<void(std::shared_ptr<const T>)>;

    // 内联模式：回调直接在发布者线程上执行。
    Subscriber(Bus& bus, std::string topic, Callback cb)
        : Subscriber(bus, std::move(topic), std::move(cb), nullptr)
    {
    }

    // 排队模式：回调在指定 executor 的线程上执行。
    Subscriber(Bus& bus, std::string topic, Callback cb, Executor& exec)
        : Subscriber(bus, std::move(topic), std::move(cb), &exec)
    {
    }

    Subscriber(const Subscriber&) = delete;
    Subscriber& operator=(const Subscriber&) = delete;

    // 移动必须把源句柄置空：默认移动会留下原 id，且目标原有订阅不会被注销。
    Subscriber(Subscriber&& other) noexcept
        : bus_(other.bus_)
        , id_(other.id_)
        , impl_(std::move(other.impl_))
    {
        other.bus_ = nullptr;
        other.id_ = 0;
    }

    Subscriber& operator=(Subscriber&& other) noexcept
    {
        if (this != &other) {
            reset();
            bus_ = other.bus_;
            id_ = other.id_;
            impl_ = std::move(other.impl_);
            other.bus_ = nullptr;
            other.id_ = 0;
        }
        return *this;
    }

    ~Subscriber() { reset(); }

    void reset()
    {
        if (impl_) {
            impl_->active.store(false, std::memory_order_release);
            if (bus_) {
                bus_->remove_subscription(id_);
            }
            impl_.reset();
        }
        bus_ = nullptr;
        id_ = 0;
    }

    std::uint64_t mismatch_count() const
    {
        return impl_ ? impl_->mismatch.load(std::memory_order_relaxed) : 0;
    }

private:
    struct Impl : SubscriptionBase
    {
        Callback cb;
        Executor* exec = nullptr;
        Bus* bus = nullptr;
        std::atomic<std::uint64_t> mismatch{0};

        void deliver(const Sample& sample) override
        {
            auto p = sample.as<T>();
            if (!p) {
                mismatch.fetch_add(1, std::memory_order_relaxed);
                if (bus) {
                    bus->note_type_mismatch();
                }
                return;
            }
            // 回调异常在边界处截获，避免穿透 Publisher 或终止 worker 线程。
            if (exec) {
                Bus* b = bus;
                exec->post([cb = cb, p = std::move(p), b]() mutable {
                    try {
                        cb(p);
                    } catch (...) {
                        if (b) {
                            b->note_callback_error();
                        }
                    }
                });
            } else {
                try {
                    cb(p);
                } catch (...) {
                    if (bus) {
                        bus->note_callback_error();
                    }
                }
            }
        }
    };

    Subscriber(Bus& bus, std::string topic, Callback cb, Executor* exec)
        : bus_(&bus)
    {
        auto impl = std::make_shared<Impl>();
        impl->cb = std::move(cb);
        impl->exec = exec;
        impl->bus = &bus;
        id_ = bus.add_subscription(topic, impl);
        impl_ = std::move(impl);
    }

    Bus* bus_ = nullptr;
    std::uint64_t id_ = 0;
    std::shared_ptr<Impl> impl_;
};

}  // namespace ipb