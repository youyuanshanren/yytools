/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   独立单文件调试日志头：零依赖、可单独拷贝使用
 *          提供带颜色分级、时间戳与线程 ID 的日志宏（yy* 系列走 printf，
 *          yc* 系列走 std::cout），以及日志级别过滤与输出开关；
 *          不依赖 yytools 的其它任何头文件。
 * @file    debug_simple.h
 * @note    独立单文件头（yy/standalone/）：不依赖 yytools 其他头，可单独拷贝使用；
 *          跨平台线程 ID 获取逻辑已内联，保持与 yy/platform_compat.h 一致的行为。
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:24
 * **********************************************************************
 * @remarks
 * - 面向"复制粘贴到任意工程"的场景：只需拷贝本文件即可获得日志能力，
 *   适合不想引入整个 yytools 的第三方代码或临时调试工程。
 * - 日志宏分两组：
 *   yyFatal / yyCritica / yyError / yyWarning / yyNotice / yyInfo /
 *   yyDebug / yyTrace 为 printf 风格，参数为 ( format, ... )；
 *   ycFatal / ycCritica / ... / ycTrace 为 C++ 流风格，参数为单个流对象。
 * - 日志级别由 SET_LEVEL( v ) 设置（全局变量 g_debugLevel），
 *   低于当前级别的日志不输出；yyTest 只打印日志头不打印正文。
 * - 定义 NO_MSG 可一次性关闭全部日志输出，此时所有宏展开为空语句。
 * - PROJECT_NAME 宏决定日志头里的工程名，默认 "Mid"；
 *   FILE_BASE_NAME_ 宏决定显示的文件名，默认取 __FILE__。
 * - 时间戳格式为 "%F %T:mmm"（毫秒级），线程 ID 的获取方式与
 *   yy/platform_compat.h 保持一致，仅用于日志标识。
 ************************************************************************/
#pragma once

#ifdef _WIN32
// 避免 windows.h 的 min/max 宏污染 std::min/std::numeric_limits::min()
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include <thread>

#ifndef _WIN32
#include <pthread.h>
#endif

#if !defined( _WIN32 ) && !defined( __ANDROID__ ) && !defined( __QNX__ ) \
    && !defined( __QNXNTO__ )
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace debug_simple_detail {

#if !defined( _WIN32 )

/************************************************************************
 * @brief   将整型 pthread_t 线程 ID 转换为 int64_t
 ************************************************************************/
inline int64_t pthreadIdToInt( pthread_t t )
{
    return static_cast<int64_t>( t );
}

/************************************************************************
 * @brief   将指针型 pthread_t 线程 ID 转换为 int64_t
 ************************************************************************/
inline int64_t pthreadIdToInt( void* p )
{
    return static_cast<int64_t>( reinterpret_cast<uintptr_t>( p ) );
}

#endif

/************************************************************************
 * @brief   跨平台获取当前线程 ID 标识（仅用于日志 TID）
 * **********************************************************************
 * @remarks
 * Windows 取 GetCurrentThreadId；QNX/Android 取 pthread_self；
 * Linux glibc 取内核 TID
 ************************************************************************/
inline int64_t currentThreadId()
{
#ifdef _WIN32
    return static_cast<int64_t>( GetCurrentThreadId() );
#elif defined( __QNX__ ) || defined( __QNXNTO__ ) || defined( __ANDROID__ )
    return pthreadIdToInt( pthread_self() );
#else
    return static_cast<int64_t>( syscall( SYS_gettid ) );
#endif
}

}  // namespace debug_simple_detail

/************************************************************************
 * @brief   获取当前线程 ID 并转换为 long
 * @return  当前线程 ID 的 long 值
 * **********************************************************************
 * @remarks
 * 跨平台线程 ID 辅助函数（QNX / Android / Linux / Windows 统一）
 ************************************************************************/
inline long gettidCompat()
{
    return static_cast<long>( debug_simple_detail::currentThreadId() );
}

// 跨平台未使用属性
#ifdef _MSC_VER
#define YY_UNUSED
#else
#define YY_UNUSED __attribute__( ( unused ) )
#endif

#define RESET       "\033[0m"
#define BLACK       "\033[30m"        /* 黑色 */
#define RED         "\033[31m"        /* 红色 */
#define GREEN       "\033[32m"        /* 绿色 */
#define YELLOW      "\033[33m"        /* 黄色 */
#define BLUE        "\033[34m"        /* 蓝色 */
#define MAGENTA     "\033[35m"        /* 品红色 */
#define CYAN        "\033[36m"        /* 青色 */
#define WHITE       "\033[37m"        /* 白色 */
#define BOLDBLACK   "\033[1m\033[30m" /* 粗体黑色 */
#define BOLDRED     "\033[1m\033[31m" /* 粗体红色 */
#define BOLDGREEN   "\033[1m\033[32m" /* 粗体绿色 */
#define BOLDYELLOW  "\033[1m\033[33m" /* 粗体黄色 */
#define BOLDBLUE    "\033[1m\033[34m" /* 粗体蓝色 */
#define BOLDMAGENTA "\033[1m\033[35m" /* 粗体品红色 */
#define BOLDCYAN    "\033[1m\033[36m" /* 粗体青色 */
#define BOLDWHITE   "\033[1m\033[37m" /* 粗体白色 */

#ifndef FILE_BASE_NAME_
#ifdef _WIN32
#define FILE_BASE_NAME_                                                   \
    ( strrchr( __FILE__, '\\' )                                           \
          ? ( strrchr( __FILE__, '\\' ) + 1 )                             \
          : ( strrchr( __FILE__, '/' ) ? ( strrchr( __FILE__, '/' ) + 1 ) \
                                       : __FILE__ ) )
#else
#define FILE_BASE_NAME_ \
    ( strrchr( __FILE__, '/' ) ? ( strrchr( __FILE__, '/' ) + 1 ) : __FILE__ )
#endif
#endif

enum DebugLevel
{
    Debug_Level_None = 0,  // Level_Emergency 未使用

    Debug_Level_Fatal,
    Debug_Level_Critica,
    Debug_Level_Error,
    Debug_Level_Warning,
    Debug_Level_Notice,
    Debug_Level_Info,
    Debug_Level_Debug,
    Debug_Level_Trace,

    Debug_Level_All,
};

YY_UNUSED static DebugLevel g_debugLevel = Debug_Level_All;

/************************************************************************
 * @brief   获取当前时间戳字符串（含毫秒）
 * @return  形如 2023-05-04 12:12:21:234 的时间戳字符串（存于线程局部缓冲）
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_UNUSED static const char* getTimestamp()
{
    auto now               = std::chrono::system_clock::now();
    std::time_t now_time_t = std::chrono::system_clock::to_time_t( now );
    std::tm* now_tm        = std::localtime( &now_time_t );

    const size_t buffsize                = 32;
    thread_local char buffer[ buffsize ] = { 0 };
    strftime( buffer, buffsize, "%F %T", now_tm );

    const uint32_t coefficient = 1000;
    std::chrono::milliseconds ms;
    ms = std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch() )
         % coefficient;

    const size_t buffsize2                 = 64;
    thread_local char buffer2[ buffsize2 ] = { 0 };
    // ms.count() 的类型是 duration 的 rep（Windows 上为 __int64，Linux 为
    // long），直接配 "%03ld" 会在 MSVC 下标量类型不匹配（C4477）；
    // 毫秒取模后恒在 0~999，显式窄化为 long 即可跨平台统一用 %03ld。
    snprintf( buffer2,
              buffsize2,
              "%s:%03ld",
              buffer,
              static_cast<long>( ms.count() ) );
    return buffer2;
}

#ifndef PROJECT_NAME
#define PROJECT_NAME "Mid"
#endif

#define SET_LEVEL( v )    \
    do                    \
    {                     \
        g_debugLevel = v; \
    }                     \
    while ( 0 )

#define PRINT_HEAD( color, type )                        \
    {                                                    \
        printf( " " color "[%s][" PROJECT_NAME "][" type \
                "][%ld][%s:%d][%s]:" RESET,              \
                getTimestamp(),                          \
                gettidCompat(),                          \
                FILE_BASE_NAME_,                         \
                __LINE__,                                \
                __FUNCTION__ );                          \
    }

#define PRINT_BODY( format, ... )             \
    {                                         \
        printf( format "\n", ##__VA_ARGS__ ); \
    }

#define YC_COUT( s )            \
    do                          \
    {                           \
        std::cout << s << "\n"; \
    }                           \
    while ( 0 )

//===================================================================================
#if defined( NO_MSG )
#define yyFatal( format, ... )
#define yyCritica( format, ... )
#define yyError( format, ... )
#define yyWarning( format, ... )
#define yyNotice( format, ... )
#define yyInfo( format, ... )
#define yyDebug( format, ... )
#define yyTrace( format, ... )
//==============
#define yyTest
//==============
#define ycFatal( s )
#define ycCritica( s )
#define ycError( s )
#define ycWarning( s )
#define ycNotice( s )
#define ycInfo( s )
#define ycDebug( s )
#define ycTrace( s )
#else
#define yyFatal( format, ... )                                             \
    do                                                                     \
    {                                                                      \
        if ( Debug_Level_Fatal <= g_debugLevel )                           \
        {                                                                  \
            PRINT_HEAD( BOLDRED, "F" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                  \
    }                                                                      \
    while ( 0 )

#define yyCritica( format, ... )                                               \
    do                                                                         \
    {                                                                          \
        if ( Debug_Level_Critica <= g_debugLevel )                             \
        {                                                                      \
            PRINT_HEAD( BOLDMAGENTA, "C" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                      \
    }                                                                          \
    while ( 0 )

#define yyError( format, ... )                                             \
    do                                                                     \
    {                                                                      \
        if ( Debug_Level_Error <= g_debugLevel )                           \
        {                                                                  \
            PRINT_HEAD( BOLDRED, "E" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                  \
    }                                                                      \
    while ( 0 )

#define yyWarning( format, ... )                                              \
    do                                                                        \
    {                                                                         \
        if ( Debug_Level_Warning <= g_debugLevel )                            \
        {                                                                     \
            PRINT_HEAD( BOLDYELLOW, "W" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                     \
    }                                                                         \
    while ( 0 )

#define yyNotice( format, ... )                                             \
    do                                                                      \
    {                                                                       \
        if ( Debug_Level_Notice <= g_debugLevel )                           \
        {                                                                   \
            PRINT_HEAD( BOLDBLUE, "N" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                   \
    }                                                                       \
    while ( 0 )

#define yyInfo( format, ... )                                               \
    do                                                                      \
    {                                                                       \
        if ( Debug_Level_Info <= g_debugLevel )                             \
        {                                                                   \
            PRINT_HEAD( BOLDBLUE, "I" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                   \
    }                                                                       \
    while ( 0 )

#define yyDebug( format, ... )                                               \
    do                                                                       \
    {                                                                        \
        if ( Debug_Level_Debug <= g_debugLevel )                             \
        {                                                                    \
            PRINT_HEAD( BOLDGREEN, "D" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                    \
    }                                                                        \
    while ( 0 )

#define yyTrace( format, ... )                                          \
    do                                                                  \
    {                                                                   \
        if ( Debug_Level_Trace <= g_debugLevel )                        \
        {                                                               \
            PRINT_HEAD( BLUE, "T" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                               \
    }                                                                   \
    while ( 0 )

//==============
#define yyTest( format, ... )                    \
    do                                           \
    {                                            \
        if ( Debug_Level_Trace <= g_debugLevel ) \
        {                                        \
            PRINT_HEAD( BLUE, "T" )              \
        }                                        \
    }                                            \
    while ( 0 )

//==============
// yc 系列：C++ 流式日志输出（使用 std::cout << ...）
#define ycFatal( s )                                \
    do                                              \
    {                                               \
        if ( Debug_Level_Fatal <= g_debugLevel )    \
        {                                           \
            PRINT_HEAD( BOLDRED, "F" ) YC_COUT( s ) \
        }                                           \
    }                                               \
    while ( 0 )

#define ycCritica( s )                                  \
    do                                                  \
    {                                                   \
        if ( Debug_Level_Critica <= g_debugLevel )      \
        {                                               \
            PRINT_HEAD( BOLDMAGENTA, "C" ) YC_COUT( s ) \
        }                                               \
    }                                                   \
    while ( 0 )

#define ycError( s )                                \
    do                                              \
    {                                               \
        if ( Debug_Level_Error <= g_debugLevel )    \
        {                                           \
            PRINT_HEAD( BOLDRED, "E" ) YC_COUT( s ) \
        }                                           \
    }                                               \
    while ( 0 )

#define ycWarning( s )                                 \
    do                                                 \
    {                                                  \
        if ( Debug_Level_Warning <= g_debugLevel )     \
        {                                              \
            PRINT_HEAD( BOLDYELLOW, "W" ) YC_COUT( s ) \
        }                                              \
    }                                                  \
    while ( 0 )

#define ycNotice( s )                                \
    do                                               \
    {                                                \
        if ( Debug_Level_Notice <= g_debugLevel )    \
        {                                            \
            PRINT_HEAD( BOLDBLUE, "N" ) YC_COUT( s ) \
        }                                            \
    }                                                \
    while ( 0 )

#define ycInfo( s )                                  \
    do                                               \
    {                                                \
        if ( Debug_Level_Info <= g_debugLevel )      \
        {                                            \
            PRINT_HEAD( BOLDBLUE, "I" ) YC_COUT( s ) \
        }                                            \
    }                                                \
    while ( 0 )

#define ycDebug( s )                                  \
    do                                                \
    {                                                 \
        if ( Debug_Level_Debug <= g_debugLevel )      \
        {                                             \
            PRINT_HEAD( BOLDGREEN, "D" ) YC_COUT( s ) \
        }                                             \
    }                                                 \
    while ( 0 )

#define ycTrace( s )                             \
    do                                           \
    {                                            \
        if ( Debug_Level_Trace <= g_debugLevel ) \
        {                                        \
            PRINT_HEAD( BLUE, "T" ) YC_COUT( s ) \
        }                                        \
    }                                            \
    while ( 0 )

#endif
//===================================================================================
