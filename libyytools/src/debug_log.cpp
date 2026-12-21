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
#include <mutex>
#include <string_view>
#include <vector>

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

//==========================================================================
// T-20: spdlog 风格 pattern（只借鉴实现方式，不引入 spdlog 依赖）
//==========================================================================

/// 片段：字面量或占位符。pattern 在 setPattern 时一次性编译成片段数组，
/// 每条日志只做顺序格式化，禁止逐条重新解析 pattern。
struct PatternFragment
{
    bool literal = false;  ///< true 字面量文本 / false 占位符
    std::string text;      ///< 字面量内容（literal 时）
    char code = 0;         ///< 占位符字符（如 'Y' 'l' 'v'）
};

/// 颜色区间（字节偏移，仅控制台输出着色，文件输出忽略）
struct ColorRange
{
    size_t begin = 0;
    size_t end   = 0;
};

// 注意：有意泄漏（永不销毁）。异步日志工作线程在静态析构期间仍可能
// 打日志，销毁编译结果会导致释放后使用。访问一律经 patternMutex() 串行化
// （同步模式下多线程可能并发打日志）。
std::mutex& patternMutex()
{
    static std::mutex* m = new std::mutex();
    return *m;
}

/// 当前已编译 pattern（空数组 = 默认格式）
std::vector<PatternFragment>& compiledPattern()
{
    static std::vector<PatternFragment>* p =
        new std::vector<PatternFragment>();
    return *p;
}

/// 当前 pattern 的颜色区间（与 compiledPattern 的片段渲染结果对应）
std::vector<ColorRange>& compiledColorRanges()
{
    static std::vector<ColorRange>* p = new std::vector<ColorRange>();
    return *p;
}

/// 未知占位符只告警一次
bool g_unknownPlaceholderWarned = false;

const char* levelName( uint32_t level )
{
    switch ( level )
    {
        case Level_Fatal :
            return "Fatal";
        case Level_Critica :
            return "Critical";
        case Level_Error :
            return "Error";
        case Level_Warning :
            return "Warning";
        case Level_Notice :
            return "Notice";
        case Level_Info :
            return "Info";
        case Level_Debug :
            return "Debug";
        case Level_Trace :
            return "Trace";
        default :
            return "Unknown";
    }
}

/// pattern 输出的级别颜色码（与默认 colorPrint 的映射一致）
const char* colorCodeFor( uint32_t level )
{
    switch ( level )
    {
        case Level_Fatal :
            return BOLDYELLOW;
        case Level_Critica :
            return BOLDCYAN;
        case Level_Error :
            return BOLDRED;
        case Level_Warning :
            return YELLOW;
        case Level_Notice :
            return BLUE;
        case Level_Info :
            return BLUE;
        case Level_Debug :
            return GREEN;
        default :
            return "";
    }
}

/// 本地时间分解：年月日时分秒 + 毫秒
void fillTimeParts( const TimePoint& tp, std::tm& tmv, int& ms )
{
    std::time_t t = std::chrono::system_clock::to_time_t( tp );
#ifdef _WIN32
    localtime_s( &tmv, &t );
#else
    localtime_r( &t, &tmv );
#endif
    const long long msSinceEpoch = std::chrono::duration_cast<
                                       std::chrono::milliseconds>(
                                       tp.time_since_epoch() )
                                       .count();
    ms = static_cast<int>( msSinceEpoch % 1000 );
    if ( ms < 0 )
    {
        ms += 1000;
    }
}

/// 编译 pattern 为片段数组；未知占位符按字面量输出并只告警一次。
/// 颜色标记 %^ / %$ 作为占位符片段保留，渲染期换算为字节区间。
std::vector<PatternFragment> compilePattern( const std::string& pattern )
{
    std::vector<PatternFragment> frags;
    std::string lit;

    auto flushLit = [ & ]()
    {
        if ( !lit.empty() )
        {
            frags.push_back( PatternFragment{ true, lit, 0 } );
            lit.clear();
        }
    };

    for ( size_t i = 0; i < pattern.size(); ++i )
    {
        const char c = pattern[ i ];
        if ( c != '%' )
        {
            lit.push_back( c );
            continue;
        }
        if ( i + 1 >= pattern.size() )
        {
            // 末尾孤立 '%'：按字面量处理
            lit.push_back( '%' );
            break;
        }
        const char code = pattern[ ++i ];
        switch ( code )
        {
            case '%' :
                lit.push_back( '%' );
                break;
            case '^' :
            case '$' :
                flushLit();
                frags.push_back( PatternFragment{ false, std::string(), code } );
                break;
            case 'Y' :
            case 'm' :
            case 'd' :
            case 'H' :
            case 'M' :
            case 'S' :
            case 'e' :
            case 'l' :
            case 'L' :
            case 't' :
            case 'n' :
            case 's' :
            case '#' :
            case '!' :
            case 'v' :
                flushLit();
                frags.push_back( PatternFragment{ false, std::string(), code } );
                break;
            default :
                // 未知占位符：按原样输出（含 '%'），只告警一次
                if ( !g_unknownPlaceholderWarned )
                {
                    yyError( "debug_log: 未知 pattern 占位符 '%%%c'，按原样输出",
                             code );
                    g_unknownPlaceholderWarned = true;
                }
                lit.push_back( '%' );
                lit.push_back( code );
                break;
        }
    }
    flushLit();
    return frags;
}

/// 渲染一行完整日志（头部 + 消息体，含换行）；颜色区间在渲染期就地记录
void renderPatternLine( const std::vector<PatternFragment>& frags,
                        const OutputData& data,
                        std::string& out,
                        std::vector<ColorRange>& ranges )
{
    out.clear();
    ranges.clear();

    std::tm tmv {};
    int ms = 0;
    bool timeReady = false;
    auto ensureTime = [ & ]()
    {
        if ( !timeReady )
        {
            fillTimeParts( data.time_point, tmv, ms );
            timeReady = true;
        }
    };

    char tmp[ 64 ];
    // 颜色区间配对：遇到 '^' 记录当前位置为区间开始，'$' 闭合最近的开始
    std::vector<size_t> openStack;

    for ( const auto& f : frags )
    {
        if ( f.literal )
        {
            out.append( f.text );
            continue;
        }
        switch ( f.code )
        {
            case 'Y' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%04d", tmv.tm_year + 1900 );
                out.append( tmp );
                break;
            case 'm' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%02d", tmv.tm_mon + 1 );
                out.append( tmp );
                break;
            case 'd' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%02d", tmv.tm_mday );
                out.append( tmp );
                break;
            case 'H' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%02d", tmv.tm_hour );
                out.append( tmp );
                break;
            case 'M' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%02d", tmv.tm_min );
                out.append( tmp );
                break;
            case 'S' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%02d", tmv.tm_sec );
                out.append( tmp );
                break;
            case 'e' :
                ensureTime();
                snprintf( tmp, sizeof( tmp ), "%03d", ms );
                out.append( tmp );
                break;
            case 'l' :
                out.append( levelName( data.context.level ) );
                break;
            case 'L' :
                out.push_back( levelStr( data.context.level ) );
                break;
            case 't' :
                snprintf( tmp,
                          sizeof( tmp ),
                          "%lld",
                          static_cast<long long>( data.tid ) );
                out.append( tmp );
                break;
            case 'n' :
                if ( data.context.model != nullptr )
                {
                    out.append( data.context.model );
                }
                break;
            case 's' :
                out.append( getFileName( data.context.file ) );
                break;
            case '#' :
                snprintf( tmp,
                          sizeof( tmp ),
                          "%u",
                          static_cast<unsigned>( data.context.line ) );
                out.append( tmp );
                break;
            case '!' :
                if ( data.context.function != nullptr )
                {
                    out.append( data.context.function );
                }
                break;
            case 'v' :
                out.append( data.user_str );
                break;
            case '^' :
                openStack.push_back( out.size() );
                break;
            case '$' :
                if ( !openStack.empty() )
                {
                    const size_t b = openStack.back();
                    openStack.pop_back();
                    if ( out.size() > b )
                    {
                        ranges.push_back( ColorRange{ b, out.size() } );
                    }
                }
                break;
            default :
                break;
        }
    }
}

/// 控制台按颜色区间着色输出（无区间时整行无色）
void colorPrintPattern( uint32_t level,
                        const std::string& line,
                        const std::vector<ColorRange>& ranges )
{
    if ( ranges.empty() )
    {
        std::fwrite( line.data(), 1, line.size(), stdout );
        return;
    }

    // 区间可能重叠 / 嵌套：按字节标记合并为若干连续着色段
    std::vector<uint8_t> colored( line.size(), 0 );
    for ( const auto& r : ranges )
    {
        const size_t b = std::min( r.begin, line.size() );
        const size_t e = std::min( r.end, line.size() );
        for ( size_t i = b; i < e; ++i )
        {
            colored[ i ] = 1;
        }
    }

    const char* color = colorCodeFor( level );
    bool inColor      = false;
    size_t runStart   = 0;
    for ( size_t i = 0; i <= line.size(); ++i )
    {
        const bool cur = ( i < line.size() ) ? ( colored[ i ] != 0 ) : false;
        if ( cur != inColor )
        {
            std::fwrite( line.data() + runStart,
                         1,
                         i - runStart,
                         stdout );
            runStart = i;
            if ( cur )
            {
                std::fputs( color, stdout );
                inColor = true;
            }
            else
            {
                std::fputs( RESET, stdout );
                inColor = false;
            }
        }
    }
    // 末尾未着色的尾巴（不在任何区间内）：循环只在与 color 段切换处写出，
    // 全程无 color 段或尾巴超过最后一段时由这里补写
    if ( runStart < line.size() && !inColor )
    {
        std::fwrite( line.data() + runStart, 1, line.size() - runStart, stdout );
    }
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
            bool usePattern = false;
            {
                std::lock_guard<std::mutex> lk( patternMutex() );
                usePattern = !compiledPattern().empty();
            }

            if ( usePattern )
            {
                // ---- T-20: pattern 路径（一次性编译的片段数组顺序格式化）----
                std::string line;
                std::vector<ColorRange> ranges;
                {
                    std::lock_guard<std::mutex> lk( patternMutex() );
                    renderPatternLine(
                        compiledPattern(), *data, line, ranges );
                }

                if ( ( g_outtype & Out_Console ) != 0 )
                {
                    colorPrintPattern( data->context.level, line, ranges );
                }

#ifndef YY_LOG_NO_FILE_SAVE
                if ( ( g_outtype & Out_File ) != 0 )
                {
                    // 文件输出忽略颜色标记（renderPatternLine 不写入转义码）
                    g_ctrl.saveMessage( line.data(), line.size() );
                }
#endif
            }
            else
            {
                // ---- 默认路径（与历史版本逐字节一致）----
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
        }

        if ( ( g_handle != nullptr ) && ( ( g_outtype & Out_User ) != 0 ) )
        {
            g_handle( data );
        }
    };

    // 注意：pushBack 返回 bool（有界队列饱和语义），
    // 此处日志落盘无界池必然入队成功，显式丢弃返回值
    if ( g_bSyncType )
    {
        pf();
    }
    else
    {
        (void) WorkThread::getTaskThread().pushBack( pf );
    }
}

void MessageLoggerCtrl::setGlobalCategory( const char* category )
{
    if ( std::strlen( category ) > 1 )
    {
        getCategory() = category;
    }
}

bool MessageLoggerCtrl::setPattern( const std::string& pattern )
{
    // 空串 = 恢复默认格式（输出与历史版本逐字节一致）
    std::vector<PatternFragment> frags = compilePattern( pattern );
    std::lock_guard<std::mutex> lk( patternMutex() );
    compiledPattern().swap( frags );
    compiledColorRanges().clear();
    return true;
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
