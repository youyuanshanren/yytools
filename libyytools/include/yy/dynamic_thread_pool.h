/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   动态线程池：core/max 线程数模型 + 有界队列 + 空闲回收
 *          任务积压时自动扩容到 max_threads，worker 空闲超过
 *          keep_alive 后自动缩容回 core_threads；队列满时按
 *          SaturationPolicy 处理，并提供与 TaskThreadPool 一致的
 *          shutdown / shutdownNow / awaitTermination 关闭语义。
 * @file    dynamic_thread_pool.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - 与 TaskThreadPool（固定大小池）并存而非合并：两者的线程数模型对
 *   锁粒度、worker 生命周期管理要求差异太大，硬塞一个类会让每条路径
 *   都带上不必要的复杂度（见 docs/TaskThreadPool升级规划.md 第七节）。
 * - 扩容规则：入队后若队列占用 >= expand_threshold 且 total < max，
 *   创建新 worker（扩容有成本，不做逐任务激进扩容）。
 * - 缩容规则：worker 空闲超过 keep_alive 且 total > core 时自行退出；
 *   keep_alive 建议 >= 1s，避免"刚退出又要创建"的抖动。
 * - shutdownNow 清空队列时被丢弃任务的 commit future 以
 *   broken_promise 异常呈现（packaged_task 被析构）。
 * - 析构自动 shutdownNow + 等待退出，紧急资源回收场景不会卡住进程。
 ************************************************************************/
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "yy/export.h"
#include "yy/global_macro.h"
#include "yy/task_thread_pool.h"  // SaturationPolicy / ThreadPoolStats

namespace yy {

/************************************************************************
 * @brief   动态线程池
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YY_API DynamicThreadPool
{
    DELETE_COPY_MOVE( DynamicThreadPool )

public:
    /************************************************************************
     * @brief   构造动态线程池
     * @param   core_threads 核心线程数（始终保持，>=1）
     * @param   max_threads  最大线程数（>= core_threads，构造后不变）
     * @param   queue_capacity 队列容量；0 = 无界（此时不扩容，
     *                         行为退化为固定 core 线程池）
     * @param   policy       队列满时的饱和策略
     * @param   keep_alive   超线程空闲回收超时；0 = 不回收
     * @param   expand_threshold 队列占用达到该比例（0-100）后触发扩容
     * **********************************************************************
     * @remarks
     * 构造后立即创建 core_threads 个 worker 并开始接收任务。
     ************************************************************************/
    DynamicThreadPool( uint32_t core_threads           = 1,
                       uint32_t max_threads            = 1,
                       uint32_t queue_capacity         = 0,
                       SaturationPolicy policy         = SaturationPolicy::kCallerRuns,
                       std::chrono::milliseconds keep_alive = std::chrono::milliseconds( 0 ),
                       uint32_t expand_threshold       = 80 );

    /************************************************************************
     * @brief   销毁动态线程池（等价 shutdownNow + 等待全部退出）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~DynamicThreadPool();

    /************************************************************************
     * @brief   平滑关闭：标记停止，队列中已有任务继续执行完毕
     * @return  true 表示关闭前线程池处于运行状态；false 表示本已停止
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool shutdown();

    /************************************************************************
     * @brief   紧急关闭：标记停止并清空队列，不等待积压任务
     * @return  被丢弃（未执行）的任务数量
     * **********************************************************************
     * @remarks
     * 正在执行中的任务不受影响，安全退出。
     ************************************************************************/
    size_t shutdownNow();

    /************************************************************************
     * @brief   带超时等待所有 worker 退出
     * @param   timeout 最长等待时间
     * @return  true 表示全部 worker 已退出；false 表示超时
     * **********************************************************************
     * @remarks
     * 本接口不 join worker：超时后仍由析构 / 后续调用负责回收。
     ************************************************************************/
    bool awaitTermination( std::chrono::milliseconds timeout );

    /************************************************************************
     * @brief   在队列尾部插入一个新的任务
     * @param   task
     * @return  true 表示入队成功；false 表示触发饱和策略且任务未入队
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool pushBack( TaskWork&& task );

    /************************************************************************
     * @brief   在队列尾部插入一个新的任务
     * @param   task
     * @return  true 表示入队成功；false 表示触发饱和策略且任务未入队
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool pushBack( const TaskWork& task );

    /************************************************************************
     * @brief   提交可调用对象及参数到线程池异步执行并返回 future
     * @tparam F 可调用对象类型
     * @tparam Args 调用参数类型
     * @param   f 任务函数
     * @param   args 任务参数
     * @return  异步执行结果的 std::future
     * **********************************************************************
     * @remarks
     * 线程池已停止时改为同步执行该任务（与 TaskThreadPool::commit 一致）。
     ************************************************************************/
    template <class F, class... Args>
    auto commit( F&& f, Args&&... args )
        -> std::future<decltype( f( args... ) )>
    {
        using RetType = decltype( f( args... ) );
        auto task     = std::make_shared<std::packaged_task<RetType()>>(
            std::bind( std::forward<F>( f ), std::forward<Args>( args )... ) );

        std::future<RetType> future = task->get_future();

        if ( isStop() )
        {
            ( *task )();
        }
        else
        {
            TaskWork work = [ task ]() { ( *task )(); };
            pushBack( std::move( work ) );
        }

        return future;
    }

    /************************************************************************
     * @brief   当前线程池线程是否停止执行任务
     * @return  true 表示已标记停止
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] bool isStop() const;

    /************************************************************************
     * @brief   获取线程池运行统计（含动态扩缩容视角的 worker 数）
     * @return  ThreadPoolStats
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] ThreadPoolStats getStats() const;

    /************************************************************************
     * @brief   当前队列深度
     * @return  队列中待执行任务数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] uint32_t getTaskNum() const;

    /************************************************************************
     * @brief   核心 / 最大线程数与空闲回收超时（只读配置）
     * @return  (core_threads, max_threads, keep_alive)
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::tuple<uint32_t, uint32_t, std::chrono::milliseconds>
    getConfig() const;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

}  // namespace yy