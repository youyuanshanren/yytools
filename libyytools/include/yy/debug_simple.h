/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    debug_simple.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:24
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include <thread>

// Cross-platform thread ID helper
#ifdef _WIN32
inline long gettid_compat()
{
    return static_cast<long>( GetCurrentThreadId() );
}
#else
inline long gettid_compat()
{
    return syscall( SYS_gettid );
}
#endif

// Cross-platform unused attribute
#ifdef _MSC_VER
#define YY_UNUSED
#else
#define YY_UNUSED __attribute__( ( unused ) )
#endif

#define RESET       "\033[0m"
#define BLACK       "\033[30m"        /* Black */
#define RED         "\033[31m"        /* Red */
#define GREEN       "\033[32m"        /* Green */
#define YELLOW      "\033[33m"        /* Yellow */
#define BLUE        "\033[34m"        /* Blue */
#define MAGENTA     "\033[35m"        /* Magenta */
#define CYAN        "\033[36m"        /* Cyan */
#define WHITE       "\033[37m"        /* White */
#define BOLDBLACK   "\033[1m\033[30m" /* Bold Black */
#define BOLDRED     "\033[1m\033[31m" /* Bold Red */
#define BOLDGREEN   "\033[1m\033[32m" /* Bold Green */
#define BOLDYELLOW  "\033[1m\033[33m" /* Bold Yellow */
#define BOLDBLUE    "\033[1m\033[34m" /* Bold Blue */
#define BOLDMAGENTA "\033[1m\033[35m" /* Bold Magenta */
#define BOLDCYAN    "\033[1m\033[36m" /* Bold Cyan */
#define BOLDWHITE   "\033[1m\033[37m" /* Bold White */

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
    Debug_Level_None = 0,  // Level_Emergency no used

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

YY_UNUSED static const char* GetTimestamp()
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
    snprintf( buffer2, buffsize2, "%s:%03ld", buffer, ms.count() );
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
                GetTimestamp(),                          \
                gettid_compat(),                         \
                FILE_BASE_NAME_,                         \
                __LINE__,                                \
                __FUNCTION__ );                          \
    }

#define PRINT_BODY( format, ... )             \
    {                                         \
        printf( format "\n", ##__VA_ARGS__ ); \
    }

#define YC_COUT( s )             \
    do                           \
    {                            \
        std::cout << s << "\n";  \
    }                            \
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
#define yyFatal( format, ... )                                            \
    do                                                                    \
    {                                                                     \
        if ( Debug_Level_Fatal <= g_debugLevel )                          \
        {                                                                 \
            PRINT_HEAD( BOLDRED, "F" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                 \
    }                                                                     \
    while ( 0 )

#define yyCritica( format, ... )                                              \
    do                                                                        \
    {                                                                         \
        if ( Debug_Level_Critica <= g_debugLevel )                            \
        {                                                                     \
            PRINT_HEAD( BOLDMAGENTA, "C" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                     \
    }                                                                         \
    while ( 0 )

#define yyError( format, ... )                                            \
    do                                                                    \
    {                                                                     \
        if ( Debug_Level_Error <= g_debugLevel )                          \
        {                                                                 \
            PRINT_HEAD( BOLDRED, "E" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                 \
    }                                                                     \
    while ( 0 )

#define yyWarning( format, ... )                                             \
    do                                                                       \
    {                                                                        \
        if ( Debug_Level_Warning <= g_debugLevel )                           \
        {                                                                    \
            PRINT_HEAD( BOLDYELLOW, "W" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                    \
    }                                                                        \
    while ( 0 )

#define yyNotice( format, ... )                                           \
    do                                                                    \
    {                                                                     \
        if ( Debug_Level_Notice <= g_debugLevel )                         \
        {                                                                 \
            PRINT_HEAD( BOLDBLUE, "N" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                 \
    }                                                                     \
    while ( 0 )

#define yyInfo( format, ... )                                             \
    do                                                                    \
    {                                                                     \
        if ( Debug_Level_Info <= g_debugLevel )                           \
        {                                                                 \
            PRINT_HEAD( BOLDBLUE, "I" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                 \
    }                                                                     \
    while ( 0 )

#define yyDebug( format, ... )                                              \
    do                                                                      \
    {                                                                       \
        if ( Debug_Level_Debug <= g_debugLevel )                            \
        {                                                                   \
            PRINT_HEAD( BOLDGREEN, "D" ) PRINT_BODY( format, ##__VA_ARGS__ ) \
        }                                                                   \
    }                                                                       \
    while ( 0 )

#define yyTrace( format, ... )                                           \
    do                                                                    \
    {                                                                     \
        if ( Debug_Level_Trace <= g_debugLevel )                          \
        {                                                                 \
            PRINT_HEAD( BLUE, "T" ) PRINT_BODY( format, ##__VA_ARGS__ )    \
        }                                                                 \
    }                                                                     \
    while ( 0 )

//==============
#define yyTest( format, ... )                  \
    do                                          \
    {                                           \
        if ( Debug_Level_Trace <= g_debugLevel ) \
        {                                       \
            PRINT_HEAD( BLUE, "T" )             \
        }                                       \
    }                                           \
    while ( 0 )

//==============
// yc series: C++ stream-style logging (uses std::cout << ...)
#define ycFatal( s )                                        \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Fatal <= g_debugLevel )            \
        {                                                   \
            PRINT_HEAD( BOLDRED, "F" ) YC_COUT( s )          \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycCritica( s )                                      \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Critica <= g_debugLevel )          \
        {                                                   \
            PRINT_HEAD( BOLDMAGENTA, "C" ) YC_COUT( s )      \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycError( s )                                        \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Error <= g_debugLevel )            \
        {                                                   \
            PRINT_HEAD( BOLDRED, "E" ) YC_COUT( s )          \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycWarning( s )                                      \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Warning <= g_debugLevel )          \
        {                                                   \
            PRINT_HEAD( BOLDYELLOW, "W" ) YC_COUT( s )       \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycNotice( s )                                       \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Notice <= g_debugLevel )           \
        {                                                   \
            PRINT_HEAD( BOLDBLUE, "N" ) YC_COUT( s )         \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycInfo( s )                                         \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Info <= g_debugLevel )             \
        {                                                   \
            PRINT_HEAD( BOLDBLUE, "I" ) YC_COUT( s )         \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycDebug( s )                                        \
    do                                                      \
    {                                                       \
        if ( Debug_Level_Debug <= g_debugLevel )            \
        {                                                   \
            PRINT_HEAD( BOLDGREEN, "D" ) YC_COUT( s )        \
        }                                                   \
    }                                                       \
    while ( 0 )

#define ycTrace( s )                                       \
    do                                                     \
    {                                                      \
        if ( Debug_Level_Trace <= g_debugLevel )           \
        {                                                  \
            PRINT_HEAD( BLUE, "T" ) YC_COUT( s )            \
        }                                                  \
    }                                                      \
    while ( 0 )

#endif
//===================================================================================
