/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   同步原语：读写锁与计数信号量
 *          （跨平台 Windows/Linux/Android/QNX）
 * @file    sync.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 设计取舍：
 * - 读写锁 yy::ReadWriteLock 底层复用 std::shared_timed_mutex（C++14），
 *   而非自研读写锁算法。自研算法要自己处理写者饥饿、读者惊群、
 *   不可重入等边界，正确性成本高；标准库实现已在 pthread_rwlock /
 *   SRWLOCK 之上做过验证。本类只做两件事：
 *     1) 提供比 std::shared_lock/std::unique_lock 更直观的调用形式；
 *     2) 补齐标准库缺失的「带超时获取」与「RAII 守卫」两类用法。
 * - std::shared_mutex 本身不带超时等待，故底层选 shared_timed_mutex；
 *   二者接口完全一致，仅多出 try_lock_for / try_lock_shared_for。
 * - 信号量 yy::Semaphore 用 std::mutex + std::condition_variable 自研，
 *   因为 std::counting_semaphore 是 C++20 才引入，而本库基线是 C++17
 *   （见 CMakeLists.txt 的 CMAKE_CXX_STANDARD 17）。
 *
 * 与既有模块的分工：
 * - yy::mutex（std::mutex）：只区分读写、无法并发读；
 * - yy::ReadWriteLock（本文件）：多读单写，读写锁粒度；
 * - yy::BlockingQueue（blocking_queue.h）：带背压的数据队列，不是锁；
 * - yy::Semaphore（本文件）：纯计数信号量，用于「N 个资源 / N 个令牌」。
 *
 * 公平性：std::shared_timed_mutex 不保证写者优先，在读持续涌入时
 * 写者可能被延迟。本库不额外实现写者优先策略 —— 需要严格公平的场景
 * 应改用消息队列（MessageBus）而不是读写锁。
 *
 * 锁升级/降级的陷阱（务必知道）：
 *   POSIX 规定「已持有写锁的线程再获取同一读写锁的读锁」是错误用法，
 *   在 Linux(glibc) 上表现为**立即失败**（EDEADLK），不会等待超时。
 *   所以 tryLockReadFor() 在「本线程自己持写锁」时返回 false 且耗时为 0，
 *   这是正确行为而不是 bug。**不要在持写锁时再取读锁**（想读就直接用读锁）。
 *   同理，持有读锁时升级为写锁也是未定义行为，本类不提供升级接口。
 ************************************************************************/
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <shared_mutex>

#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   读写锁：允许多个读者并发，写者独占
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 不可拷贝、不可移动。
 * - 底层为 std::shared_timed_mutex，跨平台行为一致。
 * - 不保证写者公平（见文件头 remarks）。
 ************************************************************************/
class ReadWriteLock
{
    DELETE_COPY_MOVE( ReadWriteLock )

public:
    /************************************************************************
     * @brief   构造读写锁
     **********************************************************************/
    ReadWriteLock() = default;

    /************************************************************************
     * @brief   析构读写锁
     * **********************************************************************
     * @remarks 必须确保没有线程持有该锁时析构
     **********************************************************************/
    ~ReadWriteLock() = default;

    /************************************************************************
     * @brief   获取读锁（阻塞直到可获得）
     **********************************************************************
     * @remarks 可重入性由底层实现决定，不要在持有读锁时再获取写锁
     ************************************************************************/
    void lockRead()
    {
        _mutex.lock_shared();
    }

    /************************************************************************
     * @brief   释放读锁
     **********************************************************************/
    void unlockRead()
    {
        _mutex.unlock_shared();
    }

    /************************************************************************
     * @brief   获取写锁（阻塞直到可获得）
     **********************************************************************/
    void lockWrite()
    {
        _mutex.lock();
    }

    /************************************************************************
     * @brief   释放写锁
     **********************************************************************/
    void unlockWrite()
    {
        _mutex.unlock();
    }

    /************************************************************************
     * @brief   尝试获取读锁，不阻塞
     * @return  true 获取成功；false 失败
     **********************************************************************/
    bool tryLockRead()
    {
        return _mutex.try_lock_shared();
    }

    /************************************************************************
     * @brief   尝试获取写锁，不阻塞
     * @return  true 获取成功；false 失败
     **********************************************************************/
    bool tryLockWrite()
    {
        return _mutex.try_lock();
    }

    /************************************************************************
     * @brief   带超时获取读锁
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 在超时前获取成功；false 超时或失败
     **********************************************************************
     * @remarks std::shared_mutex 没有超时等待，此能力由底层
     *   shared_timed_mutex 提供
     ************************************************************************/
    bool tryLockReadFor( int64_t timeoutMs )
    {
        if ( timeoutMs < 0 )
        {
            _mutex.lock_shared();
            return true;
        }
        return _mutex.try_lock_shared_for( std::chrono::milliseconds( timeoutMs ) );
    }

    /************************************************************************
     * @brief   带超时获取写锁
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 在超时前获取成功；false 超时或失败
     **********************************************************************/
    bool tryLockWriteFor( int64_t timeoutMs )
    {
        if ( timeoutMs < 0 )
        {
            _mutex.lock();
            return true;
        }
        return _mutex.try_lock_for( std::chrono::milliseconds( timeoutMs ) );
    }

    /************************************************************************
     * @brief   读锁 RAII 守卫
     * @date    2026-12-11
     **********************************************************************
     * @remarks
     * 构造即加读锁，析构即解锁；可移动，移动后源对象不再解锁。
     ************************************************************************/
    class ReadGuard
    {
    public:
        /************************************************************************
         * @brief   构造并获取读锁
         * @param   lock 目标读写锁
         **********************************************************************/
        explicit ReadGuard( ReadWriteLock& lock ) : _lock( &lock )
        {
            _lock->lockRead();
        }

        /************************************************************************
         * @brief   析构并释放读锁
         **********************************************************************/
        ~ReadGuard()
        {
            if ( _lock != nullptr )
            {
                _lock->unlockRead();
            }
        }

        ReadGuard( ReadGuard&& other ) noexcept : _lock( other._lock )
        {
            other._lock = nullptr;
        }

        ReadGuard( const ReadGuard& )            = delete;
        ReadGuard& operator=( const ReadGuard& ) = delete;
        ReadGuard& operator=( ReadGuard&& )      = delete;

    private:
        ReadWriteLock* _lock;
    };

    /************************************************************************
     * @brief   写锁 RAII 守卫
     * @date    2026-12-11
     ************************************************************************/
    class WriteGuard
    {
    public:
        /************************************************************************
         * @brief   构造并获取写锁
         * @param   lock 目标读写锁
         **********************************************************************/
        explicit WriteGuard( ReadWriteLock& lock ) : _lock( &lock )
        {
            _lock->lockWrite();
        }

        /************************************************************************
         * @brief   析构并释放写锁
         **********************************************************************/
        ~WriteGuard()
        {
            if ( _lock != nullptr )
            {
                _lock->unlockWrite();
            }
        }

        WriteGuard( WriteGuard&& other ) noexcept : _lock( other._lock )
        {
            other._lock = nullptr;
        }

        WriteGuard( const WriteGuard& )            = delete;
        WriteGuard& operator=( const WriteGuard& ) = delete;
        WriteGuard& operator=( WriteGuard&& )      = delete;

    private:
        ReadWriteLock* _lock;
    };

    /************************************************************************
     * @brief   获取读锁守卫（阻塞）
     * @return  ReadGuard 读锁守卫，析构时自动解锁
     **********************************************************************/
    ReadGuard readLock()
    {
        return ReadGuard( *this );
    }

    /************************************************************************
     * @brief   获取写锁守卫（阻塞）
     * @return  WriteGuard 写锁守卫，析构时自动解锁
     **********************************************************************/
    WriteGuard writeLock()
    {
        return WriteGuard( *this );
    }

private:
    std::shared_timed_mutex _mutex;
};

/************************************************************************
 * @brief   计数信号量：表示「N 个可用资源」
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * - 不可拷贝、不可移动。
 * - 与 C++20 的 std::counting_semaphore 语义一致，区别是本实现额外
 *   支持带超时获取（C++17 基线没有 std::counting_semaphore）。
 ************************************************************************/
class Semaphore
{
    DELETE_COPY_MOVE( Semaphore )

public:
    /************************************************************************
     * @brief   构造信号量
     * @param   initialCount 初始可用计数（不能为负）
     **********************************************************************/
    explicit Semaphore( int32_t initialCount = 0 ) : _count( initialCount < 0 ? 0 : initialCount ) {}

    /************************************************************************
     * @brief   析构信号量
     **********************************************************************/
    ~Semaphore() = default;

    /************************************************************************
     * @brief   获取一个令牌（阻塞直到可用）
     **********************************************************************/
    void acquire()
    {
        std::unique_lock<std::mutex> lock( _mutex );
        _cv.wait( lock, [ this ] { return _count > 0; } );
        --_count;
    }

    /************************************************************************
     * @brief   尝试获取一个令牌，不阻塞
     * @return  true 获取成功；false 当前无可用令牌
     **********************************************************************/
    bool tryAcquire()
    {
        std::lock_guard<std::mutex> lock( _mutex );
        if ( _count <= 0 )
        {
            return false;
        }
        --_count;
        return true;
    }

    /************************************************************************
     * @brief   带超时获取一个令牌
     * @param   timeoutMs 超时毫秒；<0 表示无限等待
     * @return  true 在超时前获取成功；false 超时或失败
     **********************************************************************/
    bool acquireFor( int64_t timeoutMs )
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

    /************************************************************************
     * @brief   释放令牌
     * @param   count 释放数量（不能为负）
     * @remarks 释放会唤醒等待者；count 大于当前等待者数时，多余令牌
     *   累积在计数中
     **********************************************************************/
    void release( int32_t count = 1 )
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

    /************************************************************************
     * @brief   查询当前可用令牌数
     * @return  int32_t 可用计数
     **********************************************************************/
    int32_t available() const
    {
        std::lock_guard<std::mutex> lock( _mutex );
        return _count;
    }

private:
    mutable std::mutex      _mutex;
    std::condition_variable _cv;
    int32_t                 _count;
};

}  // namespace yy
