#ifndef YY_PLATFORM_COMPAT_H
#define YY_PLATFORM_COMPAT_H

// yytools 跨平台兼容层：线程 ID 获取。
//
// 三端差异：
//   - Windows          : GetCurrentThreadId()
//   - Linux (glibc)    : syscall(SYS_gettid)，内核线程 ID
//   - Android (bionic) : bionic 无 SYS_gettid 头文件支持，用
//   gettid()/pthread_self()
//   - QNX 7.1          : 无 SYS_gettid，用 pthread_self()
//
// 返回值只用于日志里的 TID 标识，不用于调度/信号，各平台数值不同无碍。

#include <cstdint>

#ifdef _WIN32
// MSVC 下 windows.h 会定义 min/max 宏，污染 std::numeric_limits::min() 等写法
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

#if !defined( _WIN32 ) && !defined( __ANDROID__ ) && !defined( __QNX__ ) \
    && !defined( __QNXNTO__ )
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace yy {
namespace compat {

namespace detail {
#if !defined( _WIN32 )

/************************************************************************
 * @brief   将整型 pthread_t 线程 ID 转换为 int64_t
 * @param   t pthread_t 线程 ID（整型版本重载）
 * @return  线程 ID 的 int64_t 表示
 * **********************************************************************
 * @remarks
 * pthread_t 在 Android(bionic) 上是 long 整型，在 QNX 上是指针类型
 * 用重载同时兼容两者，避免对整型做 reinterpret_cast 的编译错误
 * Windows 无 pthread_t 类型，不参与此重载
 ************************************************************************/
inline int64_t pthreadIdToInt( pthread_t t )
{
    return static_cast<int64_t>( t );
}

/************************************************************************
 * @brief   将指针型 pthread_t 线程 ID 转换为 int64_t
 * @param   p pthread_t 线程 ID（指针版本重载）
 * @return  线程 ID 的 int64_t 表示
 * **********************************************************************
 * @remarks
 * pthread_t 在 Android(bionic) 上是 long 整型，在 QNX 上是指针类型
 * 用重载同时兼容两者，避免对整型做 reinterpret_cast 的编译错误
 * Windows 无 pthread_t 类型，不参与此重载
 ************************************************************************/
inline int64_t pthreadIdToInt( void* p )
{
    return static_cast<int64_t>( reinterpret_cast<uintptr_t>( p ) );
}
#endif
}  // namespace detail

/************************************************************************
 * @brief   跨平台获取当前线程的 ID 标识
 * @return  当前线程的 int64_t 标识（仅用于日志 TID，不用于调度或信号）
 * **********************************************************************
 * @remarks
 * Windows 取 GetCurrentThreadId，QNX/Android 取 pthread_self，Linux glibc
 * 取内核 TID
 ************************************************************************/
inline int64_t currentThreadId()
{
#ifdef _WIN32
    return static_cast<int64_t>( GetCurrentThreadId() );
#elif defined( __QNX__ ) || defined( __QNXNTO__ ) || defined( __ANDROID__ )
    // QNX / Android：无 SYS_gettid；pthread_self 是唯一稳定的跨平台标识。
    return detail::pthreadIdToInt( pthread_self() );
#else
    // Linux glibc：内核 TID，日志里最好用。
    return static_cast<int64_t>( syscall( SYS_gettid ) );
#endif
}

}  // namespace compat
}  // namespace yy

#endif  // YY_PLATFORM_COMPAT_H
