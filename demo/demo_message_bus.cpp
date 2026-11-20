/************************************************************************
 * @brief   yy::MessageBus 进程内消息总线示例
 * @file    demo_message_bus.cpp
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 演示：基本发布/订阅、零拷贝扇出、回调内重入发布（ping-pong）、
 *       便捷退订（按句柄 / 按 topic）、统计信息、close 排空。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#include "yy/message_bus.h"

int main()
{
    std::cout << "=== MessageBus Demo ===\n" << std::endl;

    // 创建总线主对象：2 个工作线程，每订阅队列上限 1024
    yy::MessageBus::Options opts;
    opts.workers = 2;
    yy::MessageBus bus(opts);

    // 测试1: 基本发布/订阅 + 零拷贝扇出
    std::cout << "[Test 1] Publish / subscribe, zero-copy fanout" << std::endl;
    std::atomic<int> received{0};
    auto sub1 = bus.subscribe<int>("sensor", [&](std::shared_ptr<const int> v) {
        std::cout << "  subscriber 1 got: " << *v << std::endl;
        received.fetch_add(1);
    });
    auto sub2 = bus.subscribe<int>("sensor", [&](std::shared_ptr<const int> v) {
        std::cout << "  subscriber 2 got: " << *v << " (same data pointer)" << std::endl;
        received.fetch_add(1);
    });
    bus.emplace<int>("sensor", 42);
    while (received.load() < 2) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::cout << "  subscriber_count(sensor): " << bus.subscriber_count("sensor") << std::endl;
    std::cout << std::endl;

    // 测试2: 回调内重入发布（ping-pong 链式）
    std::cout << "[Test 2] Reentrant publish (ping-pong)" << std::endl;
    std::atomic<int> pong{0};
    auto pong_sub = bus.subscribe<std::string>("pong", [&](std::shared_ptr<const std::string> msg) {
        std::cout << "  pong got: " << *msg << std::endl;
        pong.fetch_add(1);
    });
    auto ping_sub = bus.subscribe<int>("ping", [&](std::shared_ptr<const int> v) {
        std::cout << "  ping got: " << *v << ", reply pong" << std::endl;
        bus.emplace<std::string>("pong", "hello from ping callback");
    });
    bus.emplace<int>("ping", 1);
    while (pong.load() < 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::cout << std::endl;

    // 测试3: 便捷退订（按句柄 / 按 topic 批量）
    std::cout << "[Test 3] Unsubscribe by handle / by topic" << std::endl;
    bus.unsubscribe(sub1);  // 等价于 sub1.reset()
    std::cout << "  after unsubscribe(sub1), subscriber_count(sensor): "
              << bus.subscriber_count("sensor") << std::endl;
    auto tmp = bus.subscribe<int>("temp", [](std::shared_ptr<const int>) {});
    std::cout << "  unsubscribe(\"temp\") removed: " << bus.unsubscribe("temp") << std::endl;
    std::cout << std::endl;

    // 测试4: 统计信息 + close 排空
    std::cout << "[Test 4] Stats and close (drain)" << std::endl;
    for (int i = 0; i < 10; ++i) {
        bus.emplace<int>("sensor", i);
    }
    bus.close();  // 返回后所有已发布消息均已处理
    auto st = bus.stats();
    std::cout << "  published: " << st.published << ", delivered: " << st.delivered
              << ", no_subscriber: " << st.no_subscriber << ", dropped: " << st.dropped
              << std::endl;

    std::cout << "\n=== Demo finished ===" << std::endl;
    return 0;
}