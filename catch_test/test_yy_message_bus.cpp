/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::MessageBus 核心语义测试
 * @file    test_yy_message_bus.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 覆盖：基本收发 / 零拷贝扇出 / 每订阅串行 FIFO / 多线程并发发布 /
 *       回调内重入发布 / 类型不匹配 / 回调异常 / 退订与 RAII /
 *       多实例隔离 / 多工作线程并行 / close 排空 / 句柄晚于 Bus 析构 / 队列溢出 /
 *       便捷退订 API。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "yy/message_bus.h"

#define DEFINE_MOD_NAME "test_message_bus"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std::chrono_literals;
using namespace yy;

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

static MessageBus::Options opts(std::size_t workers, std::size_t cap = 4096)
{
    MessageBus::Options o;
    o.workers = workers;
    o.queue_capacity = cap;
    return o;
}

// 1. 基本收发：emplace 发布，lambda 回调在工作线程收到消息
TEST_CASE("message_bus basic")
{
    MessageBus bus(opts(2));
    std::atomic<int> value{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { value.store(*v); });
    bus.emplace<int>("t", 42);
    REQUIRE(wait_until([&] { return value.load() == 42; }));
    REQUIRE(bus.subscriber_count("t") == 1);
}

// 2. 零拷贝扇出：同一 topic 的两个订阅者拿到同一指针
TEST_CASE("message_bus fanout zero copy")
{
    MessageBus bus(opts(2));
    std::atomic<const void*> p1{nullptr};
    std::atomic<const void*> p2{nullptr};
    auto s1 = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { p1.store(v.get()); });
    auto s2 = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) { p2.store(v.get()); });
    auto data = std::make_shared<const int>(7);
    const void* raw = data.get();
    bus.publish("t", data);
    REQUIRE(wait_until([&] { return p1.load() && p2.load(); }));
    REQUIRE(p1.load() == raw);
    REQUIRE(p2.load() == raw);
}

// 3. 每订阅串行 FIFO：4 个工作线程下，单订阅回调仍按发布顺序串行执行
//    （回调内不加锁写 vector，依赖 strand 的串行保证）
TEST_CASE("message_bus per subscription ordering")
{
    MessageBus bus(opts(4));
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
    REQUIRE(wait_until([&] { return done.load() == N; }));
    for (int i = 0; i < N; ++i) {
        REQUIRE(seq[i] == i);
    }
}

// 4. 多线程并发发布：4 线程 × 250 条，全部送达且不丢不重
TEST_CASE("message_bus multithread publish")
{
    MessageBus bus(opts(4));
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
    REQUIRE(wait_until([&] { return count.load() == T * M; }));
    auto st = bus.stats();
    REQUIRE(st.published == T * M);
    REQUIRE(st.delivered == T * M);
    REQUIRE(st.dropped == 0);
}

// 5. 可重入：回调内发布到其他 topic；以及回调内向自身 topic 再发布（链式）
TEST_CASE("message_bus reentrant publish")
{
    MessageBus bus(opts(2));
    std::atomic<int> pong{0};
    auto pong_sub = bus.subscribe<std::string>(
        "pong", [&](std::shared_ptr<const std::string>) { pong.fetch_add(1); });
    auto ping_sub = bus.subscribe<int>(
        "ping", [&](std::shared_ptr<const int>) { bus.emplace<std::string>("pong", "hi"); });
    bus.emplace<int>("ping", 1);
    REQUIRE(wait_until([&] { return pong.load() == 1; }));

    // 自循环：收到 v < 5 就发布 v+1，验证同订阅重入不死锁、顺序正确
    std::atomic<int> last{0};
    auto loop_sub = bus.subscribe<int>("loop", [&](std::shared_ptr<const int> v) {
        last.store(*v);
        if (*v < 5) {
            bus.emplace<int>("loop", *v + 1);
        }
    });
    bus.emplace<int>("loop", 1);
    REQUIRE(wait_until([&] { return last.load() == 5; }));
}

// 6. 类型不匹配：回调不触发，只计数，不影响同 topic 的正确订阅
TEST_CASE("message_bus type mismatch")
{
    MessageBus bus(opts(2));
    std::atomic<int> good{0};
    std::atomic<int> bad{0};
    auto s_good = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { good.fetch_add(1); });
    auto s_bad = bus.subscribe<std::string>(
        "t", [&](std::shared_ptr<const std::string>) { bad.fetch_add(1); });
    bus.emplace<int>("t", 1);
    bus.emplace<int>("t", 2);
    REQUIRE(wait_until([&] { return good.load() == 2; }));
    REQUIRE(bad.load() == 0);
    REQUIRE(s_bad.mismatch_count() == 2);
    REQUIRE(bus.stats().type_mismatch == 2);
}

// 7. 回调异常：被截获计数，后续消息照常投递
TEST_CASE("message_bus callback exception")
{
    MessageBus bus(opts(1));
    std::atomic<int> count{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) {
        count.fetch_add(1);
        if (*v == 0) {
            throw std::runtime_error("boom");
        }
    });
    bus.emplace<int>("t", 0);
    bus.emplace<int>("t", 1);
    REQUIRE(wait_until([&] { return count.load() == 2; }));
    REQUIRE(bus.stats().callback_errors == 1);
}

// 8. 退订：reset() 与 RAII 作用域析构都立即注销；句柄可移动
TEST_CASE("message_bus unsubscribe")
{
    MessageBus bus(opts(2));
    std::atomic<int> count{0};
    {
        auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { count.fetch_add(1); });
        bus.emplace<int>("t", 1);
        REQUIRE(wait_until([&] { return count.load() == 1; }));
        sub.reset();
        REQUIRE(!sub);
        REQUIRE(bus.subscriber_count("t") == 0);
        bus.emplace<int>("t", 2);  // 已退订：不再投递
    }  // 句柄析构再次 reset 应安全（幂等）
    bus.emplace<int>("t", 3);  // 无订阅者
    std::this_thread::sleep_for(20ms);
    REQUIRE(count.load() == 1);
    REQUIRE(bus.stats().no_subscriber == 2);

    // 移动句柄：原句柄置空，目标继续接收
    std::atomic<int> moved_count{0};
    auto a = bus.subscribe<int>("m", [&](std::shared_ptr<const int>) { moved_count.fetch_add(1); });
    auto b = std::move(a);
    REQUIRE(!a);
    REQUIRE(static_cast<bool>(b));
    bus.emplace<int>("m", 1);
    REQUIRE(wait_until([&] { return moved_count.load() == 1; }));
}

// 9. 多实例隔离：两个 Bus 的同名 topic 互不串扰
TEST_CASE("message_bus multi instance")
{
    MessageBus bus_a(opts(1));
    MessageBus bus_b(opts(1));
    std::atomic<int> a{0}, b{0};
    auto sa = bus_a.subscribe<int>("t", [&](std::shared_ptr<const int>) { a.fetch_add(1); });
    auto sb = bus_b.subscribe<int>("t", [&](std::shared_ptr<const int>) { b.fetch_add(1); });
    bus_a.emplace<int>("t", 1);
    REQUIRE(wait_until([&] { return a.load() == 1; }));
    std::this_thread::sleep_for(20ms);
    REQUIRE(b.load() == 0);
    bus_b.emplace<int>("t", 1);
    REQUIRE(wait_until([&] { return b.load() == 1; }));
}

// 10. 多工作线程并行：两个订阅的回调必须能同时运行
//     （A 的回调等待 B 开始；若线程池串行则会超时失败）
TEST_CASE("message_bus parallel workers")
{
    MessageBus bus(opts(2));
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
    REQUIRE(wait_until([&] { return a_started.load() && b_started.load() && a_saw_b.load(); }));
}

// 11. close 排空：close() 返回后所有已发布消息均已处理；之后发布/订阅被拒绝
TEST_CASE("message_bus close drain")
{
    std::atomic<int> count{0};
    MessageBus bus(opts(2));
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) {
        std::this_thread::sleep_for(1ms);
        count.fetch_add(1);
    });
    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        bus.emplace<int>("t", i);
    }
    bus.close();  // 排空在途任务后才返回
    REQUIRE(count.load() == N);
    const auto published = bus.stats().published;
    bus.emplace<int>("t", 0);  // 已关闭：忽略
    REQUIRE(bus.stats().published == published);
    auto late = bus.subscribe<int>("t", [](std::shared_ptr<const int>) {});
    REQUIRE(!late);
    bus.close();  // 幂等
}

// 12. 句柄晚于 Bus 析构：weak_ptr 兜底，reset/析构不崩溃
TEST_CASE("message_bus handle outlives bus")
{
    auto bus = std::make_unique<MessageBus>(opts(1));
    auto sub = bus->subscribe<int>("t", [](std::shared_ptr<const int>) {});
    bus->emplace<int>("t", 1);
    bus.reset();  // 先销毁 Bus
    sub.reset();  // 句柄退订应安全
    REQUIRE(!sub);
}

// 13. 队列溢出：慢回调 + 小容量，DropOldest 丢旧保新，最新消息必达
TEST_CASE("message_bus overflow")
{
    MessageBus::Options o = opts(1, 8);
    o.overflow = MessageBus::Overflow::DropOldest;
    MessageBus bus(o);
    std::atomic<int> last{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int> v) {
        std::this_thread::sleep_for(2ms);
        last.store(*v);
    });
    for (int i = 0; i < 100; ++i) {
        bus.emplace<int>("t", i);
    }
    REQUIRE(wait_until([&] { return last.load() == 99; }));
    REQUIRE(bus.stats().dropped > 0);

    // DropNewest：只验证丢弃计数生效
    MessageBus::Options o2 = opts(1, 8);
    o2.overflow = MessageBus::Overflow::DropNewest;
    MessageBus bus2(o2);
    std::atomic<int> count{0};
    auto sub2 = bus2.subscribe<int>("t", [&](std::shared_ptr<const int>) {
        std::this_thread::sleep_for(2ms);
        count.fetch_add(1);
    });
    for (int i = 0; i < 100; ++i) {
        bus2.emplace<int>("t", i);
    }
    REQUIRE(wait_until([&] { return bus2.stats().dropped > 0; }));
    REQUIRE(count.load() <= 100);
}

// 14. 便捷退订 API：bus.unsubscribe(句柄) 与 bus.unsubscribe(topic)
TEST_CASE("message_bus unsubscribe api")
{
    MessageBus bus(opts(2));
    std::atomic<int> count{0};
    auto sub = bus.subscribe<int>("t", [&](std::shared_ptr<const int>) { count.fetch_add(1); });
    bus.emplace<int>("t", 1);
    REQUIRE(wait_until([&] { return count.load() == 1; }));

    // 按句柄退订：等价于 sub.reset()，幂等
    bus.unsubscribe(sub);
    REQUIRE(!sub);
    REQUIRE(bus.subscriber_count("t") == 0);
    bus.unsubscribe(sub);  // 空句柄再退订应安全
    bus.emplace<int>("t", 2);
    std::this_thread::sleep_for(20ms);
    REQUIRE(count.load() == 1);

    // 按 topic 批量退订：无需逐个跟踪句柄
    std::atomic<int> c1{0}, c2{0};
    auto s1 = bus.subscribe<int>("m", [&](std::shared_ptr<const int>) { c1.fetch_add(1); });
    auto s2 = bus.subscribe<int>("m", [&](std::shared_ptr<const int>) { c2.fetch_add(1); });
    REQUIRE(bus.unsubscribe("m") == 2);
    REQUIRE(bus.subscriber_count("m") == 0);
    REQUIRE(bus.unsubscribe("m") == 0);     // 幂等
    REQUIRE(bus.unsubscribe("none") == 0);  // 不存在的 topic
    bus.emplace<int>("m", 1);
    std::this_thread::sleep_for(20ms);
    REQUIRE(c1.load() == 0);
    REQUIRE(c2.load() == 0);
    // 句柄仍非空但不再接收；reset/析构依然安全
    REQUIRE(static_cast<bool>(s1));
    s1.reset();
    s2.reset();

    // 回调内退订自身 topic（重入不死锁，后续消息被跳过）
    std::atomic<int> self_count{0};
    auto self_sub = bus.subscribe<int>("self", [&](std::shared_ptr<const int>) {
        self_count.fetch_add(1);
        bus.unsubscribe("self");
    });
    bus.emplace<int>("self", 1);
    bus.emplace<int>("self", 2);
    REQUIRE(wait_until([&] { return self_count.load() == 1; }));
    std::this_thread::sleep_for(20ms);
    REQUIRE(self_count.load() == 1);
    REQUIRE(bus.subscriber_count("self") == 0);
}