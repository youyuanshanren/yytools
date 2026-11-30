/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   RAII 作用域退出执行工具（同类实现：QScopeGuard / co::defer /
 * absl::ScopeGuard）
 * @file    scope_guard.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 纯头文件实现，无需编译进库。
 * 用法：
 *   {
 *       auto g = yy::defer( [] { cleanup(); } );   // 作用域退出时执行
 *       g.dismiss();                               //
 * 取消执行（提前成功返回等场景）
 *   }
 *   {
 *       yy::ScopeGuard g( [&] { unlock(); } );     // C++17 CTAD，直接由 lambda
 * 推导
 *   }
 * 注意：
 *   - 可移动（转移所有权后原对象自动 dismiss），禁止拷贝；
 *   - 析构时若未 dismiss 则执行回调，回调在析构中抛出异常会导致 terminate（与
 * QScopeGuard 一致）；
 *   - 头文件内模板实现，不导出符号，故不使用 YY_API。
 ************************************************************************/
#pragma once

#include <type_traits>
#include <utility>

namespace yy {

/************************************************************************
 * @brief   作用域退出守卫：析构时若未 dismiss 则执行 fn
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 典型用法：yy::ScopeGuard g( fn ); 或 auto g = yy::defer( fn );
 ************************************************************************/
template <typename Fn>
class ScopeGuard
{
public:
    /************************************************************************
     * @brief   构造守卫对象，绑定退出回调
     * @param   fn  退出时执行的可调用对象
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit ScopeGuard( Fn&& fn )
        : _fn( std::move( fn ) )
        , _active( true )
    {
    }

    explicit ScopeGuard( const Fn& fn )
        : _fn( fn )
        , _active( true )
    {
    }

    /************************************************************************
     * @brief   移动构造：接管 other 的回调，other 变为已取消状态
     * @param   other
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ScopeGuard( ScopeGuard&& other ) noexcept(
        std::is_nothrow_move_constructible<Fn>::value )
        : _fn( std::move( other._fn ) )
        , _active( other._active )
    {
        other.dismiss();
    }

    /************************************************************************
     * @brief   移动赋值：先执行（或取消）自身回调，再接管 other
     * @param   other
     * @return  ScopeGuard&
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ScopeGuard& operator=( ScopeGuard&& other )
    {
        if ( this != &other )
        {
            if ( _active )
            {
                _fn();
            }
            _fn     = std::move( other._fn );
            _active = other._active;
            other.dismiss();
        }
        return *this;
    }

    ScopeGuard( const ScopeGuard& )            = delete;
    ScopeGuard& operator=( const ScopeGuard& ) = delete;

    /************************************************************************
     * @brief   析构：未 dismiss 则执行回调
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~ScopeGuard()
    {
        if ( _active )
        {
            _fn();
        }
    }

    /************************************************************************
     * @brief   取消退出执行（例如操作提前成功、无需回滚时）
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void dismiss() noexcept { _active = false; }

private:
    Fn _fn;
    bool _active;
};

// C++17 类模板参数推导指引：由 lambda / 函数指针等直接推导 Fn
template <typename Fn>
ScopeGuard( Fn&& ) -> ScopeGuard<std::decay_t<Fn>>;

/************************************************************************
 * @brief   便捷函数：创建作用域退出守卫
 * @param   fn  退出时执行的可调用对象
 * @return  ScopeGuard<std::decay_t<Fn>>
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 典型用法：auto g = yy::defer( [] { std::free( p ); } );
 ************************************************************************/
template <typename Fn>
[[nodiscard]] ScopeGuard<std::decay_t<Fn>> defer( Fn&& fn )
{
    return ScopeGuard<std::decay_t<Fn>>( std::forward<Fn>( fn ) );
}

}  // namespace yy
