#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "ipb/sample.hpp"

namespace ipb {

class SubscriptionBase {
public:
    virtual ~SubscriptionBase() = default;
    virtual void deliver(const Sample& sample) = 0;
    std::atomic<bool> active{true};
};

// 进程内通用 topic 路由器：任何组件（算法模块、监控、日志、界面等）都可
// 直接通过 Publisher/Subscriber 接入，不依赖 Module。
// 生命周期必须长于所有 publisher/subscriber/module。
class Bus {
public:
    struct Stats {
        std::uint64_t published = 0;
        std::uint64_t delivered = 0;
        std::uint64_t no_subscriber = 0;
        std::uint64_t type_mismatch = 0;
        std::uint64_t callback_errors = 0;
    };

    Bus() = default;
    ~Bus();
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    void publish(const std::string& topic, const Sample& sample);
    void stop();

    std::size_t subscriber_count(const std::string& topic) const;
    Stats stats() const;

    std::uint64_t add_subscription(const std::string& topic,
                                   std::shared_ptr<SubscriptionBase> sub);
    void remove_subscription(std::uint64_t id);
    void note_type_mismatch();
    void note_callback_error();

private:
    struct Entry {
        std::uint64_t id;
        std::weak_ptr<SubscriptionBase> sub;
    };

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, std::vector<Entry>> topics_;
    std::unordered_map<std::uint64_t, std::string> id_to_topic_;
    std::atomic<std::uint64_t> next_id_{1};
    std::atomic<std::uint64_t> published_{0};
    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::uint64_t> no_subscriber_{0};
    std::atomic<std::uint64_t> type_mismatch_{0};
    std::atomic<std::uint64_t> callback_errors_{0};
    bool stopped_ = false;
};

}  // namespace ipb