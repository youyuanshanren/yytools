#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "ipb/bus.hpp"
#include "ipb/sample.hpp"

namespace ipb {

template <class T>
class Publisher
{
public:
    Publisher() = default;

    Publisher(Bus& bus, std::string topic)
        : bus_(&bus)
        , topic_(std::move(topic))
    {
    }

    void publish(std::shared_ptr<const T> data)
    {
        if (!bus_ || !data) {
            return;
        }
        Sample s = Sample::wrap<T>(std::move(data));
        s.seq = seq_->fetch_add(1, std::memory_order_relaxed) + 1;
        s.stamp = std::chrono::steady_clock::now();
        bus_->publish(topic_, s);
    }

    template <class... Args>
    void emplace(Args&&... args)
    {
        publish(std::make_shared<T>(std::forward<Args>(args)...));
    }

    const std::string& topic() const { return topic_; }

    explicit operator bool() const { return bus_ != nullptr; }

private:
    Bus* bus_ = nullptr;
    std::string topic_;
    std::shared_ptr<std::atomic<std::uint64_t>> seq_ =
        std::make_shared<std::atomic<std::uint64_t>>(0);
};

}  // namespace ipb