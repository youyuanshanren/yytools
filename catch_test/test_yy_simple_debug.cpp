#include "yy/debug_simple.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

void testSimple()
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

TEST_CASE( "simple debug" )
{
    testSimple();
    CHECK( 1 == 1 );
}