/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   / 计数 receiver：计数器放在 shared_ptr 里，对象析构后仍可断言
 * @file    test_yy_signal_slot.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <string>
#include <thread>

#include "yy/YSignalSlot.h"
#include "yy/YTaskThreadPool.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

namespace {

struct Printer : YReceiver
{
    explicit Printer( YTaskThreadPool* pool = nullptr )
        : YReceiver( pool )
    {
    }

    void onValue( int v, const string& s )
    {
        last_v.store( v );
        {
            lock_guard<mutex> lg( m );
            last_s = s;
        }
        done.set_value();
    }

    void onBlock( int v )
    {
        last_v.store( v );
        block_done.set_value();
    }

    atomic<int> last_v { 0 };
    string last_s;
    mutex m;
    promise<void> done;
    promise<void> block_done;
};

/// 计数 receiver：计数器放在 shared_ptr 里，对象析构后仍可断言
struct CountingPrinter : YReceiver
{
    using YReceiver::YReceiver;

    void onValue( int, const string& ) { calls->fetch_add( 1 ); }

    shared_ptr<atomic<int>> calls = make_shared<atomic<int>>( 0 );
};

bool waitReady( future<void> f, int timeout_ms = 3000 )
{
    return f.wait_for( chrono::milliseconds( timeout_ms ) )
           == future_status::ready;
}

}  // namespace

TEST_CASE( "signal slot direct" )
{
    YSignal<int, string> sig;

    bool called = false;
    int got_v   = 0;
    string got_s;
    auto conn = sig.connect(
        [ & ]( int v, const string& s )
        {
            called = true;
            got_v  = v;
            got_s  = s;
        },
        YConnectionType::Direct );

    REQUIRE( conn );

    sig.emit( 7, "hello" );

    REQUIRE( called );
    REQUIRE( got_v == 7 );
    REQUIRE( got_s == "hello" );

    // 断连后不再触发
    conn.disconnect();
    called = false;
    sig.emit( 8, "world" );
    REQUIRE_FALSE( called );
}

TEST_CASE( "signal slot queued to default pool" )
{
    auto& pool = YTaskThreadPool::getDefaultQueue();
    pool.startRun( 1 );

    YSignal<int, string> sig;
    Printer printer;  // 未绑定队列，也未显式指定 -> 默认线程池

    auto conn =
        sig.connect( &printer, &Printer::onValue, YConnectionType::Queued );
    REQUIRE( conn );

    sig.emit( 42, "queued" );

    REQUIRE( waitReady( printer.done.get_future() ) );
    REQUIRE( printer.last_v.load() == 42 );
    {
        lock_guard<mutex> lg( printer.m );
        REQUIRE( printer.last_s == "queued" );
    }
    conn.disconnect();
}

TEST_CASE( "signal slot queued to specified pool" )
{
    YTaskThreadPool pool( 1 );  // 独立单线程队列，任务串行

    YSignal<int, string> sig;
    atomic<int> count { 0 };
    promise<void> finished;
    auto finished_future = finished.get_future();

    auto conn = sig.connect(
        [ & ]( int v, const string& )
        {
            if ( count.fetch_add( v ) + v == 6 )
            {
                finished.set_value();
            }
        },
        YConnectionType::Queued,
        &pool );

    REQUIRE( conn );

    sig.emit( 1, "a" );
    sig.emit( 2, "b" );
    sig.emit( 3, "c" );

    REQUIRE( waitReady( std::move( finished_future ) ) );
    REQUIRE( count.load() == 6 );
    conn.disconnect();
}

TEST_CASE( "signal slot receiver thread affinity" )
{
    YTaskThreadPool pool( 1 );

    YSignal<int, string> sig;
    Printer printer( &pool );  // YReceiver 绑定线程队列

    auto conn =
        sig.connect( &printer, &Printer::onValue, YConnectionType::Auto );
    REQUIRE( conn );

    sig.emit( 1, "affinity" );

    REQUIRE( waitReady( printer.done.get_future() ) );
    REQUIRE( printer.last_v.load() == 1 );
    conn.disconnect();
}

TEST_CASE( "signal slot blocking queued" )
{
    YTaskThreadPool pool( 1 );

    YSignal<int, string> sig;
    Printer printer( &pool );

    sig.connect( &printer, &Printer::onBlock, YConnectionType::BlockingQueued );

    sig.emit( 9, "blocking" );

    // emit 返回时槽一定已执行完
    REQUIRE( printer.block_done.get_future().wait_for( chrono::seconds( 0 ) )
             == future_status::ready );
    REQUIRE( printer.last_v.load() == 9 );
}

TEST_CASE( "signal slot stopped pool falls back to direct" )
{
    YTaskThreadPool pool( 1 );
    pool.waitStop();  // 队列停止

    YSignal<int, string> sig;
    bool called = false;

    auto conn = sig.connect( [ & ]( int, const string& ) { called = true; },
                             YConnectionType::Queued,
                             &pool );

    sig.emit( 1, "fallback" );

    // 队列停止时退化为 Direct，槽仍然被执行
    REQUIRE( called );
    conn.disconnect();
}

TEST_CASE( "signal slot with fewer args" )
{
    YSignal<int, string> sig;
    atomic<int> got_v { 0 };
    promise<void> done;
    auto done_future = done.get_future();

    // 槽只接收第一个参数，第二个被忽略
    sig.connect(
        [ & ]( int v )
        {
            got_v.store( v );
            done.set_value();
        } );

    sig.emit( 5, "extra" );

    REQUIRE( waitReady( std::move( done_future ) ) );
    REQUIRE( got_v.load() == 5 );
}

TEST_CASE( "signal slot emit safe reentrancy" )
{
    YSignal<int> sig;

    atomic<int> count { 0 };
    promise<void> done;
    auto done_future = done.get_future();

    YConnection inner;
    inner = sig.connect(
        [ & ]( int v )
        {
            if ( count.fetch_add( 1 ) + 1 == 2 )
            {
                done.set_value();
            }
        } );

    // 槽内 connect / disconnect 不死锁
    sig.connect(
        [ & ]( int )
        {
            auto c = sig.connect( []( int ) {} );
            c.disconnect();
        },
        YConnectionType::Direct );

    sig.emit( 1 );
    sig.emit( 1 );

    REQUIRE( waitReady( std::move( done_future ) ) );
    REQUIRE( count.load() == 2 );
}

TEST_CASE( "receiver destruction auto disconnects" )
{
    YTaskThreadPool pool( 1 );
    YSignal<int, string> sig;

    auto printer = make_shared<CountingPrinter>( &pool );
    auto calls   = printer->calls;

    auto conn = sig.connect(
        printer.get(), &CountingPrinter::onValue, YConnectionType::Queued );
    REQUIRE( conn );

    // 存活期间：排队槽正常执行
    sig.emit( 1, "alive" );
    for ( int i = 0; i < 3000 && calls->load() == 0; ++i )
    {
        this_thread::sleep_for( chrono::milliseconds( 1 ) );
    }
    REQUIRE( calls->load() == 1 );

    // 析构 -> 存活令牌释放，自动断连；不手动 disconnect
    printer.reset();

    // 析构后 emit：不崩溃、不触发已析构 receiver 的槽
    sig.emit( 2, "destroyed" );

    // 之前排队的任务若在析构后才出队，也必须跳过
    this_thread::sleep_for( chrono::milliseconds( 100 ) );
    REQUIRE( calls->load() == 1 );

    // 死连接已在 emit 时被清理，再次 emit 同样安全
    sig.emit( 3, "cleaned" );
    this_thread::sleep_for( chrono::milliseconds( 100 ) );
    REQUIRE( calls->load() == 1 );
}

TEST_CASE( "receiver destruction auto disconnects blocking queued" )
{
    YTaskThreadPool pool( 1 );
    YSignal<int, string> sig;

    auto calls = make_shared<atomic<int>>( 0 );

    {
        CountingPrinter printer( &pool );
        printer.calls = calls;
        sig.connect( &printer,
                     &CountingPrinter::onValue,
                     YConnectionType::BlockingQueued );

        // 存活期间：emit 阻塞等待槽执行完
        sig.emit( 1, "alive" );
        REQUIRE( calls->load() == 1 );
    }  // printer 析构 -> 自动断连

    // 析构后 BlockingQueued 连接被跳过，emit 正常返回
    sig.emit( 2, "destroyed" );
    REQUIRE( calls->load() == 1 );
}

TEST_CASE( "auto with explicit pool is queued" )
{
    YTaskThreadPool pool( 1 );
    YSignal<int> sig;
    promise<void> gate;
    auto ready = gate.get_future().share();
    atomic<int> ran { 0 };
    atomic<bool> opened { false };
    auto openGate = [ & ]
    {
        if ( !opened.exchange( true ) )
        {
            gate.set_value();
        }
    };

    auto conn = sig.connect(
        [ & ]( int )
        {
            ready.wait();
            ran.store( 1 );
        },
        YConnectionType::Auto,
        &pool );
    REQUIRE( conn );

    // 兜底线程：实现若退化为 BlockingQueued，也不让测试永久挂死
    thread watchdog(
        [ & ]
        {
            this_thread::sleep_for( chrono::milliseconds( 500 ) );
            openGate();
        } );

    const auto t0 = chrono::steady_clock::now();
    sig.emit( 1 );
    const auto elapsed = chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now() - t0 );

    REQUIRE( elapsed < chrono::milliseconds( 200 ) );
    REQUIRE( ran.load() == 0 );  // Auto 应异步返回，槽尚未执行

    openGate();
    for ( int i = 0; i < 2000 && ran.load() == 0; ++i )
    {
        this_thread::sleep_for( chrono::milliseconds( 1 ) );
    }
    watchdog.join();
    REQUIRE( ran.load() == 1 );
    conn.disconnect();
}

TEST_CASE( "blocking queued slot exception does not deadlock" )
{
    YTaskThreadPool pool( 1 );
    YSignal<int> sig;
    auto bad = sig.connect( []( int ) { throw runtime_error( "slot failed" ); },
                            YConnectionType::BlockingQueued,
                            &pool );
    REQUIRE( bad );

    atomic<bool> returned { false };
    atomic<bool> threw { false };
    thread t(
        [ & ]
        {
            try
            {
                sig.emit( 1 );
            }
            catch ( const runtime_error& )
            {
                threw.store( true );
            }
            returned.store( true );
        } );

    for ( int i = 0; i < 2000 && !returned.load(); ++i )
    {
        this_thread::sleep_for( chrono::milliseconds( 1 ) );
    }
    if ( returned.load() )
    {
        t.join();
    }
    else
    {
        t.detach();  // 退化实现下线程永久阻塞，放弃等待避免 terminate
    }

    REQUIRE( returned.load() );
    REQUIRE( threw.load() );

    // 异常后线程池仍可正常服务后续连接
    bad.disconnect();
    atomic<int> ok { 0 };
    auto good = sig.connect( [ & ]( int v ) { ok.store( v ); },
                             YConnectionType::BlockingQueued,
                             &pool );
    sig.emit( 2 );
    REQUIRE( ok.load() == 2 );
    good.disconnect();
}
