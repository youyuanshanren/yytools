// test_nbus.cpp —— nbus 核心语义测试（无第三方测试框架，断言失败即抛异常）。
//
// 覆盖：基本收发 / 零拷贝扇出 / 每订阅串行 FIFO / 多线程并发发布 /
//       回调内重入发布 / 类型不匹配 / 回调异常 / 退订与 RAII /
//       多实例隔离 / 多工作线程并行 / close 排空 / 句柄晚于 Bus 析构 / 队列溢出。

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <nbus/nbus.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

#define CHECK(cond)                                                                           \
    do {                                                                                      \
        if (!(cond))                                                                          \
            throw std::runtime_error(std::string("CHECK 失败: ") + #cond + " @ " + __FILE__ + \
                                     ":" + std::to_string(__LINE__));                         \
    } while (0)

// 带超时的轮询等待，避免异步回调未落定导致误判
template <class Pred>
static bool wait_until(Pred pred, std::chrono::milliseconds timeout = 5000ms)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

static nbus::Bus::Options opts(std::size_t workers, std::size_t cap = 4096)
{
    nbus::Bus::Options o;
    o.workers = workers;
    o.queue_capacity = cap;
    return o;
}

// 1. 基本收发：emplace 发布，lambda 回调在工作线程收到消息
static void test_basic()
{
    nbus::Bus bus(opts(2));
    std::atomic<int> value{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { value.store(*v); });
    bus.emplace<int>("t", 42);
    CHECK(wait_until([&] { return value.load() == 42; }));
    CHECK(bus.subscriber_count("t") == 1);
}

// 2. 零拷贝扇出：同一 topic 的两个订阅者拿到同一指针
static void test_fanout_zero_copy()
{
    nbus::Bus bus(opts(2));
    std::atomic<const void*> p1{nullptr};
    std::atomic<const void*> p2{nullptr};
    auto s1 = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { p1.store(v.get()); });
    auto s2 = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { p2.store(v.get()); });
    auto data = std::make_shared<const int>(7);
    const void* raw = data.get();
    bus.publish("t", data);
    CHECK(wait_until([&] { return p1.load() && p2.load(); }));
    CHECK(p1.load() == raw);
    CHECK(p2.load() == raw);
}

// 3. 每订阅串行 FIFO：4 个工作线程下，单订阅回调仍按发布顺序串行执行
//    （回调内不加锁写 vector，依赖 strand 的串行保证）
static void test_per_sub_ordering()
{
    nbus::Bus bus(opts(4));
    std::vector<int> seq;
    std::atomic<std::size_t> done{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) {
        seq.push_back(*v);
        done.fetch_add(1);  // 原子计数同步，主线程据此安全读取 seq
    });
    constexpr int N = 2000;
    for (int i = 0; i < N; ++i) {
        bus.emplace<int>("t", i);
    }
    CHECK(wait_until([&] { return done.load() == N; }));
    for (int i = 0; i < N; ++i) {
        CHECK(seq[i] == i);
    }
}

// 4. 多线程并发发布：4 线程 × 250 条，全部送达且不丢不重
static void test_multithread_publish()
{
    nbus::Bus bus(opts(4));
    constexpr int T = 4, M = 250;
    std::atomic<int> count{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { count.fetch_add(1); });
    std::vector<std::thread> pubs;
    for (int t = 0; t < T; ++t) {
        pubs.emplace_back([&bus] {
            for (int i = 0; i < M; ++i) {
                bus.emplace<int>("t", i);
            }
        });
    }
    for (auto& th : pubs) {
        th.join();
    }
    CHECK(wait_until([&] { return count.load() == T * M; }));
    auto st = bus.stats();
    CHECK(st.published == T * M);
    CHECK(st.delivered == T * M);
    CHECK(st.dropped == 0);
}

// 5. 可重入：回调内发布到其他 topic；以及回调内向自身 topic 再发布（链式）
static void test_reentrant_publish()
{
    nbus::Bus bus(opts(2));
    std::atomic<int> pong{0};
    auto pong_sub = bus.subscribe<std::string>(
        "pong", [&](std::shared_ptr<const std::string>) { pong.fetch_add(1); });
    auto ping_sub = bus.subscribe<int>(
        "ping", [&](std::shared_ptr<const int>) { bus.emplace<std::string>("pong", "hi"); });
    bus.emplace<int>("ping", 1);
    CHECK(wait_until([&] { return pong.load() == 1; }));

    // 自循环：收到 v < 5 就发布 v+1，验证同订阅重入不死锁、顺序正确
    std::atomic<int> last{0};
    auto loop_sub = bus.subscribe<int>("loop", [&](std::shared_ptr<const int> v) {
        last.store(*v);
        if (*v < 5) {
            bus.emplace<int>("loop", *v + 1);
        }
    });
    bus.emplace<int>("loop", 1);
    CHECK(wait_until([&] { return last.load() == 5; }));
}

// 6. 类型不匹配：回调不触发，只计数，不影响同 topic 的正确订阅
static void test_type_mismatch()
{
    nbus::Bus bus(opts(2));
    std::atomic<int> good{0};
    std::atomic<int> bad{0};
    auto s_good = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { good.fetch_add(1); });
    auto s_bad = bus.subscribe<std::string>(
        "t", [&](std::shared_ptr<const std::string>) { bad.fetch_add(1); });
    bus.emplace<int>("t", 1);
    bus.emplace<int>("t", 2);
    CHECK(wait_until([&] { return good.load() == 2; }));
    CHECK(bad.load() == 0);
    CHECK(s_bad.mismatch_count() == 2);
    CHECK(bus.stats().type_mismatch == 2);
}

// 7. 回调异常：被截获计数，后续消息照常投递
static void test_callback_exception()
{
    nbus::Bus bus(opts(1));
    std::atomic<int> count{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) {
        count.fetch_add(1);
        if (*v == 0) {
            throw std::runtime_error("boom");
        }
    });
    bus.emplace<int>("t", 0);
    bus.emplace<int>("t", 1);
    CHECK(wait_until([&] { return count.load() == 2; }));
    CHECK(bus.stats().callback_errors == 1);
}

// 8. 退订：reset() 与 RAII 作用域析构都立即注销
static void test_unsubscribe()
{
    nbus::Bus bus(opts(2));
    std::atomic<int> count{0};
    {
        auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { count.fetch_add(1); });
        bus.emplace<int>("t", 1);
        CHECK(wait_until([&] { return count.load() == 1; }));
        sub.reset();
        CHECK(!sub);
        CHECK(bus.subscriber_count("t") == 0);
        bus.emplace<int>("t", 2);  // 已退订：不再投递
    }  // 句柄析构再次 reset 应安全（幂等）
    bus.emplace<int>("t", 3);  // 无订阅者
    std::this_thread::sleep_for(20ms);
    CHECK(count.load() == 1);
    CHECK(bus.stats().no_subscriber == 2);

    // 移动句柄：原句柄置空，目标继续接收
    std::atomic<int> moved_count{0};
    auto a = bus.subscribe<int>("m", [&](std::shared_ptr<const int>) { moved_count.fetch_add(1); });
    auto b = std::move(a);
    CHECK(!a);
    CHECK(static_cast<bool>(b));
    bus.emplace<int>("m", 1);
    CHECK(wait_until([&] { return moved_count.load() == 1; }));
}

// 9. 多实例隔离：两个 Bus 的同名 topic 互不串扰
static void test_multi_instance()
{
    nbus::Bus bus_a(opts(1));
    nbus::Bus bus_b(opts(1));
    std::atomic<int> a{0}, b{0};
    auto sa = bus_a.subscribe<int>("t", [&](std::shared_ptr<const int>) { a.fetch_add(1); });
    auto sb = bus_b.subscribe<int>("t", [&](std::shared_ptr<const int>) { b.fetch_add(1); });
    bus_a.emplace<int>("t", 1);
    CHECK(wait_until([&] { return a.load() == 1; }));
    std::this_thread::sleep_for(20ms);
    CHECK(b.load() == 0);
    bus_b.emplace<int>("t", 1);
    CHECK(wait_until([&] { return b.load() == 1; }));
}

// 10. 多工作线程并行：两个订阅的回调必须能同时运行
//     （A 的回调等待 B 开始；若线程池串行则会超时失败）
static void test_parallel_workers()
{
    nbus::Bus bus(opts(2));
    std::atomic<bool> a_started{false}, b_started{false}, a_saw_b{false};
    auto sa = bus.subscribe<int>("a", [&](std::shared_ptr<const int>) {
        a_started.store(true);
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (!b_started.load() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(1ms);
        }
        a_saw_b.store(b_started.load());
    });
    auto sb = bus.subscribe<int>("b", [&](std::shared_ptr<const int>) { b_started.store(true); });
    bus.emplace<int>("a", 1);
    bus.emplace<int>("b", 1);
    CHECK(wait_until([&] { return a_started.load() && b_started.load() && a_saw_b.load(); }));
}

// 11. close 排空：close() 返回后所有已发布消息均已处理；之后发布/订阅被拒绝
static void test_close_drain()
{
    std::atomic<int> count{0};
    nbus::Bus bus(opts(2));
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) {
        std::this_thread::sleep_for(1ms);
        count.fetch_add(1);
    });
    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        bus.emplace<int>("t", i);
    }
    bus.close();  // 排空在途任务后才返回
    CHECK(count.load() == N);
    const auto published = bus.stats().published;
    bus.emplace<int>("t", 0);  // 已关闭：忽略
    CHECK(bus.stats().published == published);
    auto late = bus.subscribe<int>("t", [](std::shared_ptr<const int>) {});
    CHECK(!late);
    bus.close();  // 幂等
}

// 12. 句柄晚于 Bus 析构：weak_ptr 兜底，reset/析构不崩溃
static void test_handle_outlives_bus()
{
    auto bus = std::make_unique<nbus::Bus>(opts(1));
    auto sub = bus->subscribe<int>("t", [](std::shared_ptr<const int>) {});
    bus->emplace<int>("t", 1);
    bus.reset();  // 先销毁 Bus
    sub.reset();  // 句柄退订应安全
    CHECK(!sub);
}

// 13. 队列溢出：慢回调 + 小容量，DropOldest 丢旧保新，最新消息必达
static void test_overflow()
{
    nbus::Bus::Options o = opts(1, 8);
    o.overflow = nbus::Overflow::DropOldest;
    nbus::Bus bus(o);
    std::atomic<int> last{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) {
        std::this_thread::sleep_for(2ms);
        last.store(*v);
    });
    for (int i = 0; i < 100; ++i) {
        bus.emplace<int>("t", i);
    }
    CHECK(wait_until([&] { return last.load() == 99; }));
    CHECK(bus.stats().dropped > 0);

    // DropNewest：只验证丢弃计数生效
    nbus::Bus::Options o2 = opts(1, 8);
    o2.overflow = nbus::Overflow::DropNewest;
    nbus::Bus bus2(o2);
    std::atomic<int> count{0};
    auto sub2 = bus2.subscribe<int>("t", [&](std::shared_ptr<const int>) {
        std::this_thread::sleep_for(2ms);
        count.fetch_add(1);
    });
    for (int i = 0; i < 100; ++i) {
        bus2.emplace<int>("t", i);
    }
    CHECK(wait_until([&] { return bus2.stats().dropped > 0; }));
    CHECK(count.load() <= 100);
}

int main()
{
    struct Case
    {
        const char* name;
        void (*fn)();
    };

    const Case cases[] = {
        {              "basic",               test_basic},
        {   "fanout_zero_copy",    test_fanout_zero_copy},
        {   "per_sub_ordering",    test_per_sub_ordering},
        {"multithread_publish", test_multithread_publish},
        {  "reentrant_publish",   test_reentrant_publish},
        {      "type_mismatch",       test_type_mismatch},
        { "callback_exception",  test_callback_exception},
        {        "unsubscribe",         test_unsubscribe},
        {     "multi_instance",      test_multi_instance},
        {   "parallel_workers",    test_parallel_workers},
        {        "close_drain",         test_close_drain},
        {"handle_outlives_bus", test_handle_outlives_bus},
        {           "overflow",            test_overflow},
    };
    int failed = 0;
    for (const auto& c : cases) {
        try {
            c.fn();
            std::printf("[PASS] %s\n", c.name);
        } catch (const std::exception& e) {
            std::printf("[FAIL] %s: %s\n", c.name, e.what());
            ++failed;
        }
    }
    std::printf("%zu 个用例，%d 个失败\n", sizeof(cases) / sizeof(cases[0]), failed);
    return failed == 0 ? 0 : 1;
}