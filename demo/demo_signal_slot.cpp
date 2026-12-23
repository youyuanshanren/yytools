/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 直连 —— 槽在 emit 调用栈内同步执行
 * @file    demo_signal_slot.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

/************************************************************************
 * @brief   yy::YSignal 简易信号槽示例
 * **********************************************************************
 * @remarks
 * 演示：直连、排队到 yytools 默认线程池、显式指定线程池、
 *       阻塞排队、YReceiver 线程亲和性、槽参数少于信号参数、断连。
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#include "yy/YLibraryGuard.h"
#include "yy/YSignalSlot.h"

namespace {

struct Printer : yy::YReceiver
{
    explicit Printer( yy::YTaskThreadPool* pool = nullptr )
        : yy::YReceiver( pool )
    {
    }

    void onValue( int v, const std::string& s )
    {
        std::cout << "  [receiver ] tid 工作线程执行, v=" << v << " s=" << s
                  << std::endl;
        done.set_value();
    }

    std::promise<void> done;
};

}  // namespace

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== SignalSlot Demo ===" << std::endl;
    std::cout << "main tid=" << std::this_thread::get_id() << std::endl;

    yy::YSignal<int, std::string> sig;

    // 测试1: 直连 —— 槽在 emit 调用栈内同步执行
    std::cout << "\n[Test 1] Direct connection" << std::endl;
    bool directRan = false;
    auto c1        = sig.connect(
        [ & ]( int v )
        {
            directRan = true;
            std::cout << "  [direct   ] tid=" << std::this_thread::get_id()
                      << " v=" << v << " (emit 内同步执行)" << std::endl;
        },
        yy::YConnectionType::Direct );
    sig.emit( 7, "hello" );
    std::cout << "  directRan=" << std::boolalpha << directRan << std::endl;
    c1.disconnect();

    // 测试2: 排队到 yytools 默认线程池（未指定队列）
    std::cout << "\n[Test 2] Queued to default YTaskThreadPool" << std::endl;
    Printer printerDefault;
    auto fv = printerDefault.done.get_future();
    auto c2 = sig.connect(
        &printerDefault, &Printer::onValue, yy::YConnectionType::Queued );
    sig.emit( 42, "default pool" );
    fv.wait();
    std::cout << "  槽已在默认线程池线程执行完毕" << std::endl;
    c2.disconnect();

    // 测试3: 显式指定线程池 + Auto 连接
    std::cout << "\n[Test 3] Auto with explicit YTaskThreadPool" << std::endl;
    yy::YTaskThreadPool pool( 1 );  // 单线程队列，任务串行执行
    std::atomic<int> sum { 0 };
    auto c3 = sig.connect(
        [ & ]( int v, const std::string& s )
        {
            sum += v;
            std::cout << "  [pool     ] v=" << v << " s=" << s << std::endl;
        },
        yy::YConnectionType::Auto,  // 有指定队列 -> Queued
        &pool );
    sig.emit( 1, "a" );
    sig.emit( 2, "b" );
    sig.emit( 3, "c" );
    while ( sum.load() < 6 )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }
    std::cout << "  sum=" << sum << "（同一队列串行执行）" << std::endl;
    c3.disconnect();

    // 测试4: BlockingQueued —— 槽在工作线程执行，emit 阻塞等待完成
    std::cout << "\n[Test 4] BlockingQueued" << std::endl;
    Printer printerBlock( &pool );
    auto fb = printerBlock.done.get_future();
    auto c4 = sig.connect(
        &printerBlock, &Printer::onValue, yy::YConnectionType::BlockingQueued );
    sig.emit( 9, "blocking" );
    bool finished =
        fb.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready;
    std::cout << "  emit 返回时槽已完成: " << std::boolalpha << finished
              << std::endl;
    c4.disconnect();

    // 测试5: 槽参数少于信号参数（只取前 N 个）
    std::cout << "\n[Test 5] Slot with fewer args" << std::endl;
    std::atomic<bool> prefixRan { false };
    sig.connect(
        [ & ]( int v )
        {
            prefixRan = true;
            std::cout << "  [prefix   ] 只接收第一个参数 v=" << v << std::endl;
        } );
    sig.emit( 5, "extra ignored" );
    while ( !prefixRan.load() )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }

    // 测试6: 析构自动断连 —— YReceiver 析构后 emit 安全跳过其槽
    std::cout << "\n[Test 6] Auto disconnect on destruction" << std::endl;
    {
        Printer printerScoped( &pool );
        auto fv2 = printerScoped.done.get_future();
        sig.connect(
            &printerScoped, &Printer::onValue, yy::YConnectionType::Queued );
        sig.emit( 11, "scoped" );
        fv2.wait();
        std::cout << "  作用域内 emit 正常触发（排队到线程池）" << std::endl;
    }  // printerScoped 析构 -> 存活令牌释放，自动断连

    sig.emit( 12, "after destroy" );  // 不崩溃、不触发已析构 receiver 的槽
    std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
    std::cout << "  receiver 析构后 emit 安全，死连接已清理" << std::endl;

    std::cout << "\n=== Demo finished ===" << std::endl;
    return 0;
}
