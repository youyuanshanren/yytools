/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   秒表与作用域计时器：基于 std::chrono::steady_clock 的耗时统计
 *          纯头文件实现，无第三方依赖。YStopWatch 提供 start/restart/elapsed
 *          系列接口（QElapsedTimer 风格）；YScopeTimer 是 RAII 计时器，
 *          析构时回调上报耗时，适合快速埋点。
 * @file    stop_watch.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 全部使用 steady_clock（单调时钟），不受系统时间跳变影响，适合测耗时。
 * - 返回值：毫秒/微秒/纳秒均为 int64_t，避免无符号回绕。
 * - YScopeTimer 默认在析构时向 stderr 打印 "[name] xxx us"；可传入自定义
 *   回调（签名 void(const std::string& name, int64_t elapsed_us)）接管输出。
 ************************************************************************/
#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   秒表：测量从 start 到当前的单调时钟耗时
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 用法：
 *   yy::YStopWatch sw;           // 构造即开始
 *   ... do work ...
 *   int64_t ms = sw.elapsed();  // 毫秒
 *   sw.restart();               // 重新计时
 ************************************************************************/
class YStopWatch
{
public:
    using Clock     = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    /************************************************************************
     * @brief   构造并立即开始计时
     ************************************************************************/
    YStopWatch()
        : _start( Clock::now() )
    {
    }

    /************************************************************************
     * @brief   重新开始计时（清零）
     ************************************************************************/
    void start() { _start = Clock::now(); }

    /************************************************************************
     * @brief   重新开始计时，并返回重新开始前已经过的毫秒数
     * @return  int64_t 重新开始前的耗时（毫秒）
     **********************************************************************/
    int64_t restart()
    {
        TimePoint now = Clock::now();
        int64_t ms    = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now - _start )
                            .count();
        _start        = now;
        return ms;
    }

    /************************************************************************
     * @brief   自 start 以来经过的毫秒数
     ************************************************************************/
    int64_t elapsed() const
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   Clock::now() - _start )
            .count();
    }

    /************************************************************************
     * @brief   自 start 以来经过的微秒数
     ************************************************************************/
    int64_t elapsedUs() const
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(
                   Clock::now() - _start )
            .count();
    }

    /************************************************************************
     * @brief   自 start 以来经过的纳秒数
     ************************************************************************/
    int64_t elapsedNs() const
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
                   Clock::now() - _start )
            .count();
    }

    /************************************************************************
     * @brief   是否已超过指定毫秒数
     * @param   ms 阈值（毫秒）
     * @return  true 表示自 start 起经过的时间 >= ms
     ************************************************************************/
    bool hasExpired( int64_t ms ) const { return elapsed() >= ms; }

private:
    TimePoint _start;
};

/************************************************************************
 * @brief   RAII 作用域计时器：构造时开始计时，析构时回调上报微秒耗时
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 用法一（默认打印到 stderr）：
 *   {
 *       yy::YScopeTimer t( "loadConfig" );
 *       loadConfig();
 *   }  // 析构打印 [loadConfig] 1234 us
 * 用法二（自定义回调）：
 *   yy::YScopeTimer t( "render", [](auto& name, auto us){ log("%s %ld",
 * name.c_str(), us); } );
 ************************************************************************/
class YScopeTimer
{
public:
    using Callback = std::function<void( const std::string&, int64_t )>;

    /************************************************************************
     * @brief   构造并开始计时，析构时以默认行为打印到 stderr
     * @param   name 埋点名（打印前缀）
     ************************************************************************/
    explicit YScopeTimer( std::string name )
        : _name( std::move( name ) )
        , _cb( defaultCallback() )
    {
    }

    /************************************************************************
     * @brief   构造并开始计时，析构时调用自定义回调上报耗时
     * @param   name 埋点名
     * @param   cb 回调，参数为 (name, elapsed_us)
     ************************************************************************/
    YScopeTimer( std::string name, Callback cb )
        : _name( std::move( name ) )
        , _cb( std::move( cb ) )
    {
    }

    /************************************************************************
     * @brief   析构：停止计时并调用回调上报微秒耗时
     ************************************************************************/
    ~YScopeTimer()
    {
        if ( _cb )
        {
            _cb( _name, _sw.elapsedUs() );
        }
    }

    DELETE_COPY( YScopeTimer )
    DELETE_MOVE( YScopeTimer )

private:
    static Callback defaultCallback()
    {
        return []( const std::string& name, int64_t us )
        {
            std::fprintf( stderr,
                          "[YScopeTimer] %s : %lld us\n",
                          name.c_str(),
                          static_cast<long long>( us ) );
        };
    }

    std::string _name;
    Callback _cb;
    YStopWatch _sw;
};

}  // namespace yy
