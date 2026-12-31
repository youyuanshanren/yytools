/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   简易信号槽（C++17，线程投递基于 YTaskThreadPool）
 * @file    signal_slot.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-23 11:00
 * **********************************************************************
 * @remarks
 * 纯头文件实现，仅用 C++17 及以内特性，不依赖 Qt / Boost.Signals2。
 *
 * 基本用法：
 *   yy::YSignal<int, std::string> sig;
 *   auto conn = sig.connect([](int v) { ... });      // 直连
 *   sig.connect(&obj, &Obj::onValue,
 *               YConnectionType::Queued, &pool);      // 排队到指定线程池
 *   sig.emit(1, "hello");
 *   conn.disconnect();
 *
 * 线程模型（类似 Qt 连接类型）：
 *   * Direct          槽在 emit 调用线程同步执行；
 *   * Queued          槽投递到线程池异步执行，emit 立即返回；
 *   * BlockingQueued  槽投递到线程池执行，emit 阻塞等待槽执行完；
 *   * Auto            显式指定线程池或 YReceiver 绑定了线程队列时
 *                     Queued，否则 Direct。
 *   * 线程队列选择优先级：connect 显式指定的 YTaskThreadPool* >
 *     YReceiver 绑定的队列 > yy::YTaskThreadPool::getDefaultQueue()
 *     （yytools 默认线程任务队列）。
 *   * 目标线程池已停止时自动退化为 Direct（与 YTaskThreadPool::commit
 *     语义一致），保证槽不丢失；BlockingQueued 则直接同步执行。
 *
 * 参数推导（编译期）：
 *   * 槽参数可以少于信号参数，只传前 N 个；
 *   * 类型不兼容时编译期 static_assert 报错；
 *   * 信号参数按值拷贝进队列任务，需可拷贝；大对象建议传 shared_ptr。
 *
 * 线程安全：
 *   * connect / disconnect / emit 线程安全；
 *   * emit 先拷贝连接快照再逐个调用槽，槽内 connect/disconnect 不死锁；
 *   * 析构自动断连：继承 YReceiver 的对象析构时释放存活令牌，之后
 *     emit 跳过其槽调用、排队任务执行前也会检测并跳过，连接在下次
 *     emit 时被自动清理；非 YReceiver 对象仍需自行保证生命周期；
 *   * BlockingQueued 在槽所属线程池工作线程内 emit 会死锁（无法检测
 *     同线程），使用方需自行规避。
 *   * 显式传入或 YReceiver 绑定的 YTaskThreadPool 必须比连接活得更久。
 *   * BlockingQueued 槽抛出的异常会传播到 emit 调用线程（与 Direct 一致）；
 *     Queued 槽的异常由线程池兜底处理，不会影响 emit。
 *   * 槽函数对象每次调用按值复制，其内部可变状态不跨 emit 累积；
 *     需要共享状态请捕获 shared_ptr。
 ************************************************************************/
#pragma once

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "yy/YTaskThreadPool.h"

namespace yy {

/************************************************************************
 * @brief   连接类型
 * @date    2026-11-23 11:00
 * **********************************************************************
 * @remarks 连接类型：自动 / 直连 / 队列 / 阻塞队列
 ************************************************************************/
enum class YConnectionType
{
    Auto,            ///< 显式指定/YReceiver 绑定队列时 Queued，否则 Direct
    Direct,          ///< 槽在 emit 调用线程同步执行
    Queued,          ///< 槽投递到线程池异步执行
    BlockingQueued,  ///< 槽投递到线程池执行，emit 阻塞等待
};

/************************************************************************
 * @brief   接收者：记录对象绑定的线程队列（线程亲和性）与存活令牌
 * @date    2026-11-23 11:00
 * **********************************************************************
 * @remarks 槽所属对象继承 YReceiver 后，Queued/Auto 连接自动投递到
 *          绑定的 YTaskThreadPool；不绑定则使用 yytools 默认线程池。
 *          析构时自动释放存活令牌，YSignal 检测到令牌失效后跳过并
 *          清理对应连接，实现「析构自动断连」，无需手动 disconnect。
 *          带线程亲和性的对象不可复制、不可移动。
 ************************************************************************/
class YReceiver
{
    DELETE_COPY_MOVE( YReceiver )

public:
    explicit YReceiver( YTaskThreadPool* pool = nullptr )
        : pool_( pool )
    {
    }

    /************************************************************************
     * @brief   析构：最先释放存活令牌，之后所有连接的槽调用被跳过
     * **********************************************************************
     * @remarks
     ************************************************************************/
    virtual ~YReceiver() { alive_.reset(); }

    /************************************************************************
     * @brief   迁移对象到指定线程队列
     * @param   pool 目标线程池
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void moveToThreadPool( YTaskThreadPool& pool ) { pool_ = &pool; }

    /************************************************************************
     * @brief   获取绑定的线程队列，未绑定时返回 nullptr
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YTaskThreadPool* threadPool() const { return pool_; }

    /************************************************************************
     * @brief   获取存活令牌（供 YSignal 持有 weak 引用探测析构）
     ************************************************************************/
    std::weak_ptr<void> aliveToken() const { return alive_; }

private:
    YTaskThreadPool* pool_       = nullptr;
    std::shared_ptr<void> alive_ = std::make_shared<char>( 'r' );
};

namespace detail {

template <class F, class Tup, std::size_t... I>

/************************************************************************
 * @brief   判断槽能否以元组中指定下标的元素作为参数调用
 * @tparam F 槽可调用对象类型
 * @tparam Tup 信号参数元组类型
 * @tparam I 选取的参数下标序列
 * @return  true 表示槽可用这些元素调用；false 表示不可调用
 * **********************************************************************
 * @remarks
 ************************************************************************/
constexpr bool invocableImpl( std::index_sequence<I...> )
{
    return std::
        is_invocable_v<F, decltype( std::get<I>( std::declval<Tup&>() ) )...>;
}

template <class F, class Tup, std::size_t N>

/************************************************************************
 * @brief   判断槽能否接收参数元组的前 N 个元素
 * @tparam F 槽可调用对象类型
 * @tparam Tup 信号参数元组类型
 * @tparam N 取前 N 个参数
 * @return  true 表示可接收前 N 个参数；false 表示不可接收
 * **********************************************************************
 * @remarks
 ************************************************************************/
constexpr bool invocableN()
{
    return invocableImpl<F, Tup>( std::make_index_sequence<N> {} );
}

/// 从 N = 参数个数递减试探，找到槽能接收的最大前缀长度
template <class F, class Tup, std::size_t N = std::tuple_size_v<Tup>>
struct slot_arity
{
    /************************************************************************
     * @brief   从参数个数开始递减试探，求出槽能接收的最大前缀长度
     * @return  槽可接收的最大前缀参数个数
     * **********************************************************************
     * @remarks
     * 编译期递归试探直到找到可调用的前缀长度
     ************************************************************************/
    static constexpr std::size_t compute()
    {
        if constexpr ( invocableN<F, Tup, N>() )
        {
            return N;
        }
        else
        {
            return slot_arity<F, Tup, N - 1>::value;
        }
    }

    /************************************************************************
     * @brief   保存槽可接收的最大前缀参数个数，作为编译期常量
     * @return  编译期常量，即槽能接收的最大前缀参数个数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static constexpr std::size_t value = compute();
};

template <class F, class Tup>
struct slot_arity<F, Tup, 0>
{
    static_assert( invocableN<F, Tup, 0>(),
                   "slot is not callable with signal args" );
    static constexpr std::size_t value = 0;
};

template <class F, class Tup, std::size_t... I>

/************************************************************************
 * @brief   以元组中指定下标的元素调用槽函数
 * @tparam F 槽可调用对象类型
 * @tparam Tup 信号参数元组类型
 * @tparam I 传给槽的参数下标序列
 * @param   f 待调用的槽函数对象
 * @param   t 保存信号参数的元组
 * **********************************************************************
 * @remarks
 ************************************************************************/
void callPrefix( F& f, Tup& t, std::index_sequence<I...> )
{
    std::invoke( f, std::get<I>( t )... );
}

/// 成员函数包装为可调用对象，trailing return type 处于 SFINAE
/// 立即上下文，参数不匹配时不会硬编译错误（替代 C++20 bind_front）
template <class Obj, class Mem>

/************************************************************************
 * @brief   将成员函数包装为可调用对象
 * @tparam Obj 成员函数所属对象类型
 * @tparam Mem 成员函数指针类型
 * @param   obj 成员函数所属对象
 * @param   mem 成员函数指针
 * @return  包装后的可调用 lambda 对象
 * **********************************************************************
 * @remarks
 * trailing return type 处于 SFINAE 立即上下文，参数不匹配时不会硬编译错误
 * 替代 C++20 的 bind_front
 ************************************************************************/
auto memberSlot( Obj* obj, Mem mem )
{
    return [ obj, mem ]( auto&&... xs )
               -> decltype( std::invoke(
                   mem, obj, std::forward<decltype( xs )>( xs )... ) )
    { return std::invoke( mem, obj, std::forward<decltype( xs )>( xs )... ); };
}

enum class Exec
{
    Direct,
    Queued,
    BlockingQueued,
};

/************************************************************************
 * @brief   按优先级选择槽任务投递的目标线程队列
 * @param   receiver 接收者对象，可为空
 * @param   pool 显式指定的线程池，可为空
 * @return  选中的线程池指针：显式指定优先，其次 YReceiver 绑定，最后为默认队列
 * **********************************************************************
 * @remarks
 * 线程队列选择优先级：显式指定 > YReceiver 绑定 > 默认线程池
 ************************************************************************/
inline YTaskThreadPool* pickPool( YReceiver* receiver, YTaskThreadPool* pool )
{
    if ( pool != nullptr )
    {
        return pool;
    }
    if ( receiver != nullptr )
    {
        return receiver->threadPool();
    }
    return &YTaskThreadPool::getDefaultQueue();
}

/************************************************************************
 * @brief   根据连接类型与线程池状态解析槽的实际执行方式
 * @param   type 连接类型
 * @param   receiver 接收者对象，可为空
 * @param   pool 显式指定的线程池，可为空
 * @return  解析后的执行方式，取值为 Direct、Queued 或 BlockingQueued
 * **********************************************************************
 * @remarks
 * Auto 在未表达跨线程意图时保持 Direct
 * 无队列或队列已停止时退化为 Direct
 ************************************************************************/
inline Exec resolve( YConnectionType type,
                     YReceiver* receiver,
                     YTaskThreadPool* pool )
{
    if ( type == YConnectionType::Direct )
    {
        return Exec::Direct;
    }

    // Auto：仅当显式指定线程池或 YReceiver 绑定了线程队列时才排队，
    // 否则保持 Direct（未表达跨线程意图时不做隐式异步）
    if ( type == YConnectionType::Auto && pool == nullptr
         && ( receiver == nullptr || receiver->threadPool() == nullptr ) )
    {
        return Exec::Direct;
    }

    YTaskThreadPool* queue = pickPool( receiver, pool );
    if ( queue == nullptr || queue->isStop() )
    {
        // 无队列或队列已停止：退化为 Direct，与 commit 的同步执行语义一致
        return Exec::Direct;
    }

    // Auto 与 Queued 均为异步投递；只有 BlockingQueued 需要等待槽完成
    if ( type == YConnectionType::Queued || type == YConnectionType::Auto )
    {
        return Exec::Queued;
    }
    return Exec::BlockingQueued;
}

}  // namespace detail

/************************************************************************
 * @brief   连接句柄：显式断连（析构不自动断连）
 * @date    2026-11-23 11:00
 ************************************************************************/
class YConnection
{
public:
    /************************************************************************
     * @brief   默认构造一个空连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection() = default;

    /************************************************************************
     * @brief   断开该连接，之后 emit 不再调用对应槽
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void disconnect() const
    {
        if ( disconnect_ )
        {
            disconnect_();
        }
    }

    /************************************************************************
     * @brief   判断连接句柄是否有效
     * @return  true 表示持有断开回调即连接有效；false 表示空连接
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit operator bool() const { return static_cast<bool>( disconnect_ ); }

private:
    template <class... Args>
    friend class YSignal;

    /************************************************************************
     * @brief   保存用于断开该连接的回调函数
     * **********************************************************************
     * @remarks
     ************************************************************************/
    std::function<void()> disconnect_;
};

/************************************************************************
 * @brief   信号：emit 时按连接类型把槽调用分派到指定线程队列
 * @tparam  Args 信号参数类型
 * @date    2026-11-23 11:00
 * **********************************************************************
 * @remarks 不可复制、不可移动。所有公开方法线程安全。
 ************************************************************************/
template <class... Args>
class YSignal
{
    using Tuple = std::tuple<Args...>;

    struct Entry
    {
        std::uint64_t id    = 0;
        YReceiver* receiver = nullptr;
        std::weak_ptr<void> alive;  ///< receiver 存活令牌
        YConnectionType type  = YConnectionType::Auto;
        YTaskThreadPool* pool = nullptr;

        /************************************************************************
         * @brief   保存实际调用槽的函数对象
         * **********************************************************************
         * @remarks
         ************************************************************************/
        std::function<void( Args... )> call;

        /************************************************************************
         * @brief   判断该连接是否已失效
         * @return  true 表示 receiver 非空且存活令牌已过期；false
         * 表示连接仍有效
         * **********************************************************************
         * @remarks
         * receiver 已析构的连接视为死连接
         ************************************************************************/
        bool dead() const { return receiver != nullptr && alive.expired(); }
    };

    struct State
    {
        std::mutex m;
        std::uint64_t nextId = 0;
        std::vector<std::shared_ptr<Entry>> entries;
    };

public:
    /************************************************************************
     * @brief   构造信号并初始化其共享状态
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSignal()
        : state_( std::make_shared<State>() )
    {
    }

    /************************************************************************
     * @brief   禁用拷贝构造，信号不可复制
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSignal( const YSignal& )            = delete;
    YSignal& operator=( const YSignal& ) = delete;

    /************************************************************************
     * @brief   禁用移动构造，信号不可移动
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YSignal( YSignal&& )            = delete;
    YSignal& operator=( YSignal&& ) = delete;

    /************************************************************************
     * @brief   连接槽函数（lambda / 函数对象）
     * @param   f 槽函数，参数可少于信号参数（取前 N 个）
     * @param   type 连接类型
     * @return  YConnection 连接句柄
     * @date    2026-11-23 11:00
     ************************************************************************/
    template <class F>

    /************************************************************************
     * @brief   连接函数对象或 lambda 类型的槽
     * @tparam F 槽函数类型
     * @param   f 槽函数，参数可少于信号参数，只取前若干个
     * @param   type 连接类型，默认 Auto
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection connect( F&& f, YConnectionType type = YConnectionType::Auto )
    {
        return connectImpl( std::forward<F>( f ), type, nullptr );
    }

    /************************************************************************
     * @brief   连接槽函数，并指定线程队列
     * @param   f 槽函数
     * @param   type 连接类型（Direct 时 pool 不生效）
     * @param   pool Queued/BlockingQueued/Auto 投递的目标线程池
     * @return  YConnection 连接句柄
     * @date    2026-11-23 11:00
     ************************************************************************/
    template <class F>

    /************************************************************************
     * @brief   连接函数对象槽并指定投递的目标线程池
     * @tparam F 槽函数类型
     * @param   f 槽函数
     * @param   type 连接类型，Direct 时 pool 不生效
     * @param   pool Queued、BlockingQueued 或 Auto 的目标线程池
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection connect( F&& f, YConnectionType type, YTaskThreadPool* pool )
    {
        return connectImpl( std::forward<F>( f ), type, pool );
    }

    /************************************************************************
     * @brief   连接成员函数槽
     * @param   obj 槽所属对象；若继承 YReceiver 则自动携带其线程队列
     * @param   mem 成员函数指针
     * @param   type 连接类型
     * @return  YConnection 连接句柄
     * @date    2026-11-23 11:00
     ************************************************************************/
    template <class Obj, class Mem>

    /************************************************************************
     * @brief   连接成员函数槽
     * @tparam Obj 槽所属对象类型
     * @tparam Mem 成员函数指针类型
     * @param   obj 槽所属对象，继承 YReceiver 时自动携带其线程队列
     * @param   mem 成员函数指针
     * @param   type 连接类型，默认 Auto
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection connect( Obj* obj,
                         Mem mem,
                         YConnectionType type = YConnectionType::Auto )
    {
        return connectMember( obj, mem, type, nullptr );
    }

    /************************************************************************
     * @brief   连接成员函数槽，并指定线程队列
     * @param   obj 槽所属对象
     * @param   mem 成员函数指针
     * @param   type 连接类型
     * @param   pool Queued/BlockingQueued/Auto 投递的目标线程池，
     *          优先级高于 obj 继承 YReceiver 绑定的队列
     * @return  YConnection 连接句柄
     * @date    2026-11-23 11:00
     ************************************************************************/
    template <class Obj, class Mem>

    /************************************************************************
     * @brief   连接成员函数槽并指定投递的目标线程池
     * @tparam Obj 槽所属对象类型
     * @tparam Mem 成员函数指针类型
     * @param   obj 槽所属对象
     * @param   mem 成员函数指针
     * @param   type 连接类型
     * @param   pool 目标线程池，优先级高于 obj 绑定队列
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection connect( Obj* obj,
                         Mem mem,
                         YConnectionType type,
                         YTaskThreadPool* pool )
    {
        return connectMember( obj, mem, type, pool );
    }

    /************************************************************************
     * @brief   发射信号，依次调用所有已连接槽
     * @param   args 信号参数（按值拷贝，需可拷贝）
     * **********************************************************************
     * @remarks
     * @remarks 先拷贝连接快照再调用槽，槽内 connect/disconnect 不死锁。
     * Queued 连接下 emit 返回时槽可能尚未执行。
     * 发射时自动清理 receiver 已析构的死连接。
     ************************************************************************/
    void emit( Args... args ) const
    {
        std::vector<std::shared_ptr<Entry>> snapshot;
        {
            std::lock_guard<std::mutex> lk( state_->m );
            auto& v = state_->entries;
            // 析构自动断连：清理 receiver 已析构的连接
            v.erase( std::remove_if( v.begin(),
                                     v.end(),
                                     []( const std::shared_ptr<Entry>& e )
                                     { return e->dead(); } ),
                     v.end() );
            snapshot = v;
        }
        for ( auto& e : snapshot )
        {
            e->call( args... );
        }
    }

private:
    template <class F>

    /************************************************************************
     * @brief   连接函数对象槽的内部实现，生成调用任务并注册连接
     * @tparam F 槽函数类型
     * @param   f 槽函数
     * @param   type 连接类型
     * @param   pool 显式指定的线程池
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YConnection connectImpl( F&& f,
                             YConnectionType type,
                             YTaskThreadPool* pool )
    {
        using Fn                = std::decay_t<F>;
        constexpr std::size_t N = detail::slot_arity<Fn&, Tuple>::value;
        using Prefix            = std::make_index_sequence<N>;

        auto entry  = std::make_shared<Entry>();
        entry->type = type;
        entry->pool = pool;

        entry->call = [ fn = Fn( std::forward<F>( f ) ), type, pool ](
                          Args... args ) mutable
        {
            detail::Exec exec = detail::resolve( type, nullptr, pool );

            auto task = [ fn, args... ]() mutable
            {
                auto t = std::forward_as_tuple( args... );
                detail::callPrefix( fn, t, Prefix {} );
            };

            dispatch( exec, nullptr, pool, std::move( task ) );
        };

        return registerEntry( entry );
    }

    template <class Obj, class Mem>

    /************************************************************************
     * @brief   连接成员函数槽的内部实现，处理 YReceiver 存活令牌并注册连接
     * @tparam Obj 槽所属对象类型
     * @tparam Mem 成员函数指针类型
     * @param   obj 槽所属对象
     * @param   mem 成员函数指针
     * @param   type 连接类型
     * @param   pool 显式指定的线程池
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     * obj 继承 YReceiver 时持有其存活令牌，析构后发射与排队执行前均会跳过该槽
     ************************************************************************/
    YConnection connectMember( Obj* obj,
                               Mem mem,
                               YConnectionType type,
                               YTaskThreadPool* pool )
    {
        using Fn                = decltype( detail::memberSlot( obj, mem ) );
        constexpr std::size_t N = detail::slot_arity<Fn&, Tuple>::value;
        using Prefix            = std::make_index_sequence<N>;

        YReceiver* receiver = nullptr;
        if constexpr ( std::is_base_of<YReceiver, Obj>::value )
        {
            receiver = obj;
        }

        auto entry      = std::make_shared<Entry>();
        entry->type     = type;
        entry->pool     = pool;
        entry->receiver = receiver;
        // 析构自动断连：持有 receiver 的存活令牌
        if ( receiver != nullptr )
        {
            entry->alive = receiver->aliveToken();
        }

        entry->call = [ fn = Fn( detail::memberSlot( obj, mem ) ),
                        type,
                        receiver,
                        alive = entry->alive,
                        pool ]( Args... args ) mutable
        {
            // emit 时 receiver 已析构：直接跳过
            if ( receiver != nullptr && alive.expired() )
            {
                return;
            }

            detail::Exec exec = detail::resolve( type, receiver, pool );

            auto task = [ fn,
                          alive,
                          has_token = ( receiver != nullptr ),
                          args... ]() mutable
            {
                // 排队任务执行前 receiver 已析构：跳过，避免悬垂访问
                if ( has_token && alive.expired() )
                {
                    return;
                }
                auto t = std::forward_as_tuple( args... );
                detail::callPrefix( fn, t, Prefix {} );
            };

            dispatch( exec, receiver, pool, std::move( task ) );
        };

        return registerEntry( entry );
    }

    /************************************************************************
     * @brief   按执行方式将槽任务分派到当前线程或目标线程池
     * @param   exec 解析后的执行方式
     * @param   receiver 接收者对象，可为空
     * @param   pool 目标线程池
     * @param   task 待执行的槽任务
     * **********************************************************************
     * @remarks
     * Direct 直接同步执行任务
     * BlockingQueued 通过 promise 等待槽完成并把异常传播到 emit 线程
     ************************************************************************/
    static void dispatch( detail::Exec exec,
                          YReceiver* receiver,
                          YTaskThreadPool* pool,
                          std::function<void()>&& task )
    {
        if ( exec == detail::Exec::Direct )
        {
            task();
            return;
        }

        YTaskThreadPool* queue = detail::pickPool( receiver, pool );
        // resolve 已保证此时 queue 有效；BlockingQueued 用 promise 等待
        std::shared_ptr<std::promise<void>> done;
        if ( exec == detail::Exec::BlockingQueued )
        {
            done = std::make_shared<std::promise<void>>();
        }

        TaskWork work =
            [ task, done ]() mutable
        {
            if ( !done )
            {
                task();
                return;
            }
            // 必须保证 promise 一定被兑现：线程池会吞掉任务异常并重启
            // 工作线程，若此处不 set_exception 则 emit 永久阻塞
            try
            {
                task();
                done->set_value();
            }
            catch ( ... )
            {
                done->set_exception( std::current_exception() );
            }
        };
        if ( !queue->pushBack( std::move( work ) ) )
        {
            // 停止后 pushBack 拒绝入队时退化为 Direct，保证不丢槽也不死等。
            work();
        }

        if ( done )
        {
            // 槽异常传播到 emit 调用线程，与 Direct 连接行为一致
            done->get_future().get();
        }
    }

    /************************************************************************
     * @brief   将连接项注册到共享状态并生成对应的断开句柄
     * @param   entry 待注册的连接项
     * @return  YConnection 连接句柄
     * **********************************************************************
     * @remarks
     * 槽异常传播到 emit 调用线程，与 Direct 连接行为一致
     ************************************************************************/
    YConnection registerEntry( const std::shared_ptr<Entry>& entry )
    {
        YConnection conn;
        {
            std::lock_guard<std::mutex> lk( state_->m );
            entry->id = ++state_->nextId;
            state_->entries.push_back( entry );
        }

        std::weak_ptr<State> weak = state_;
        std::uint64_t id          = entry->id;
        conn.disconnect_          = [ weak, id ]
        {
            if ( auto s = weak.lock() )
            {
                std::lock_guard<std::mutex> lk( s->m );
                auto& v = s->entries;
                v.erase(
                    std::remove_if( v.begin(),
                                    v.end(),
                                    [ id ]( const std::shared_ptr<Entry>& e )
                                    { return e->id == id; } ),
                    v.end() );
            }
        };
        return conn;
    }

private:
    std::shared_ptr<State> state_;
};

}  // namespace yy