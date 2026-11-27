#include "ipb/executor.hpp"

#include <utility>

namespace ipb {

Executor::Executor(std::string name, std::size_t capacity, Overflow overflow)
    : name_(std::move(name))
    , capacity_(capacity ? capacity : 1)
    , overflow_(overflow)
{
}

Executor::~Executor()
{
    stop();
    // 只有“在自身 worker 线程里销毁 Executor”这种不受支持的用法才会走到这里：
    // 不能 join 自己，只能 detach 兜底。
    if (worker_.joinable()) {
        worker_.detach();
    }
}

void Executor::start()
{
    std::lock_guard<std::mutex> lk(mutex_);
    if (running_ || closed_) {
        return;
    }
    running_ = true;
    worker_ = std::thread([this] { run(); });
    worker_id_ = worker_.get_id();
}

void Executor::stop(bool drain)
{
    bool self = false;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        closed_ = true;
        if (!drain) {
            queue_.clear();
        }
        self = running_ && worker_id_ == std::this_thread::get_id();
    }
    not_empty_.notify_all();
    not_full_.notify_all();
    // 回调里停止自己的 executor：不能 join 自己（也不能去抢 stop_mutex_，
    // 否则会与正在 join 的线程互相等待），留给后续 stop()/析构完成 join。
    if (self) {
        return;
    }
    std::lock_guard<std::mutex> stop_lk(stop_mutex_);
    if (worker_.joinable()) {
        worker_.join();
    }
    std::lock_guard<std::mutex> lk(mutex_);
    running_ = false;
}

bool Executor::post(std::function<void()> task)
{
    std::unique_lock<std::mutex> lk(mutex_);
    if (closed_) {
        return false;
    }
    if (queue_.size() >= capacity_) {
        switch (overflow_) {
            case Overflow::DropNewest:
                ++dropped_;
                return false;
            case Overflow::DropOldest:
                queue_.pop_front();
                ++dropped_;
                break;
            case Overflow::Block:
                not_full_.wait(lk, [this] { return closed_ || queue_.size() < capacity_; });
                if (closed_) {
                    return false;
                }
                break;
        }
    }
    queue_.push_back(std::move(task));
    not_empty_.notify_one();
    return true;
}

std::size_t Executor::pending() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return queue_.size();
}

std::uint64_t Executor::dropped() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return dropped_;
}

std::uint64_t Executor::failed() const
{
    std::lock_guard<std::mutex> lk(mutex_);
    return failed_;
}

void Executor::run()
{
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lk(mutex_);
            not_empty_.wait(lk, [this] { return closed_ || !queue_.empty(); });
            if (queue_.empty()) {
                return;
            }
            task = std::move(queue_.front());
            queue_.pop_front();
        }
        not_full_.notify_one();
        try {
            task();
        } catch (...) {
            // 异常不能穿出 worker 线程（否则 std::terminate 整个进程）。
            std::lock_guard<std::mutex> lk(mutex_);
            ++failed_;
        }
    }
}

}  // namespace ipb