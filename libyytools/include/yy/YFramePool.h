/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   帧内存池：yy::YObjectPool 的 YMessageBus 薄封装（形态 A shared_ptr
 *          / 形态 B 零分配 Frame<T> 句柄），供 yy::YMessageBus 算法流传输使用
 * @file    frame_pool.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks
 * 本文件自 T-18 起改为基于 object_pool.h 通用 yy::YObjectPool<T> 的薄封装：
 * 槽位机制（槽位地址终身稳定、reset() 定制点、池满回退与统计、生命周期
 * 兜底）全部由 YObjectPool 提供，YFramePool 只保留 YMessageBus 特有的两种
 * 取帧形态。公开 API 与重构前完全一致，test_yy_frame_pool 不修改即通过。
 *
 *   A. std::shared_ptr<T> + 回收 deleter（YFramePool::acquire，总线默认）
 *      auto f = pool.acquire<Frame>(); f->score = 0.9; bus.publish("d", f);
 *      * 槽位与对象内部容器（vector / cv::Mat）终身复用，回收不跑析构；
 *      * 完全保持 std::shared_ptr API（weak_ptr / static_pointer_cast 照旧）；
 *      * 残余成本：每条消息 1 次控制块 alloc/free（约 48B）。
 *
 *   B. yy::Frame<T> 侵入式计数句柄（YFramePool::acquireFrame，热点链路可选）
 *      bus.publish_frame("d", bus.acquireFrame<Pipeline>());
 *      bus.subscribeFrame<Pipeline>("d", [](yy::Frame<Pipeline> f) { use(*f);
 * });
 *      * 计数内嵌槽位，稳态 0 次 alloc/free；
 *      * 代价：回调签名变为 Frame<T>，只暴露 const 视图（发布前用 writable()
 *        填充）。
 *
 * 池满（在途帧数达到容量）时：
 *   * 形态 A 回退普通堆分配，归还即 delete，计入 fallback；
 *   * 形态 B 扩一个新槽位并永久保留（内存停在高水位，换稳态零分配），计入
 *     fallback；
 *   * 两者都不阻塞、不丢帧，最坏退化为普通堆分配的行为。
 *
 * 关键保证（由 YObjectPool 承载）：
 *   * 槽位地址终身稳定，对象可跨线程安全共享；
 *   * 池的生命周期由引用兜底：deleter / Frame 都持有池的 shared_ptr，
 *     池可先于最后一个引用销毁（总线先析构也安全），不会悬挂；
 *   * 归零即清空（PoolPolicy：优先 T::reset()，其次 *p = T{}，否则析构重建），
 *     下一帧不会看到上一帧的残留；
 *   * 空闲栈用 mutex 保护：acquire 多在生产者线程、release 在工作线程，
 *     临界区仅一次 push/pop。无锁演进版见 lockfree_queue.h 的
 *     yy::YLockFreePool（Treiber 栈 + 版本计数防 ABA）。
 *
 * 继承约束：YFramePool 不得再挂第二层 enable_shared_from_this
 * （见 object_pool.h 头注释）。
 ************************************************************************/
#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include "yy/YObjectPool.h"
#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

// 零分配帧句柄（形态 B），定义见本文件后半部分
template <class T>
class Frame;

namespace detail {

/************************************************************************
 * @brief   帧槽位池：yy::YObjectPool<T> 的 YMessageBus 薄封装
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks 槽位机制全部继承自 YObjectPool<T>，本类只实现两种取帧形态。
 ************************************************************************/
template <class T>
class YFramePool final : public YObjectPool<T>
{
    // 依赖基类的嵌套类型须显式引入（两阶段查找）
    using typename YObjectPool<T>::Slot;

public:
    using YObjectPool<T>::YObjectPool;

    /************************************************************************
     * @brief   形态 A：取一帧，返回可写的 shared_ptr，最后一次释放自动还池
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 槽位不足时回退普通堆分配（计入 fallback），绝不阻塞。
     ************************************************************************/
    template <class... Args>
    std::shared_ptr<T> acquire( Args&&... args )
    {
        Slot* slot = nullptr;
        {
            std::lock_guard<std::mutex> lk( this->mutex_ );
            slot = this->takeSlotLocked( false, nullptr );
        }
        if ( !slot )
        {
            this->noteFallback();
            return std::shared_ptr<T>( new T( std::forward<Args>( args )... ) );
        }

        T* p = this->fillSlot( *slot, std::forward<Args>( args )... );

        // deleter 捕获 YObjectPool 的 shared_ptr 保活池（YFramePool 的
        // shared_from_this 未启用，统一走基类，见 object_pool.h 继承约束）
        auto self = this->shared_from_this();
        return std::shared_ptr<T>(
            p, [ self, slot ]( T* obj ) { self->recycleShared( slot, obj ); } );
    }

    /************************************************************************
     * @brief   形态 B：取一帧，返回零分配句柄 Frame<T>
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 池满时扩一个新槽位并永久保留（高水位换稳态零分配）；仅当触及
     *          kMaxSlots 硬上限才失败，返回 valid()==false 的空句柄。
     ************************************************************************/
    template <class... Args>
    Frame<T> acquireFrame( Args&&... args );

    // recycleSlot 继承自 YObjectPool<T>：FrameBox 归零时清空对象并压回空闲栈
};

}  // namespace detail

/************************************************************************
 * @brief   零分配帧句柄（形态 B）：侵入式引用计数，归零自动还池
 * @date    2026-11-25 10:00
 * **********************************************************************
 * @remarks 由 YFramePool<T> 创建；YMessageBus 的 subscribeFrame
 * 回调按值收到它。 只暴露 const 视图；发布前用 writable() 填充。
 ************************************************************************/
template <class T>
class Frame
{
public:
    /************************************************************************
     * @brief   构造一个空帧句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    Frame() = default;

    /************************************************************************
     * @brief   拷贝构造帧句柄，共享同一槽位帧
     * @param   other 待拷贝的帧句柄
     * **********************************************************************
     * @remarks
     * 拷贝 FrameBox 会增加槽位引用计数
     ************************************************************************/
    Frame( const Frame& other ) = default;

    /************************************************************************
     * @brief   移动构造帧句柄，接管 other 的槽位引用
     * @param   other 被移动的帧句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    Frame( Frame&& other ) noexcept
        : p_( other.p_ )
        , box_( std::move( other.box_ ) )
    {
        other.p_ = nullptr;
    }

    Frame& operator=( const Frame& other )
    {
        if ( this != &other )
        {
            p_   = other.p_;
            box_ = other.box_;
        }
        return *this;
    }

    Frame& operator=( Frame&& other ) noexcept
    {
        if ( this != &other )
        {
            p_ = other.p_;

            /************************************************************************
             * @brief   移动赋值时接管 other 的帧盒子
             * **********************************************************************
             * @remarks
             * 移动后 other 的对象指针置空
             ************************************************************************/
            box_     = std::move( other.box_ );
            other.p_ = nullptr;
        }
        return *this;
    }

    /************************************************************************
     * @brief   析构帧句柄，最后一个引用归零时槽位自动还池
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~Frame() = default;

    const T& operator*() const noexcept { return *p_; }

    const T* operator->() const noexcept { return p_; }

    /************************************************************************
     * @brief   判断帧句柄是否有效
     * @return  盒子有效且对象指针非空时返回 true，否则返回 false
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool valid() const noexcept { return box_.valid() && p_ != nullptr; }

    /************************************************************************
     * @brief   帧句柄有效性到 bool 的转换，等价于 valid()
     * @return  句柄有效时返回 true，否则返回 false
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit operator bool() const noexcept { return valid(); }

    /************************************************************************
     * @brief   返回槽位内对象的可写引用，仅在句柄独占时可用
     * @return  槽位内 T 对象的可写引用
     * **********************************************************************
     * @remarks
     * 句柄计数大于 1 表示已扇出给订阅者，改写会造成数据撕裂
     * 内部用断言校验引用计数为 1
     ************************************************************************/
    T& writable() const noexcept
    {
        assert( box_.ref && box_.ref->load( std::memory_order_relaxed ) == 1 );
        return *p_;
    }

    /************************************************************************
     * @brief   返回帧句柄当前的引用计数
     * @return  槽位引用计数，盒子无效时返回 0
     * **********************************************************************
     * @remarks
     * 句柄计数大于 1 表示已扇出给订阅者，此时改写会造成数据撕裂
     ************************************************************************/
    long useCount() const noexcept
    {
        return box_.ref ? static_cast<long>(
                              box_.ref->load( std::memory_order_relaxed ) )
                        : 0;
    }

    /************************************************************************
     * @brief   释放帧句柄持有的槽位引用并清空句柄
     * **********************************************************************
     * @remarks
     * 依次调用 box_.release()、box_.clear() 并将对象指针置空
     ************************************************************************/
    void reset() noexcept
    {
        box_.release();
        box_.clear();
        p_ = nullptr;
    }

    // 逃生舱：转成 shared_ptr<const T>（此时会分配控制块，热点链路慎用）
    std::shared_ptr<const T> toShared() const;

    // ---- YMessageBus 内部用途：跨 YSample 传递与重建句柄 ----

    /************************************************************************
     * @brief   交出帧盒子并把本句柄置空，供跨 YSample 传递
     * @return  被移出的帧盒子
     * **********************************************************************
     * @remarks
     * 供 YMessageBus 内部跨 YSample 传递与重建句柄使用
     ************************************************************************/
    detail::FrameBox takeBox() noexcept
    {
        p_ = nullptr;
        return std::move( box_ );
    }

    /************************************************************************
     * @brief   从帧盒子重建帧句柄
     * @param   b 来源帧盒子
     * @return  重建的帧句柄，盒子无效时返回空句柄
     * **********************************************************************
     * @remarks
     * FrameBox 拷贝构造即 retain(+1)，不可再手动 retain，否则计数泄漏
     * 供 YMessageBus 内部跨 YSample 传递与重建句柄使用
     ************************************************************************/
    static Frame fromBox( const detail::FrameBox& b )
    {
        if ( !b.valid() )
        {
            return Frame();
        }
        // FrameBox 拷贝构造即 retain(+1)，不可再手动 retain，否则计数泄漏
        return Frame( static_cast<T*>( b.view ), detail::FrameBox( b ) );
    }

private:
    friend class detail::YFramePool<T>;

    /************************************************************************
     * @brief   用对象指针和帧盒子构造帧句柄，供池内部使用
     * @param   p 指向槽位内对象的指针
     * @param   b 与该对象对应的帧盒子
     * **********************************************************************
     * @remarks
     * FrameBox 拷贝构造即 retain(+1)，此处以移动方式接管，不可再手动 retain
     * 否则计数泄漏
     ************************************************************************/
    Frame( T* p, detail::FrameBox&& b )
        : p_( p )
        , box_( std::move( b ) )
    {
    }

    T* p_ = nullptr;
    detail::FrameBox box_;
};

// ---- YFramePool<T> 的成员依赖 Frame<T> 的完整类型，故放到最后定义 ----
namespace detail {

template <class T>
template <class... Args>
Frame<T> YFramePool<T>::acquireFrame( Args&&... args )
{
    bool grew  = false;
    Slot* slot = nullptr;
    {
        std::lock_guard<std::mutex> lk( this->mutex_ );

        /************************************************************************
         * @brief   在 acquireFrame 中持锁取槽位，允许越容量扩容并回报是否扩容
         * **********************************************************************
         * @remarks
         * 返回 nullptr 时触及 kMaxSlots 硬上限，将返回空句柄
         ************************************************************************/
        slot = this->takeSlotLocked( true, &grew );
    }
    if ( !slot )
    {
        /************************************************************************
         * @brief   触及 kMaxSlots 硬上限时记录回退并返回空句柄
         * **********************************************************************
         * @remarks
         * 不阻塞、不抛异常，由调用者自行降级
         ************************************************************************/
        this->noteFallback();
        return Frame<T>();
    }
    if ( grew )
    {
        /************************************************************************
         * @brief   越过 pool_capacity 扩槽位时记录回退提示
         * **********************************************************************
         * @remarks
         * 功能不受影响，提示调用者调大容量
         ************************************************************************/
        this->noteFallback();
    }

    /************************************************************************
     * @brief   在取到的槽位中用给定参数构造或重建对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    T* p = this->fillSlot( *slot, std::forward<Args>( args )... );
    auto core =
        std::static_pointer_cast<detail::PoolCore>( this->shared_from_this() );
    return Frame<T>(
        p,

        /************************************************************************
         * @brief   用槽位信息构造帧盒子并组装成帧句柄返回
         * **********************************************************************
         * @remarks
         * 引用计数与代数取自槽位，池指针由 shared_from_this 转换而来
         ************************************************************************/
        FrameBox( static_cast<void*>( p ),
                  &slot->ref,
                  slot->gen,
                  static_cast<void*>( slot ),
                  std::move( core ) ) );
}

}  // namespace detail

template <class T>
std::shared_ptr<const T> Frame<T>::toShared() const
{
    if ( !valid() )
    {
        return {};
    }
    // 别名 shared_ptr：控制块持有 Frame 副本，存活期间槽位不会被复用
    auto holder = std::make_shared<Frame<T>>( *this );
    return std::shared_ptr<const T>( holder, p_ );
}

}  // namespace yy
