// demo.cpp —— nbus 最小示例：单个 main + lambda，不定义任何自定义类。
//
// 演示单主对象 API 的全部要点：
//   创建 Bus（配置工作线程数）→ subscribe 写回调 → 多线程 publish →
//   回调内重入发布 → 类型不匹配 → 退订 → 统计 → close。

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <nbus/nbus.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

// 轮询等待异步条件成立（演示用，生产代码可用 promise/条件变量）
template <class Pred>
static void wait_until(Pred pred)
{
    while (!pred()) {
        std::this_thread::sleep_for(1ms);
    }
}

int main()
{
    // ------------------------------------------------------------------
    // 1. 创建主对象：4 个工作线程，每订阅最多缓存 1024 条待处理消息。
    //    之后所有操作都只针对 bus 这一个对象。
    // ------------------------------------------------------------------
    nbus::Bus::Options opts;
    opts.workers = 4;
    nbus::Bus bus(opts);

    constexpr int kThreads = 4;
    constexpr int kPerThread = 100;
    constexpr int kTotal = kThreads * kPerThread;
    std::atomic<int> received{0};
    std::promise<void> done;
    auto done_f = done.get_future();

    // ------------------------------------------------------------------
    // 2. 订阅：写一个 lambda 即可，返回 RAII 句柄（析构自动退订）。
    //    回调在工作线程上异步执行；同一订阅串行且按发布顺序。
    // ------------------------------------------------------------------
    auto sub = bus.subscribe<int>("sensor", [&](std::shared_ptr<const int> v) {
        (void)v;
        if (received.fetch_add(1) + 1 == kTotal) {
            done.set_value();
        }
    });

    // ------------------------------------------------------------------
    // 3. 同一 topic 再订阅一个观察者：零拷贝扇出，两个回调拿到同一指针。
    // ------------------------------------------------------------------
    auto monitor = bus.subscribe<int>("sensor", [](std::shared_ptr<const int> v) {
        static std::atomic<int> printed{0};
        if (printed.fetch_add(1) < 3) {
            std::cout << "[monitor " << std::this_thread::get_id() << "] ptr=" << v.get()
                      << "  <- 与其他订阅者共享同一份数据\n";
        }
    });

    // ------------------------------------------------------------------
    // 4. 多线程并发发布：publish/emplace 线程安全，无需调用者加锁。
    // ------------------------------------------------------------------
    std::vector<std::thread> pubs;
    for (int t = 0; t < kThreads; ++t) {
        pubs.emplace_back([&bus, t] {
            for (int i = 0; i < kPerThread; ++i) {
                bus.emplace<int>("sensor", t * kPerThread + i);
            }
        });
    }
    for (auto& th : pubs) {
        th.join();
    }
    done_f.wait();
    std::cout << "sensor 收到 " << received.load() << "/" << kTotal << " 条\n";

    // ------------------------------------------------------------------
    // 5. API 可重入：回调内部直接再发布（ping -> pong），不会死锁。
    // ------------------------------------------------------------------
    std::promise<void> pong_done;
    auto pong_f = pong_done.get_future();
    auto pong_sub = bus.subscribe<std::string>("pong", [&](std::shared_ptr<const std::string> m) {
        std::cout << "[pong " << std::this_thread::get_id() << "] " << *m << "\n";
        pong_done.set_value();
    });
    auto ping_sub = bus.subscribe<int>("ping", [&](std::shared_ptr<const int>) {
        bus.emplace<std::string>("pong", "来自回调内部的发布");
    });
    bus.emplace<int>("ping", 1);
    pong_f.wait();

    // ------------------------------------------------------------------
    // 6. 类型不匹配：sensor 上发布 int，string 订阅不会触发回调，
    //    只累加 mismatch 计数（类型检查在发布线程同步完成）。
    // ------------------------------------------------------------------
    auto wrong = bus.subscribe<std::string>("sensor", [](std::shared_ptr<const std::string>) {
        std::cout << "BUG: 类型不匹配的回调不应被触发\n";
    });
    bus.emplace<int>("sensor", -1);
    std::cout << "类型不匹配次数: " << wrong.mismatch_count() << " (期望 1)\n";

    // ------------------------------------------------------------------
    // 7. 退订：reset() 立即注销（句柄析构时也会自动退订）。
    //    之后再发布，monitor 不再收到消息。
    // ------------------------------------------------------------------
    monitor.reset();
    bus.emplace<int>("sensor", -2);

    // ------------------------------------------------------------------
    // 8. 向没有订阅者的 topic 发布：安全丢弃，计入 no_subscriber。
    // ------------------------------------------------------------------
    bus.emplace<int>("nobody", 42);

    // ------------------------------------------------------------------
    // 9. 回调抛异常：总线截获并计入 callback_errors，不影响其他订阅。
    // ------------------------------------------------------------------
    auto boom_sub = bus.subscribe<int>(
        "boom", [](std::shared_ptr<const int>) { throw std::runtime_error("callback error"); });
    bus.emplace<int>("boom", 0);

    // 等待所有异步回调落定，再读取统计
    wait_until([&] { return received.load() == kTotal + 2; });
    wait_until([&] { return bus.stats().callback_errors == 1; });

    // ------------------------------------------------------------------
    // 10. 统计校验：
    //     published = 400(sensor) + 1(ping) + 1(pong) + 2(sensor 补发)
    //                 + 1(nobody) + 1(boom) = 406
    //     delivered = 400*2(sub+monitor) + 2*3(补发时 wrong 已订阅)
    //                 + 1(退订后只剩 sub+wrong) + 1(ping) + 1(pong) + 1(boom) = 808
    //     no_subscriber = 1，type_mismatch = 2，callback_errors = 1
    // ------------------------------------------------------------------
    auto st = bus.stats();
    std::cout << "bus stats: published=" << st.published << " delivered=" << st.delivered
              << " no_subscriber=" << st.no_subscriber << " type_mismatch=" << st.type_mismatch
              << " callback_errors=" << st.callback_errors << " dropped=" << st.dropped << "\n";

    const bool ok = received.load() == kTotal + 2 && st.published == 406 && st.delivered == 808 &&
                    st.no_subscriber == 1 && st.type_mismatch == 2 && st.callback_errors == 1 &&
                    st.dropped == 0 && wrong.mismatch_count() == 2;

    // ------------------------------------------------------------------
    // 11. 停止主对象：排空在途任务并 join 工作线程；之后 publish 被忽略。
    //     句柄即使晚于 bus 析构也安全（内部 weak_ptr 兜底）。
    // ------------------------------------------------------------------
    bus.close();
    bus.emplace<int>("sensor", -3);  // 已停止：不会再投递
    std::cout << (ok ? "DEMO OK\n" : "DEMO FAILED\n");
    return ok ? 0 : 1;
}