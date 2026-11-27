#pragma once
// nbus —— 单主对象进程内消息总线（header-only，C++17）。
//
// 设计参照 nng / nanomsg / zenoh：调用者只面对一个 Bus 主对象——
//   nbus::Bus bus(opts);                                   // 创建主对象，内置工作线程池
//   auto sub = bus.subscribe<T>("topic", [](auto msg){});  // 订阅：写回调即可，句柄析构自动退订
//   bus.publish("topic", msg); / bus.emplace<T>("topic", ...);  // 发布：直接调用
//
// 核心保证：
//   * 所有公开 API 线程安全、可重入：回调内可以再发布、再订阅、退订；
//   * 回调统一在 Bus 的工作线程上异步执行，线程数由 Options::workers 配置；
//   * 同一订阅的回调串行、且按发布顺序执行（每订阅 strand）；不同订阅可并行；
//   * 零拷贝扇出：消息本体为 shared_ptr<const void> + type_index，
//     同一 topic 的所有订阅者共享同一份数据，无额外堆分配；
//   * 类型不匹配的订阅不会触发回调，只累加 mismatch 计数；
//   * 回调异常在边界截获，只累加 callback_errors，不影响其他订阅。
//
// 多实例而非单例：Bus 可创建任意多个，互相隔离（便于测试与多总线域）。
// 需要单例时由调用者自行封装一层 static 访问器即可。
//
// 生命周期约定：
//   * Subscription 句柄可安全地比 Bus 活得久（内部 weak_ptr 兜底）；
//   * close() / 析构会排空在途任务并 join 工作线程；
//     不可在工作线程的回调内 close() 或销毁 Bus（会 join 自身）。

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nbus {

// 队列满时的丢弃策略。不提供 Block：回调内重入发布时 Block 会自锁死锁。
enum class Overflow {
    DropOldest,
    DropNewest
};

namespace detail {

// 类型擦除的消息载体：数据本体 + 类型标识 + 序号/时间戳。
struct Sample
{
    std::type_index type{typeid(void)};
    std::shared_ptr<const void> data;
    std::uint64_t seq = 0;
    std::chrono::steady_clock::time_point stamp{};
};

struct State;

// 订阅公共基类：active 标志 + 每订阅 strand（待处理队列 + scheduled 标志）。
// strand 保证同一订阅的回调串行 FIFO：任意时刻至多一个 drain 任务在线程池里。
struct SubBase : std::enable_shared_from_this<SubBase>
{
    virtual ~SubBase() = default;
    virtual void deliver(const Sample& s) = 0;

    std::atomic<bool> active{true};
    std::atomic<std::uint64_t> mismatch{0};

    std::mutex strand_mutex;
    std::deque<Sample> pending;  // 有界，上限为 Options::queue_capacity
    bool scheduled = false;      // guarded by strand_mutex
};

// Bus 的全部共享状态：路由表 + 统计 + 工作线程池。
// Bus 与 Subscription 通过 shared_ptr/weak_ptr 共享，句柄可安全晚于 Bus 析构。
struct State
{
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

    // ---- 工作线程池 ----
    // 共享队列里只放各订阅的 drain 任务，数量天然不超过订阅数，故无需设上限；
    // 背压与丢弃发生在每订阅的 pending 队列上（见 SubImpl::deliver）。
    std::mutex q_mutex;
    std::condition_variable q_cv;
    std::deque<std::function<void()>> queue;
    bool pool_stopped = false;  // guarded by q_mutex
    std::vector<std::thread> workers;

    std::size_t capacity;
    Overflow overflow;

    State(std::size_t cap, Overflow ov)
        : capacity(cap)
        , overflow(ov)
    {
    }
};

// 向线程池投递任务；池已停止时返回 false。
inline bool enqueue(State& st, std::function<void()> task)
{
    {
        std::lock_guard<std::mutex> lk(st.q_mutex);
        if (st.pool_stopped) {
            return false;
        }
        st.queue.push_back(std::move(task));
    }
    st.q_cv.notify_one();
    return true;
}

// 工作线程主循环：stop 后先排空队列再退出（drain 语义）。
inline void worker_loop(State* st)
{
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lk(st->q_mutex);
            st->q_cv.wait(lk, [st] { return st->pool_stopped || !st->queue.empty(); });
            if (st->queue.empty()) {
                return;  // 已停止且排空
            }
            task = std::move(st->queue.front());
            st->queue.pop_front();
        }
        try {
            task();
        } catch (...) {
            // 任务内部已截获回调异常，这里兜底防止工作线程终止
        }
    }
}

// 从路由表注销一个订阅。
inline void remove_entry(State& st, std::uint64_t id)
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

// 类型化订阅实现：类型检查 + 入 strand + 调度 drain。
template <class T>
struct SubImpl : SubBase
{
    std::function<void(std::shared_ptr<const T>)> cb;
    std::weak_ptr<State> state;

    void deliver(const Sample& s) override
    {
        if (s.type != std::type_index(typeid(T))) {
            mismatch.fetch_add(1, std::memory_order_relaxed);
            if (auto st = state.lock()) {
                st->type_mismatch.fetch_add(1, std::memory_order_relaxed);
            }
            return;
        }
        auto st = state.lock();
        if (!st) {
            return;
        }
        auto self = this->shared_from_this();
        bool need_schedule = false;
        {
            std::lock_guard<std::mutex> lk(this->strand_mutex);
            if (this->pending.size() >= st->capacity) {
                st->dropped.fetch_add(1, std::memory_order_relaxed);
                if (st->overflow == Overflow::DropNewest) {
                    return;
                }
                this->pending.pop_front();  // DropOldest
            }
            this->pending.push_back(s);
            need_schedule = !this->scheduled;
            this->scheduled = true;
        }
        if (need_schedule) {
            bool ok =
                enqueue(*st, [self, st] { static_cast<SubImpl<T>*>(self.get())->drain(*st); });
            if (!ok) {
                // 池已停止：复位调度标志，pending 中消息不再执行
                std::lock_guard<std::mutex> lk(this->strand_mutex);
                this->scheduled = false;
            }
        }
    }

    // 串行排空本订阅的待处理消息；回调执行期间不持 strand 锁，
    // 因此回调内重入发布到同一 topic 也不会死锁。
    void drain(State& st)
    {
        for (;;) {
            Sample s;
            {
                std::lock_guard<std::mutex> lk(this->strand_mutex);
                if (!this->active.load(std::memory_order_acquire) || this->pending.empty()) {
                    this->pending.clear();
                    this->scheduled = false;
                    return;
                }
                s = std::move(this->pending.front());
                this->pending.pop_front();
            }
            auto p = std::static_pointer_cast<const T>(s.data);
            try {
                this->cb(p);
            } catch (...) {
                st.callback_errors.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }
};

}  // namespace detail

// RAII 订阅句柄：析构或 reset() 即退订。可移动、不可复制。
// 退订不等待在途回调：尚未执行的已入队消息会被跳过。
class Subscription
{
public:
    Subscription() = default;
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;

    Subscription(Subscription&& other) noexcept
        : state_(std::move(other.state_))
        , impl_(std::move(other.impl_))
        , id_(other.id_)
    {
        other.id_ = 0;
    }

    Subscription& operator=(Subscription&& other) noexcept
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

    ~Subscription() { reset(); }

    void reset()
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

    std::uint64_t mismatch_count() const
    {
        return impl_ ? impl_->mismatch.load(std::memory_order_relaxed) : 0;
    }

    explicit operator bool() const { return impl_ != nullptr; }

private:
    friend class Bus;

    Subscription(std::weak_ptr<detail::State> st, std::shared_ptr<detail::SubBase> impl,
                 std::uint64_t id)
        : state_(std::move(st))
        , impl_(std::move(impl))
        , id_(id)
    {
    }

    std::weak_ptr<detail::State> state_;
    std::shared_ptr<detail::SubBase> impl_;
    std::uint64_t id_ = 0;
};

// 主对象：进程内 topic 路由器 + 内置工作线程池。
// 所有公开方法线程安全、可重入。不可复制、不可移动。
class Bus
{
public:
    struct Options
    {
        std::size_t workers = 1;            // 工作线程数（0 按 1 处理）
        std::size_t queue_capacity = 1024;  // 每订阅待处理消息上限
        Overflow overflow = Overflow::DropOldest;
    };

    struct Stats
    {
        std::uint64_t published = 0;        // 发布次数（close 后不计）
        std::uint64_t delivered = 0;        // 投递次数（含类型不匹配与入队后被丢弃的）
        std::uint64_t no_subscriber = 0;    // 无订阅者而丢弃的消息数
        std::uint64_t type_mismatch = 0;    // 类型不匹配次数
        std::uint64_t callback_errors = 0;  // 回调抛异常次数
        std::uint64_t dropped = 0;          // 队列满丢弃的消息数
    };

    // 构造函数在类外定义：嵌套类 Options 的默认成员初始化器
    // 不允许出现在同一外围类内的默认实参中。
    Bus();
    explicit Bus(Options opts);

    ~Bus() { close(); }

    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    // 发布：data 为 shared_ptr<const T>，所有订阅者零拷贝共享。
    // 可在任意线程调用，包括订阅回调内部。
    template <class T>
    void publish(const std::string& topic, std::shared_ptr<const T> data)
    {
        if (!data) {
            return;
        }
        auto st = state_;
        if (st->routes_closed.load(std::memory_order_acquire)) {
            return;
        }

        detail::Sample s;
        s.type = std::type_index(typeid(T));
        s.data = std::move(data);
        s.seq = st->seq.fetch_add(1, std::memory_order_relaxed) + 1;
        s.stamp = std::chrono::steady_clock::now();
        st->published.fetch_add(1, std::memory_order_relaxed);

        // 扇出前复制目标并释放路由锁：回调内可自由再发布/再订阅/退订。
        std::vector<std::weak_ptr<detail::SubBase>> targets;
        {
            std::shared_lock<std::shared_mutex> lk(st->route_mutex);
            auto it = st->topics.find(topic);
            if (it == st->topics.end() || it->second.empty()) {
                st->no_subscriber.fetch_add(1, std::memory_order_relaxed);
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
                    st->delivered.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }

    // 就地构造消息并发布，等价于 publish(topic, make_shared<T>(args...))。
    template <class T, class... Args>
    void emplace(const std::string& topic, Args&&... args)
    {
        publish<T>(topic, std::make_shared<T>(std::forward<Args>(args)...));
    }

    // 订阅：cb 在工作线程上异步执行，同一订阅串行 FIFO。
    // Bus 已 close 时返回空句柄。
    template <class T>
    Subscription subscribe(const std::string& topic,
                           std::function<void(std::shared_ptr<const T>)> cb)
    {
        auto st = state_;
        auto impl = std::make_shared<detail::SubImpl<T>>();
        impl->cb = std::move(cb);
        impl->state = st;
        std::uint64_t id = 0;
        {
            std::unique_lock<std::shared_mutex> lk(st->route_mutex);
            if (!st->routes_closed.load(std::memory_order_relaxed)) {
                id = st->next_id.fetch_add(1, std::memory_order_relaxed);
                st->topics[topic].push_back({id, impl});
                st->id_to_topic[id] = topic;
            }
        }
        if (id == 0) {
            return {};
        }
        return Subscription(st, std::move(impl), id);
    }

    std::size_t subscriber_count(const std::string& topic) const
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

    Stats stats() const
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

    // 停止：拒绝新发布/新订阅，排空在途任务后 join 工作线程。幂等。
    // 不可在工作线程的回调内调用。
    void close()
    {
        auto st = state_;
        st->routes_closed.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(st->q_mutex);
            if (st->pool_stopped) {
                return;
            }
            st->pool_stopped = true;
        }
        st->q_cv.notify_all();
        for (auto& w : st->workers) {
            if (w.joinable()) {
                w.join();
            }
        }
        st->workers.clear();
        std::unique_lock<std::shared_mutex> lk(st->route_mutex);
        st->topics.clear();
        st->id_to_topic.clear();
    }

private:
    std::shared_ptr<detail::State> state_;
};

inline Bus::Bus()
    : Bus(Options{})
{
}

inline Bus::Bus(Options opts)
    : state_(std::make_shared<detail::State>(opts.queue_capacity, opts.overflow))
{
    if (opts.workers == 0) {
        opts.workers = 1;
    }
    state_->workers.reserve(opts.workers);
    for (std::size_t i = 0; i < opts.workers; ++i) {
        state_->workers.emplace_back([st = state_.get()] { detail::worker_loop(st); });
    }
}

}  // namespace nbus