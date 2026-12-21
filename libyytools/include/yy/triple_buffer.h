/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   无锁三缓冲
 * @file triple_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-06-16 13:55:53
 * **********************************************************************
 * @remarks 三个预分配缓冲，分别为「写缓冲」「空闲缓冲」「读缓冲」，
 *          通过空闲缓冲做中转，读写永远不碰同一个缓冲。
 *          工作线程写完「写缓冲」后，原子交换「写缓冲」和「空闲缓冲」，
 *          原写缓冲变为最新的可读空闲缓冲；
 *          渲染线程准备渲染时，原子交换「读缓冲」和「空闲缓冲」，
 *          拿到最新的缓冲进行读取，原读缓冲变为空闲缓冲。
 *          实现上写/读各自持有**私有索引**，唯一共享的是 _state
 *          （中间缓冲索引 + 新数据标志），通过 CAS 交接；读侧没有新数据时
 *          返回上次读到的缓冲，不会在两帧之间来回跳。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <type_traits>

// #include "yy/global_macro.h"

namespace yy {

namespace detail {

template <typename T>
struct is_shared_ptr : std::false_type
{
};

template <typename T>
struct is_shared_ptr<std::shared_ptr<T>> : std::true_type
{
};

template <typename T>
struct is_unique_ptr : std::false_type
{
};

template <typename T>
struct is_unique_ptr<std::unique_ptr<T>> : std::true_type
{
};

template <typename T>
constexpr bool is_shared_ptr_v = is_shared_ptr<T>::value;

template <typename T>
constexpr bool is_unique_ptr_v = is_unique_ptr<T>::value;

template <typename T>
constexpr bool is_smart_ptr_v = is_shared_ptr_v<T> || is_unique_ptr_v<T>;

}  // namespace detail

/************************************************************************
 * @brief   无锁三缓冲类
 * @tparam  T 缓冲区数据类型
 * **********************************************************************
 * @remarks 使用 C++17 if constexpr 实现编译期分派：
 *          - 普通类型：内部存储指针，write时拷贝数据，read时返回const指针
 *          - 智能指针类型（shared_ptr/unique_ptr）：仅存储指针，不拷贝数据
 ************************************************************************/
template <typename T>
class TripleBuffer
{
    /************************************************************************
     * @brief   禁用拷贝构造
     * **********************************************************************
     * @remarks
     ************************************************************************/
    TripleBuffer( const TripleBuffer& )            = delete;
    TripleBuffer& operator=( const TripleBuffer& ) = delete;

    /************************************************************************
     * @brief   禁用移动构造
     * **********************************************************************
     * @remarks
     ************************************************************************/
    TripleBuffer( TripleBuffer&& )            = delete;
    TripleBuffer& operator=( TripleBuffer&& ) = delete;

public:
    /************************************************************************
     * @brief   构造函数
     * **********************************************************************
     * @remarks
     * @remarks 普通类型：new 三个对象；智能指针类型：默认构造
     ************************************************************************/
    TripleBuffer()
    {
        if constexpr ( !detail::is_smart_ptr_v<T> )
        {
            _buffers[ 0 ] = new T();
            _buffers[ 1 ] = new T();
            _buffers[ 2 ] = new T();
        }
    }

    /************************************************************************
     * @brief   析构函数
     * **********************************************************************
     * @remarks
     * @remarks 普通类型：delete 三个对象；智能指针类型：默认析构
     ************************************************************************/
    ~TripleBuffer()
    {
        if constexpr ( !detail::is_smart_ptr_v<T> )
        {
            delete _buffers[ 0 ];
            delete _buffers[ 1 ];
            delete _buffers[ 2 ];
        }
    }

    /************************************************************************
     * @brief   写入数据到缓冲区
     * @param   data 要写入的数据
     * **********************************************************************
     * @remarks
     * @remarks 工作线程调用此函数写入数据
     * 普通类型：进行一次拷贝；智能指针类型：仅存储指针
     ************************************************************************/
    void write( const T& data )
    {
        if constexpr ( detail::is_smart_ptr_v<T> )
        {
            _buffers[ _writeIndex ] = data;
        }
        else
        {
            *_buffers[ _writeIndex ] = data;
        }

        // 把写线程私有缓冲发布为新的“中间”缓冲，并置新数据标志；
        // 原来的中间缓冲成为下一次写目标。release 保证数据先于索引可见。
        const uint8_t w = _writeIndex;
        uint8_t s       = _state.load( std::memory_order_relaxed );
        for ( ;; )
        {
            const uint8_t oldMiddle = static_cast<uint8_t>( s & kIndexMask );
            const uint8_t next      = static_cast<uint8_t>( w | kNewFlag );
            if ( _state.compare_exchange_weak( s,
                                               next,
                                               std::memory_order_release,
                                               std::memory_order_relaxed ) )
            {
                _writeIndex = oldMiddle;
                return;
            }
        }
    }

    /************************************************************************
     * @brief   从缓冲区读取数据
     * @return  普通类型返回 const T*，智能指针类型返回 T
     * **********************************************************************
     * @remarks
     * @remarks 渲染线程调用此函数读取数据
     * @remarks 没有新数据时返回上次读到的缓冲（不会在两帧之间来回跳），
     *          有新数据时原子换入最新缓冲并清除新数据标志。
     ************************************************************************/
    auto read()
    {
        uint8_t s = _state.load( std::memory_order_acquire );
        if ( ( s & kNewFlag ) != 0 )
        {
            const uint8_t r = _readIndex;
            for ( ;; )
            {
                if ( ( s & kNewFlag ) == 0 )
                {
                    break;
                }
                const uint8_t newRead = static_cast<uint8_t>( s & kIndexMask );
                // 旧读缓冲成为新的中间缓冲，同时清除新数据标志
                const uint8_t next = r;
                if ( _state.compare_exchange_weak( s,
                                                   next,
                                                   std::memory_order_acquire,
                                                   std::memory_order_acquire ) )
                {
                    _readIndex = newRead;
                    break;
                }
            }
        }

        if constexpr ( detail::is_smart_ptr_v<T> )
        {
            return _buffers[ _readIndex ];
        }
        else
        {
            return static_cast<const T*>( _buffers[ _readIndex ] );
        }
    }

private:
    /************************************************************************
     * @brief   缓冲区存储类型
     * @remarks 普通类型存储 T*，智能指针类型直接存储 T
     ************************************************************************/
    using BufferType = std::conditional_t<detail::is_smart_ptr_v<T>, T, T*>;

    static constexpr uint8_t kIndexMask = 0x03;  ///< 低 2 位：中间缓冲索引
    static constexpr uint8_t kNewFlag   = 0x04;  ///< 第 3 位：有新数据

    BufferType _buffers[ 3 ] {};        ///< 三个缓冲区
    std::atomic<uint8_t> _state { 2 };  ///< 唯一共享状态：中间索引 + 新数据位
    uint8_t _writeIndex { 0 };          ///< 写线程私有索引
    uint8_t _readIndex { 1 };           ///< 读线程私有索引
};

}  // namespace yy
