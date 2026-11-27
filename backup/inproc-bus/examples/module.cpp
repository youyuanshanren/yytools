#include "module.hpp"

#include <utility>

namespace ipb {

Module::Module(Bus& bus, std::string name, std::size_t queueCapacity)
    : bus_(bus)
    , name_(std::move(name))
    , executor_(name_ + ".exec", queueCapacity)
{
}

Module::~Module()
{
    shutdown(false);
}

void Module::start()
{
    if (started_ || stopped_) {
        return;
    }
    started_ = true;
    executor_.start();
    onStart();
}

void Module::stop()
{
    shutdown(true);
}

void Module::shutdown(bool drain)
{
    if (stopped_) {
        return;
    }
    stopped_ = true;
    subs_.clear();
    onStop();
    // 析构路径（drain=false）丢弃未执行任务：此时派生类成员已析构，
    // 再执行捕获 this 的回调就是 UAF。显式 stop() 仍排空在途数据。
    executor_.stop(drain);
    started_ = false;
}

}  // namespace ipb