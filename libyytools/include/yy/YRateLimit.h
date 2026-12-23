/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   令牌桶限流器（YTokenBucket，纯头文件实现）
 * @file    rate_limit.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 纯头文件实现，不建 .cpp；不引入任何第三方依赖。
 * - **线程安全**：内部使用 std::mutex 保护状态（available() 为 const，
 *   锁成员声明为 mutable）。
 * - rate <= 0 表示拒绝一切请求：tryAcquire() 恒返回 false，acquire()
 *   立即返回 false（不会死等）。
 ************************************************************************/
#pragma once

#include <chrono>
#include <cstddef>
#include <mutex>
#include <thread>

namespace yy {

/************************************************************************
 * @brief   令牌桶限流器：按速率产生令牌，桶容量限制突发量
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks **线程安全**：内部加锁保护令牌状态，可在多线程下共享使用。
 * 用法示例：
 *   yy::YTokenBucket bucket( 100.0, 200.0 );  // 100 个/秒，突发 200 个
 *   if ( !bucket.tryAcquire() ) { return; }  // 超限则拒绝
 ************************************************************************/
class YTokenBucket
{
public:
    /************************************************************************
     * @brief   构造令牌桶
     * @param   rate 每秒产生的令牌数（<= 0 表示拒绝一切请求）
     * @param   capacity 桶容量（最大突发量；<= 0 时取 rate 的正值，
     *              rate 也 <= 0 时取 1）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * @remarks 初始状态为满桶
     ************************************************************************/
    explicit YTokenBucket( double rate, double capacity = 0.0 )
        : _rate( rate )
        , _capacity( capacity > 0.0 ? capacity : ( rate > 0.0 ? rate : 1.0 ) )
    {
        _tokens = _capacity;
        _last   = std::chrono::steady_clock::now();
    }

    /************************************************************************
     * @brief   尝试获取 n 个令牌
     * @param   n 需要的令牌数（0 视为成功）
     * @return  true 表示获取成功（已扣除令牌）；false 表示令牌不足
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * @remarks rate <= 0 时恒返回 false
     ************************************************************************/
    bool tryAcquire( size_t n = 1 )
    {
        if ( n == 0 )
        {
            return true;
        }
        std::lock_guard<std::mutex> lock( _mutex );
        if ( _rate <= 0.0 )
        {
            return false;
        }
        refillLocked();
        if ( _tokens < static_cast<double>( n ) )
        {
            return false;
        }
        _tokens -= static_cast<double>( n );
        return true;
    }

    /************************************************************************
     * @brief   尝试获取 1 个令牌
     * @return  true 表示获取成功；false 表示令牌不足
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool allow() { return tryAcquire( 1 ); }

    /************************************************************************
     * @brief   阻塞等待直到获取到 n 个令牌
     * @param   n 需要的令牌数
     * @return  true 表示获取成功；false 表示 rate <= 0（拒绝一切请求）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * @remarks 内部以 sleep 轮询等待（最长单次休眠 20ms）；
     * rate <= 0 或 n 超过桶容量时直接返回 false，不会死等
     ************************************************************************/
    bool acquire( size_t n = 1 )
    {
        if ( n == 0 )
        {
            return true;
        }
        if ( _rate <= 0.0 )
        {
            return false;
        }
        {
            std::lock_guard<std::mutex> lock( _mutex );
            if ( static_cast<double>( n ) > _capacity )
            {
                // 桶容量不足，永远无法凑齐 n 个令牌：直接失败，避免死等
                return false;
            }
        }
        while ( true )
        {
            if ( tryAcquire( n ) )
            {
                return true;
            }
            std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
        }
    }

    /************************************************************************
     * @brief   令牌桶清空（恢复满桶并重置计时）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void reset()
    {
        std::lock_guard<std::mutex> lock( _mutex );
        _tokens = _capacity;
        _last   = std::chrono::steady_clock::now();
    }

    /************************************************************************
     * @brief   当前可用令牌数
     * @return  double 可用令牌数（已包含按速率补充的部分）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    double available() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        refillLocked();
        return _tokens;
    }

    /************************************************************************
     * @brief   获取每秒产生的令牌数
     * @return  double 速率
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    double rate() const { return _rate; }

    /************************************************************************
     * @brief   获取桶容量
     * @return  double 容量（最大突发量）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    double capacity() const { return _capacity; }

private:
    /************************************************************************
     * @brief   按经过时间补充令牌（调用方须已持有锁）
     * **********************************************************************
     * @remarks
     * @remarks 令牌数上限为桶容量
     ************************************************************************/
    void refillLocked() const
    {
        if ( _rate <= 0.0 )
        {
            _tokens = 0.0;
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        const double elapsed =
            std::chrono::duration<double>( now - _last ).count();
        if ( elapsed > 0.0 )
        {
            _tokens += elapsed * _rate;
            if ( _tokens > _capacity )
            {
                _tokens = _capacity;
            }
            _last = now;
        }
    }

    mutable std::mutex _mutex;                            ///< 保护令牌状态
    double _rate { 0.0 };                                 ///< 每秒产生的令牌数
    double _capacity { 0.0 };                             ///< 桶容量
    mutable double _tokens { 0.0 };                       ///< 当前令牌数
    mutable std::chrono::steady_clock::time_point _last;  ///< 上次补充时刻
};

}  // namespace yy
