/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   帧内存池非模板部分实现（PoolCore / FrameBox）
 * @file    frame_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks
 * YFramePool<T> / Frame<T> 是头文件模板，在调用方编译单元实例化；此处只放需要
 * 跨库导出的非模板部分，避免把模板状态塞进 .cpp。
 ************************************************************************/

#include "yy/YFramePool.h"

#include <atomic>
#include <mutex>

namespace yy {
namespace detail {

//==============================================================
// PoolCore
//==============================================================

PoolCore::PoolCore( std::size_t capacity,
                    std::atomic<std::uint64_t>* fallback_sink )
    : capacity_( capacity == 0 ? 1 : capacity )
    , sink_( fallback_sink )
{
}

PoolCore::~PoolCore() = default;

std::size_t PoolCore::capacity() const
{
    std::lock_guard<std::mutex> lk( mutex_ );
    return capacity_;
}

std::size_t PoolCore::slots() const
{
    std::lock_guard<std::mutex> lk( mutex_ );
    return created_;
}

std::size_t PoolCore::inUse() const
{
    std::lock_guard<std::mutex> lk( mutex_ );
    return in_use_;
}

std::uint64_t PoolCore::recycled() const
{
    return recycled_.load( std::memory_order_relaxed );
}

std::uint64_t PoolCore::fallback() const
{
    return fallback_.load( std::memory_order_relaxed );
}

void PoolCore::noteFallback()
{
    fallback_.fetch_add( 1, std::memory_order_relaxed );
    if ( sink_ )
    {
        sink_->fetch_add( 1, std::memory_order_relaxed );
    }
}

//==============================================================
// FrameBox
//==============================================================

FrameBox::FrameBox( void* v,
                    std::atomic<std::uint32_t>* r,
                    std::uint32_t g,
                    void* s,
                    std::shared_ptr<PoolCore> p )
    : view( v )
    , ref( r )
    , gen( g )
    , slot( s )
    , pool( std::move( p ) )
{
}

FrameBox::FrameBox( const FrameBox& other )
    : view( other.view )
    , ref( other.ref )
    , gen( other.gen )
    , slot( other.slot )
    , pool( other.pool )
{
    retain();
}

FrameBox& FrameBox::operator=( const FrameBox& other )
{
    if ( this != &other )
    {
        release();
        view = other.view;
        ref  = other.ref;
        gen  = other.gen;
        slot = other.slot;
        pool = other.pool;
        retain();
    }
    return *this;
}

FrameBox::FrameBox( FrameBox&& other ) noexcept
    : view( other.view )
    , ref( other.ref )
    , gen( other.gen )
    , slot( other.slot )
    , pool( std::move( other.pool ) )
{
    other.view = nullptr;
    other.ref  = nullptr;
    other.gen  = 0;
    other.slot = nullptr;
}

FrameBox& FrameBox::operator=( FrameBox&& other ) noexcept
{
    if ( this != &other )
    {
        release();
        view       = other.view;
        ref        = other.ref;
        gen        = other.gen;
        slot       = other.slot;
        pool       = std::move( other.pool );
        other.view = nullptr;
        other.ref  = nullptr;
        other.gen  = 0;
        other.slot = nullptr;
    }
    return *this;
}

FrameBox::~FrameBox()
{
    release();
}

void FrameBox::retain() const noexcept
{
    if ( ref )
    {
        ref->fetch_add( 1, std::memory_order_relaxed );
    }
}

void FrameBox::release() noexcept
{
    if ( !ref )
    {
        return;
    }
    // 归零：最后一个持有者放手，槽位可安全复用（acq_rel
    // 保证此前的写入对下一帧可见）
    if ( ref->fetch_sub( 1, std::memory_order_acq_rel ) == 1 )
    {
        std::shared_ptr<PoolCore> p =
            std::move( pool );  // 先接管保活引用，再清盒
        void* at = slot;
        clear();
        if ( p )
        {
            p->recycleSlot( at );
        }
    }
}

void FrameBox::clear() noexcept
{
    view = nullptr;
    ref  = nullptr;
    gen  = 0;
    slot = nullptr;
    pool.reset();
}

}  // namespace detail
}  // namespace yy
