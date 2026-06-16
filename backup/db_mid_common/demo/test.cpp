/**
 * Copyright (c) Chengdu HSAE
 * All rights reserved.
 *------------------------------------------------------------------------------
 * \file test.cpp
 * \brief
 *------------------------------------------------------------------------------
 * \author WangYongliang:  youyuanshanren@163.com
 * \date   2020-10-15
 *******************************************************************************/

#include <sys/syscall.h>
#include <unistd.h>

#include <cmath>
#include <random>

#include "bst_debug_message.h"
#include "test.h"

using namespace db;
using namespace std;

/**
 * test share memory
 */

#define SIZE 1024
#define MEM_KEY "123456"

#pragma pack(1)

struct TestData1
{
    char d;
    long long c;
    char a;
    long long b;
};

struct TestData2
{
    char d;
    long long c;
    char a;
    long long b;
};

struct TestData3
{
    char d;
    long long c;
    char a;
    long long b;
};

#pragma pack()

struct TestData4
{
    char d;
    long long c;
    char a;
    long long b;
};

struct TestData
{
    char p1;
    TestData1 d1;
    char p2;
    TestData2 d2;
    char p3;
    TestData3 d3;
    char p4;
    TestData4 d4;
};

#pragma pack()

/**
 * \brief
 * \param
 * \return
 ******************************************************************************/
int CShareMemoryTest()
{
    int err = 0;
    CShareMemory shareM;
    auto shmptr = shareM.Init(MEM_KEY, SIZE);
    if (shmptr == nullptr)
    {
        return -1;
    }

    printf("parent:pid is %d,share memory from %lx to %lx \n", getpid(),
           (unsigned long)shmptr, (unsigned long)((char*)shmptr + SIZE));

    int a = 0;
    if (shareM.IsCreate())
    {
        printf("father write:");
        std::cin >> err;
        TestData* pDate = (TestData*)(shmptr);

        printf("father write begin:=========\n");
        while (a < 50000)
        {
            static bool b = true;
            //            a++;
            //            pDate->a += 1;
            //            pDate->b -= 1;
            //            pDate->c += 100.111222;

            if (b)
            {
                pDate->d1.b = 0xaaaabbbbcccdddd;
                pDate->d2.b = 0xaaaabbbbcccdddd;
                pDate->d3.b = 0xaaaabbbbcccdddd;
                pDate->d4.b = 0xaaaabbbbcccdddd;
            }
            else
            {
                pDate->d1.b = 0;
                pDate->d2.b = 0;
                pDate->d3.b = 0;
                pDate->d4.b = 0;
            }
            b = !b;

            // printf( "count%d: father write: a:%lld, b:%lld,c:%f\n", a,
            // pDate->a, pDate->b, pDate->c );
            // usleep( 10 );
        }
    }
    else
    {
        printf("child read:\n");
        std::cin >> err;
        if (err < 100)
        {
            TestData* pDate = (TestData*)(shmptr);
            printf("child read begin:=========\n");
            while (a < 500000)
            {
                // a++;

                auto d1 = pDate->d1.b;
                if ((d1 != 0) && (d1 != 0xaaaabbbbcccdddd))
                {
                    printf("b1:0x%llx\n", d1);
                }

                auto d2 = pDate->d2.b;
                if ((d2 != 0) && (d2 != 0xaaaabbbbcccdddd))
                {
                    printf("b2:0x%llx\n", d2);
                }

                auto d3 = pDate->d3.b;
                if ((d3 != 0) && (d3 != 0xaaaabbbbcccdddd))
                {
                    printf("b3:0x%llx\n", d3);
                }

                auto d4 = pDate->d4.b;
                if ((d4 != 0) && (d4 != 0xaaaabbbbcccdddd))
                {
                    printf("b:0x%llx\n", d4);
                }

                // printf( "count:%d child read: a:%lld, b:%lld,c:%f\n", a,
                // pDate->a, pDate->b, pDate->c );
                // usleep( 1 );
            }
        }
    }

    printf("any btn exit");
    // std::cin >> err;
    return 0;
}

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

/**
 * \brief
 * \param
 * \return
 ******************************************************************************/
int TaskThreadPoolTest()
{
    string test = "abcdefdhighj";
    auto& pool = TaskThreadPool::GetDefaultQueue();
    pool.StartRun(2);

    auto f1 = []() { fun1(100); };
    TaskWork task1;
    task1 = f1;

    pool.PushBack(task1);
    pool.PushBack([]() { fun1(200); });
    pool.PushBack(f1);

    for (char i = 0; i < 10; i++)
    {
        test[i] = i;
        pool.PushBack([=]() {
            this_thread::sleep_for(chrono::microseconds(1));
            auto str = to_string(i);
            cout << "\n tid:" << syscall(SYS_gettid) << " " << str << " "
                 << test << endl;
        });
    }
    this_thread::sleep_for(chrono::microseconds(100));

    auto ff = pool.commit(gfun{}, 0);
    auto gg = pool.commit(&A::Cfun);

    for (int i = 0; i < 50; i++)
    {
        pool.PushBack([=]() { fun1(i * 100); });
    }

    cout << gg.get() << "  " << ff.get() << "  " << endl;
    future<std::string> gh = pool.commit(A::Bfun, 9998, "mult args", 123);
    cout << "gh:" << gh.get() << endl;

    auto zz = pool.commit([]() -> int { return A::Cfun(); });
    cout << "zz:" << zz.get() << endl;
    pool.Stop();

    return 0;
}

//==================================================================
// test task timer
//==================================================================

int QueueTimerTest()
{
    bool bwait = true;

    QueueTimer t1(500, true);

    auto now = GetNowMs();
    MSG_OUT("now :%ld", now);
    t1.SetCallBack([&]() {
        static int time = 0;
        time++;
        auto nowtime = GetNowMs();
        MSG_OUT("time1 timeout time:[%d],[%ld]", time, nowtime);
        if (time > 10)
        {
            t1.Stop();
            bwait = false;
        }
    });

    t1.Start();

    auto fun = []() { MSG_STR("time2 timeout"); };

    QueueTimer t2(1000, fun, true);
    t2.Start();

    QueueTimer t3(500, true);
    t3.SetCallBack([&]() {
        static auto num = 500;
        num += 55;
        static long last = 0;
        auto now1 = GetNowMs();
        MSG_OUT("time3 timeout :%ld, timernum:[%d], [%ld]", now1, num * 1000,
                now1 - last);
        last = now1;
        t1.Restart();
        t3.Start(num);
    });

    t3.Start();

    QueueTimer::LaterWorkOnce([]() { MSG_STR("later work once"); }, 2000);
    int d;
    cin >> d;
    return 1;
}

int CmdLineParserTest()
{
    vector<string> cmd_line_group = {"/home/test.exe", "--help", "--verison",
                                     "--depth=100", "--testversion=1.1.1"};

    CmdLineParser parser(cmd_line_group);

    if (parser.has("--help"))
    {
        MSG_OUT("has --help");
    }

    if (parser.has("--depth"))
    {
        int depth = atoi(parser["--depth"].c_str());
        MSG_OUT("has depth:%d", depth);
    }

    if (parser.has("--testversion"))
    {
        auto& str = parser["--testversion"];
        MSG_OUT("has testversion:%s", str.c_str());
    }

    return 0;
}

//==================================================================
// test task timer
//==================================================================
#if 0

//#define slots
//#define signals public

struct Observable
{
public slots:
    void onAction1( int v ) { std::cout << "action1: " << v << std::endl; }

    void onAction2( int v, const std::string& s )
    {
        std::cout << "action2: " << v << " s: " << s << std::endl;
    }

    void onActionPass( int v, std::string& s, double d )
    {
        std::cout << "action2: " << v << " s: " << s << " d: " << d
                  << std::endl;
    }
};

struct Observer
{
//signals: //定义信号对象，必须和槽函数参数列表一致。
    Signal<void( int )> action1;
    Signal<void( int, std::string, double )> action2;
};

int sig_slot_test()
{
    Observer observer;
    Observable observable;

    //方式1  使用observer的信号对象进行连接槽函数 function。
    observer.action1.connect( std::bind(
        &Observable::onAction1, &observable, std::placeholders::_1 ) );
    observer.action2.connect( std::bind( &Observable::onAction2, &observable,
        std::placeholders::_1, std::placeholders::_2 ) );

    //方式2 使用observer的信号对象进行连接槽函数 lambda。
    observer.action1.connect(
        [&observable]( int v ) { observable.onAction1( v ); } );
    observer.action2.connect( [&observable]( int v, std::string s, double d ) {
        observable.onActionPass( v, s, d );
    } );

    observer.action1.emit( 10 );
    observer.action2.emit( 22, "hello world", 10.44 );

    return 0;
}
#endif
