/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_debug_log.cpp
 * @file    test_yy_debug_log.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#define DEFINE_MOD_NAME "test"
#include "yy/YDebugLog.h"

#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

inline void testYyDebug()
{
    yyFatal( "yyFatal:%s %d", "ssss", 12334 );
    yyCritica( "yyCritica" );
    yyError( "yyError" );
    yyWarning( "yyWarning" );
    yyNotice( "yyNotice" );
    yyInfo( "yyInfo" );
    yyDebug( "yyDebug" );
    yyTrace( "yyTrace" );
}

TEST_CASE( "setGlobalCategory" )
{
    YMessageLoggerCtrl::setGlobalCategory( "debug" );
    YMessageLoggerCtrl::setLevel( Level_All );
    testYyDebug();
    CHECK( 1 == 1 );
}

TEST_CASE( "case" )
{
    SECTION( "print none" )
    {
        YMessageLoggerCtrl::setLevel( Level_None );
        testYyDebug();
        CHECK( 1 == 1 );
    }

    SECTION( "print warning" )
    {
        testYyDebug();
        CHECK( 1 == 1 );
    }
}

TEST_CASE( "setUserMessageHandler" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    SECTION( "user print only" )
    {
        auto userfun = []( OutputDataPtr ptr )
        {
            printf( "user fun call!\n user_str:%s\n head:%s\n",
                    ptr->user_str.c_str(),
                    ptr->head.c_str() );
        };

        YMessageLoggerCtrl::setUserMessageHandler( userfun );

        testYyDebug();
        CHECK( 1 == 1 );
    }

    SECTION( "user print && default print" )
    {
        auto userfun = []( OutputDataPtr ptr )
        {
            printf( "user fun call!\n user_str:%s\n head:%s\n",
                    ptr->user_str.c_str(),
                    ptr->head.c_str() );
        };

        YMessageLoggerCtrl::setUserMessageHandler( userfun );
        testYyDebug();
        CHECK( 1 == 1 );
    }

    CHECK( 1 == 1 );
}

TEST_CASE( "setUserMessageHandler capture" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setOutType( Out_User );

    int count = 0;
    std::string last;
    YMessageLoggerCtrl::setUserMessageHandler(
        [ &count, &last ]( OutputDataPtr ptr )
        {
            ++count;
            last = ptr->user_str;
        } );

    yyInfo( "capture test" );
    YMessageLoggerCtrl::flush();

    CHECK( count == 1 );
    CHECK( last == "capture test\n" );

    YMessageLoggerCtrl::setUserMessageHandler( nullptr );
    YMessageLoggerCtrl::setOutType( Out_Console );
}