/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   分级日志核心实现（原符号全量重写）
 * @file    YDebugLog.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * - 调用点采样时间，异步后端只格式化不取当前时间。
 * - 秒级时间缓存（localtime_r/localtime_s + 手写日期拼接），微秒/毫秒来自
 *   同一次采样 time_point。
 * - 级别过滤、输出目标、格式化路径、同步/异步提交均通过函数指针/标志表
 *   在配置变更时一次性构建，热路径不做逐行分支判断。
 * - 异步后端：专属后台线程 + 预分配环形槽位 + 批量消费 + notify_one。
 * - 控制台颜色沿用 standalone/debug_simple.h 的 ANSI 宏与级别配色。
 ************************************************************************/

#include "yy/YDebugLog.h"

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <unistd.h>  // getpid()
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <mutex>
#include <thread>
#include <memory>
#include <utility>
#include <vector>

#include "debug_log_save.h"
#include "library_runtime.h"

#include "yy/YString.h"
#include "yy/platform_compat.h"

// 颜色宏：与 standalone/debug_simple.h 保持一致（此处不直接包含该头，
// 避免其 yy* 宏与 YDebugLog.h 冲突）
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

namespace yy {

namespace {

constexpr size_t kAsyncQueueCapacity = 8192;
constexpr size_t kAsyncBatchSize     = 64;
constexpr uint32_t kLastMsgLevel     = Level_Trace;

//==========================================================================
// 渲染与记录视图
//==========================================================================

struct ColorRange
{
    size_t begin = 0;
    size_t end   = 0;
};

struct RecordView
{
    uint32_t level    = 0;
    const char* model = nullptr;
    const char* file  = nullptr;
    const char* func  = nullptr;
    uint32_t line     = 0;
    int64_t tid       = 0;
    TimePoint time_point {};
    const char* text = nullptr;
    size_t text_len  = 0;
};

using FormatFn = void ( * )( const RecordView&,
                             std::string&,
                             std::vector<ColorRange>& );
using WriterFn = void ( * )( const RecordView&,
                             const std::string&,
                             const ColorRange*,
                             size_t );
using SubmitFn = void ( * )( const RecordView& );

//==========================================================================
// 轻量无析构全局配置与日志运行时状态入口（对象生命周期由 Runtime 槽位持有）
//==========================================================================

struct EnabledTable
{
    std::atomic<bool> enabled[ Level_All + 1 ];

    EnabledTable()
    {
        for ( uint32_t i = 0; i <= Level_All; ++i )
        {
            enabled[ i ].store( i >= Level_Fatal && i <= kLastMsgLevel,
                                std::memory_order_relaxed );
        }
    }
};

EnabledTable& enabledTable()
{
    // 值对象正常静态持有，不再堆分配后有意泄漏。
    static EnabledTable t;
    return t;
}

std::atomic<uint8_t> g_level { Level_All };
std::atomic<uint8_t> g_outtype { Out_Console };
std::atomic<FormatFn> g_format_fn { nullptr };
std::atomic<WriterFn> g_write_fn { nullptr };
std::atomic<SubmitFn> g_submit_fn { nullptr };
std::atomic<bool> g_unknownPlaceholderWarned { false };

class AsyncQueue;
struct PatternData;

struct LogRuntimeState
{
    std::shared_ptr<const std::string> category {
        std::make_shared<const std::string>( YString::getSelfProcessName() )
    };
    std::shared_ptr<const UserMessageHandler> handle;
    std::shared_ptr<const PatternData> pattern;
#ifndef YY_LOG_NO_FILE_SAVE
    std::shared_ptr<LogSaveCtrl> log_save;
#endif
    std::shared_ptr<AsyncQueue> async_queue;
    std::mutex create_mutex;
    std::atomic<bool> stopping { false };

    void shutdown();
};

std::shared_ptr<LogRuntimeState> logState( bool create );
std::shared_ptr<AsyncQueue> asyncQueue( bool create );

//==========================================================================
// 工具函数
//==========================================================================

inline int64_t getTid()
{
    return yy::compat::currentThreadId();
}

const char* baseName( const char* path )
{
    if ( path == nullptr )
    {
        return "";
    }
    const char* base = path;
    for ( const char* p = path; *p != '\0'; ++p )
    {
        if ( *p == '/' || *p == '\\' )
        {
            base = p + 1;
        }
    }
    return base;
}

constexpr char levelStr( uint32_t level )
{
    switch ( level )
    {
        case Level_Fatal :
            return 'F';
        case Level_Critica :
            return 'C';
        case Level_Error :
            return 'E';
        case Level_Warning :
            return 'W';
        case Level_Notice :
            return 'N';
        case Level_Info :
            return 'I';
        case Level_Debug :
            return 'D';
        case Level_Trace :
            return 'T';
        default :
            return ' ';
    }
}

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

/// 控制台级别颜色（沿用 standalone/debug_simple.h 的配色）
const char* colorCodeFor( uint32_t level )
{
    switch ( level )
    {
        case Level_Fatal :
            return BOLDRED;
        case Level_Critica :
            return BOLDMAGENTA;
        case Level_Error :
            return BOLDRED;
        case Level_Warning :
            return BOLDYELLOW;
        case Level_Notice :
            return BOLDBLUE;
        case Level_Info :
            return BOLDBLUE;
        case Level_Debug :
            return BOLDGREEN;
        case Level_Trace :
            return BLUE;
        default :
            return "";
    }
}

inline void appendU64( std::string& out, uint64_t value )
{
    char buf[ 24 ];
    int n = 0;
    do
    {
        buf[ n++ ] = static_cast<char>( '0' + ( value % 10 ) );
        value /= 10;
    }
    while ( value != 0 );
    while ( n > 0 )
    {
        out.push_back( buf[ --n ] );
    }
}

inline void appendU64Fixed( std::string& out, uint64_t value, int width )
{
    char buf[ 24 ];
    int n = 0;
    do
    {
        buf[ n++ ] = static_cast<char>( '0' + ( value % 10 ) );
        value /= 10;
    }
    while ( value != 0 && n < width );
    while ( n < width )
    {
        buf[ n++ ] = '0';
    }
    while ( n > 0 )
    {
        out.push_back( buf[ --n ] );
    }
}

inline void appendI64( std::string& out, int64_t value )
{
    if ( value < 0 )
    {
        out.push_back( '-' );
        appendU64( out, static_cast<uint64_t>( -( value + 1 ) ) + 1 );
    }
    else
    {
        appendU64( out, static_cast<uint64_t>( value ) );
    }
}

//==========================================================================
// 秒级时间缓存
//==========================================================================

struct ThreadScratch
{
    std::string line;
    std::vector<ColorRange> ranges;
    std::vector<size_t> openStack;
    std::vector<ColorRange> merged;

    bool hasSec     = false;
    int64_t lastSec = 0;
    std::tm tm {};
    char secPrefix[ 24 ] = { 0 };  // "YYYY-MM-DD HH:MM:SS"
    size_t secPrefixLen  = 0;

    int subSeconds = 0;  // 0..999999 微秒余数
};

ThreadScratch& scratch()
{
    thread_local ThreadScratch s;
    return s;
}

void ensureTime( ThreadScratch& s, const TimePoint& tp )
{
    const auto us     = std::chrono::duration_cast<std::chrono::microseconds>(
                            tp.time_since_epoch() )
                            .count();
    const int64_t sec = us / 1000000;
    int64_t rem       = us % 1000000;
    if ( rem < 0 )
    {
        rem += 1000000;
    }
    s.subSeconds = static_cast<int>( rem );

    if ( s.hasSec && s.lastSec == sec )
    {
        return;
    }

    s.lastSec           = sec;
    s.hasSec            = true;
    const std::time_t t = static_cast<std::time_t>( sec );
#ifdef _WIN32
    localtime_s( &s.tm, &t );
#else
    localtime_r( &t, &s.tm );
#endif
    std::string tmp;
    tmp.reserve( 24 );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_year + 1900 ), 4 );
    tmp.push_back( '-' );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_mon + 1 ), 2 );
    tmp.push_back( '-' );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_mday ), 2 );
    tmp.push_back( ' ' );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_hour ), 2 );
    tmp.push_back( ':' );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_min ), 2 );
    tmp.push_back( ':' );
    appendU64Fixed( tmp, static_cast<uint64_t>( s.tm.tm_sec ), 2 );
    s.secPrefixLen = std::min( tmp.size(), sizeof( s.secPrefix ) - 1 );
    std::memcpy( s.secPrefix, tmp.data(), s.secPrefixLen );
    s.secPrefix[ s.secPrefixLen ] = '\0';
}

//==========================================================================
// 默认格式渲染（与历史版本逐字节一致，唯一差别仅来自颜色表）
//==========================================================================

void formatDefault( const RecordView& r,
                    std::string& line,
                    std::vector<ColorRange>& ranges )
{
    ThreadScratch& s = scratch();
    ensureTime( s, r.time_point );

    line.clear();
    ranges.clear();

    line.reserve( s.secPrefixLen + 96 + r.text_len );
    line.push_back( ' ' );
    // [时间戳:微秒]
    line.push_back( '[' );
    line.append( s.secPrefix, s.secPrefixLen );
    line.push_back( ':' );
    appendU64Fixed( line, static_cast<uint64_t>( s.subSeconds ), 6 );
    line.push_back( ']' );
    // [类别]
    line.push_back( '[' );
    if ( auto st = logState( detail::runtimeLogAllowed() ) )
    {
        auto category = std::atomic_load( &st->category );
        if ( category )
        {
            line.append( *category );
        }
    }
    line.push_back( ']' );
    // [模块]
    line.push_back( '[' );
    if ( r.model != nullptr )
    {
        line.append( r.model );
    }
    line.push_back( ']' );
    // [级别字符]
    line.push_back( '[' );
    line.push_back( levelStr( r.level ) );
    line.push_back( ']' );
    // [线程 ID]
    line.push_back( '[' );
    appendI64( line, r.tid );
    line.push_back( ']' );
    // [文件:行]
    line.push_back( '[' );
    line.append( baseName( r.file ) );
    line.push_back( ':' );
    appendU64( line, r.line );
    line.push_back( ']' );
    // [函数]:
    line.push_back( '[' );
    if ( r.func != nullptr )
    {
        line.append( r.func );
    }
    line.append( "]:" );

    const size_t headEnd = line.size();
    // 头部着色区间（控制台生效，文件忽略）
    ranges.push_back( ColorRange { 0, headEnd } );

    if ( r.text != nullptr && r.text_len > 0 )
    {
        line.append( r.text, r.text_len );
    }
    line.push_back( '\n' );
}

//==========================================================================
// pattern 编译与渲染
//==========================================================================

struct PatternFragment
{
    bool literal = false;
    std::string text;
    char code = 0;
};

struct PatternData
{
    std::vector<PatternFragment> frags;
};

std::vector<PatternFragment> compilePattern( const std::string& pattern )
{
    std::vector<PatternFragment> frags;
    std::string lit;

    auto flushLit = [ & ]()
    {
        if ( !lit.empty() )
        {
            frags.push_back( PatternFragment { true, std::move( lit ), 0 } );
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
                frags.push_back(
                    PatternFragment { false, std::string(), code } );
                break;
            default :
                if ( !g_unknownPlaceholderWarned.exchange(
                         true, std::memory_order_relaxed ) )
                {
                    yyError(
                        "debug_log: 未知 pattern 占位符 '%%%c'，按原样输出",
                        code );
                }
                lit.push_back( '%' );
                lit.push_back( code );
                break;
        }
    }
    flushLit();
    return frags;
}

void formatPattern( const RecordView& r,
                    std::string& line,
                    std::vector<ColorRange>& ranges )
{
    ThreadScratch& s = scratch();
    ensureTime( s, r.time_point );

    line.clear();
    ranges.clear();
    s.openStack.clear();

    auto st   = logState( false );
    auto data = st ? std::atomic_load( &st->pattern )
                   : std::shared_ptr<const PatternData> {};
    if ( data == nullptr )
    {
        formatDefault( r, line, ranges );
        return;
    }

    for ( const auto& f : data->frags )
    {
        if ( f.literal )
        {
            line.append( f.text );
            continue;
        }
        switch ( f.code )
        {
            case 'Y' :
                appendU64Fixed(
                    line, static_cast<uint64_t>( s.tm.tm_year + 1900 ), 4 );
                break;
            case 'm' :
                appendU64Fixed(
                    line, static_cast<uint64_t>( s.tm.tm_mon + 1 ), 2 );
                break;
            case 'd' :
                appendU64Fixed(
                    line, static_cast<uint64_t>( s.tm.tm_mday ), 2 );
                break;
            case 'H' :
                appendU64Fixed(
                    line, static_cast<uint64_t>( s.tm.tm_hour ), 2 );
                break;
            case 'M' :
                appendU64Fixed( line, static_cast<uint64_t>( s.tm.tm_min ), 2 );
                break;
            case 'S' :
                appendU64Fixed( line, static_cast<uint64_t>( s.tm.tm_sec ), 2 );
                break;
            case 'e' :
                appendU64Fixed(
                    line, static_cast<uint64_t>( s.subSeconds / 1000 ), 3 );
                break;
            case 'l' :
                line.append( levelName( r.level ) );
                break;
            case 'L' :
                line.push_back( levelStr( r.level ) );
                break;
            case 't' :
                appendI64( line, r.tid );
                break;
            case 'n' :
                if ( r.model != nullptr )
                {
                    line.append( r.model );
                }
                break;
            case 's' :
                line.append( baseName( r.file ) );
                break;
            case '#' :
                appendU64( line, r.line );
                break;
            case '!' :
                if ( r.func != nullptr )
                {
                    line.append( r.func );
                }
                break;
            case 'v' :
                if ( r.text != nullptr && r.text_len > 0 )
                {
                    line.append( r.text, r.text_len );
                }
                break;
            case '^' :
                s.openStack.push_back( line.size() );
                break;
            case '$' :
                if ( !s.openStack.empty() )
                {
                    const size_t b = s.openStack.back();
                    s.openStack.pop_back();
                    if ( line.size() > b )
                    {
                        ranges.push_back( ColorRange { b, line.size() } );
                    }
                }
                break;
            default :
                break;
        }
    }

    if ( line.empty() || line.back() != '\n' )
    {
        line.push_back( '\n' );
    }
}

//==========================================================================
// 输出函数（控制台 / 文件 / 用户回调及其组合）
//==========================================================================

void writeConsoleLine( const RecordView& r,
                       const std::string& line,
                       const ColorRange* ranges,
                       size_t rangeCount )
{
    if ( ranges == nullptr || rangeCount == 0 )
    {
        if ( !line.empty() )
        {
            std::fwrite( line.data(), 1, line.size(), stdout );
        }
        return;
    }

    ThreadScratch& s = scratch();
    s.merged.clear();
    s.merged.reserve( rangeCount );
    for ( size_t i = 0; i < rangeCount; ++i )
    {
        size_t b = std::min( ranges[ i ].begin, line.size() );
        size_t e = std::min( ranges[ i ].end, line.size() );
        if ( e > b )
        {
            s.merged.push_back( ColorRange { b, e } );
        }
    }
    if ( s.merged.empty() )
    {
        if ( !line.empty() )
        {
            std::fwrite( line.data(), 1, line.size(), stdout );
        }
        return;
    }

    std::sort( s.merged.begin(),
               s.merged.end(),
               []( const ColorRange& a, const ColorRange& b )
               { return a.begin < b.begin; } );

    // 合并重叠/相邻区间
    size_t w = 0;
    for ( size_t i = 0; i < s.merged.size(); ++i )
    {
        if ( w > 0 && s.merged[ i ].begin <= s.merged[ w - 1 ].end )
        {
            s.merged[ w - 1 ].end =
                std::max( s.merged[ w - 1 ].end, s.merged[ i ].end );
        }
        else
        {
            s.merged[ w++ ] = s.merged[ i ];
        }
    }
    s.merged.resize( w );

    const char* color   = colorCodeFor( r.level );
    const bool hasColor = color[ 0 ] != '\0';
    size_t pos          = 0;
    for ( const auto& rng : s.merged )
    {
        if ( rng.begin > pos )
        {
            std::fwrite( line.data() + pos, 1, rng.begin - pos, stdout );
        }
        if ( hasColor )
        {
            std::fputs( color, stdout );
        }
        std::fwrite( line.data() + rng.begin, 1, rng.end - rng.begin, stdout );
        if ( hasColor )
        {
            std::fputs( RESET, stdout );
        }
        pos = rng.end;
    }
    if ( pos < line.size() )
    {
        std::fwrite( line.data() + pos, 1, line.size() - pos, stdout );
    }
}

#ifndef YY_LOG_NO_FILE_SAVE
std::shared_ptr<LogSaveCtrl> fileSaveCtrl( bool create );
#endif

void writeFileLine( const std::string& line )
{
#ifndef YY_LOG_NO_FILE_SAVE
    if ( auto ctrl = fileSaveCtrl( true ) )
    {
        ctrl->saveMessage( line.data(), line.size() );
    }
#else
    (void)line;
#endif
}

void writeUserCallback( const RecordView& r )
{
    auto st = logState( false );
    auto holder =
        st ? std::atomic_load( &st->handle )
           : std::shared_ptr<const UserMessageHandler> {};
    if ( !holder || !( *holder ) )
    {
        return;
    }
    try
    {
        auto data        = std::make_shared<OutputData>();
        data->time_point = r.time_point;
        data->tid        = r.tid;
        data->context =
            MessageLogContext { r.model, r.file, r.func, r.level, r.line };
        if ( r.text != nullptr && r.text_len > 0 )
        {
            data->user_str.assign( r.text, r.text_len );
        }
        data->user_str.push_back( '\n' );
        ( *holder )( data );
    }
    catch ( ... )
    {
        // 用户回调异常不得影响业务
    }
}

// 输出目标组合特化（由 setOutType 选择，热路径无位运算分支）
void writeOutNone( const RecordView&,
                   const std::string&,
                   const ColorRange*,
                   size_t )
{
}

void writeOutConsole( const RecordView& r,
                      const std::string& line,
                      const ColorRange* ranges,
                      size_t n )
{
    writeConsoleLine( r, line, ranges, n );
}

void writeOutFile( const RecordView&,
                   const std::string& line,
                   const ColorRange*,
                   size_t )
{
    writeFileLine( line );
}

void writeOutUser( const RecordView& r,
                   const std::string&,
                   const ColorRange*,
                   size_t )
{
    writeUserCallback( r );
}

void writeOutConsoleFile( const RecordView& r,
                          const std::string& line,
                          const ColorRange* ranges,
                          size_t n )
{
    writeConsoleLine( r, line, ranges, n );
    writeFileLine( line );
}

void writeOutConsoleUser( const RecordView& r,
                          const std::string& line,
                          const ColorRange* ranges,
                          size_t n )
{
    writeConsoleLine( r, line, ranges, n );
    writeUserCallback( r );
}

void writeOutFileUser( const RecordView& r,
                       const std::string& line,
                       const ColorRange*,
                       size_t )
{
    writeFileLine( line );
    writeUserCallback( r );
}

void writeOutAll( const RecordView& r,
                  const std::string& line,
                  const ColorRange* ranges,
                  size_t n )
{
    writeConsoleLine( r, line, ranges, n );
    writeFileLine( line );
    writeUserCallback( r );
}

WriterFn selectWriter( OutType type )
{
    switch ( static_cast<uint8_t>( type ) )
    {
        case Out_Console :
            return &writeOutConsole;
        case Out_File :
            return &writeOutFile;
        case Out_User :
            return &writeOutUser;
        case Out_ConsoleAndFile :
            return &writeOutConsoleFile;
        case ( Out_Console | Out_User ) :
            return &writeOutConsoleUser;
        case ( Out_File | Out_User ) :
            return &writeOutFileUser;
        case Out_All :
            return &writeOutAll;
        default :
            return &writeOutNone;
    }
}

//==========================================================================
// 单条记录处理（同步/异步 worker 共用）
//==========================================================================

void processRecord( const RecordView& r )
{
    try
    {
        ThreadScratch& s = scratch();
        FormatFn fmt     = g_format_fn.load( std::memory_order_acquire );
        if ( fmt == nullptr )
        {
            fmt = &formatDefault;
        }
        fmt( r, s.line, s.ranges );

        WriterFn writer = g_write_fn.load( std::memory_order_acquire );
        if ( writer == nullptr )
        {
            writer = &writeOutConsole;
        }
        writer( r, s.line, s.ranges.data(), s.ranges.size() );
    }
    catch ( ... )
    {
        // 日志失败绝不能传播到业务线程
    }
}

//==========================================================================
// 预分配环形异步队列
//==========================================================================

struct QueueSlot
{
    uint32_t level    = 0;
    const char* model = nullptr;
    const char* file  = nullptr;
    const char* func  = nullptr;
    uint32_t line     = 0;
    int64_t tid       = 0;
    TimePoint time_point {};
    std::string text;
};

RecordView makeView( const QueueSlot& slot )
{
    RecordView v;
    v.level      = slot.level;
    v.model      = slot.model;
    v.file       = slot.file;
    v.func       = slot.func;
    v.line       = slot.line;
    v.tid        = slot.tid;
    v.time_point = slot.time_point;
    v.text       = slot.text.data();
    v.text_len   = slot.text.size();
    return v;
}

class AsyncQueue
{
public:
    explicit AsyncQueue( size_t capacity )
        : capacity_( capacity > 0 ? capacity : 1 )
        , slots_( capacity_ )
        , batch_( std::min( capacity_, kAsyncBatchSize ) )
    {
        worker_ = std::thread( [ this ]() { workerLoop(); } );
    }

    ~AsyncQueue() { stopAndJoin(); }

    bool push( const RecordView& v )
    {
        std::unique_lock<std::mutex> lk( mutex_ );
        cv_space_.wait( lk, [ this ]() {
            return count_ < capacity_ || stopping_;
        } );
        if ( stopping_ )
        {
            return false;
        }

        QueueSlot& slot = slots_[ tail_ ];
        slot.level      = v.level;
        slot.model      = v.model;
        slot.file       = v.file;
        slot.func       = v.func;
        slot.line       = v.line;
        slot.tid        = v.tid;
        slot.time_point = v.time_point;
        slot.text.assign( v.text != nullptr ? v.text : "",
                          v.text != nullptr ? v.text_len : 0 );
        tail_ = ( tail_ + 1 ) % capacity_;
        ++count_;
        lk.unlock();
        cv_not_empty_.notify_one();
        return true;
    }

    void flush()
    {
        if ( isWorkerThread() )
        {
            return;
        }
        std::unique_lock<std::mutex> lk( mutex_ );
        cv_done_.wait( lk, [ this ]() {
            return ( count_ == 0 && !processing_ ) || stopping_;
        } );
    }

    bool stopAndJoin()
    {
        {
            std::lock_guard<std::mutex> lk( mutex_ );
            stopping_ = true;
        }
        cv_not_empty_.notify_all();
        cv_space_.notify_all();
        cv_done_.notify_all();

        std::lock_guard<std::mutex> joinLk( join_mutex_ );
        if ( !worker_.joinable() )
        {
            return true;
        }
        if ( isWorkerThread() )
        {
            // 日志工作线程不能 join 自身；后续普通停机线程负责最终 join。
            return false;
        }
        worker_.join();
        return true;
    }

    bool isWorkerThread() const
    {
        const auto id = workerThreadId_.load( std::memory_order_acquire );
        return id != 0 && id == yy::compat::currentThreadId();
    }

private:
    void workerLoop()
    {
        workerThreadId_.store( yy::compat::currentThreadId(),
                               std::memory_order_release );
        for ( ;; )
        {
            size_t n = 0;
            {
                std::unique_lock<std::mutex> lk( mutex_ );
                cv_not_empty_.wait( lk, [ this ]() {
                    return count_ > 0 || stopping_;
                } );
                if ( count_ == 0 && stopping_ )
                {
                    processing_ = false;
                    lk.unlock();
                    cv_space_.notify_all();
                    cv_done_.notify_all();
                    break;
                }
                processing_ = true;
                while ( count_ > 0 && n < batch_.size() )
                {
                    QueueSlot& slot   = slots_[ head_ ];
                    batch_[ n ].level = slot.level;
                    batch_[ n ].model = slot.model;
                    batch_[ n ].file  = slot.file;
                    batch_[ n ].func  = slot.func;
                    batch_[ n ].line  = slot.line;
                    batch_[ n ].tid   = slot.tid;
                    batch_[ n ].time_point = slot.time_point;
                    batch_[ n ].text.swap( slot.text );
                    head_ = ( head_ + 1 ) % capacity_;
                    --count_;
                    ++n;
                }
            }
            cv_space_.notify_all();

            for ( size_t i = 0; i < n; ++i )
            {
                try
                {
                    processRecord( makeView( batch_[ i ] ) );
                }
                catch ( ... )
                {
                }
            }

            {
                std::lock_guard<std::mutex> lk( mutex_ );
                for ( size_t i = 0; i < n; ++i )
                {
                    batch_[ i ].text.clear();
                }
                processing_ = false;
            }
            cv_done_.notify_all();
        }
        workerThreadId_.store( 0, std::memory_order_release );
    }

    size_t capacity_ { 0 };
    std::vector<QueueSlot> slots_;
    std::vector<QueueSlot> batch_;
    size_t head_ { 0 };
    size_t tail_ { 0 };
    size_t count_ { 0 };
    bool processing_ { false };
    bool stopping_ { false };
    std::mutex mutex_;
    std::mutex join_mutex_;
    std::condition_variable cv_not_empty_;
    std::condition_variable cv_space_;
    std::condition_variable cv_done_;
    std::thread worker_;
    mutable std::atomic<int64_t> workerThreadId_ { 0 };
};

std::shared_ptr<LogRuntimeState> logState( bool create )
{
    std::lock_guard<std::mutex> lock( detail::runtimeResourceMutex() );
    auto& slot = detail::runtimeLogSlot();
    if ( !slot )
    {
        if ( !create || !detail::runtimeLogAllowed() )
        {
            return nullptr;
        }
        slot = std::make_shared<LogRuntimeState>();
    }
    return std::static_pointer_cast<LogRuntimeState>( slot );
}

std::shared_ptr<AsyncQueue> asyncQueue( bool create )
{
    auto st = logState( create );
    if ( !st )
    {
        return nullptr;
    }
    auto q = std::atomic_load( &st->async_queue );
    if ( q || !create )
    {
        return q;
    }

    std::lock_guard<std::mutex> lk( st->create_mutex );
    if ( st->stopping.load( std::memory_order_acquire )
         || !detail::runtimeLogAllowed() )
    {
        return std::atomic_load( &st->async_queue );
    }
    q = std::atomic_load( &st->async_queue );
    if ( !q )
    {
        q = std::make_shared<AsyncQueue>( kAsyncQueueCapacity );
        std::atomic_store( &st->async_queue, q );
    }
    return q;
}

#ifndef YY_LOG_NO_FILE_SAVE
std::shared_ptr<LogSaveCtrl> fileSaveCtrl( bool create )
{
    auto st = logState( create );
    if ( !st )
    {
        return nullptr;
    }
    auto ctrl = std::atomic_load( &st->log_save );
    if ( ctrl || !create )
    {
        return ctrl;
    }

    std::lock_guard<std::mutex> lk( st->create_mutex );
    if ( st->stopping.load( std::memory_order_acquire )
         || !detail::runtimeLogAllowed() )
    {
        return nullptr;
    }
    ctrl = std::atomic_load( &st->log_save );
    if ( !ctrl )
    {
        ctrl = std::make_shared<LogSaveCtrl>();
        std::atomic_store( &st->log_save, ctrl );
    }
    return ctrl;
}
#endif

void LogRuntimeState::shutdown()
{
    bool expected = false;
    if ( !stopping.compare_exchange_strong( expected, true ) )
    {
        return;
    }
    if ( auto q = std::atomic_load( &async_queue ) )
    {
        q->stopAndJoin();
    }
    std::atomic_store( &async_queue, std::shared_ptr<AsyncQueue> {} );
#ifndef YY_LOG_NO_FILE_SAVE
    if ( auto ctrl = std::atomic_load( &log_save ) )
    {
        ctrl->flush();
    }
    std::atomic_store( &log_save, std::shared_ptr<LogSaveCtrl> {} );
#endif
    std::atomic_store( &handle, std::shared_ptr<const UserMessageHandler> {} );
    std::atomic_store( &pattern, std::shared_ptr<const PatternData> {} );
}

void flushAsyncQueue()
{
    if ( auto q = asyncQueue( false ) )
    {
        q->flush();
    }
}

void submitAsync( const RecordView& v )
{
    if ( auto q = asyncQueue( true ) )
    {
        // 后台线程自身再次打日志（如用户回调内）时直接同步处理，避免满队列自锁。
        if ( q->isWorkerThread() )
        {
            processRecord( v );
            return;
        }
        q->push( v );
    }
}

// 同步提交：直接在当前线程处理
void submitSync( const RecordView& v )
{
    processRecord( v );
}

//==========================================================================
// 记录提交与时间戳采样
//==========================================================================

void commitRecord( const RecordView& v )
{
    if ( !YMessageLoggerCtrl::isEnabled( v.level ) )
    {
        return;
    }
    if ( !detail::runtimeLogAllowed() )
    {
        // 正常停机后的晚到错误日志：只写 stderr，不触碰已释放队列/文件状态。
        if ( v.level >= Level_Fatal && v.level <= Level_Error )
        {
            if ( v.text != nullptr && v.text_len > 0 )
            {
                std::fwrite( v.text, 1, v.text_len, stderr );
            }
            std::fputc( '\n', stderr );
        }
        return;
    }
    try
    {
        SubmitFn submit = g_submit_fn.load( std::memory_order_acquire );
        if ( submit == nullptr )
        {
            submit = &submitAsync;
        }
        submit( v );
    }
    catch ( ... )
    {
    }
}

TimePoint nowTimePoint()
{
    return std::chrono::system_clock::now();
}

}  // namespace

namespace detail {

void shutdownLogSystemServices()
{
    std::shared_ptr<LogRuntimeState> state;
    {
        std::lock_guard<std::mutex> lock( runtimeResourceMutex() );
        state = std::static_pointer_cast<LogRuntimeState>( runtimeLogSlot() );
    }
    if ( !state )
    {
        runtimeSetLogAllowed( false );
        return;
    }

    // 保持槽位和 log_allowed 可用（若此前未被信号模式关闭），让 worker 排空已有记录时仍能读到
    // category/pattern/handle/log_save；外部新投递会被 state->stopping 拦截。
    state->shutdown();
    runtimeSetLogAllowed( false );

    {
        std::lock_guard<std::mutex> lock( runtimeResourceMutex() );
        if ( runtimeLogSlot() == state )
        {
            runtimeLogSlot().reset();
        }
    }
}

bool isInternalLogWorkerThread() noexcept
{
    try
    {
        auto state = logState( false );
        if ( !state )
        {
            return false;
        }
        auto q = std::atomic_load( &state->async_queue );
        return q && q->isWorkerThread();
    }
    catch ( ... )
    {
        return false;
    }
}

}  // namespace detail

//==========================================================================
// YDebug 实现
//==========================================================================

YDebug::YDebug() noexcept
{
    _data   = _small;
    _cap    = sizeof( _small );
    _len    = 0;
    _active = false;
}

YDebug::YDebug( uint32_t level,
                const char* file,
                uint32_t line,
                const char* function,
                const char* name )
{
    _data    = _small;
    _cap     = sizeof( _small );
    _len     = 0;
    _context = MessageLogContext { name, file, function, level, line };
    _active  = YMessageLoggerCtrl::isEnabled( level );
    if ( _active )
    {
        _time_point = nowTimePoint();
        _tid        = getTid();
    }
}

YDebug::~YDebug()
{
    try
    {
        if ( _active )
        {
            RecordView v;
            v.level      = _context.level;
            v.model      = _context.model;
            v.file       = _context.file;
            v.func       = _context.function;
            v.line       = _context.line;
            v.tid        = _tid;
            v.time_point = _time_point;
            v.text       = _data;
            v.text_len   = _len;
            commitRecord( v );
        }
    }
    catch ( ... )
    {
    }
    if ( _data != nullptr && _data != _small )
    {
        delete[] _data;
    }
}

void YDebug::grow( size_t need )
{
    if ( _len + need <= _cap )
    {
        return;
    }
    size_t newCap = _cap * 2;
    while ( newCap < _len + need )
    {
        newCap *= 2;
    }
    char* newBuf = new char[ newCap ];
    if ( _len > 0 )
    {
        std::memcpy( newBuf, _data, _len );
    }
    if ( _data != _small )
    {
        delete[] _data;
    }
    _data = newBuf;
    _cap  = newCap;
}

void YDebug::appendRaw( const char* data, size_t len )
{
    if ( !_active || data == nullptr || len == 0 )
    {
        return;
    }
    grow( len );
    std::memcpy( _data + _len, data, len );
    _len += len;
}

YDebug& YDebug::write( const char* data, size_t len )
{
    appendRaw( data, len );
    return *this;
}

void YDebug::appendUnsigned( unsigned long long value )
{
    char buf[ 24 ];
    int n = 0;
    do
    {
        buf[ n++ ] = static_cast<char>( '0' + ( value % 10 ) );
        value /= 10;
    }
    while ( value != 0 );
    char out[ 24 ];
    for ( int i = 0; i < n; ++i )
    {
        out[ i ] = buf[ n - 1 - i ];
    }
    appendRaw( out, static_cast<size_t>( n ) );
}

void YDebug::appendSigned( long long value )
{
    if ( value < 0 )
    {
        appendRaw( "-", 1 );
        appendUnsigned( static_cast<unsigned long long>( -( value + 1 ) )
                        + 1ULL );
    }
    else
    {
        appendUnsigned( static_cast<unsigned long long>( value ) );
    }
}

YDebug& YDebug::operator<<( bool value )
{
    if ( _active )
    {
        appendRaw( value ? "true" : "false", value ? 4 : 5 );
    }
    return *this;
}

YDebug& YDebug::operator<<( char value )
{
    if ( _active )
    {
        appendRaw( &value, 1 );
    }
    return *this;
}

YDebug& YDebug::operator<<( signed char value )
{
    return ( *this ) << static_cast<int>( value );
}

YDebug& YDebug::operator<<( unsigned char value )
{
    return ( *this ) << static_cast<unsigned int>( value );
}

YDebug& YDebug::operator<<( short value )
{
    return ( *this ) << static_cast<int>( value );
}

YDebug& YDebug::operator<<( unsigned short value )
{
    return ( *this ) << static_cast<unsigned int>( value );
}

YDebug& YDebug::operator<<( int value )
{
    if ( _active )
    {
        appendSigned( value );
    }
    return *this;
}

YDebug& YDebug::operator<<( unsigned int value )
{
    if ( _active )
    {
        appendUnsigned( value );
    }
    return *this;
}

YDebug& YDebug::operator<<( long value )
{
    return ( *this ) << static_cast<long long>( value );
}

YDebug& YDebug::operator<<( unsigned long value )
{
    return ( *this ) << static_cast<unsigned long long>( value );
}

YDebug& YDebug::operator<<( long long value )
{
    if ( _active )
    {
        appendSigned( value );
    }
    return *this;
}

YDebug& YDebug::operator<<( unsigned long long value )
{
    if ( _active )
    {
        appendUnsigned( value );
    }
    return *this;
}

YDebug& YDebug::operator<<( float value )
{
    return ( *this ) << static_cast<double>( value );
}

YDebug& YDebug::operator<<( double value )
{
    if ( _active )
    {
        char buf[ 64 ];
        int n = std::snprintf( buf, sizeof( buf ), "%g", value );
        if ( n > 0 )
        {
            appendRaw( buf, static_cast<size_t>( std::min<int>( n, 63 ) ) );
        }
    }
    return *this;
}

YDebug& YDebug::operator<<( long double value )
{
    if ( _active )
    {
        char buf[ 96 ];
        int n = std::snprintf( buf, sizeof( buf ), "%Lg", value );
        if ( n > 0 )
        {
            appendRaw( buf, static_cast<size_t>( std::min<int>( n, 95 ) ) );
        }
    }
    return *this;
}

YDebug& YDebug::operator<<( const char* value )
{
    if ( _active && value != nullptr )
    {
        appendRaw( value, std::strlen( value ) );
    }
    return *this;
}

YDebug& YDebug::operator<<( char* value )
{
    return ( *this ) << static_cast<const char*>( value );
}

YDebug& YDebug::operator<<( const std::string& value )
{
    if ( _active )
    {
        appendRaw( value.data(), value.size() );
    }
    return *this;
}

YDebug& YDebug::operator<<( std::string_view value )
{
    if ( _active )
    {
        appendRaw( value.data(), value.size() );
    }
    return *this;
}

YDebug& YDebug::operator<<( const void* value )
{
    if ( _active )
    {
        appendRaw( "0x", 2 );
        const uintptr_t p = reinterpret_cast<uintptr_t>( value );
        char buf[ 2 * sizeof( uintptr_t ) + 1 ];
        int n = std::snprintf(
            buf, sizeof( buf ), "%llx", static_cast<unsigned long long>( p ) );
        if ( n > 0 )
        {
            appendRaw( buf, static_cast<size_t>( n ) );
        }
    }
    return *this;
}

YDebug& YDebug::operator<<( std::nullptr_t )
{
    if ( _active )
    {
        appendRaw( "nullptr", 7 );
    }
    return *this;
}

//==========================================================================
// YMessageLogger 实现
//==========================================================================

void YMessageLogger::output( const char* format, ... ) const
{
    if ( !YMessageLoggerCtrl::isEnabled( _context.level ) )
    {
        return;
    }
    try
    {
        TimePoint tp      = nowTimePoint();
        const int64_t tid = getTid();

        const char* fmt = ( format != nullptr ) ? format : "";
        char stackBuf[ 1024 ];
        va_list args;
        va_start( args, format );
        const int needed =
            std::vsnprintf( stackBuf, sizeof( stackBuf ), fmt, args );
        va_end( args );
        if ( needed < 0 )
        {
            return;
        }

        const char* text = stackBuf;
        size_t textLen   = 0;
        thread_local std::string tlDynamic;
        if ( static_cast<size_t>( needed ) < sizeof( stackBuf ) )
        {
            textLen = static_cast<size_t>( needed );
        }
        else
        {
            tlDynamic.resize( static_cast<size_t>( needed ) + 1 );
            va_list args2;
            va_start( args2, format );
            std::vsnprintf( tlDynamic.data(), tlDynamic.size(), fmt, args2 );
            va_end( args2 );
            text    = tlDynamic.data();
            textLen = static_cast<size_t>( needed );
        }

        RecordView v;
        v.level      = _context.level;
        v.model      = _context.model;
        v.file       = _context.file;
        v.func       = _context.function;
        v.line       = _context.line;
        v.tid        = tid;
        v.time_point = tp;
        v.text       = text;
        v.text_len   = textLen;
        commitRecord( v );
    }
    catch ( ... )
    {
    }
}

YDebug YMessageLogger::output() const
{
    return YDebug( _context.level,
                   _context.file,
                   _context.line,
                   _context.function,
                   _context.model );
}

YDebug YMessageLogger::stream() const
{
    return YDebug( _context.level,
                   _context.file,
                   _context.line,
                   _context.function,
                   _context.model );
}

YDebug YMessageLogger::noDebug() const
{
    return YDebug();
}

//==========================================================================
// YMessageLoggerCtrl 实现
//==========================================================================

void YMessageLoggerCtrl::setOutType( OutType type )
{
    // 输出类型只切换写函数指针；文件刷盘由日志自身的运行时停机负责，
    // 不再向 CrashExit 注册临时 yyFatal 任务。
    g_outtype.store( static_cast<uint8_t>( type ), std::memory_order_release );
    g_write_fn.store( selectWriter( type ), std::memory_order_release );
    if ( ( type & Out_File ) == 0 )
    {
        flush();
    }
}

bool YMessageLoggerCtrl::setPattern( const std::string& pattern )
{
    std::shared_ptr<const PatternData> next;
    if ( !pattern.empty() )
    {
        std::vector<PatternFragment> frags = compilePattern( pattern );
        if ( !frags.empty() )
        {
            auto data     = std::make_shared<PatternData>();
            data->frags   = std::move( frags );
            next          = std::move( data );
        }
    }

    if ( auto st = logState( true ) )
    {
        std::atomic_store( &st->pattern, next );
    }
    g_format_fn.store( next ? &formatPattern : &formatDefault,
                       std::memory_order_release );
    return true;
}

void YMessageLoggerCtrl::setGlobalCategory( const char* category )
{
    if ( category != nullptr && std::strlen( category ) > 1 )
    {
        if ( auto st = logState( true ) )
        {
            std::shared_ptr<const std::string> next =
                std::make_shared<const std::string>( category );
            std::atomic_store( &st->category, next );
        }
    }
}

void YMessageLoggerCtrl::setLevel( MsgLevel level )
{
    g_level.store( static_cast<uint8_t>( level ), std::memory_order_release );
    EnabledTable& t          = enabledTable();
    const uint32_t threshold = static_cast<uint32_t>( level );
    for ( uint32_t i = 0; i <= Level_All; ++i )
    {
        const bool on =
            ( i >= Level_Fatal && i <= kLastMsgLevel && i <= threshold );
        t.enabled[ i ].store( on, std::memory_order_release );
    }
}

bool YMessageLoggerCtrl::isEnabled( uint32_t level ) noexcept
{
    if ( level > kLastMsgLevel )
    {
        return false;
    }
    return enabledTable().enabled[ level ].load( std::memory_order_acquire );
}

void YMessageLoggerCtrl::setMsgLogCfg( MsgLogCfg& cfg )
{
#ifndef YY_LOG_NO_FILE_SAVE
    if ( auto ctrl = fileSaveCtrl( true ) )
    {
        ctrl->setLogCfg( cfg );
        ctrl->init();
    }
#else
    (void)cfg;
#endif
}

void YMessageLoggerCtrl::flush()
{
    flushAsyncQueue();
#ifndef YY_LOG_NO_FILE_SAVE
    if ( auto ctrl = fileSaveCtrl( false ) )
    {
        ctrl->flush();
    }
#endif
}

std::string YMessageLoggerCtrl::getLastFileLogError()
{
#ifndef YY_LOG_NO_FILE_SAVE
    if ( auto ctrl = fileSaveCtrl( false ) )
    {
        return ctrl->getLastError();
    }
    return std::string();
#else
    return std::string();
#endif
}

void YMessageLoggerCtrl::setSyncType()
{
    flushAsyncQueue();
    g_submit_fn.store( &submitSync, std::memory_order_release );
}

void YMessageLoggerCtrl::setUserMessageHandler( UserMessageHandler handle )
{
    std::shared_ptr<const UserMessageHandler> next;
    if ( handle )
    {
        next = std::make_shared<const UserMessageHandler>( std::move( handle ) );
    }
    if ( auto st = logState( true ) )
    {
        std::atomic_store( &st->handle, std::move( next ) );
    }
}

// 进程启动即建立默认函数指针配置（仅静态基础配置，不创建线程/文件）
namespace {
struct StaticInitializer
{
    StaticInitializer()
    {
        g_format_fn.store( &formatDefault, std::memory_order_relaxed );
        g_write_fn.store( selectWriter( Out_Console ),
                          std::memory_order_relaxed );
        g_submit_fn.store( &submitAsync, std::memory_order_relaxed );
    }
};

StaticInitializer g_staticInitializer;
}  // namespace

}  // namespace yy
