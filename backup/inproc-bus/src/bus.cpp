#include "ipb/bus.hpp"

#include <algorithm>
#include <mutex>
#include <shared_mutex>
#include <utility>

namespace ipb {

Bus::~Bus()
{
    stop();
}

void Bus::publish(const std::string& topic, const Sample& sample)
{
    published_.fetch_add(1, std::memory_order_relaxed);
    std::vector<std::weak_ptr<SubscriptionBase>> targets;
    {
        std::shared_lock<std::shared_mutex> lk(mutex_);
        if (stopped_) {
            return;
        }
        auto it = topics_.find(topic);
        if (it == topics_.end() || it->second.empty()) {
            no_subscriber_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        targets.reserve(it->second.size());
        for (const auto& e : it->second) {
            targets.push_back(e.sub);
        }
    }
    // 投递在锁外进行：回调里可以自由地再发布/再订阅。
    for (auto& w : targets) {
        if (auto s = w.lock()) {
            if (s->active.load(std::memory_order_acquire)) {
                s->deliver(sample);
                delivered_.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }
}

void Bus::stop()
{
    std::unique_lock<std::shared_mutex> lk(mutex_);
    stopped_ = true;
    topics_.clear();
    id_to_topic_.clear();
}

std::size_t Bus::subscriber_count(const std::string& topic) const
{
    std::shared_lock<std::shared_mutex> lk(mutex_);
    auto it = topics_.find(topic);
    if (it == topics_.end()) {
        return 0;
    }
    std::size_t n = 0;
    for (const auto& e : it->second) {
        if (!e.sub.expired()) {
            ++n;  // 只统计仍存活订阅，忽略在途析构留下的空条目
        }
    }
    return n;
}

Bus::Stats Bus::stats() const
{
    Stats s;
    s.published = published_.load(std::memory_order_relaxed);
    s.delivered = delivered_.load(std::memory_order_relaxed);
    s.no_subscriber = no_subscriber_.load(std::memory_order_relaxed);
    s.type_mismatch = type_mismatch_.load(std::memory_order_relaxed);
    s.callback_errors = callback_errors_.load(std::memory_order_relaxed);
    return s;
}

std::uint64_t Bus::add_subscription(const std::string& topic, std::shared_ptr<SubscriptionBase> sub)
{
    std::unique_lock<std::shared_mutex> lk(mutex_);
    if (stopped_) {
        return 0;
    }
    auto id = next_id_.fetch_add(1, std::memory_order_relaxed);
    topics_[topic].push_back(Entry{id, std::move(sub)});
    id_to_topic_[id] = topic;
    return id;
}

void Bus::remove_subscription(std::uint64_t id)
{
    if (id == 0) {
        return;
    }
    std::unique_lock<std::shared_mutex> lk(mutex_);
    auto it = id_to_topic_.find(id);
    if (it == id_to_topic_.end()) {
        return;
    }
    auto tit = topics_.find(it->second);
    if (tit != topics_.end()) {
        auto& v = tit->second;
        v.erase(std::remove_if(v.begin(), v.end(), [id](const Entry& e) { return e.id == id; }),
                v.end());
        if (v.empty()) {
            topics_.erase(tit);
        }
    }
    id_to_topic_.erase(it);
}

void Bus::note_type_mismatch()
{
    type_mismatch_.fetch_add(1, std::memory_order_relaxed);
}

void Bus::note_callback_error()
{
    callback_errors_.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace ipb