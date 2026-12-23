/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   读写锁实现
 * @file    read_write_lock.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 全部转调 std::shared_timed_mutex；负超时（<0）按无限等待处理。
 * 拆分自 YSync.h（历史版本见 git）。
 ************************************************************************/

#include "yy/YReadWriteLock.h"

#include <chrono>

namespace yy {

/************************************************************************
 * YReadWriteLock
 ************************************************************************/

YReadWriteLock::YReadWriteLock() = default;

YReadWriteLock::~YReadWriteLock() = default;

void YReadWriteLock::lockRead()
{
    _mutex.lock_shared();
}

void YReadWriteLock::unlockRead()
{
    _mutex.unlock_shared();
}

void YReadWriteLock::lockWrite()
{
    _mutex.lock();
}

void YReadWriteLock::unlockWrite()
{
    _mutex.unlock();
}

bool YReadWriteLock::tryLockRead()
{
    return _mutex.try_lock_shared();
}

bool YReadWriteLock::tryLockWrite()
{
    return _mutex.try_lock();
}

bool YReadWriteLock::tryLockReadFor( int64_t timeoutMs )
{
    if ( timeoutMs < 0 )
    {
        _mutex.lock_shared();
        return true;
    }
    return _mutex.try_lock_shared_for( std::chrono::milliseconds( timeoutMs ) );
}

bool YReadWriteLock::tryLockWriteFor( int64_t timeoutMs )
{
    if ( timeoutMs < 0 )
    {
        _mutex.lock();
        return true;
    }
    return _mutex.try_lock_for( std::chrono::milliseconds( timeoutMs ) );
}

/************************************************************************
 * YReadWriteLock::YReadLocker
 ************************************************************************/

YReadWriteLock::YReadLocker::YReadLocker( YReadWriteLock& lock )
    : _lock( &lock )
{
    _lock->lockRead();
}

YReadWriteLock::YReadLocker::~YReadLocker()
{
    if ( _lock != nullptr )
    {
        _lock->unlockRead();
    }
}

YReadWriteLock::YReadLocker::YReadLocker( YReadLocker&& other ) noexcept
    : _lock( other._lock )
{
    other._lock = nullptr;
}

/************************************************************************
 * YReadWriteLock::YWriteLocker
 ************************************************************************/

YReadWriteLock::YWriteLocker::YWriteLocker( YReadWriteLock& lock )
    : _lock( &lock )
{
    _lock->lockWrite();
}

YReadWriteLock::YWriteLocker::~YWriteLocker()
{
    if ( _lock != nullptr )
    {
        _lock->unlockWrite();
    }
}

YReadWriteLock::YWriteLocker::YWriteLocker( YWriteLocker&& other ) noexcept
    : _lock( other._lock )
{
    other._lock = nullptr;
}

/************************************************************************
 * YReadWriteLock 守卫工厂
 ************************************************************************/

YReadWriteLock::YReadLocker YReadWriteLock::readLock()
{
    return YReadLocker( *this );
}

YReadWriteLock::YWriteLocker YReadWriteLock::writeLock()
{
    return YWriteLocker( *this );
}

}  // namespace yy
