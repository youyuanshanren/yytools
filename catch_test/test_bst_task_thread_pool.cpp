#include <sys/syscall.h>

#include <thread>

#include "bst_mid_common"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace db;
using namespace Catch;
using namespace Matchers;

//==================================================================
// test task thread pool
//==================================================================

void fun1(int slp)
{
    printf("  hello, fun1 !  %ld\n", syscall(SYS_gettid));
    if (slp > 0)
    {
        printf(" ======= fun1 sleep %d  =========  %ld\n", slp,
               syscall(SYS_gettid));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

struct gfun
{
    int operator()(int n)
    {
        printf("%d  hello, gfun !  %ld\n", n, syscall(SYS_gettid));
        return 42;
    }
};

class A
{
public:
    static int Afun(int n = 0)
    {
        std::cout << n << "  hello, Afun !  " << syscall(SYS_gettid)
                  << std::endl;
        return n;
    }

    static std::string Bfun(int n, std::string str, char c)
    {
        std::cout << n << "  hello, Bfun !  " << str.c_str() << "  " << (int)c
                  << "  " << syscall(SYS_gettid) << std::endl;
        return str;
    }

    static int Cfun()
    {
        std::random_device r;

        // 选择 1 与 6666 间的随机数
        std::default_random_engine e1(r());
        std::uniform_int_distribution<int> uniform_dist(1, 6666);
        return uniform_dist(e1);
    }
};

TEST_CASE("case 1")
{
    string test = "abcdefdhighj";
    auto& pool = TaskThreadPool::GetDefaultQueue();
    pool.startRun(2);

    auto f1 = []() { fun1(100); };
    TaskWork task1;
    task1 = f1;

    pool.pushBack(task1);
    pool.pushBack([]() { fun1(200); });
    pool.pushBack(f1);

    for (char i = 0; i < 10; i++)
    {
        test[i] = i;
        pool.pushBack([=]() {
            this_thread::sleep_for(chrono::microseconds(1));
            auto str = to_string(i);
            bstInfo("%s %s", str.c_str(), test.c_str());
        });
    }
    this_thread::sleep_for(chrono::microseconds(100));

    auto ff = pool.commit(gfun{}, 0);
    auto gg = pool.commit(&A::Cfun);

    for (int i = 0; i < 50; i++)
    {
        pool.pushBack([=]() { fun1(i * 100); });
    }

    bstInfo("gg.get: %d, ff.get : %d", gg.get(), ff.get());
    future<std::string> gh = pool.commit(A::Bfun, 9998, "mult args", 123);
    bstInfo("gh: %s", gh.get().c_str());
    auto zz = pool.commit([]() -> int { return A::Cfun(); });
    bstInfo("zz:%d", zz.get());
    pool.waitStop();
    CHECK(1 == 1);
}
