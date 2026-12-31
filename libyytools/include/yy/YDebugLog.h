/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   分级日志模块：控制台 / 文件 / 用户自定义处理器三路输出
 *          提供 MsgLevel 级别枚举与 OutType 输出目标配置，
 *          通过 YMessageLoggerCtrl 全局配置日志级别、输出目标、
 *          文件命名与滚动策略；业务侧用 yyFatal / yyError / yyDebug
 *          等宏输出带时间、线程 ID、文件名、行号的日志，同时支持
 *          yyInfo() << ... 形式的 Qt 风格流式输出。
 * @file    YDebugLog.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * - YMessageLoggerCtrl 的全部配置接口均为**全局静态**，进程内唯一；
 *   需在首次打日志前完成配置（通常放在 main 开头）。
 * - MsgLogCfg::name_type 为 Name_Fixed 时，
 *   setChangeFileType / setMaxFileSize / setMaxFilesNum 不生效。
 * - Out_User 依赖 setUserMessageHandler 注册的回调；未注册时该路输出为空操作。
 * - yyDebug 在未定义 DEBUG 宏时被编译为 No_DEBUG_MACRO（空操作），
 *   也可通过定义 No_XXX_Output 单独关闭任意级别；另支持
 *   YY_LOG_ACTIVE_LEVEL（默认 9）在编译期裁掉更高详细度级别。
 * - 日志文件输出为异步缓冲，进程异常退出前应调用 flush() 落盘。
 * - 新实现保留全部原有公开符号与默认输出格式；内部采用调用点采样时间、
 *   秒级时间缓存、预分配环形异步队列与函数指针分发表。
 * - 流式用法：yyInfo() << "x=" << x << " name=" << name;
 * - printf 用法：yyInfo("x=%d name=%s", x, name);
 ************************************************************************/
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <ostream>
#include <streambuf>
#include <string>
#include <string_view>
#include <type_traits>

#include "yy/YDateTime.h"
#include "yy/export.h"
#include "yy/global_macro.h"

#ifdef _MSC_VER
#define CHECK_PRINT( A, B )
#else
#define CHECK_PRINT( A, B ) __attribute__( ( format( printf, ( A ), ( B ) ) ) )
#endif

#ifndef FILE_BASE_NAME_
#define FILE_BASE_NAME_ __FILE__
#endif

#ifndef DEFINE_MOD_NAME
#define DEFINE_MOD_NAME "M"
#endif

// 编译期活跃级别（取 MsgLevel 数值）：默认 9（Level_All）不裁剪。
// 设为 6（Level_Info）时，yyDebug(7)/yyTrace(8) 在编译期消失；
// 显式的 No_XXX_Output / No_Any_Output 仍然优先。
#ifndef YY_LOG_ACTIVE_LEVEL
#define YY_LOG_ACTIVE_LEVEL 9
#endif

namespace yy {

/************************************************************************
 * @enum MsgLevel
 ************************************************************************/
enum MsgLevel : uint8_t
{
    Level_None = 0,  // Level_Emergency 未使用

    Level_Fatal,
    Level_Critica,
    Level_Error,
    Level_Warning,
    Level_Notice,
    Level_Info,
    Level_Debug,
    Level_Trace,

    Level_All,
};

/************************************************************************
 * @enum
 ************************************************************************/
enum OutType : uint8_t
{
    Out_Console        = 0x01,
    Out_File           = 0x02,
    Out_User           = 0x04,
    Out_ConsoleAndFile = Out_Console | Out_File,
    Out_All            = Out_Console | Out_File | Out_User,
};

/************************************************************************
 * @enum
 ************************************************************************/
enum NameType : uint8_t
{
    Name_Fixed,      /*!< 例如 install.log，文件大小无限制 */
    Name_FixedOrder, /*!< 例如 install_0.log install_1.log */
    Name_Date,       /*!< 例如 pes_20221124.log，文件大小无限制*/
    Name_DateTime,   /*!< 例如 pes_20221124_101010.log */
};

struct MsgLogCfg
{
    std::string file_path;        /*!< 日志文件路径 */
    std::string file_name_prefix; /*!< 文件名前缀字符串（空时默认进程名） */
    NameType name_type = Name_DateTime; /*!< 命名/轮转方式；Name_Fixed 时
                                         * max_file_size/max_files_num 不生效 */
    uint64_t max_file_size = 0;         /*!< 日志文件最大大小（字节）；Name_Date
                                         * 也支持当天内追加 _1/_2 分片 */
    uint32_t max_files_num = 1; /*!< 匹配当前前缀的日志文件最大保留数量 */
};

struct MessageLogContext
{
    const char* model    = nullptr;
    const char* file     = nullptr;
    const char* function = nullptr;
    uint32_t level       = 0;
    uint32_t line        = 0;
};

struct OutputData
{
    std::string user_str;
    std::string head;
    TimePoint time_point;
    int64_t tid;
    MessageLogContext context;
};

using OutputDataPtr = std::shared_ptr<OutputData>;

/************************************************************************
 * @brief   用户自定义打印重定向（支持带捕获的 lambda / 函数对象）
 ************************************************************************/
using UserMessageHandler = std::function<void( OutputDataPtr ptr )>;

/************************************************************************
 * @brief   内部格式化守护类型：流式消息会话对象（Qt QDebug 风格）
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * - 由 yyInfo() << ... 或 YMessageLogger::stream() 返回；构造时在调用点
 *   采样时间，operator<< 链式追加内容，完整表达式结束（析构）时提交。
 * - 过滤级别未启用时不分配、不追加、析构不提交。
 * - 禁止拷贝/移动，避免重复提交。
 ************************************************************************/
class YY_API YDebug
{
public:
    /************************************************************************
     * @brief   构造流式消息会话对象
     * @param   level 日志级别
     * @param   file 文件名
     * @param   line 行号
     * @param   function 函数名
     * @param   name 模块名
     * @remarks 构造时采样调用点时间；级别未启用时对象处于非激活状态
     ************************************************************************/
    YDebug( uint32_t level,
            const char* file,
            uint32_t line,
            const char* function,
            const char* name );

    /************************************************************************
     * @brief   构造非激活的空流式对象（供 noDebug 等场景使用）
     ************************************************************************/
    YDebug() noexcept;

    /************************************************************************
     * @brief   析构时提交整条流式消息
     ************************************************************************/
    ~YDebug();

    DELETE_COPY_MOVE( YDebug )

    /************************************************************************
     * @brief   追加各类值（基础类型重载，避免 ostream 路径开销）
     ************************************************************************/
    YDebug& operator<<( bool value );
    YDebug& operator<<( char value );
    YDebug& operator<<( signed char value );
    YDebug& operator<<( unsigned char value );
    YDebug& operator<<( short value );
    YDebug& operator<<( unsigned short value );
    YDebug& operator<<( int value );
    YDebug& operator<<( unsigned int value );
    YDebug& operator<<( long value );
    YDebug& operator<<( unsigned long value );
    YDebug& operator<<( long long value );
    YDebug& operator<<( unsigned long long value );
    YDebug& operator<<( float value );
    YDebug& operator<<( double value );
    YDebug& operator<<( long double value );
    YDebug& operator<<( const char* value );
    YDebug& operator<<( char* value );
    YDebug& operator<<( const std::string& value );
    YDebug& operator<<( std::string_view value );
    YDebug& operator<<( const void* value );
    YDebug& operator<<( std::nullptr_t );

    /************************************************************************
     * @brief   自定义类型：通过 operator<<(std::ostream&, T) 适配写入缓冲
     ************************************************************************/
    template <typename T,
              typename std::enable_if<
                  !std::is_arithmetic<T>::value
                      && !std::is_convertible<T, const char*>::value
                      && !std::is_same<T, std::string>::value
                      && !std::is_same<T, std::string_view>::value
                      && std::is_pointer<T>::value == false,
                  int>::type = 0>
    YDebug& operator<<( const T& value )
    {
        if ( !isActive() )
        {
            return *this;
        }
        if constexpr ( std::is_same<T, std::nullptr_t>::value )
        {
            return *this;
        }
        else
        {
            struct Buffer : std::streambuf
            {
                YDebug* owner;

                int overflow( int c ) override
                {
                    if ( c != EOF )
                    {
                        const char ch = static_cast<char>( c );
                        owner->write( &ch, 1 );
                    }
                    return c;
                }

                std::streamsize xsputn( const char* s,
                                        std::streamsize n ) override
                {
                    owner->write( s, static_cast<size_t>( n ) );
                    return n;
                }
            } buf;

            buf.owner = this;
            std::ostream os( &buf );
            os << value;
            return *this;
        }
    }

    /************************************************************************
     * @brief   当前对象是否处于激活状态
     * @return  true 表示已启用；false 表示被级别过滤
     ************************************************************************/
    bool isActive() const noexcept { return _active; }

    /************************************************************************
     * @brief   直接追加一段原始字节到消息缓冲（供反射/自定义格式化器使用）
     * @param   data 数据指针
     * @param   len  数据长度
     * @return  YDebug& 支持链式调用
     * **********************************************************************
     * @remarks 非激活状态下为空操作；不分配堆内存直到超出内联缓冲。
     ************************************************************************/
    YDebug& write( const char* data, size_t len );

private:
    void appendRaw( const char* data, size_t len );
    void appendUnsigned( unsigned long long value );
    void appendSigned( long long value );
    void grow( size_t need );

    MessageLogContext _context {};
    TimePoint _time_point {};
    int64_t _tid { 0 };
    bool _active { false };
    size_t _len { 0 };
    size_t _cap { 0 };
    char _small[ 256 ];
    char* _data { nullptr };
};

/************************************************************************
 * @brief   日志输出控制器，管理输出目标与级别
 * @date    2023-06-30 13:50
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YY_API YMessageLoggerCtrl
{
public:
    /************************************************************************
     * @brief   设置输出类型
     * @param   type
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setOutType( OutType type );

    /************************************************************************
     * @brief   设置 spdlog 风格自定义打印格式（pattern 一次性编译成片段数组）
     * @param   pattern 占位符模式串，空串表示恢复默认格式
     * @return  bool true 设置成功（保留签名兼容，pattern 按字面容错）
     * **********************************************************************
     * @remarks
     * 占位符集合（spdlog 命名，只借鉴实现方式，不引入 spdlog 依赖）：
     * - %Y %m %d %H %M %S : 日期时间（年 月 日 时 分 秒）
     * - %e : 毫秒（3 位）
     * - %l : 级别名（Fatal/Critical/Error/Warning/Notice/Info/Debug/Trace）
     * - %L : 短级别（单字符，与默认格式一致）
     * - %t : 线程 ID
     * - %n : 模块名（DEFINE_MOD_NAME）
     * - %s : 文件名    %\# : 行号    %! : 函数名
     * - %v : 消息体
     * - %^ ... %$ : 颜色区间（仅控制台输出着色，文件输出忽略标记）
     * - %% : 字面 '%'
     * 未知占位符按原样输出并只告警一次。未调用本接口时输出与历史版本
     * 逐字节一致。
     ************************************************************************/
    static bool setPattern( const std::string& pattern );

    /************************************************************************
     * @brief   设置全局类别
     * @param   category
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setGlobalCategory( const char* category );

    /************************************************************************
     * @brief   设置日志级别
     * @param   level : 高于该级别的消息不打印
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setLevel( MsgLevel level );

    /************************************************************************
     * @brief   内部快速级别判断（供日志宏门控参数求值）
     * @param   level 日志级别
     * @return  true 表示当前级别启用；false 表示被过滤
     * **********************************************************************
     * @remarks
     * 按级别索引的函数指针/标志表在 setLevel 时一次性重建，热路径无分支比较。
     ************************************************************************/
    static bool isEnabled( uint32_t level ) noexcept;

    /************************************************************************
     * @brief   设置日志配置
     * @param   cfg
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setMsgLogCfg( MsgLogCfg& cfg );

    /************************************************************************
     * @brief   刷新日志缓冲，将待写出的日志立即落盘
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void flush();

    /************************************************************************
     * @brief   获取最近一次文件日志初始化/打开失败的错误信息
     * @return  错误信息；空串表示最近一次初始化无错误
     * **********************************************************************
     * @remarks
     * - 文件日志初始化失败（路径不可创建、无权限等）不会抛异常或阻断业务，
     *   可通过本接口查询原因；关闭文件落盘构建或最近一次初始化成功时返回空串。
     ************************************************************************/
    static std::string getLastFileLogError();

    /************************************************************************
     * @brief   设置同步类型
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setSyncType();

    /************************************************************************
     * @brief   设置用户消息处理函数
     * @param   handle 用户回调，支持 lambda / 函数对象；传空表示注销
     * **********************************************************************
     * @remarks 回调以值拷贝方式保存；已注册的回调对象在替换/注销时延迟释放，
     * 不会影响正在执行中的回调
     ************************************************************************/
    static void setUserMessageHandler( UserMessageHandler handle );
};

/************************************************************************
 * @brief YMessageLogger 类
 ************************************************************************/
class YY_API YMessageLogger
{
    DELETE_COPY_MOVE( YMessageLogger )

public:
    constexpr YMessageLogger()
        : _context( {} )
    {
    }

    /************************************************************************
     * @brief   构造带完整日志上下文的 YMessageLogger
     * @param   level 日志级别
     * @param   file 文件名
     * @param   line 行号
     * @param   function 函数名
     * @param   name 日志类别名
     * **********************************************************************
     * @remarks
     ************************************************************************/
    constexpr YMessageLogger( uint32_t level,
                              const char* file,
                              uint32_t line,
                              const char* function,
                              const char* name )
        : _context( { name, file, function, level, line } )
    {
    }

    /************************************************************************
     * @brief   默认析构 YMessageLogger
     * **********************************************************************
     * @remarks
     ************************************************************************/
    ~YMessageLogger() = default;

    /************************************************************************
     * @brief   输出字符串（C printf 风格）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void output( const char* format, ... ) const CHECK_PRINT( 2, 3 );

    /************************************************************************
     * @brief   创建流式消息对象（Qt QDebug 风格，供 yyInfo() << ... 使用）
     * @return  YDebug 流式会话对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YDebug output() const;

    /************************************************************************
     * @brief   创建流式消息对象（output() 的语义别名）
     * @return  YDebug 流式会话对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YDebug stream() const;

    /************************************************************************
     * @brief   空操作的调试输出函数，忽略全部参数且不产生输出
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void noDebug( const char* /*unused*/, ... ) const CHECK_PRINT( 2, 3 ) {}

    /************************************************************************
     * @brief   空操作流式对象（供编译期关闭的 yy* 宏使用）
     * @return  非激活 YDebug 对象
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YDebug noDebug() const;

private:
    MessageLogContext _context;
};

}  // namespace yy

//==========================================================================
// 日志宏：沿用原符号；支持 yyInfo(...) 与 yyInfo() << ... 两种写法
//==========================================================================

#define yyLogLevel             yy::YMessageLoggerCtrl::setLevel

#define yyUserHandle           yy::YMessageLoggerCtrl::setUserMessageHandler

#define YY_LOG_PP_CAT_( a, b ) a##b
#define YY_LOG_PP_CAT( a, b )  YY_LOG_PP_CAT_( a, b )

// 空参数检测（Jens Gustedt 宏技巧，GCC/Clang/MSVC C++17 通用）
#define YY_LOG_HAS_COMMA_ARG( _1,   \
                              _2,   \
                              _3,   \
                              _4,   \
                              _5,   \
                              _6,   \
                              _7,   \
                              _8,   \
                              _9,   \
                              _10,  \
                              _11,  \
                              _12,  \
                              _13,  \
                              _14,  \
                              _15,  \
                              _16,  \
                              N,    \
                              ... ) \
    N
#define YY_LOG_HAS_COMMA( ... ) \
    YY_LOG_HAS_COMMA_ARG(       \
        __VA_ARGS__, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0 )
#define YY_LOG_TRIGGER_PAREN( ... ) ,
#define YY_LOG_IS_EMPTY_CASE_0001   ,

#define YY_LOG_IS_EMPTY_I( a, b, c, d ) \
    YY_LOG_PP_CAT(                      \
        YY_LOG_IS_EMPTY_CASE_,          \
        YY_LOG_PP_CAT( YY_LOG_PP_CAT( a, b ), YY_LOG_PP_CAT( c, d ) ) )
#define YY_LOG_IS_EMPTY( ... )                                \
    YY_LOG_HAS_COMMA( YY_LOG_IS_EMPTY_I(                      \
        YY_LOG_HAS_COMMA( __VA_ARGS__ ),                      \
        YY_LOG_HAS_COMMA( YY_LOG_TRIGGER_PAREN __VA_ARGS__ ), \
        YY_LOG_HAS_COMMA( __VA_ARGS__() ),                    \
        YY_LOG_HAS_COMMA( YY_LOG_TRIGGER_PAREN __VA_ARGS__() ) ) )

// 空参 -> YY_LOG_IMPL_1（流式对象），非空 -> YY_LOG_IMPL_0（printf 路径）
#define YY_LOG_DISPATCH( level, file, line, func, mod, ... )       \
    YY_LOG_PP_CAT( YY_LOG_IMPL_, YY_LOG_IS_EMPTY( __VA_ARGS__ ) )( \
        level, file, line, func, mod, ##__VA_ARGS__ )

#define YY_LOG_IMPL_1( level, file, line, func, mod, ... ) \
    yy::YMessageLogger( level, file, line, func, mod ).output()

#define YY_LOG_IMPL_0( level, file, line, func, mod, ... )     \
    do                                                         \
    {                                                          \
        if ( yy::YMessageLoggerCtrl::isEnabled( level ) )      \
        {                                                      \
            yy::YMessageLogger( level, file, line, func, mod ) \
                .output( __VA_ARGS__ );                        \
        }                                                      \
    }                                                          \
    while ( 0 )

#define yyFatal( ... )                \
    YY_LOG_DISPATCH( yy::Level_Fatal, \
                     FILE_BASE_NAME_, \
                     __LINE__,        \
                     __FUNCTION__,    \
                     DEFINE_MOD_NAME, \
                     __VA_ARGS__ )
#define yyCritica( ... )                \
    YY_LOG_DISPATCH( yy::Level_Critica, \
                     FILE_BASE_NAME_,   \
                     __LINE__,          \
                     __FUNCTION__,      \
                     DEFINE_MOD_NAME,   \
                     __VA_ARGS__ )
#define yyError( ... )                \
    YY_LOG_DISPATCH( yy::Level_Error, \
                     FILE_BASE_NAME_, \
                     __LINE__,        \
                     __FUNCTION__,    \
                     DEFINE_MOD_NAME, \
                     __VA_ARGS__ )
#define yyWarning( ... )                \
    YY_LOG_DISPATCH( yy::Level_Warning, \
                     FILE_BASE_NAME_,   \
                     __LINE__,          \
                     __FUNCTION__,      \
                     DEFINE_MOD_NAME,   \
                     __VA_ARGS__ )
#define yyNotice( ... )                \
    YY_LOG_DISPATCH( yy::Level_Notice, \
                     FILE_BASE_NAME_,  \
                     __LINE__,         \
                     __FUNCTION__,     \
                     DEFINE_MOD_NAME,  \
                     __VA_ARGS__ )
#define yyInfo( ... )                 \
    YY_LOG_DISPATCH( yy::Level_Info,  \
                     FILE_BASE_NAME_, \
                     __LINE__,        \
                     __FUNCTION__,    \
                     DEFINE_MOD_NAME, \
                     __VA_ARGS__ )
#define yyDebug( ... )                \
    YY_LOG_DISPATCH( yy::Level_Debug, \
                     FILE_BASE_NAME_, \
                     __LINE__,        \
                     __FUNCTION__,    \
                     DEFINE_MOD_NAME, \
                     __VA_ARGS__ )
#define yyTrace( ... )                \
    YY_LOG_DISPATCH( yy::Level_Trace, \
                     FILE_BASE_NAME_, \
                     __LINE__,        \
                     __FUNCTION__,    \
                     DEFINE_MOD_NAME, \
                     __VA_ARGS__ )

#define No_DEBUG_MACRO \
    while ( false )    \
    yy::YMessageLogger().noDebug

#if defined( No_Any_Output )
#define No_Fatal_Output
#define No_Critica_Output
#define No_Error_Output
#define No_Warning_Output
#define No_Notice_Output
#define No_Info_Output
#define No_Debug_Output
#define No_Trace_Output
#endif

#if YY_LOG_ACTIVE_LEVEL < 1
#define No_Fatal_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 2
#define No_Critica_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 3
#define No_Error_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 4
#define No_Warning_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 5
#define No_Notice_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 6
#define No_Info_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 7
#define No_Debug_Output
#endif
#if YY_LOG_ACTIVE_LEVEL < 8
#define No_Trace_Output
#endif

#if defined( No_Fatal_Output )
#undef yyFatal
#define yyFatal No_DEBUG_MACRO
#endif

#if defined( No_Critica_Output )
#undef yyCritica
#define yyCritica No_DEBUG_MACRO
#endif

#if defined( No_Error_Output )
#undef yyError
#define yyError No_DEBUG_MACRO
#endif

#if defined( No_Warning_Output )
#undef yyWarning
#define yyWarning No_DEBUG_MACRO
#endif

#if defined( No_Notice_Output )
#undef yyNotice
#define yyNotice No_DEBUG_MACRO
#endif

#if defined( No_Info_Output )
#undef yyInfo
#define yyInfo No_DEBUG_MACRO
#endif

#if defined( No_Debug_Output ) || !defined( DEBUG )
#undef yyDebug
#define yyDebug No_DEBUG_MACRO
#endif

#if defined( No_Trace_Output )
#undef yyTrace
#define yyTrace No_DEBUG_MACRO
#endif
