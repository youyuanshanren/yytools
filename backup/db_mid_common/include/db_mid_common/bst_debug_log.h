/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    bst_debug_log.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 16:03
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

#include "bst_datatime.h"
#include "bst_export.h"
#include "bst_global_macro.h"

#define CHECK_PRINT(A, B) __attribute__((format(printf, (A), (B))))

#ifndef FILE_BASE_NAME_
#    define FILE_BASE_NAME_ __FILE__
#endif

#ifndef DEFINE_MOD_NAME
#    define DEFINE_MOD_NAME "M"
#endif

namespace db {

/************************************************************************
 * @enum MsgLevel
 ************************************************************************/
enum MsgLevel : uint8_t
{
    Level_None = 0,  // Level_Emergency no used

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
    Out_Console = 0x01,
    Out_File = 0x02,
    Out_User = 0x04,
    Out_ConsoleAndFile = Out_Console | Out_File,
    Out_All = Out_Console | Out_File | Out_User,
};

/************************************************************************
 * @enum
 ************************************************************************/
enum NameType : uint8_t
{
    Name_Fixed,      /*!< e.g install.log, Unlimited file size */
    Name_FixedOrder, /*!< e.g install_0.log install_1.log */
    Name_Date,       /*!< e.g pes_20221124.log, Unlimited file size*/
    Name_DateTime,   /*!< e.g pes_20221124_101010.log */
};

/************************************************************************
 * @struct
 ************************************************************************/
struct MsgLogCfg
{
    std::string file_path;        /*!< log file path */
    std::string file_name_prefix; /*!< file name prefix string */
    NameType name_type =
        Name_DateTime;            /*!< if type == Name_Fixed,
                                   * setChangeFileType,setMaxFileSize,setMaxFilesNum
                                   * don't work */
    uint64_t max_file_size = 0;   /*!< log file max size, bytes*/
    uint32_t max_files_num = 1;   /*!< log files max num */
};

/************************************************************************
 * @struct
 ************************************************************************/
struct MessageLogContext
{
    const char* model = nullptr;
    const char* file = nullptr;
    const char* function = nullptr;
    uint32_t level = 0;
    uint32_t line = 0;
};

/************************************************************************
 * @struct
 ************************************************************************/
struct OutputData
{
    std::string user_str;
    std::string head;
    TimePoint time_point;
    int64_t tid;
    MessageLogContext context;
};

/************************************************************************
 * @brief
 ************************************************************************/
using OutputDataPtr = std::shared_ptr<OutputData>;

/************************************************************************
 * @brief   User-defined print redirection
 ************************************************************************/
using UserMessageHandler = void (*)(OutputDataPtr ptr);

/************************************************************************
 * @brief   MessageLoggerCtrl
 * @date    2023-06-30 13:50
 * **********************************************************************
 * @remarks
 ************************************************************************/
class BST_API MessageLoggerCtrl
{
public:
    /************************************************************************
     * @brief   Set the Out Type object
     * @param   type
     * @date    2023-06-30 13:51
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setOutType(OutType type);

    /************************************************************************
     * @brief   Set the Global Category object
     * @param   category
     * @date    2023-04-21 17:16
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setGlobalCategory(const char* category);

    /************************************************************************
     * @brief   Set the Level object,
     * @param   level : > level msg do not print
     * @date    2023-04-21 17:16
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setLevel(MsgLevel level);

    /************************************************************************
     * @brief   Set the Msg Log Cfg object
     * @param   cfg
     * @date    2023-06-30 14:17
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setMsgLogCfg(MsgLogCfg& cfg);

    /************************************************************************
     * @brief
     * @date    2023-06-30 13:58
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void flush();

    /************************************************************************
     * @brief   Set the Sync Type object
     * @date    2023-06-30 13:58
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setSyncType();

    /************************************************************************
     * @brief   Set the User Message Handler object
     * @param   handle
     * @date    2023-04-21 17:16
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static void setUserMessageHandler(UserMessageHandler handle);
};

/************************************************************************
 * @brief The MessageLogger class
 ************************************************************************/
class BST_API MessageLogger
{
    DELETE_COPY_MOVE(MessageLogger)

public:
    constexpr MessageLogger()
        : _context({})
    {}

    constexpr MessageLogger(uint32_t level, const char* file, uint32_t line,
                            const char* function, const char* name)
        : _context({name, file, function, level, line})
    {}

    ~MessageLogger() = default;

    /************************************************************************
     * @brief   out put string
     * @date    2023-05-08 18:24
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void output(const char* format, ...) const CHECK_PRINT(2, 3);

    // void output(const std::iostream& fs);

    void noDebug(const char* /*unused*/, ...) const CHECK_PRINT(2, 3) {}

private:
    MessageLogContext _context;
};

}  // namespace db

#define bstLogLevel db::MessageLoggerCtrl::setLevel

#define bstUserHandle db::MessageLoggerCtrl::setUserMessageHandler

#define bstFatal                                                  \
    db::MessageLogger(db::Level_Fatal, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)              \
        .output
#define bstCritica                                                  \
    db::MessageLogger(db::Level_Critica, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)                \
        .output
#define bstError                                                  \
    db::MessageLogger(db::Level_Error, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)              \
        .output
#define bstWarning                                                  \
    db::MessageLogger(db::Level_Warning, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)                \
        .output
#define bstNotice                                                  \
    db::MessageLogger(db::Level_Notice, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)               \
        .output
#define bstInfo                                                                \
    db::MessageLogger(db::Level_Info, FILE_BASE_NAME_, __LINE__, __FUNCTION__, \
                      DEFINE_MOD_NAME)                                         \
        .output
#define bstDebug                                                  \
    db::MessageLogger(db::Level_Debug, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)              \
        .output
#define bstTrace                                                  \
    db::MessageLogger(db::Level_Trace, FILE_BASE_NAME_, __LINE__, \
                      __FUNCTION__, DEFINE_MOD_NAME)              \
        .output

#define No_DEBUG_MACRO \
    while (false)      \
    db::MessageLogger().noDebug

#if defined(No_Any_Output)
#    define No_Fatal_Output
#    define No_Critica_Output
#    define No_Error_Output
#    define No_Warning_Output
#    define No_Notice_Output
#    define No_Info_Output
#    define No_Debug_Output
#    define No_Trace_Output
#endif

#if defined(No_Fatal_Output)
#    undef bstFatal
#    define bstFatal No_DEBUG_MACRO
#endif

#if defined(No_Critica_Output)
#    undef bstCritica
#    define bstCritica No_DEBUG_MACRO
#endif

#if defined(No_Error_Output)
#    undef bstError
#    define bstError No_DEBUG_MACRO
#endif

#if defined(No_Warning_Output)
#    undef bstWarning
#    define bstWarning No_DEBUG_MACRO
#endif

#if defined(No_Notice_Output)
#    undef bstNotice
#    define bstNotice No_DEBUG_MACRO
#endif

#if defined(No_Info_Output)
#    undef bstInfo
#    define bstInfo No_DEBUG_MACRO
#endif

#if defined(No_Debug_Output) || !defined(DEBUG)
#    undef bstDebug
#    define bstDebug No_DEBUG_MACRO
#endif

#if defined(No_Trace_Output)
#    undef bstTrace
#    define bstTrace No_DEBUG_MACRO
#endif
