/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   无锁三缓冲
 * @file triple_buffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-05-04 15:40
 * **********************************************************************
 * @remarks 三个预分配缓冲，分别为「写缓冲」「空闲缓冲」「读缓冲」，
 *          通过空闲缓冲做中转，读写永远不碰同一个缓冲。
 *          工作线程写完「写缓冲」后，原子交换「写缓冲」和「空闲缓冲」，
 *          原写缓冲变为最新的可读空闲缓冲；
 *          渲染线程准备渲染时，原子交换「读缓冲」和「空闲缓冲」，
 *          拿到最新的缓冲进行读取，原读缓冲变为空闲缓冲。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <type_traits>

#include "yy/global_macro.h"

namespace yy {

namespace detail {

template <typename T>
struct is_smart_ptr : std::false_type
{
};

template <typename T>
struct is_smart_ptr<std::shared_ptr<T>> : std::true_type
{
};

template <typename T>
struct is_smart_ptr<std::unique_ptr<T>> : std::true_type
{
};

template <typename T>
constexpr bool is_smart_ptr_v = is_smart_ptr<T>::value;

}  // namespace detail

/************************************************************************
 * @brief   无锁三缓冲类（普通类型版本）
 * @tparam  T 缓冲区数据类型
 * **********************************************************************
 * @remarks 适用于普通结构体，内部存储指针，write时拷贝数据，read时返回const指针
 ************************************************************************/
template <typename T, bool = detail::is_smart_ptr_v<T>>
class YY_API TripleBuffer
{
    DELETE_COPY_MOVE(TripleBuffer)

public:
    /************************************************************************
     * @brief   构造函数
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks
     ************************************************************************/
    TripleBuffer()
    {
        _buffers[0] = new T();
        _buffers[1] = new T();
        _buffers[2] = new T();
    }

    /************************************************************************
     * @brief   析构函数
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~TripleBuffer()
    {
        delete _buffers[0];
        delete _buffers[1];
        delete _buffers[2];
    }

    /************************************************************************
     * @brief   写入数据到缓冲区
     * @param   data 要写入的数据
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks 工作线程调用此函数写入数据，内部进行一次拷贝
     ************************************************************************/
    void write(const T& data)
    {
        *_buffers[_writeIndex] = data;
        std::atomic_thread_fence(std::memory_order_acq_rel);
        std::swap(_writeIndex, _freeIndex);
    }

    /************************************************************************
     * @brief   从缓冲区读取数据
     * @return  读缓冲区指针，无数据时返回nullptr
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks 渲染线程调用此函数读取数据，返回const指针，不允许修改
     ************************************************************************/
    [[nodiscard]] const T* read()
    {
        std::atomic_thread_fence(std::memory_order_acq_rel);
        std::swap(_readIndex, _freeIndex);
        return _buffers[_readIndex];
    }

private:
    T* _buffers[3];           ///< 三个缓冲区指针
    uint8_t _writeIndex = 0;  ///< 写缓冲区索引
    uint8_t _readIndex = 1;   ///< 读缓冲区索引
    uint8_t _freeIndex = 2;   ///< 空闲缓冲区索引
};

/************************************************************************
 * @brief   无锁三缓冲类（智能指针版本）
 * @tparam  T 智能指针类型
 * **********************************************************************
 * @remarks 适用于std::shared_ptr或std::unique_ptr，仅存储指针，不拷贝数据
 ************************************************************************/
template <typename T>
class YY_API TripleBuffer<T, true>
{
    DELETE_COPY_MOVE(TripleBuffer)

public:
    /************************************************************************
     * @brief   构造函数
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks
     ************************************************************************/
    TripleBuffer() = default;

    /************************************************************************
     * @brief   析构函数
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~TripleBuffer() = default;

    /************************************************************************
     * @brief   写入数据到缓冲区
     * @param   data 要写入的智能指针
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks 工作线程调用此函数写入数据，仅存储指针，不拷贝数据
     ************************************************************************/
    void write(const T& data)
    {
        _buffers[_writeIndex] = data;
        std::atomic_thread_fence(std::memory_order_acq_rel);
        std::swap(_writeIndex, _freeIndex);
    }

    /************************************************************************
     * @brief   从缓冲区读取数据
     * @return  读缓冲区的智能指针，无数据时返回空指针
     * @date    2023-05-04 15:40
     * **********************************************************************
     * @remarks 渲染线程调用此函数读取数据，返回智能指针
     ************************************************************************/
    [[nodiscard]] T read()
    {
        std::atomic_thread_fence(std::memory_order_acq_rel);
        std::swap(_readIndex, _freeIndex);
        return _buffers[_readIndex];
    }

private:
    T _buffers[3]{};          ///< 三个智能指针缓冲区
    uint8_t _writeIndex = 0;  ///< 写缓冲区索引
    uint8_t _readIndex = 1;   ///< 读缓冲区索引
    uint8_t _freeIndex = 2;   ///< 空闲缓冲区索引
};

}  // namespace yy