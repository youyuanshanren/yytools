#include <atomic>
#include <future>
#include <iostream>
#include <ipb/ipb.hpp>
#include <memory>
#include <thread>
#include <typeindex>

#include "module.hpp"  // 示例级 Module 封装（examples/），仅 test_module_chain 用到

struct Msg
{
    int v;
};

struct Other
{
    double x;
};

static int failures = 0;
#define CHECK(cond)                                                   \
    do {                                                              \
        if (!(cond)) {                                                \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n"; \
            ++failures;                                               \
        }                                                             \
    } while (0)

static void test_sample()
{
    auto p = std::make_shared<const Msg>(Msg{42});
    auto s = ipb::Sample::wrap<Msg>(p);
    CHECK(static_cast<bool>(s));
    CHECK(s.type() == std::type_index(typeid(Msg)));
    auto q = s.as<Msg>();
    CHECK(q && q.get() == p.get());
    CHECK(s.as<Other>() == nullptr);
    CHECK(s.use_count() >= 2);
    CHECK(s.raw() == p.get());
}

static void test_inline_pubsub()
{
    ipb::Bus bus;
    std::shared_ptr<const Msg> got;
    ipb::Subscriber<Msg> sub(bus, "t", [&](std::shared_ptr<const Msg> m) { got = m; });
    ipb::Publisher<Msg> pub(bus, "t");
    auto p = std::make_shared<const Msg>(Msg{7});
    pub.publish(p);
    CHECK(got.get() == p.get());
    CHECK(bus.subscriber_count("t") == 1);
}

static void test_fanout_zerocopy()
{
    ipb::Bus bus;
    std::shared_ptr<const Msg> a, b;
    ipb::Subscriber<Msg> s1(bus, "f", [&](std::shared_ptr<const Msg> m) { a = m; });
    ipb::Subscriber<Msg> s2(bus, "f", [&](std::shared_ptr<const Msg> m) { b = m; });
    ipb::Publisher<Msg> pub(bus, "f");
    auto p = std::make_shared<const Msg>(Msg{1});
    pub.publish(p);
    CHECK(a.get() == p.get());
    CHECK(b.get() == p.get());
    CHECK(p.use_count() >= 3);
}

static void test_queued_cross_thread()
{
    ipb::Bus bus;
    ipb::Executor exec("test", 16);
    exec.start();
    std::promise<std::thread::id> tid_p;
    std::promise<std::shared_ptr<const Msg>> val_p;
    ipb::Subscriber<Msg> sub(
        bus, "q",
        [&](std::shared_ptr<const Msg> m) {
            tid_p.set_value(std::this_thread::get_id());
            val_p.set_value(m);
        },
        exec);
    auto p = std::make_shared<const Msg>(Msg{9});
    ipb::Publisher<Msg> pub(bus, "q");
    pub.publish(p);
    CHECK(val_p.get_future().get().get() == p.get());
    CHECK(tid_p.get_future().get() != std::this_thread::get_id());
    exec.stop();
}

static void test_type_mismatch()
{
    ipb::Bus bus;
    int calls = 0;
    ipb::Subscriber<Msg> sub(bus, "m", [&](std::shared_ptr<const Msg>) { ++calls; });
    ipb::Publisher<Other> pub(bus, "m");
    pub.publish(std::make_shared<const Other>(Other{1.0}));
    CHECK(calls == 0);
    CHECK(sub.mismatch_count() == 1);
    CHECK(bus.stats().type_mismatch == 1);
}

static void test_unsubscribe()
{
    ipb::Bus bus;
    int calls = 0;
    {
        ipb::Subscriber<Msg> sub(bus, "u", [&](std::shared_ptr<const Msg>) { ++calls; });
        ipb::Publisher<Msg> pub(bus, "u");
        pub.publish(std::make_shared<const Msg>(Msg{1}));
        CHECK(calls == 1);
    }
    ipb::Publisher<Msg> pub(bus, "u");
    pub.publish(std::make_shared<const Msg>(Msg{2}));
    CHECK(calls == 1);
    CHECK(bus.subscriber_count("u") == 0);
}

static void test_overflow_drop_oldest()
{
    ipb::Executor exec("ov", 2, ipb::Overflow::DropOldest);
    std::atomic<int> sum{0};
    CHECK(exec.post([&] { sum += 1; }));
    CHECK(exec.post([&] { sum += 2; }));
    CHECK(exec.post([&] { sum += 4; }));
    CHECK(exec.dropped() == 1);
    exec.start();
    exec.stop();
    CHECK(sum.load() == 6);
}

static void test_module_chain()
{
    ipb::Bus bus;

    struct Src : ipb::Module
    {
        ipb::Publisher<Msg> out;

        explicit Src(ipb::Bus& b)
            : Module(b, "src")
            , out(output<Msg>("a"))
        {
        }

        void onStart() override
        {
            executor().post([this] { out.publish(std::make_shared<const Msg>(Msg{5})); });
        }
    };

    struct Dst : ipb::Module
    {
        std::promise<int> done;

        explicit Dst(ipb::Bus& b)
            : Module(b, "dst")
        {
            input<Msg>("a", [this](std::shared_ptr<const Msg> m) { done.set_value(m->v * 2); });
        }
    };

    Src src(bus);
    Dst dst(bus);
    auto f = dst.done.get_future();
    src.start();
    dst.start();
    CHECK(f.get() == 10);
    src.stop();
    dst.stop();
}

int main()
{
    test_sample();
    test_inline_pubsub();
    test_fanout_zerocopy();
    test_queued_cross_thread();
    test_type_mismatch();
    test_unsubscribe();
    test_overflow_drop_oldest();
    test_module_chain();
    if (failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << failures << " FAILURES\n";
    return 1;
}