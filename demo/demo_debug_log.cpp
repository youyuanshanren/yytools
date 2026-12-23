/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 基本日志输出
 * @file    demo_debug_log.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>

#include "yy/YDebugLog.h"
#include "yy/YLibraryGuard.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Debug Log Demo ===\n" << std::endl;

    // 测试1: 基本日志输出
    std::cout << "[Test 1] Basic log output" << std::endl;
    yyFatal( "This is a fatal message" );
    yyCritica( "This is a critical message" );
    yyError( "This is an error message" );
    yyWarning( "This is a warning message" );
    yyNotice( "This is a notice message" );
    yyInfo( "This is an info message" );
    yyDebug( "This is a debug message" );
    yyTrace( "This is a trace message" );
    std::cout << std::endl;

    // 测试2: 设置日志级别
    std::cout << "[Test 2] Set log level" << std::endl;
    yyLogLevel( yy::Level_Info );
    std::cout << "  Log level set to Level_Info" << std::endl;
    yyDebug( "This debug message should NOT appear" );
    yyInfo( "This info message should appear" );
    std::cout << std::endl;

    // 测试3: 设置输出类型
    std::cout << "[Test 3] Set output type" << std::endl;
    yy::YMessageLoggerCtrl::setOutType( yy::Out_Console );
    std::cout << "  Output type set to console only" << std::endl;
    yyInfo( "Message to console only" );
    std::cout << std::endl;

    // 测试4: 设置全局分类
    std::cout << "[Test 4] Set global category" << std::endl;
    yy::YMessageLoggerCtrl::setGlobalCategory( "Demo" );
    yyInfo( "Message with category" );
    std::cout << std::endl;

    // 测试5: 日志配置
    std::cout << "[Test 5] Configure log file" << std::endl;
    yy::MsgLogCfg cfg;
    cfg.file_path        = "./";
    cfg.file_name_prefix = "demo_log";
    cfg.name_type        = yy::Name_DateTime;
    cfg.max_file_size    = 1024 * 1024;
    cfg.max_files_num    = 5;
    yy::YMessageLoggerCtrl::setMsgLogCfg( cfg );
    yy::YMessageLoggerCtrl::setOutType( yy::Out_ConsoleAndFile );
    yyInfo( "This message goes to both console and file" );
    std::cout << std::endl;

    // 测试6: 刷新日志
    std::cout << "[Test 6] Flush logs" << std::endl;
    yy::YMessageLoggerCtrl::flush();
    std::cout << "  Logs flushed" << std::endl;
    std::cout << std::endl;

    std::cout << "=== Debug Log demo completed! ===" << std::endl;
    return 0;
}