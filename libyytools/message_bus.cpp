/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   进程内消息总线实现
 * @file    message_bus.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 工作线程池复用 yy::TaskThreadPool。注意 TaskThreadPool::waitStop()
 * 不会排空队列中剩余任务，故 close() 先等待在途 drain 任务全部完成
 * （inflight 计数归零）再停池，以实现排空语义。
 ************************************************************************/

#include "yy/message_bus.h"

#include <algorithm>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "yy/debug_log.h"
#include "yy/task_thread_pool.h"

namespace yy {
namespace detail {

// MessageBus 的全部共享状态：路由表 + 统计 + 工作线程池。
// MessageBus 与 Subscription 通过 shared_ptr/weak_ptr 共享，
// 句柄可安全晚于 Bus 析构。
struct State
{
    DELETE_COPY_MOVE(State)

    // ---- 路由表 ----
    mutable std::shared_mutex route_mutex;

    struct Entry
    {
        std::uint64_t id;
        std::weak_ptr<SubBase> sub;
    };

    std::unordered_map<std::string, std::vector<Entry>> topics;
    std::unordered_map<std::uint64_t, std::string> id_to_topic;
    std::atomic<std::uint64_t> next_id{1};
    std::atomic<bool> routes_closed{false};

    // ---- 统计 ----
    std::atomic<std::uint64_t> seq{0};
    std::atomic<std::uint64_t> published{0};
    std::atomic<std::uint64_t> delivered{0};
    std::atomic<std::uint64_t> no_subscriber{0};
    std::atomic<std::uint64_t> type_mismatch{0};
    std::atomic<std::uint64_t> callback_errors{0};
    std::atomic<std::uint64_t> dropped{0};

    // ---- 工作线程池（复用 TaskThreadPool）----
    // 共享队列里只放各订阅的 drain 任务，数量天然不超过订阅数，故无需设上限；
    // 背压与丢弃发生在每订阅的 pending 队列上（见 strand_deliver）。
    TaskThreadPool pool;
    std::atomic<std::uint64_t> inflight{0};  // 在途 drain 任务数
    std::mutex submit_mutex;
    bool pool_stopped = false;  // guarded by submit_mutex

    std::size_t capacity;
    MessageBus::Overflow overflow;

    State(std::size_t cap, MessageBus::Overflow ov, std::size_t workers)
        : pool(static_cast<uint32_t>(workers))
        , capacity(cap)
        , overflow(ov)
    {
    }
};

void on_mismatch(SubBase& sub, const std::weak_ptr<State>& wst)
{
    sub.mismatch.fetch_add(1, std::memory_order_relaxed);
    if (auto st = wst.lock()) {
        st->type_mismatch.fetch_add(1, std::memory_order_relaxed);
    }
}

void strand_deliver(SubBase& sub, const std::weak_ptr<State>& wst, const Sample& s)
{
    auto st = wst.lock();
    if (!st) {
        return;
    }
    bool need_schedule = false;
    {
        std::lock_guard<std::mutex> lk(sub.strand_mutex);
        if (sub.pending.size() >= st->capacity) {
            st->dropped.fetch_add(1, std::memory_order_relaxed);
            if (st->overflow == MessageBus::Overflow::DropNewest) {
                return;
            }
            sub.pending.pop_front();  // DropOldest
        }
        sub.pending.push_back(s);
        need_schedule = !sub.scheduled;
        sub.scheduled = true;
    }
    if (!need_schedule) {
        return;
    }

    auto self = sub.shared_from_this();
    std::lock_guard<std::mutex> lk(st->submit_mutex);
    if (st->pool_stopped) {
        // 池已停止：复位调度标志，pending 中消息不再执行
        std::lock_guard<std::mutex> slk(sub.strand_mutex);
        sub.scheduled = false;
        return;
    }
    st->inflight.fetch_add(1, std::memory_order_relaxed);
    st->pool.pushBack([self, st]() {
        try {
            self->drain(*st);
        } catch (...) {
            // drain 内部已截获回调异常，这里兜底防止计数泄漏
            yyError("message bus drain task get exception");
        }
        st->inflight.fetch_sub(1, std::memory_order_relaxed);
    });
}

bool strand_next(SubBase& sub, Sample& s)
{
    std::lock_guard<std::mutex> lk(sub.strand_mutex);
    if (!sub.active.load(std::memory_order_acquire) || sub.pending.empty()) {
        sub.pending.clear();
        sub.scheduled = false;
        return false;
    }
    s = std::move(sub.pending.front());
    sub.pending.pop_front();
    return true;
}

void on_callback_error(State& st)
{
    st.callback_errors.fetch_add(1, std::memory_order_relaxed);
}

void publish_sample(State& st, const std::string& topic, Sample s)
{
    if (st.routes_closed.load(std::memory_order_acquire)) {
        return;
    }
    s.seq = st.seq.fetch_add(1, std::memory_order_relaxed) + 1;
    s.stamp = std::chrono::steady_clock::now();
    st.published.fetch_add(1, std::memory_order_relaxed);

    // 扇出前复制目标并释放路由锁：回调内可自由再发布/再订阅/退订。
    std::vector<std::weak_ptr<SubBase>> targets;
    {
        std::shared_lock<std::shared_mutex> lk(st.route_mutex);
        auto it = st.topics.find(topic);
        if (it == st.topics.end() || it->second.empty()) {
            st.no_subscriber.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        targets.reserve(it->second.size());
        for (const auto& e : it->second) {
            targets.push_back(e.sub);
        }
    }
    for (auto& w : targets) {
        if (auto sub = w.lock()) {
            if (sub->active.load(std::memory_order_acquire)) {
                sub->deliver(s);
                st.delivered.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }
}

std::uint64_t register_sub(State& st, const std::string& topic, std::shared_ptr<SubBase> impl)
{
    std::unique_lock<std::shared_mutex> lk(st.route_mutex);
    if (st.routes_closed.load(std::memory_order_relaxed)) {
        return 0;
    }
    std::uint64_t id = st.next_id.fetch_add(1, std::memory_order_relaxed);
    st.topics[topic].push_back({id, impl});
    st.id_to_topic[id] = topic;
    return id;
}

void remove_entry(State& st, std::uint64_t id)
{
    std::unique_lock<std::shared_mutex> lk(st.route_mutex);
    auto it = st.id_to_topic.find(id);
    if (it == st.id_to_topic.end()) {
        return;
    }
    auto tit = st.topics.find(it->second);
    if (tit != st.topics.end()) {
        auto& v = tit->second;
        v.erase(
            std::remove_if(v.begin(), v.end(), [id](const State::Entry& e) { return e.id == id; }),
            v.end());
        if (v.empty()) {
            st.topics.erase(tit);
        }
    }
    st.id_to_topic.erase(it);
}

}  // namespace detail

//==============================================================
// Subscription
//==============================================================

Subscription::Subscription(std::weak_ptr<detail::State> st, std::shared_ptr<detail::SubBase> impl,
                           std::uint64_t id)
    : state_(std::move(st))
    , impl_(std::move(impl))
    , id_(id)
{
}

Subscription::Subscription(Subscription&& other) noexcept
    : state_(std::move(other.state_))
    , impl_(std::move(other.impl_))
    , id_(other.id_)
{
    other.id_ = 0;
}

Subscription& Subscription::operator=(Subscription&& other) noexcept
{
    if (this != &other) {
        reset();
        state_ = std::move(other.state_);
        impl_ = std::move(other.impl_);
        id_ = other.id_;
        other.id_ = 0;
    }
    return *this;
}

Subscription::~Subscription()
{
    reset();
}

void Subscription::reset()
{
    if (impl_) {
        impl_->active.store(false, std::memory_order_release);
        if (auto st = state_.lock()) {
            detail::remove_entry(*st, id_);
        }
        impl_.reset();
    }
    state_.reset();
    id_ = 0;
}

std::uint64_t Subscription::mismatch_count() const
{
    return impl_ ? impl_->mismatch.load(std::memory_order_relaxed) : 0;
}

//==============================================================
// MessageBus
//==============================================================

MessageBus::MessageBus()
    : MessageBus(Options{})
{
}

MessageBus::MessageBus(Options opts)
{
    if (opts.workers == 0) {
        opts.workers = 1;
    }
    if (opts.queue_capacity == 0) {
        opts.queue_capacity = 1;
    }
    state_ = std::make_shared<detail::State>(opts.queue_capacity, opts.overflow, opts.workers);
}

MessageBus::~MessageBus()
{
    close();
}

std::size_t MessageBus::unsubscribe(const std::string& topic)
{
    auto st = state_;
    std::unique_lock<std::shared_mutex> lk(st->route_mutex);
    auto it = st->topics.find(topic);
    if (it == st->topics.end()) {
        return 0;
    }
    std::size_t n = 0;
    for (const auto& e : it->second) {
        if (auto sub = e.sub.lock()) {
            // 与句柄 reset 同语义：置非活跃，在途 drain 会跳过剩余消息
            sub->active.store(false, std::memory_order_release);
            ++n;
        }
        st->id_to_topic.erase(e.id);
    }
    st->topics.erase(it);
    return n;
}

std::size_t MessageBus::subscriber_count(const std::string& topic) const
{
    auto st = state_;
    std::shared_lock<std::shared_mutex> lk(st->route_mutex);
    auto it = st->topics.find(topic);
    if (it == st->topics.end()) {
        return 0;
    }
    std::size_t n = 0;
    for (const auto& e : it->second) {
        if (!e.sub.expired()) {
            ++n;
        }
    }
    return n;
}

MessageBus::Stats MessageBus::stats() const
{
    auto st = state_;
    Stats s;
    s.published = st->published.load(std::memory_order_relaxed);
    s.delivered = st->delivered.load(std::memory_order_relaxed);
    s.no_subscriber = st->no_subscriber.load(std::memory_order_relaxed);
    s.type_mismatch = st->type_mismatch.load(std::memory_order_relaxed);
    s.callback_errors = st->callback_errors.load(std::memory_order_relaxed);
    s.dropped = st->dropped.load(std::memory_order_relaxed);
    return s;
}

void MessageBus::close()
{
    auto st = state_;
    st->routes_closed.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(st->submit_mutex);
        if (st->pool_stopped) {
            return;
        }
        st->pool_stopped = true;
    }
    // TaskThreadPool::waitStop 不排空剩余任务：先等在途 drain 任务全部完成，
    // 保证 close 返回后所有已入队消息的回调均已执行。
    while (st->inflight.load(std::memory_order_acquire) != 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    st->pool.waitStop();
    std::unique_lock<std::shared_mutex> lk(st->route_mutex);
    st->topics.clear();
    st->id_to_topic.clear();
}

}  // namespace yy