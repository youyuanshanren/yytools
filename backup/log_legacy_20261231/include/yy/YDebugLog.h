/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   分级日志模块：控制台 / 文件 / 用户自定义处理器三路输出
 *          提供 MsgLevel 级别枚举与 OutType 输出目标配置，
 *          通过 YMessageLoggerCtrl 全局配置日志级别、输出目标、
 *          文件命名与滚动策略；业务侧用 yyFatal / yyError / yyDebug
 *          等宏输出带时间、线程 ID、文件名、行号的日志。
 * @file    debug_log.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 16:03
 * **********************************************************************
 * @remarks
 * - YMessageLoggerCtrl 的全部配置接口均为**全局静态**，进程内唯一；
 *   需在首次打日志前完成配置（通常放在 main 开头）。
 * - MsgLogCfg::name_type 为 Name_Fixed 时，
 *   setChangeFileType / setMaxFileSize / setMaxFilesNum 不生效。
 * - Out_User 依赖 setUserMessageHandler 注册的回调；未注册时该路输出为空操作。
 * - yyDebug 在未定义 DEBUG 宏时被编译为 No_DEBUG_MACRO（空操作），
 *   也可通过定义 No_XXX_Output 单独关闭任意级别。
 * - 日志文件输出为异步缓冲，进程异常退出前应调用 flush() 落盘。
 ************************************************************************/
#pragma once
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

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
    std::string file_name_prefix; /*!< 文件名前缀字符串 */
    NameType name_type =
        Name_DateTime;          /*!< 若类型 == Name_Fixed，
                                 * setChangeFileType,setMaxFileSize,setMaxFilesNum
                                 * 不生效 */
    uint64_t max_file_size = 0; /*!< 日志文件最大大小，字节*/
    uint32_t max_files_num = 1; /*!< 日志文件最大数量 */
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
 * @brief   用户自定义打印重定向
 ************************************************************************/
using UserMessageHandler = void ( * )( OutputDataPtr ptr );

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
     * @return  bool true 设置成功；false pattern 为空指针或全部内容非法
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
     * @brief   设置同步类型
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setSyncType();

    /************************************************************************
     * @brief   设置用户消息处理函数
     * @param   handle
     * **********************************************************************
     * @remarks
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
     * @brief   输出字符串
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void output( const char* format, ... ) const CHECK_PRINT( 2, 3 );

    // void output(const std::iostream& fs);

    /************************************************************************
     * @brief   空操作的调试输出函数，忽略全部参数且不产生输出
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void noDebug( const char* /*unused*/, ... ) const CHECK_PRINT( 2, 3 ) {}

private:
    MessageLogContext _context;
};

}  // namespace yy

#define yyLogLevel   yy::YMessageLoggerCtrl::setLevel

#define yyUserHandle yy::YMessageLoggerCtrl::setUserMessageHandler

#define yyFatal                           \
    yy::YMessageLogger( yy::Level_Fatal,  \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output
#define yyCritica                          \
    yy::YMessageLogger( yy::Level_Critica, \
                        FILE_BASE_NAME_,   \
                        __LINE__,          \
                        __FUNCTION__,      \
                        DEFINE_MOD_NAME )  \
        .output
#define yyError                           \
    yy::YMessageLogger( yy::Level_Error,  \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output
#define yyWarning                          \
    yy::YMessageLogger( yy::Level_Warning, \
                        FILE_BASE_NAME_,   \
                        __LINE__,          \
                        __FUNCTION__,      \
                        DEFINE_MOD_NAME )  \
        .output
#define yyNotice                          \
    yy::YMessageLogger( yy::Level_Notice, \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output
#define yyInfo                            \
    yy::YMessageLogger( yy::Level_Info,   \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output
#define yyDebug                           \
    yy::YMessageLogger( yy::Level_Debug,  \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output
#define yyTrace                           \
    yy::YMessageLogger( yy::Level_Trace,  \
                        FILE_BASE_NAME_,  \
                        __LINE__,         \
                        __FUNCTION__,     \
                        DEFINE_MOD_NAME ) \
        .output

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
