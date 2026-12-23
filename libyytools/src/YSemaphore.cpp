/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   计数信号量实现
 * @file    semaphore.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * std::mutex + std::condition_variable 实现；release(1) 用 notify_one，
 * release(n>1) 用 notify_all；负超时（<0）按无限等待处理。
 * 拆分自 YSync.h（历史版本见 git）。
 ************************************************************************/

#include "yy/YSemaphore.h"

#include <chrono>

namespace yy {

YSemaphore::YSemaphore( int32_t initialCount )
    : _count( initialCount < 0 ? 0 : initialCount )
{
}

YSemaphore::~YSemaphore() = default;

void YSemaphore::acquire()
{
    std::unique_lock<std::mutex> lock( _mutex );
    _cv.wait( lock, [ this ] { return _count > 0; } );
    --_count;
}

bool YSemaphore::tryAcquire()
{
    std::lock_guard<std::mutex> lock( _mutex );
    if ( _count <= 0 )
    {
        return false;
    }
    --_count;
    return true;
}

bool YSemaphore::acquireFor( int64_t timeoutMs )
{
    std::unique_lock<std::mutex> lock( _mutex );
    if ( timeoutMs < 0 )
    {
        _cv.wait( lock, [ this ] { return _count > 0; } );
        --_count;
        return true;
    }
    if ( !_cv.wait_for( lock,
                        std::chrono::milliseconds( timeoutMs ),
                        [ this ] { return _count > 0; } ) )
    {
        return false;
    }
    --_count;
    return true;
}

void YSemaphore::release( int32_t count )
{
    if ( count <= 0 )
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock( _mutex );
        _count += count;
    }
    if ( count == 1 )
    {
        _cv.notify_one();
    }
    else
    {
        _cv.notify_all();
    }
}

int32_t YSemaphore::available() const
{
    std::lock_guard<std::mutex> lock( _mutex );
    return _count;
}

}  // namespace yy
