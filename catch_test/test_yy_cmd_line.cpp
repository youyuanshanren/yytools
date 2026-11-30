#include "yy/cmd_line.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

vector<string> cmd_line_group = { "/home/test.exe",
                                  "--help",
                                  "--verison",
                                  "--depth=100",
                                  "--testversion=1.1.1" };

CmdLineParser parser( cmd_line_group );

TEST_CASE( "case1" )
{
    SECTION( "contains value = bool" )
    {
        CHECK( parser.has( "--help" ) );
    }

    SECTION( "contains value = int" )
    {
        CHECK( parser.has( "--depth" ) );
        CHECK( atoi( parser[ "--depth" ].c_str() ) == 100 );
    }

    SECTION( "contains value = string" )
    {
        CHECK( parser.has( "--testversion" ) );
        CHECK_THAT( "1.1.1", Equals( parser[ "--testversion" ] ) );
    }

    SECTION( "not contains" )
    {
        CHECK_FALSE( parser.has( "xxxx" ) );
    }
}

TEST_CASE( "case2" )
{
    SECTION( "contains value = bool" )
    {
        CHECK( parser.getArg( false, "--help" ) );
    }

    SECTION( "contains value = int" )
    {
        CHECK( 100 == parser.getArg( 0, "--depth" ) );
    }

    SECTION( "contains value = string" )
    {
        CHECK( parser.getArg( string {}, "--testversion" ) == "1.1.1" );
    }

    SECTION( "not contains" )
    {
        CHECK_FALSE( parser.getArg( false, "xxxx" ) );
    }
}