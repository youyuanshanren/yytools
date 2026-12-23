/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   线程封装类：补齐 std::thread 缺失的线程属性能力
 *          （优先级 / 线程名 / CPU 亲和 / 统一线程 ID）。
 * @file    YThread.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 设计取舍（拍板 D3）：
 * - 启动方式两种都支持：① start(fn) 传 std::function；② 子类化重写
 *   execute()。
 * - 不做事件循环：yytools 不做事件循环，yynet 承担该职责；
 *   YThread 只承担「裸线程 + 属性设置」。
 * - 线程池关系：YThread 是底层，YTaskThreadPool / YDynamicThreadPool
 *   是上层（已实现）。
 *
 * 跨平台属性设置：
 * - 优先级：Linux/Android 用 setpriority(PRIO_PROCESS)；Windows 用
 *   SetThreadPriority；QNX 用 ThreadCtl(_NTO_SET_PRIORITY)。
 * - 线程名：pthread_setname_np / SetThreadDescription。
 * - CPU 亲和：pthread_setaffinity_np / SetThreadAffinityMask。
 *
 * 与 std::thread 的取舍：std::thread 只提供「起线程 + join」，
 * 属性设置全靠平台 API 手工拼；YThread 把属性设置收敛到统一接口，
 * 且提供统一线程 ID（std::thread::get_id() 各平台类型不一致）。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   线程优先级
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 各平台映射：
 * - Linux/Android：nice 值（-20 ~ 19，越低优先级越高）
 *   Idle=19 Lowest=15 Low=10 Normal=0 High=-10 Highest=-15 TimeCritical=-20
 * - Windows：SetThreadPriority 的 THREAD_PRIORITY_* 常量一一对应
 * - QNX：ThreadCtl(_NTO_SET_PRIORITY) 的优先级值（0~255，越小越高）
 ************************************************************************/
enum class YThreadPriority : int
{
    Idle         = 0,
    Lowest       = 1,
    Low          = 2,
    Normal       = 3,
    High         = 4,
    Highest      = 5,
    TimeCritical = 6
};

/************************************************************************
 * @brief   线程封装类
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - 不可拷贝；可移动（移动后源对象不再 join）。
 * - start() 前可任意设置属性（优先级 / 名称 / CPU 亲和），属性在
 *   线程启动时生效。
 * - wait() 阻塞直到线程结束（std::thread::join 语义）；detach() 分离。
 * - 用法一（函数式）：
 *     yy::YThread t( []{ printf("hello\n"); } );
 *     t.start();   // 构造不自动启动，显式 start
 *     t.wait();
 * - 用法二（子类化）：
 *     struct Worker : yy::YThread {
 *         void execute() override { ... }
 *     };
 *     Worker w; w.start();
 ************************************************************************/
class YY_API YThread
{
    DELETE_COPY( YThread )
    DATA_STRUCT_UNIQUE( YThread )

public:
    /************************************************************************
     * @brief   构造线程对象（不启动）
     **********************************************************************/
    YThread();

    /************************************************************************
     * @brief   析构：若线程仍在运行则先等待结束（避免 std::terminate）
     **********************************************************************/
    ~YThread();

    /************************************************************************
     * @brief   移动构造
     * @param   other 被移动对象
     **********************************************************************/
    YThread( YThread&& other ) noexcept;

    /************************************************************************
     * @brief   移动赋值
     * @param   other 被移动对象
     * @return  YThread&
     **********************************************************************/
    YThread& operator=( YThread&& other ) noexcept;

    /************************************************************************
     * @brief   启动线程（函数式）
     * @param   fn 线程入口函数
     * @return  true 启动成功；false 启动失败（已启动过等）
     * @remarks 已在运行或已结束（未 reset）时返回 false
     **********************************************************************/
    bool start( std::function<void()> fn );

    /************************************************************************
     * @brief   启动线程（子类化路径）
     * @return  true 启动成功
     * @remarks 子类重写 execute() 后调用本函数启动
     **********************************************************************/
    bool start();

    /************************************************************************
     * @brief   线程入口（子类化路径：重写本函数）
     * @remarks 函数式启动（start(fn)）时本函数不重写，直接执行 fn
     **********************************************************************/
    virtual void execute();

    /************************************************************************
     * @brief   等待线程结束（阻塞）
     * @remarks 未启动 / 已分离时返回立即
     **********************************************************************/
    void wait();

    /************************************************************************
     * @brief   分离线程（不等待，detached 后无法再 wait）
     **********************************************************************/
    void detach();

    /************************************************************************
     * @brief   线程是否正在运行
     * @return  bool
     **********************************************************************/
    bool isRunning() const;

    /************************************************************************
     * @brief   线程是否已结束（启动过且不再运行）
     * @return  bool
     **********************************************************************/
    bool isFinished() const;

    /************************************************************************
     * @brief   设置线程优先级
     * @param   priority 优先级
     * @remarks 线程启动后调用也可（作用于本线程对象对应的内核线程）
     **********************************************************************/
    void setPriority( YThreadPriority priority );

    /************************************************************************
     * @brief   设置线程名（调试器 / 日志可见）
     * @param   name 线程名（<= 15 字节有效，POSIX 限制）
     * @return  true 设置成功；false 平台不支持
     **********************************************************************/
    bool setName( const std::string& name );

    /************************************************************************
     * @brief   设置 CPU 亲和（线程绑定到指定核心集合）
     * @param   cpuMask CPU 位图（第 i 位为 1 表示可运行在第 i 核）
     * @return  true 设置成功；false 平台不支持或参数非法
     * @remarks Windows 下 mask 为 AffinityMask 位图；QNX 7.1 编译验证，
     *          实机验证走 P-01 配套
     **********************************************************************/
    bool setAffinity( uint64_t cpuMask );

    /************************************************************************
     * @brief   当前线程的统一 ID（跨平台）
     * @return  int64_t
     * @remarks
     * - Linux：内核 TID（syscall(SYS_gettid)）
     * - Windows：GetCurrentThreadId
     * - Android/QNX：pthread_self 的整数表示
     * - 复用 yy::compat::currentThreadId，见 platform_compat.h
     **********************************************************************/
    static int64_t currentThreadId();

    /************************************************************************
     * @brief   本线程对象对应内核线程的 ID
     * @return  int64_t；未启动返回 0
     **********************************************************************/
    int64_t threadId() const;

private:
    /************************************************************************
     * @brief   线程入口包装：设置属性 → 调用 execute()/fn → 收尾
     **********************************************************************/
    void runWrapper();

    // _fn / _running / _finished / _threadId / _priority / _name /
    // _affinity / _affinitySet / _thread / _detached 下沉到
    // YThreadData（YThread.cpp），头文件只见 unique_ptr<_pdata>。
};

}  // namespace yy
