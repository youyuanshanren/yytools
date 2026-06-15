#include "yy/debug_log.h"

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstring>
#include <ctime>

// "yy/debug_simple.h" is intentionally not included here
// because its macros (yyFatal, etc.) conflict with yy/debug_log.h macros.
// debug_log.cpp uses the MessageLogger-based macros from debug_log.h.
// Only the color escape codes are needed from debug_simple.h:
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

OutType g_outtype      = Out_Console;
MsgLevel g_level       = Level_All;
std::string g_category = GetSelfProcessName();
LogSaveCtrl g_ctrl;

UserMessageHandler g_handle = nullptr;

struct WorkThread
{
    static TaskThreadPool& getTaskThread()
    {
        static TaskThreadPool pool( 1 );
        return pool;
    }
};

// TODO (wyl): maybe add working time
// const auto gSysStart = std::chrono::steady_clock::now();

constexpr char levelStr( uint32_t level )
{
    constexpr char strmap[] = {
        'e',  // emergency
        'F',  // Fatal,
        'C',  // Critica,
        'E',  // Error,
        'W',  // Warning,
        'N',  // Notice,
        'I',  // Info,
        'D',  // Debug,
        'T',  // Trace,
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
#ifdef _WIN32
    return static_cast<int64_t>( GetCurrentThreadId() );
#else
    return syscall( SYS_gettid );
#endif
}

/************************************************************************
 * @brief   Get the File Name object
 * @param   file
 * @return  std::string_view
 * @date    2023-05-11 10:42
 * **********************************************************************
 * @remarks 如果没有使用cmake重定义FILE_BASE_NAME_，则使用函数来计算文件名
 ************************************************************************/
std::string_view getFileName( const char* file )
{
    return g_bRedefinFile ? file : GetFileBaseName( file );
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
    auto size      = vsnprintf( buff, buffsize, format, args );
    data->user_str = std::string( buff, size ) + '\n';
    va_end( args );

    // work in another thread
    auto pf = [ data ]()
    {
        if ( g_outtype != Out_User )
        {
            const size_t buff_size       = 1024;
            char buff_local[ buff_size ] = { 0 };
            auto len = sprintf( buff_local,
                                " [%s][%s][%s][%c][%lld][%s:%u][%s]:",
                                GetTimestamp( data->time_point, E_DayTimeUs ),
                                g_category.c_str(),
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

            if ( ( g_outtype & Out_File ) != 0 )
            {
                memcpy( buff_local + len,
                        data->user_str.data(),
                        data->user_str.size() );

                g_ctrl.saveMessage( buff_local, len + data->user_str.size() );
            }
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
        g_category = category;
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
    g_ctrl.setLogCfg( cfg );
    WorkThread::getTaskThread().pushBack( []() { g_ctrl.init(); } );
}

void MessageLoggerCtrl::flush()
{
    g_ctrl.flush();
}

void MessageLoggerCtrl::setSyncType()
{
    g_bSyncType = true;
}

// void MessageLogger::output(const std::iostream& fs)
//{}

}  // namespace yy
