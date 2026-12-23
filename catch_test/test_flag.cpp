/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_flag.cpp
 * @file    test_flag.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：默认值、四种取值写法、bool 三态、值内 '='、"--" 位置参数、
 *       未知参数、类型错误、帮助文本。
 ************************************************************************/

#include <string>

#include "catch.hpp"

#include "yy/YFlag.h"

DEF_bool( t_verbose, false, "test bool" );
DEF_int32( t_port, 8080, "test int32" );
DEF_int64( t_max, -1, "test int64" );
DEF_uint32( t_workers, 4, "test uint32" );
DEF_uint64( t_seed, 0, "test uint64" );
DEF_double( t_ratio, 1.5, "test double" );
DEF_string( t_cfg, "app.conf", "test string" );

TEST_CASE( "flag defaults" )
{
    // 默认值来自 DEF_xxx 声明处，未解析前即生效
    CHECK_FALSE( FLG_t_verbose );
    CHECK( FLG_t_port == 8080 );
    CHECK( FLG_t_max == -1 );
    CHECK( FLG_t_workers == 4U );
    CHECK( FLG_t_seed == 0U );
    CHECK( FLG_t_ratio == Approx( 1.5 ) );
    CHECK( FLG_t_cfg == "app.conf" );
}

TEST_CASE( "flag value forms" )
{
    {
        const char* argv[] = { "prog", "--t_port=9000" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_port == 9000 );
    }
    {
        const char* argv[] = { "prog", "-t_port=9001" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_port == 9001 );
    }
    {
        const char* argv[] = { "prog", "--t_port", "9002" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( FLG_t_port == 9002 );
    }
    {
        const char* argv[] = { "prog", "-t_port", "9003" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( FLG_t_port == 9003 );
    }
    {
        // 标准 main 的 char** 也能直接传入（const char* const* 形参）
        char prog[]  = "prog";
        char opt[]   = "--t_port=9004";
        char* argv[] = { prog, opt };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_port == 9004 );
    }
}

TEST_CASE( "flag bool forms" )
{
    {
        const char* argv[] = { "prog", "-t_verbose" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_verbose );
    }
    {
        const char* argv[] = { "prog", "--t_verbose=false" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK_FALSE( FLG_t_verbose );
    }
    {
        const char* argv[] = { "prog", "-t_verbose", "0" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK_FALSE( FLG_t_verbose );
    }
    {
        const char* argv[] = { "prog", "--t_verbose", "true" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( FLG_t_verbose );
    }
}

TEST_CASE( "flag value contains equal sign" )
{
    {
        const char* argv[] = { "prog", "--t_cfg=a=b=c" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_cfg == "a=b=c" );
    }
    {
        const char* argv[] = { "prog", "--t_cfg=" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( FLG_t_cfg.empty() );
    }
}

TEST_CASE( "flag positional args" )
{
    const char* argv[] = { "prog", "--t_port", "9000",      "in.txt",
                           "--",   "-x",       "--t_port=1" };
    CHECK( yy::flag::parse( 7, argv ) );
    CHECK( FLG_t_port == 9000 );  // "--" 之后的 --t_port=1 不再生效

    const auto& rest = yy::flag::args();
    REQUIRE( rest.size() == 3 );
    CHECK( rest[ 0 ] == "in.txt" );
    CHECK( rest[ 1 ] == "-x" );
    CHECK( rest[ 2 ] == "--t_port=1" );

    // "-8" 这类负数按位置参数处理，不当作 flag
    const char* negative[] = { "prog", "-8" };
    CHECK( yy::flag::parse( 2, negative ) );
    REQUIRE( yy::flag::args().size() == 1 );
    CHECK( yy::flag::args()[ 0 ] == "-8" );
}

TEST_CASE( "flag unknown and invalid" )
{
    std::string err;

    const char* unknown[] = { "prog", "--nope" };
    CHECK_FALSE( yy::flag::parse( 2, unknown, &err ) );
    CHECK( err.find( "--nope" ) != std::string::npos );

    const char* invalid[] = { "prog", "--t_port=abc" };
    CHECK_FALSE( yy::flag::parse( 2, invalid, &err ) );
    CHECK( err.find( "t_port" ) != std::string::npos );

    const char* ratio[] = { "prog", "--t_ratio=2.5" };
    CHECK( yy::flag::parse( 2, ratio ) );
    CHECK( FLG_t_ratio == Approx( 2.5 ) );

    const char* negative[] = { "prog", "--t_max", "-1234567890123" };
    CHECK( yy::flag::parse( 3, negative ) );
    CHECK( FLG_t_max == -1234567890123LL );
}

TEST_CASE( "flag help text" )
{
    const std::string help = yy::flag::helpText();
    CHECK( help.find( "Usage:" ) != std::string::npos );
    // 帮助文本按 coost 风格展示：-name,-alias（-- 等价写法不重复展示）
    CHECK( help.find( "-t_port" ) != std::string::npos );
    CHECK( help.find( "8080" ) != std::string::npos );
    CHECK( help.find( "test int32" ) != std::string::npos );
}
