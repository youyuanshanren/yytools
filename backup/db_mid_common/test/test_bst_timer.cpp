#include <thread>

#include "bst_mid_common"

// #define CATCH_CONFIG_MAIN
// #define CATCH_CONFIG_RUNNER
// #include "catch.hpp"

using namespace std;
using namespace db;

// using namespace Catch;
// using namespace Matchers;

// TEST_CASE("timer")

int main(int argc, char* argv[])
{
    QueueTimer::LaterWorkOnce([]() { bstInfo("later work once"); }, 2000);
    bool bwait = true;

    QueueTimer t1(500, true);

    auto now = GetMilliSecondsCount();
    bstInfo("now :%ld", now);
    t1.setCallBack([&]() {
        static int time = 0;
        time++;
        auto nowtime = GetMilliSecondsCount();
        bstInfo("time1 timeout time:[%d],[%ld]", time, nowtime);
        if (time > 10)
        {
            t1.stop();
            bwait = false;
        }
    });

    t1.start();

    auto fun = []() { bstInfo("time2 timeout"); };

    QueueTimer t2(1000, fun, true);
    t2.start();

    QueueTimer t3(500, true);
    t3.setCallBack([&]() {
        static auto num = 500;
        num += 55;
        static long last = 0;
        auto now1 = GetMilliSecondsCount();
        bstInfo("time3 timeout :%ld, timernum:[%d], [%ld]", now1, num * 1000,
                now1 - last);
        last = now1;
        t1.restart();
        t3.start(num);
    });

    t3.start();

    this_thread::sleep_for(10s);

    t1.stop();
    t2.stop();
    t3.stop();

    return 1;
}
