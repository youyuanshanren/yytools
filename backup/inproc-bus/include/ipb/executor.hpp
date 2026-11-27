#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace ipb {

enum class Overflow {
    DropOldest,
    DropNewest,
    Block
};

// 有界任务队列 + 单工作线程。
// stop(true) 先排空在途任务再 join；stop(false) 直接丢弃未执行任务。
// 会向本 executor 回投任务的回调，切勿使用 Overflow::Block（会自锁死锁）。
// 不支持在自身 worker 线程里停止或销毁 Executor。
class Executor
{
public:
    explicit Executor(std::string name, std::size_t capacity = 1024,
                      Overflow overflow = Overflow::DropOldest);
    ~Executor();
    Executor(const Executor&) = delete;
    Executor& operator=(const Executor&) = delete;

    void start();
    void stop(bool drain = true);
    bool post(std::function<void()> task);

    std::size_t pending() const;
    std::uint64_t dropped() const;
    std::uint64_t failed() const;

    const std::string& name() const { return name_; }

private:
    void run();

    std::string name_;
    std::size_t capacity_;
    Overflow overflow_;

    mutable std::mutex mutex_;
    std::mutex stop_mutex_;  // 保证 join 只由一个线程执行
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::deque<std::function<void()>> queue_;
    bool running_ = false;
    bool closed_ = false;
    std::uint64_t dropped_ = 0;
    std::uint64_t failed_ = 0;
    std::thread worker_;
    std::thread::id worker_id_{};  // 缓存 id，避免 worker 线程并发访问 worker_
};

}  // namespace ipb