// lambda_demo.cpp —— 纯匿名函数（lambda）最小示例。
//
// 不定义任何自定义类，也不使用 Module 封装：消息直接用 int / std::string，
// 全部逻辑写在 main 里，用 lambda 作为订阅回调，逐一演示核心 API：
//   Bus / Publisher / Subscriber（内联与排队两种模式）/ Executor / 统计与退订。
//
// 线程模型要点：
//   - 内联订阅（不传 Executor）：回调在“发布者线程”上同步执行；
//   - 排队订阅（传入 Executor）：回调在“该 Executor 的工作线程”上异步执行。

#include <future>
#include <iostream>
#include <ipb/ipb.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

int main()
{
    // ------------------------------------------------------------------
    // 1. 创建总线：进程内的 topic 路由器。
    //    生命周期必须长于所有 Publisher / Subscriber / Executor。
    // ------------------------------------------------------------------
    ipb::Bus bus;

    // ------------------------------------------------------------------
    // 2. 创建发布者：绑定 topic "sensor"，消息类型为 int。
    //    Publisher 会自动为每条消息填充递增序号 seq 和时间戳 stamp。
    // ------------------------------------------------------------------
    ipb::Publisher<int> pub(bus, "sensor");

    constexpr int kMessages = 6;
    std::promise<void> done;  // 用于等待排队订阅处理完最后一条消息
    auto done_f = done.get_future();

    // ------------------------------------------------------------------
    // 3. 内联订阅：构造时不传 Executor，lambda 直接在发布者线程执行。
    //    回调参数是 shared_ptr<const int>：同一 topic 的多个订阅者共享
    //    同一份数据（零拷贝扇出），打印指针即可验证。
    // ------------------------------------------------------------------
    ipb::Subscriber<int> inline_sub(bus, "sensor", [](std::shared_ptr<const int> v) {
        std::cout << "[inline " << std::this_thread::get_id() << "] value=" << *v
                  << " ptr=" << v.get() << "\n";
    });

    // ------------------------------------------------------------------
    // 4. 排队订阅：先创建并启动一个 Executor（有界队列 + 单工作线程），
    //    再把它传给 Subscriber，lambda 就会改在 worker 线程上异步执行。
    //    对比上面内联回调打印的线程 id，可以直观看到两种模式的区别。
    // ------------------------------------------------------------------
    ipb::Executor worker("worker");
    worker.start();
    ipb::Subscriber<int> queued_sub(
        bus, "sensor",
        [&done, kMessages](std::shared_ptr<const int> v) {
            std::cout << "[queued " << std::this_thread::get_id() << "] value=" << *v
                      << " ptr=" << v.get() << "  <- 零拷贝：与 inline 订阅共享同一份数据\n";
            if (*v == kMessages - 1) {
                done.set_value();  // 最后一条：通知主线程
            }
        },
        worker);

    // ------------------------------------------------------------------
    // 5. 类型不匹配订阅：同一 topic 上订阅 std::string，而发布的是 int。
    //    回调永远不会触发，总线只累加 mismatch 计数，不影响其他订阅者。
    // ------------------------------------------------------------------
    ipb::Subscriber<std::string> wrong_sub(bus, "sensor", [](std::shared_ptr<const std::string>) {
        std::cout << "BUG: 类型不匹配的回调不应被触发\n";
    });

    std::cout << "topic \"sensor\" 上的订阅者数量: " << bus.subscriber_count("sensor") << "\n";

    // ------------------------------------------------------------------
    // 6. 发布消息：emplace(...) 就地构造 shared_ptr<const int> 并发布；
    //    也可以先构造好 shared_ptr 再调用 publish(...)，两者等价。
    //    每次 publish 都会扇出到上面 3 个订阅者（其中 1 个类型不匹配）。
    // ------------------------------------------------------------------
    for (int i = 0; i < kMessages; ++i) {
        pub.emplace(i);
    }

    done_f.wait();  // 等排队订阅处理完最后一条（内联回调此时早已执行完）

    std::cout << "类型不匹配次数: " << wrong_sub.mismatch_count() << " (期望 " << kMessages
              << ")\n";

    // ------------------------------------------------------------------
    // 7. 提前退订：reset() 立即注销订阅（析构时也会自动退订）。
    //    之后再发布，类型匹配的接收者只剩 queued_sub（wrong_sub 仍在
    //    订阅，但类型不匹配不会收到回调）。
    // ------------------------------------------------------------------
    inline_sub.reset();
    pub.emplace(100);
    std::cout << "退订后订阅者数量: " << bus.subscriber_count("sensor") << "\n";

    worker.stop();  // 默认 drain=true：排空在途任务（含上面那条 100）后再退出

    // ------------------------------------------------------------------
    // 8. 向没有订阅者的 topic 发布：消息被安全丢弃，计入 no_subscriber。
    // ------------------------------------------------------------------
    ipb::Publisher<int> orphan_pub(bus, "nobody");
    orphan_pub.emplace(42);

    // ------------------------------------------------------------------
    // 9. 回调抛异常：总线在边界处截获，只累加 callback_errors，
    //    不会穿透到发布者线程，也不会影响其他订阅者。
    // ------------------------------------------------------------------
    ipb::Subscriber<int> boom_sub(bus, "boom", [](std::shared_ptr<const int>) {
        throw std::runtime_error("callback error");
    });
    ipb::Publisher<int> boom_pub(bus, "boom");
    boom_pub.emplace(0);
    std::cout << "回调抛异常后主线程仍正常运行\n";

    // ------------------------------------------------------------------
    // 10. 查看总线统计并校验结果。
    //     published     = 6(sensor) + 1(退订后) + 1(nobody) + 1(boom) = 9
    //     delivered     = 6*3 + 1*2 + 1(boom) = 21
    //                     （类型不匹配的订阅也算一次投递，只是回调不触发）
    //     no_subscriber = 1，type_mismatch = 6 + 1(退订后那条) = 7，
    //     callback_errors = 1
    // ------------------------------------------------------------------
    auto st = bus.stats();
    std::cout << "bus stats: published=" << st.published << " delivered=" << st.delivered
              << " no_subscriber=" << st.no_subscriber << " type_mismatch=" << st.type_mismatch
              << " callback_errors=" << st.callback_errors << "\n";

    const bool ok = st.published == 9 && st.delivered == 21 && st.no_subscriber == 1 &&
                    st.type_mismatch == kMessages + 1 && st.callback_errors == 1 &&
                    wrong_sub.mismatch_count() == kMessages + 1;

    // ------------------------------------------------------------------
    // 11. 停止总线：清空路由表，之后的 publish 会被忽略。
    //     注意顺序：先停 Executor，再让订阅者/发布者析构，最后停 Bus。
    // ------------------------------------------------------------------
    bus.stop();
    pub.emplace(-1);  // 已停止：不会再投递
    std::cout << (ok ? "DEMO OK\n" : "DEMO FAILED\n");
    return ok ? 0 : 1;
}