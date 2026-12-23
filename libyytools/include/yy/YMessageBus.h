/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   进程内消息总线（单主对象，topic 路由 + 异步回调）
 * @file    message_bus.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks
 * 设计参照 nng / nanomsg / zenoh：调用者只面对一个 YMessageBus 主对象——
 *   yy::YMessageBus bus( opts );                                //
 * 创建主对象，内置工作线程池 auto sub = bus.subscribe<T>( "topic", []( auto msg
 * ) {} ); // 订阅：写回调即可，句柄析构自动退订 bus.publish( "topic", msg ); /
 * bus.emplace<T>( "topic", ... );
 * // 发布：直接调用
 *
 * 核心保证：
 *   * 所有公开 API 线程安全、可重入：回调内可以再发布、再订阅、退订；
 *   * 回调统一在 Bus 的工作线程上异步执行，线程数由 Options::workers 配置；
 *   * 同一订阅的回调串行、且按发布顺序执行（每订阅 strand）；不同订阅可并行；
 *   * 零拷贝扇出：消息本体为 shared_ptr<const void> + type_index，
 *     同一 topic 的所有订阅者共享同一份数据，无额外堆分配；
 *   * 类型不匹配的订阅不会触发回调，只累加 mismatch 计数；
 *   * 回调异常在边界截获，只累加 callback_errors，不影响其他订阅。
 *
 * 帧内存池（算法流的定长帧复用，详见 frame_pool.h）：
 *   算法链路里每帧对象大小固定，若每帧 make_shared 就是高频「申请 + 释放」。
 *   Bus 按类型持有一个 YFramePool<T>，提供两条复用路径：
 *     A. auto f = bus.acquire<T>();  f->x = 1;  bus.publish("t", std::move(f));
 *        bus.emplace<T>("t", ...);  // 自动走池
 *        —— 回调签名仍是 std::shared_ptr<const T>，对象与内部容器终身复用，
 *           每条消息只剩 1 次 shared_ptr 控制块 alloc/free；
 *     B. bus.publish("t", bus.acquireFrame<T>());
 *        bus.subscribeFrame<T>("t", [](yy::Frame<T> f) { use(*f); });
 *        —— 侵入式计数句柄，稳态 0 次 alloc/free，供最热的单跳链路使用。
 *   池满时 A 回退普通堆分配、B 扩槽位并保留（均计入 pool_fallback），既不阻塞
 *   也不丢帧；「发布即移交」：publish 之后不得再改写已发布的对象。
 *
 * 多实例而非单例：YMessageBus 可创建任意多个，互相隔离（便于测试与多总线域）。
 * 需要单例时由调用者自行封装一层 static 访问器即可。
 *
 * 生命周期约定：
 *   * YSubscription 句柄可安全地比 Bus 活得久（内部 weak_ptr 兜底）；
 *   * close() / 析构会排空在途任务并停止工作线程；
 *     不可在工作线程的回调内 close() 或销毁 Bus（会等待自身）。
 ************************************************************************/
#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <utility>

#include "yy/YFramePool.h"
#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

class YMessageBus;

namespace detail {

struct State;

// 消息形态：shared_ptr 支撑 / 帧池句柄支撑。同一 topic 上两种形态互不投递，
// 形态不符按类型不匹配计入 mismatch。
enum class YSampleKind : std::uint8_t
{
    Shared,  // data 有效（外部 make_shared 或池化 acquire 的结果）
    Pooled   // box 有效（acquireFrame / publish_frame 的帧句柄）
};

// 类型擦除的消息载体：数据本体 + 类型标识 + 序号/时间戳。
struct YSample
{
    /************************************************************************
     * @brief   类型擦除消息载体的类型标识字段，默认指向 void
     * **********************************************************************
     * @remarks
     * 消息载体包含数据本体、类型标识、序号与时间戳
     * 形态不符按类型不匹配计入 mismatch
     ************************************************************************/
    std::type_index type { typeid( void ) };
    YSampleKind kind { YSampleKind::Shared };
    std::shared_ptr<const void> data;  // Shared 形态
    FrameBox box;                      // Pooled 形态：拷贝即槽位计数 +1
    std::uint64_t seq = 0;
    std::chrono::steady_clock::time_point stamp {};
};

// 订阅公共基类：active 标志 + 每订阅 strand（待处理队列 + scheduled 标志）。
// strand 保证同一订阅的回调串行 FIFO：任意时刻至多一个 drain 任务在线程池里。
struct SubBase : std::enable_shared_from_this<SubBase>
{
    /************************************************************************
     * @brief   析构订阅公共基类
     * **********************************************************************
     * @remarks
     * strand 保证同一订阅的回调串行 FIFO，任意时刻至多一个 drain 任务在线程池里
     ************************************************************************/
    virtual ~SubBase() = default;

    /************************************************************************
     * @brief   将一条消息投递到该订阅的待处理队列
     * @param   s 待投递的采样消息
     * **********************************************************************
     * @remarks
     * 由类型化订阅实现重写，先做类型与形态检查再入 strand
     ************************************************************************/
    virtual void deliver( const YSample& s ) = 0;

    /************************************************************************
     * @brief   串行排空本订阅的待处理消息并执行回调
     * @param   st 总线状态引用
     * **********************************************************************
     * @remarks
     * 由类型化订阅实现重写
     ************************************************************************/
    virtual void drain( State& st ) = 0;

    std::atomic<bool> active { true };
    std::atomic<std::uint64_t> mismatch { 0 };
    YSampleKind kind { YSampleKind::Shared };  // 注册时确定，之后只读

    std::mutex strand_mutex;
    std::deque<YSample>
        pending;  // 有界，上限为 YMessageBus::Options::queue_capacity
    bool scheduled = false;  // guarded by strand_mutex
};

// ---- 非模板辅助函数（实现见 message_bus.cpp）----
// 模板在调用方编译单元实例化，会跨库调用这些函数，故均需导出。

/************************************************************************
 * @brief   累加一次类型不匹配计数，订阅级与总线级同时计入
 * @param   sub 发生不匹配的订阅
 * @param   wst 指向总线状态的弱引用
 * **********************************************************************
 * @remarks
 * 总线已销毁时通过弱引用判断后跳过总线级计数
 ************************************************************************/
YY_API void onMismatch( SubBase& sub, const std::weak_ptr<State>& wst );

/************************************************************************
 * @brief   将消息送入订阅的 strand：容量检查、丢弃策略并调度 drain 任务
 * @param   sub 目标订阅
 * @param   wst 指向总线状态的弱引用
 * @param   s 待入队的采样消息
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API void strandDeliver( SubBase& sub,
                           const std::weak_ptr<State>& wst,
                           const YSample& s );

/************************************************************************
 * @brief   从订阅 strand 取出下一条待处理消息
 * @param   sub 目标订阅
 * @param   s 输出参数，接收取出的消息
 * @return  取到消息返回 true，已退订或队列空时复位 scheduled 并返回 false
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API bool strandNext( SubBase& sub, YSample& s );

/************************************************************************
 * @brief   累加一次回调异常计数
 * @param   st 总线状态引用
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API void onCallbackError( State& st );

/************************************************************************
 * @brief   按 topic 扇出路由消息，填充序号与时间戳并投递给各订阅
 * @param   st 总线状态引用
 * @param   topic 发布的目标主题
 * @param   s 待发布的采样消息
 * **********************************************************************
 * @remarks
 * 复制到目标后先释放路由锁再投递
 ************************************************************************/
YY_API void publishSample( State& st, const std::string& topic, YSample s );

/************************************************************************
 * @brief   将订阅注册到路由表并返回订阅 id
 * @param   st 总线状态引用
 * @param   topic 要订阅的主题
 * @param   impl 订阅实现对象
 * @return  分配的订阅 id，总线已 close 时返回 0
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::uint64_t registerSub( State& st,
                                  const std::string& topic,
                                  std::shared_ptr<SubBase> impl );

/************************************************************************
 * @brief   按订阅 id 从路由表注销一个订阅
 * @param   st 总线状态引用
 * @param   id 待注销的订阅 id
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API void removeEntry( State& st, std::uint64_t id );

// 帧池注册表（按 type_index 每类型一个池，随 Bus 存活）：
// getPool 取或建；peekPool 只查不建（供 poolStats）。
// 注册表读多写极少（每个类型只在首次取帧时建一次池），故实现为「写时复制快照」，
// 读者无锁；factory 用普通函数指针而非
// std::function，避免每帧构造闭包与堆分配。
// 返回的裸指针由注册表持有强引用保活（生命期 = Bus），取帧后句柄自身另有保活。
using PoolFactory =
    std::shared_ptr<PoolCore> ( * )( std::size_t, std::atomic<std::uint64_t>* );

/************************************************************************
 * @brief   按类型取帧池，不存在时用 factory 新建
 * @param   st 总线状态引用
 * @param   ti 帧对象类型的 type_index
 * @param   factory 新建帧池的工厂函数指针
 * @return  对应类型的帧池裸指针，由注册表保活
 * **********************************************************************
 * @remarks
 * 注册表按 type_index 每类型一个池，随 Bus 存活
 * 读多写极少，实现为写时复制快照，读者无锁
 * factory 用普通函数指针而非 std::function，避免每帧构造闭包与堆分配
 * 返回裸指针由注册表持强引用保活，取帧后句柄自身另有保活
 ************************************************************************/
YY_API PoolCore* getPool( State& st, std::type_index ti, PoolFactory factory );

/************************************************************************
 * @brief   按类型只查询帧池，不存在时不新建
 * @param   st 总线状态引用，只读
 * @param   ti 帧对象类型的 type_index
 * @return  对应类型的帧池裸指针，未建池时返回 nullptr
 * **********************************************************************
 * @remarks
 * 供 poolStats 使用
 ************************************************************************/
YY_API PoolCore* peekPool( const State& st, std::type_index ti );

/************************************************************************
 * @brief   查询总线是否启用帧池
 * @param   st 总线状态引用，只读
 * @return  Options::enable_frame_pool 为 true 时返回 true，否则返回 false
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API bool poolEnabledOf( const State& st );

/************************************************************************
 * @brief   累加一次池化取帧计数
 * @param   st 总线状态引用
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API void onPoolAcquire( State& st );

// 按类型建池（供 getPool 的 factory 使用）
template <class T>
std::shared_ptr<PoolCore> makePool( std::size_t capacity,
                                    std::atomic<std::uint64_t>* sink )
{
    return std::make_shared<YFramePool<T>>( capacity, sink );
}

// 类型化订阅实现（薄模板）：类型检查 + 类型化回调执行，其余逻辑在 cpp。
template <class T>
struct SubImpl : SubBase
{
    /************************************************************************
     * @brief   类型化订阅的业务回调，接收指向常量 T 的 shared_ptr
     * **********************************************************************
     * @remarks
     * 类型检查与回调执行的其余逻辑在 cpp 中实现
     ************************************************************************/
    std::function<void( std::shared_ptr<const T> )> cb;
    std::weak_ptr<State> state;

    /************************************************************************
     * @brief   校验消息类型与形态后送入本订阅的 strand
     * @param   s 待投递的采样消息
     * **********************************************************************
     * @remarks
     * 类型或形态不符时累加 mismatch 并跳过
     ************************************************************************/
    void deliver( const YSample& s ) override
    {
        if ( s.type != std::type_index( typeid( T ) ) || s.kind != kind )
        {
            onMismatch( *this, state );
            return;
        }
        strandDeliver( *this, state, s );
    }

    /************************************************************************
     * @brief   串行排空待处理消息并执行类型化回调
     * @param   st 总线状态引用
     * **********************************************************************
     * @remarks
     * 回调执行期间不持 strand 锁
     * 回调内重入发布到同一 topic 也不会死锁
     * 回调抛出的异常在边界截获并计入 callback_errors
     ************************************************************************/
    void drain( State& st ) override
    {
        for ( ;; )
        {
            YSample s;
            if ( !strandNext( *this, s ) )
            {
                return;
            }
            auto p = std::static_pointer_cast<const T>( s.data );
            try
            {
                cb( p );
            }
            catch ( ... )
            {
                onCallbackError( st );
            }
        }
    }
};

// 帧句柄订阅实现（形态 B）：回调收到零分配 Frame<T>，其余逻辑同上。
template <class T>
struct SubFrameImpl : SubBase
{
    /************************************************************************
     * @brief   帧句柄订阅的业务回调，按值接收零分配 Frame<T>
     * **********************************************************************
     * @remarks
     * 其余逻辑与类型化订阅实现相同
     ************************************************************************/
    std::function<void( Frame<T> )> cb;
    std::weak_ptr<State> state;

    /************************************************************************
     * @brief   构造帧句柄订阅实现，并将消息形态标记为 Pooled
     * **********************************************************************
     * @remarks
     ************************************************************************/
    SubFrameImpl() { kind = YSampleKind::Pooled; }

    /************************************************************************
     * @brief   校验消息类型与形态后送入帧句柄订阅的 strand
     * @param   s 待投递的采样消息
     * **********************************************************************
     * @remarks
     * 仅接收 Pooled 形态，类型或形态不符时累加 mismatch
     ************************************************************************/
    void deliver( const YSample& s ) override
    {
        if ( s.type != std::type_index( typeid( T ) ) || s.kind != kind )
        {
            onMismatch( *this, state );
            return;
        }
        strandDeliver( *this, state, s );
    }

    /************************************************************************
     * @brief   串行排空待处理消息，由帧盒子重建句柄并执行回调
     * @param   st 总线状态引用
     * **********************************************************************
     * @remarks
     * 由 FrameBox 重建句柄时引用计数加一
     * 回调返回后最后一个引用归零即还池
     * 回调异常在边界截获并计入 callback_errors
     ************************************************************************/
    void drain( State& st ) override
    {
        for ( ;; )
        {
            YSample s;
            if ( !strandNext( *this, s ) )
            {
                return;
            }
            // 由盒子重建句柄（计数 +1）；回调返回后最后一个引用归零即还池
            auto f = Frame<T>::fromBox( s.box );
            try
            {
                cb( std::move( f ) );
            }
            catch ( ... )
            {
                onCallbackError( st );
            }
        }
    }
};

}  // namespace detail

/************************************************************************
 * @brief   RAII 订阅句柄：析构或 reset() 即退订。可移动、不可复制。
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks 退订不等待在途回调：尚未执行的已入队消息会被跳过。
 *          句柄可安全地比 YMessageBus 活得久。
 ************************************************************************/
class YY_API YSubscription
{
    DELETE_COPY( YSubscription )

public:
    YSubscription() = default;

    /************************************************************************
     * @brief   移动构造订阅句柄，接管 other 的订阅
     * @param   other 被移动的订阅句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSubscription( YSubscription&& other ) noexcept;
    YSubscription& operator=( YSubscription&& other ) noexcept;

    /************************************************************************
     * @brief   析构订阅句柄，若仍有效则退订
     * **********************************************************************
     * @remarks
     * 退订不等待在途回调，尚未执行的已入队消息会被跳过
     * 句柄可安全地比 YMessageBus 活得久
     ************************************************************************/
    ~YSubscription();

    /************************************************************************
     * @brief   退订并释放句柄，幂等
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void reset();

    /************************************************************************
     * @brief   本订阅累计的类型不匹配次数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::uint64_t mismatchCount() const;

    /************************************************************************
     * @brief   判断订阅句柄是否持有有效订阅实现
     * @return  impl_ 非空时返回 true，否则返回 false
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit operator bool() const { return impl_ != nullptr; }

private:
    friend class YMessageBus;

    /************************************************************************
     * @brief   用总线状态弱引用、订阅实现和订阅 id 构造订阅句柄
     * @param   st 指向总线状态的弱引用
     * @param   impl 订阅实现对象
     * @param   id 订阅 id
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSubscription( std::weak_ptr<detail::State> st,
                   std::shared_ptr<detail::SubBase> impl,
                   std::uint64_t id );

    std::weak_ptr<detail::State> state_;
    std::shared_ptr<detail::SubBase> impl_;
    std::uint64_t id_ = 0;
};

/************************************************************************
 * @brief   进程内消息总线主对象：topic 路由器 + 内置工作线程池
 * @date    2026-11-20 10:00
 * **********************************************************************
 * @remarks 所有公开方法线程安全、可重入。不可复制、不可移动。
 *          工作线程池复用 yy::YTaskThreadPool。
 ************************************************************************/
class YY_API YMessageBus
{
    DELETE_COPY_MOVE( YMessageBus )

public:
    // 队列满时的丢弃策略。不提供 Block：回调内重入发布时 Block 会自锁死锁。
    enum class Overflow
    {
        DropOldest,  // 丢最旧，保最新
        DropNewest   // 丢最新，保已入队
    };

    struct Options
    {
        std::size_t workers = 1;  // 工作线程数（0 按 1 处理）
        std::size_t queue_capacity =
            1024;  // 每订阅待处理消息上限（0 按 1 处理）
        Overflow overflow = Overflow::DropOldest;
        std::size_t pool_capacity =
            0;  // 每类型帧池槽位上限（0 自动取 queue_capacity/4）
        bool enable_frame_pool =
            true;  // false 则 acquire/emplace 退回 make_shared
    };

    struct PoolStats
    {
        std::size_t capacity   = 0;  // 槽位上限
        std::size_t slots      = 0;  // 已创建槽位数（高水位）
        std::size_t inUse      = 0;  // 仍在外部存活的帧数
        std::uint64_t recycled = 0;
        std::uint64_t fallback = 0;  // 池满回退次数
    };

    struct Stats
    {
        std::uint64_t published = 0;  // 发布次数（close 后不计）
        std::uint64_t delivered =
            0;  // 投递次数（含类型不匹配与入队后被丢弃的）
        std::uint64_t no_subscriber   = 0;  // 无订阅者而丢弃的消息数
        std::uint64_t type_mismatch   = 0;  // 类型/形态不匹配次数
        std::uint64_t callback_errors = 0;  // 回调抛异常次数
        std::uint64_t dropped         = 0;  // 队列满丢弃的消息数
        std::uint64_t pool_acquire    = 0;  // 池化取帧次数
        std::uint64_t pool_fallback   = 0;  // 各类型池满回退次数合计
    };

    /************************************************************************
     * @brief   以默认配置构造消息总线
     * **********************************************************************
     * @remarks
     * 构造函数在类外定义，因嵌套类 Options
     * 的默认成员初始化器不能作为同类内的默认实参
     ************************************************************************/
    YMessageBus();

    /************************************************************************
     * @brief   以指定配置构造消息总线
     * @param   opts 总线配置项
     * **********************************************************************
     * @remarks
     * 构造函数在类外定义
     ************************************************************************/
    explicit YMessageBus( Options opts );

    /************************************************************************
     * @brief   析构消息总线，排空在途任务并停止工作线程
     * **********************************************************************
     * @remarks
     * 不可在工作线程的回调内销毁总线
     ************************************************************************/
    ~YMessageBus();

    /************************************************************************
     * @brief   发布：data 为 shared_ptr<const T>，所有订阅者零拷贝共享
     * @date    2026-11-20 10:00
     * **********************************************************************
     * @remarks 可在任意线程调用，包括订阅回调内部。
     ************************************************************************/
    template <class T>

    /************************************************************************
     * @brief   按 topic 发布消息，所有订阅者零拷贝共享同一份数据
     * @tparam T
     * @param   topic 发布的目标主题
     * @param   data 指向常量 T 的 shared_ptr
     * **********************************************************************
     * @remarks
     * 可在任意线程调用，包括订阅回调内部
     * data 为空时直接返回
     ************************************************************************/
    void publish( const std::string& topic, std::shared_ptr<const T> data )
    {
        if ( !data )
        {
            return;
        }
        detail::YSample s;
        s.type = std::type_index( typeid( T ) );
        s.data = std::move( data );
        detail::publishSample( *state_, topic, std::move( s ) );
    }

    /************************************************************************
     * @brief   就地构造消息并发布，等价于 publish( topic,
     * make_shared<T>(args...) )
     * @date    2026-11-20 10:00
     ************************************************************************/
    template <class T, class... Args>

    /************************************************************************
     * @brief   就地构造消息并发布，等价于 publish 一个由给定参数构造的对象
     * @tparam T
     * @tparam Args
     * @param   topic 发布的目标主题
     * @param   args 构造 T 所用的参数
     * **********************************************************************
     * @remarks
     * 池开关与回退逻辑在 acquire 内处理，此处不重复判断
     ************************************************************************/
    void emplace( const std::string& topic, Args&&... args )
    {
        // 池开关与回退逻辑均在 acquire 内，此处不重复判断
        publish<T>( topic,
                    std::shared_ptr<const T>(
                        acquire<T>( std::forward<Args>( args )... ) ) );
    }

    /************************************************************************
     * @brief   形态 A：从帧池取一可写对象，最后一次引用释放时自动还池
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 与 publish 配套使用（「发布即移交」）：publish 后请 reset() 本地
     *          指针，不要继续改写——所有订阅者共享同一份数据。
     *          池满时回退普通堆分配，语义不变。
     ************************************************************************/
    template <class T, class... Args>
    std::shared_ptr<T> acquire( Args&&... args )
    {
        if ( !detail::poolEnabledOf( *state_ ) )
        {
            return std::make_shared<T>( std::forward<Args>( args )... );
        }
        auto* pool = static_cast<detail::YFramePool<T>*>( detail::getPool(
            *state_, std::type_index( typeid( T ) ), &detail::makePool<T> ) );

        /************************************************************************
         * @brief   池化取帧路径中累加一次池化取帧计数
         * **********************************************************************
         * @remarks
         ************************************************************************/
        detail::onPoolAcquire( *state_ );
        return pool->acquire( std::forward<Args>( args )... );
    }

    /************************************************************************
     * @brief   形态 B：取零分配帧句柄（侵入式计数），与 publish/subscribeFrame
     * 配套
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 本路径始终走池（enable_frame_pool=false 也不影响，因为 Frame
     * 必须 由池创建）。返回句柄 valid()==false 仅可能出现在触及池硬上限时。
     ************************************************************************/
    template <class T, class... Args>
    Frame<T> acquireFrame( Args&&... args )
    {
        auto* pool = static_cast<detail::YFramePool<T>*>( detail::getPool(
            *state_, std::type_index( typeid( T ) ), &detail::makePool<T> ) );

        /************************************************************************
         * @brief   取帧句柄时累加一次池化取帧计数
         * **********************************************************************
         * @remarks
         * 该路径始终走池，不受 enable_frame_pool 影响
         ************************************************************************/
        detail::onPoolAcquire( *state_ );
        return pool->acquireFrame( std::forward<Args>( args )... );
    }

    /************************************************************************
     * @brief   发布帧句柄（形态 B）：所有权移交总线，最后一个引用归零即还池
     * @date    2026-11-25 10:00
     ************************************************************************/
    template <class T>

    /************************************************************************
     * @brief   按 topic 发布帧句柄，所有权移交总线，最后一个引用归零即还池
     * @tparam T
     * @param   topic 发布的目标主题
     * @param   f 待发布的帧句柄
     * **********************************************************************
     * @remarks
     * 无效句柄直接返回
     * takeBox 转移所有权，本地 f 置空，符合发布即移交
     ************************************************************************/
    void publish( const std::string& topic, Frame<T> f )
    {
        if ( !f.valid() )
        {
            return;
        }
        detail::YSample s;
        s.type = std::type_index( typeid( T ) );
        s.kind = detail::YSampleKind::Pooled;
        s.box  = f.takeBox();  // 转移所有权：本地 f 置空，符合「发布即移交」
        detail::publishSample( *state_, topic, std::move( s ) );
    }

    /************************************************************************
     * @brief   订阅：cb 在工作线程上异步执行，同一订阅串行 FIFO
     * @date    2026-11-20 10:00
     * **********************************************************************
     * @remarks Bus 已 close 时返回空句柄。
     ************************************************************************/
    template <class T>

    /************************************************************************
     * @brief   订阅指定 topic，回调在工作线程上异步执行且同一订阅串行 FIFO
     * @tparam T
     * @param   topic 要订阅的主题
     * @param   cb 消息到达时执行的回调
     * @return  订阅句柄，总线已 close 时返回空句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSubscription subscribe(
        const std::string& topic,
        std::function<void( std::shared_ptr<const T> )> cb )
    {
        auto impl        = std::make_shared<detail::SubImpl<T>>();
        impl->cb         = std::move( cb );
        impl->state      = state_;
        std::uint64_t id = detail::registerSub( *state_, topic, impl );
        if ( id == 0 )
        {
            return {};
        }
        return YSubscription( state_, std::move( impl ), id );
    }

    /************************************************************************
     * @brief   订阅帧句柄（形态 B）：回调按值收到零分配 Frame<T>
     * @date    2026-11-25 10:00
     * **********************************************************************
     * @remarks 只接收 publish(topic, Frame<T>) 发布的消息；用 shared_ptr 发布的
     *          同类型消息会计入 mismatch。回调内拷贝 Frame 即共享同一帧。
     ************************************************************************/
    template <class T>

    /************************************************************************
     * @brief   订阅帧句柄形态消息，回调按值收到零分配 Frame<T>
     * @tparam T
     * @param   topic 要订阅的主题
     * @param   cb 帧句柄到达时执行的回调
     * @return  订阅句柄，总线已 close 时返回空句柄
     * **********************************************************************
     * @remarks
     * 只接收 publish(topic, Frame<T>) 发布的消息
     * 用 shared_ptr 发布的同类型消息会计入 mismatch
     * 回调内拷贝 Frame 即共享同一帧
     ************************************************************************/
    YSubscription subscribeFrame( const std::string& topic,
                                  std::function<void( Frame<T> )> cb )
    {
        auto impl        = std::make_shared<detail::SubFrameImpl<T>>();
        impl->cb         = std::move( cb );
        impl->state      = state_;
        std::uint64_t id = detail::registerSub( *state_, topic, impl );
        if ( id == 0 )
        {
            return {};
        }
        return YSubscription( state_, std::move( impl ), id );
    }

    /************************************************************************
     * @brief   退订单个订阅，等价于 sub.reset()，与 subscribe 对称的便捷入口
     * **********************************************************************
     * @remarks
     * @remarks 幂等；退订后句柄置空。可在回调内调用。
     ************************************************************************/
    void unsubscribe( YSubscription& sub ) { sub.reset(); }

    /************************************************************************
     * @brief   按 topic 批量退订其下全部订阅，无需逐个跟踪句柄
     * @return  被注销的有效订阅数量
     * **********************************************************************
     * @remarks
     * @remarks 幂等；topic 不存在时返回 0。退订后对应句柄仍非空但不再
     * 接收消息，其 reset()/析构依然安全。可在回调内调用。
     ************************************************************************/
    std::size_t unsubscribe( const std::string& topic );

    /************************************************************************
     * @brief   查询 topic 当前有效订阅者数量
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::size_t subscriberCount( const std::string& topic ) const;

    /************************************************************************
     * @brief   获取总线统计快照
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] Stats stats() const;

    /************************************************************************
     * @brief   单个类型的帧池统计；该类型从未取过帧时各项为 0
     * @date    2026-11-25 10:00
     ************************************************************************/
    template <class T>

    /************************************************************************
     * @brief   返回单个类型的帧池统计快照
     * @tparam T
     * @return  该类型的帧池统计，从未取过帧时各项为 0
     * **********************************************************************
     * @remarks
     * 通过 peekPool 只查不建，避免为此创建帧池
     ************************************************************************/
    PoolStats poolStats() const
    {
        PoolStats s;
        const detail::PoolCore* core =
            detail::peekPool( *state_, std::type_index( typeid( T ) ) );
        if ( !core )
        {
            return s;
        }
        s.capacity = core->capacity();
        s.slots    = core->slots();
        s.inUse    = core->inUse();
        s.recycled = core->recycled();
        s.fallback = core->fallback();
        return s;
    }

    /************************************************************************
     * @brief   停止：拒绝新发布/新订阅，排空在途任务后停止工作线程。幂等。
     * **********************************************************************
     * @remarks
     * @remarks 不可在工作线程的回调内调用。
     * 与 publish 并发调用时，边界消息可能被丢弃。
     ************************************************************************/
    void close();

private:
    std::shared_ptr<detail::State> state_;
};

}  // namespace yy