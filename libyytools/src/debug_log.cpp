/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   此处有意不包含 "yy/standalone/debug_simple.h"，因为其宏（如 yyFatal）与
 * @file    debug_log.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/debug_log.h"

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <unistd.h>  // getpid()
#endif

#include <chrono>
#include <cstring>
#include <ctime>
#include <string_view>

#include "yy/platform_compat.h"

// 此处有意不包含 "yy/standalone/debug_simple.h"，因为其宏（如 yyFatal）与
// yy/debug_log.h 的宏冲突。debug_log.cpp 使用 debug_log.h 中基于
// MessageLogger 的宏。从 debug_simple.h 仅需要颜色转义码：
#define RESET       "\033[0m"
#define BLACK       "\033[30m"
#define RED         "\033[31m"
#define GREEN       "\033[32m"
#define YELLOW      "\033[33m"
#define BLUE        "\033[34m"
#define MAGENTA     "\033[35m"
#define CYAN        "\033[36m"
#define WHITE       "\033[37m"
#define BOLDBLACK   "\033[1m\033[30m"
#define BOLDRED     "\033[1m\033[31m"
#define BOLDGREEN   "\033[1m\033[32m"
#define BOLDYELLOW  "\033[1m\033[33m"
#define BOLDBLUE    "\033[1m\033[34m"
#define BOLDMAGENTA "\033[1m\033[35m"
#define BOLDCYAN    "\033[1m\033[36m"
#define BOLDWHITE   "\033[1m\033[37m"

#include "crash_exit.h"
#include "debug_log_save.h"

#include "yy/string.h"
#include "yy/task_thread_pool.h"

namespace yy {

bool g_bRedefinFile = false;
bool g_bSyncType    = false;

OutType g_outtype = Out_Console;
MsgLevel g_level  = Level_All;

// 注意：getCategory / g_ctrl 有意泄漏（永不销毁）。异步日志工作线程和
// CrashExit 的 atexit 处理函数在静态析构期间仍可能使用它们；销毁它们
// 会导致退出时的释放后使用 / 双重释放崩溃。
// getCategory 用函数内静态（Meyers 单例）而非命名空间级引用：init.cpp 的
// YyToolsInit 静态对象可能在 debug_log.cpp 全局对象构造之前调用
// setGlobalCategory，命名空间级引用此时尚未完成动态初始化（静态初始化
// 次序问题），函数内静态可保证首次使用时完成构造。
std::string& getCategory()
{
    static std::string* s = new std::string( getSelfProcessName() );
    return *s;
}

// YY_LOG_NO_FILE_SAVE：关闭日志落盘（工程关闭 yytools 自带日志宏时由 CMake
// 定义）。 不实例化 g_ctrl 可让 --gc-sections 剔除整个 LogSaveCtrl 实现与
// debug_log_save.cpp。
#ifndef YY_LOG_NO_FILE_SAVE
LogSaveCtrl& g_ctrl = *( new LogSaveCtrl() );
#endif

UserMessageHandler g_handle = nullptr;

struct WorkThread
{
    static TaskThreadPool& getTaskThread()
    {
        // 注意：有意泄漏（永不销毁）。CrashExit 的 atexit 处理函数可能在
        // 静态析构期间打日志；若线程池已销毁，退出时打日志会崩溃
        // （析构顺序未定义行为）。
        static TaskThreadPool* pool = new TaskThreadPool( 1 );
        return *pool;
    }
};

// TODO (wyl): 或许可以加入工作时间统计
// const auto gSysStart = std::chrono::steady_clock::now();

constexpr char levelStr( uint32_t level )
{
    constexpr char strmap[] = {
        'e',  // 紧急
        'F',  // 致命
        'C',  // 严重
        'E',  // 错误
        'W',  // 警告
        'N',  // 通知
        'I',  // 信息
        'D',  // 调试
        'T',  // 跟踪
    };

    if ( level < Level_All )
    {
        return strmap[ level ];
    }

    return ' ';
}

inline int64_t getPid()
{
#ifdef _WIN32
    static auto pid = _getpid();
#else
    static auto pid = getpid();
#endif
    return pid;
}

inline int64_t getTid()
{
    return yy::compat::currentThreadId();
}

/************************************************************************
 * @brief   获取文件名对象
 * @param   file
 * @return  std::string_view
 * **********************************************************************
 * @remarks
 * 如果没有使用cmake重定义FILE_BASE_NAME_，则使用函数来计算文件名
 ************************************************************************/
std::string_view getFileName( const char* file )
{
    return g_bRedefinFile ? file : getFileBaseName( file );
}

void colorPrint( uint32_t level, const char* str )
{
    switch ( level )
    {
        case Level_Fatal :
            printf( BOLDYELLOW "%s" RESET, str );
            break;

        case Level_Critica :
            printf( BOLDCYAN "%s" RESET, str );
            break;

        case Level_Error :
            printf( BOLDRED "%s" RESET, str );
            break;

        case Level_Warning :
            printf( YELLOW "%s" RESET, str );
            break;

        case Level_Notice :
            printf( BLUE "%s" RESET, str );
            break;

        case Level_Info :
            printf( BLUE "%s" RESET, str );
            break;

        case Level_Debug :
            printf( GREEN "%s" RESET, str );
            break;

        case Level_Trace :
            printf( "%s", str );
            break;

        default :
            break;
    }
}

void MessageLogger::output( const char* format, ... ) const
{
    if ( _context.level >= g_level )
    {
        return;
    }

    auto data        = std::make_shared<OutputData>();
    data->time_point = std::chrono::system_clock::now();
    data->context    = _context;
    data->tid        = getTid();

    const size_t buffsize              = 1024;
    thread_local char buff[ buffsize ] = { 0 };
    va_list args;
    va_start( args, format );
    auto size = vsnprintf( buff, buffsize, format, args );
    va_end( args );

    if ( size < 0 )
    {
        size = 0;
    }
    else if ( static_cast<size_t>( size ) >= buffsize )
    {
        size = buffsize - 1;  // 输出被截断
    }
    data->user_str = std::string( buff, size ) + '\n';

    // 在另一个线程中工作
    auto pf = [ data ]()
    {
        if ( g_outtype != Out_User )
        {
            // 头部（约 100 字节）+ user_str（最多 1024 字节）
            const size_t buff_size       = 2048;
            char buff_local[ buff_size ] = { 0 };
            auto len = sprintf( buff_local,
                                " [%s][%s][%s][%c][%lld][%s:%u][%s]:",
                                getTimestamp( data->time_point, E_DayTimeUs ),
                                getCategory().c_str(),
                                data->context.model,
                                levelStr( data->context.level ),
                                static_cast<long long>( data->tid ),
                                getFileName( data->context.file ).data(),
                                data->context.line,
                                data->context.function );

            if ( ( g_outtype & Out_Console ) != 0 )
            {
                colorPrint( data->context.level, buff_local );
                std::cout << data->user_str;
            }

#ifndef YY_LOG_NO_FILE_SAVE
            if ( ( g_outtype & Out_File ) != 0 )
            {
                memcpy( buff_local + len,
                        data->user_str.data(),
                        data->user_str.size() );

                g_ctrl.saveMessage( buff_local, len + data->user_str.size() );
            }
#endif
        }

        if ( ( g_handle != nullptr ) && ( ( g_outtype & Out_User ) != 0 ) )
        {
            g_handle( data );
        }
    };

    g_bSyncType ? pf() : WorkThread::getTaskThread().pushBack( pf );
}

void MessageLoggerCtrl::setGlobalCategory( const char* category )
{
    if ( std::strlen( category ) > 1 )
    {
        getCategory() = category;
    }
}

void MessageLoggerCtrl::setLevel( MsgLevel level )
{
    g_level = level;
}

void MessageLoggerCtrl::setUserMessageHandler( UserMessageHandler handle )
{
    g_handle = handle;
}

void MessageLoggerCtrl::setOutType( OutType type )
{
    g_outtype = type;
    if ( ( g_outtype & Out_File ) != 0 )
    {
        auto log_exit = []( int32_t id )
        { yyFatal( "get signal %d, eixt!", id ); };
        CrashExit::getCrashExit().regeditSigalWork( &g_outtype, log_exit );
    }
    else
    {
        flush();
        CrashExit::getCrashExit().removeSigaWork( &g_outtype );
    }
}

void MessageLoggerCtrl::setMsgLogCfg( MsgLogCfg& cfg )
{
#ifndef YY_LOG_NO_FILE_SAVE
    g_ctrl.setLogCfg( cfg );
    WorkThread::getTaskThread().pushBack( []() { g_ctrl.init(); } );
#else
    (void)cfg;
#endif
}

void MessageLoggerCtrl::flush()
{
#ifndef YY_LOG_NO_FILE_SAVE
    g_ctrl.flush();
#endif
}

void MessageLoggerCtrl::setSyncType()
{
    g_bSyncType = true;
}

// void MessageLogger::output(const std::iostream& fs)
//{}

}  // namespace yy
