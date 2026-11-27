#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <ipb/ipb.hpp>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "module.hpp"  // 示例级 Module 封装，非核心库头文件

using namespace std::chrono_literals;

static std::mutex g_log;

struct Frame
{
    int id = 0;
    std::vector<float> samples;
};

struct Stats
{
    int id = 0;
    double mean = 0.0;
};

static std::string tid()
{
    std::ostringstream os;
    os << std::this_thread::get_id();
    return os.str();
}

class SourceModule : public ipb::Module
{
public:
    SourceModule(ipb::Bus& bus, int total)
        : ipb::Module(bus, "source")
        , total_(total)
        , out_(output<Frame>("frame"))
    {
    }

protected:
    void onStart() override
    {
        executor().post([this] { produce(); });
    }

    void onStop() override { halt_.store(true); }

private:
    void produce()
    {
        if (halt_.load() || count_ >= total_) {
            return;
        }
        auto f = std::make_shared<Frame>();
        f->id = count_;
        f->samples = {float(count_), float(count_ + 1), float(count_ + 2), float(count_ + 3)};
        {
            std::lock_guard<std::mutex> lk(g_log);
            std::cout << "[source  " << tid() << "] publish frame " << f->id << " data=" << f.get()
                      << "\n";
        }
        out_.publish(f);
        ++count_;
        std::this_thread::sleep_for(5ms);
        executor().post([this] { produce(); });
    }

    int total_;
    int count_ = 0;
    std::atomic<bool> halt_{false};
    ipb::Publisher<Frame> out_;
};

class GainModule : public ipb::Module
{
public:
    GainModule(ipb::Bus& bus, float gain)
        : ipb::Module(bus, "gain")
        , gain_(gain)
        , out_(output<Frame>("frame/gain"))
    {
        input<Frame>("frame", [this](std::shared_ptr<const Frame> f) { onFrame(std::move(f)); });
    }

private:
    void onFrame(std::shared_ptr<const Frame> f)
    {
        {
            std::lock_guard<std::mutex> lk(g_log);
            std::cout << "[gain    " << tid() << "] frame " << f->id << " data=" << f.get()
                      << " use_count=" << f.use_count() << "\n";
        }
        auto o = std::make_shared<Frame>(*f);
        for (auto& s : o->samples) {
            s *= gain_;
        }
        out_.publish(std::move(o));
    }

    float gain_;
    ipb::Publisher<Frame> out_;
};

class StatsModule : public ipb::Module
{
public:
    explicit StatsModule(ipb::Bus& bus)
        : ipb::Module(bus, "stats")
        , out_(output<Stats>("stats"))
    {
        input<Frame>("frame/gain",
                     [this](std::shared_ptr<const Frame> f) { onFrame(std::move(f)); });
    }

private:
    void onFrame(std::shared_ptr<const Frame> f)
    {
        double sum = 0;
        for (float v : f->samples) {
            sum += v;
        }
        auto s = std::make_shared<Stats>();
        s->id = f->id;
        s->mean = f->samples.empty() ? 0.0 : sum / static_cast<double>(f->samples.size());
        out_.publish(std::move(s));
    }

    ipb::Publisher<Stats> out_;
};

class SinkModule : public ipb::Module
{
public:
    SinkModule(ipb::Bus& bus, int expected, std::promise<void>& done)
        : ipb::Module(bus, "sink")
        , expected_(expected)
        , done_(done)
    {
        input<Stats>("stats", [this](std::shared_ptr<const Stats> s) { onStats(std::move(s)); });
    }

private:
    void onStats(std::shared_ptr<const Stats> s)
    {
        {
            std::lock_guard<std::mutex> lk(g_log);
            std::cout << "[sink    " << tid() << "] frame " << s->id << " mean=" << s->mean << "\n";
        }
        if (++count_ == expected_) {
            done_.set_value();
        }
    }

    int expected_;
    int count_ = 0;
    std::promise<void>& done_;
};

class MonitorModule : public ipb::Module
{
public:
    explicit MonitorModule(ipb::Bus& bus)
        : ipb::Module(bus, "monitor")
    {
        input<Frame>("frame", [this](std::shared_ptr<const Frame> f) {
            std::lock_guard<std::mutex> lk(g_log);
            std::cout << "[monitor " << tid() << "] frame " << f->id << " data=" << f.get()
                      << " use_count=" << f.use_count()
                      << "  <- same pointer as source: zero-copy fan-out\n";
        });
    }
};

int main()
{
    ipb::Bus bus;
    constexpr int kFrames = 8;

    SourceModule source(bus, kFrames);
    GainModule gain(bus, 2.0f);
    StatsModule stats(bus);
    std::promise<void> done;
    auto done_f = done.get_future();
    SinkModule sink(bus, kFrames, done);
    MonitorModule monitor(bus);

    ipb::Subscriber<int> wrong_type(bus, "stats", [](std::shared_ptr<const int>) {
        std::cout << "BUG: wrong-type callback fired\n";
    });

    source.start();
    gain.start();
    stats.start();
    sink.start();
    monitor.start();

    done_f.wait();

    source.stop();
    gain.stop();
    stats.stop();
    sink.stop();
    monitor.stop();

    std::cout << "\nwrong-type subscriber mismatches: " << wrong_type.mismatch_count()
              << " (expected " << kFrames << ")\n";
    auto st = bus.stats();
    std::cout << "bus stats: published=" << st.published << " delivered=" << st.delivered
              << " no_subscriber=" << st.no_subscriber << " type_mismatch=" << st.type_mismatch
              << "\n";
    bus.stop();

    bool ok = wrong_type.mismatch_count() == kFrames;
    std::cout << (ok ? "DEMO OK\n" : "DEMO FAILED\n");
    return ok ? 0 : 1;
}