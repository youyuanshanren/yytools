/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_savelog.cpp
 * @file    test_yy_savelog.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <thread>

#define DEFINE_MOD_NAME "test_savelog"
#include "yy/debug_log.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

void init()
{
    MsgLogCfg cfg;
    cfg.file_name_prefix = "test_debug";
    cfg.name_type        = Name_FixedOrder;
    cfg.file_path        = "/tmp/bstlog";
    cfg.max_file_size    = 10000;
    cfg.max_files_num    = 5;

    MessageLoggerCtrl::setOutType( Out_All );
    MessageLoggerCtrl::setMsgLogCfg( cfg );
}

void wirtelog()
{
    for ( auto i = 0; i < 100; ++i )
    {
        yyFatal( "yyFatal:%s %d", "ssss", 12334 );
        yyCritica( "yyCritica" );
        yyError( "yyError" );
        yyWarning( "yyWarning" );
        yyNotice( "yyNotice" );
        yyInfo( "yyInfo" );
        yyDebug( "yyDebug" );
        yyTrace( "yyTrace" );
        this_thread::sleep_for( 10ms );
    }
}

TEST_CASE( "simple debug" )
{
    init();
    wirtelog();
    MessageLoggerCtrl::flush();
    CHECK( 1 == 1 );
}