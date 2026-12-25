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
#include "yy/YOs.h"

DEF_bool( t_verbose, false, "test bool" );
DEF_int32( t_port, 8080, "test int32" );
DEF_int64( t_max, -1, "test int64" );
DEF_uint32( t_workers, 4, "test uint32" );
DEF_uint64( t_seed, 0, "test uint64" );
DEF_double( t_ratio, 1.5, "test double" );
DEF_string( t_cfg, "app.conf", "test string" );

DEF_ENV_bool( e_verbose, "YY_TEST_ENV_VERBOSE", false, "env test bool" );
DEF_ENV_int32( e_port, "YY_TEST_ENV_PORT", 7000, "env test int32" );
DEF_ENV_int64( e_big, "YY_TEST_ENV_BIG", -5, "env test int64" );
DEF_ENV_uint32( e_u32, "YY_TEST_ENV_U32", 3, "env test uint32" );
DEF_ENV_uint64( e_u64, "YY_TEST_ENV_U64", 9, "env test uint64" );
DEF_ENV_double( e_ratio, "YY_TEST_ENV_RATIO", 1.25, "env test double" );
DEF_ENV_string( e_cfg, "YY_TEST_ENV_CFG", "env.conf", "env test string" );

DEF_int32( e_bind, 42, "existing flag bound to env" );
BIND_ENV( FLG_e_bind, "YY_TEST_ENV_BIND" );

int g_envOnlyCounter = 11;
BIND_ENV( g_envOnlyCounter, "YY_TEST_ENV_ONLY" );

namespace {

const char* const kEnvNames[] = {
    "YY_TEST_ENV_VERBOSE", "YY_TEST_ENV_PORT", "YY_TEST_ENV_BIG",
    "YY_TEST_ENV_U32",     "YY_TEST_ENV_U64",  "YY_TEST_ENV_RATIO",
    "YY_TEST_ENV_CFG",     "YY_TEST_ENV_BIND", "YY_TEST_ENV_ONLY",
};

struct EnvCleanGuard
{
    EnvCleanGuard()
    {
        for ( const char* n : kEnvNames )
        {
            yy::YOs::envDel( n );
        }
    }

    ~EnvCleanGuard()
    {
        for ( const char* n : kEnvNames )
        {
            yy::YOs::envDel( n );
        }
    }
};

}  // namespace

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

TEST_CASE( "flag env unset keeps current value" )
{
    EnvCleanGuard guard;
    FLG_e_port = 5555;
    FLG_e_cfg  = "keep.conf";
    std::string err;

    CHECK( yy::flag::parseEnv( &err ) );
    CHECK( err.empty() );
    CHECK( FLG_e_port == 5555 );
    CHECK( FLG_e_cfg == "keep.conf" );
}

TEST_CASE( "flag env parse all types" )
{
    EnvCleanGuard guard;
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_VERBOSE", "on" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_PORT", "9123" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_BIG", "-987654321" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_U32", "1234" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_U64", "999999" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_RATIO", "2.75" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_CFG", "from_env.conf" ) );

    std::string err;
    REQUIRE( yy::flag::parseEnv( &err ) );
    CHECK( err.empty() );
    CHECK( FLG_e_verbose );
    CHECK( FLG_e_port == 9123 );
    CHECK( FLG_e_big == -987654321 );
    CHECK( FLG_e_u32 == 1234U );
    CHECK( FLG_e_u64 == 999999U );
    CHECK( FLG_e_ratio == Approx( 2.75 ) );
    CHECK( FLG_e_cfg == "from_env.conf" );

    // 空串：string 视为显式赋空，数值/bool 视为非法且原子失败
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_CFG", "" ) );
    CHECK( yy::flag::parseEnv( &err ) );
    CHECK( FLG_e_cfg.empty() );

    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_PORT", "" ) );
    CHECK_FALSE( yy::flag::parseEnv( &err ) );
    CHECK( err.find( "YY_TEST_ENV_PORT" ) != std::string::npos );
    CHECK( FLG_e_port == 9123 );
}

TEST_CASE( "flag env and cli override order" )
{
    EnvCleanGuard guard;
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_PORT", "8001" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_CFG", "env_only.conf" ) );

    // 先 env 后 CLI：命令行覆盖命中的参数，未出现在命令行的参数保留环境变量值
    CHECK( yy::flag::parseEnv() );
    const char* argv1[] = { "prog", "--e_port=8002" };
    CHECK( yy::flag::parse( 2, argv1 ) );
    CHECK( FLG_e_port == 8002 );
    CHECK( FLG_e_cfg == "env_only.conf" );

    // 先 CLI 后 env：后调用的环境变量覆盖命令行
    CHECK( yy::flag::parse( 2, argv1 ) );
    CHECK( FLG_e_port == 8002 );
    CHECK( yy::flag::parseEnv() );
    CHECK( FLG_e_port == 8001 );

    // BIND_ENV 挂到已有 DEF_xxx 变量上，同样支持双向覆盖
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_BIND", "777" ) );
    const char* argvBind[] = { "prog", "--e_bind", "888" };
    CHECK( yy::flag::parse( 3, argvBind ) );
    CHECK( FLG_e_bind == 888 );
    CHECK( yy::flag::parseEnv() );
    CHECK( FLG_e_bind == 777 );

    // 仅环境变量参数：能被 parseEnv 赋值，但不作为命令行参数暴露
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_ONLY", "66" ) );
    CHECK( yy::flag::parseEnv() );
    CHECK( g_envOnlyCounter == 66 );

    std::string err;
    const char* badArg[] = { "prog", "--g_envOnlyCounter=1" };
    CHECK_FALSE( yy::flag::parse( 2, badArg, &err ) );
    CHECK( err.find( "unknown flag" ) != std::string::npos );
}

TEST_CASE( "flag env parse keeps positional args" )
{
    EnvCleanGuard guard;
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_PORT", "8133" ) );

    const char* argv[] = { "prog", "input.txt", "--", "-x" };
    REQUIRE( yy::flag::parse( 4, argv ) );
    REQUIRE( yy::flag::args().size() == 2 );

    // 即使后调用 parseEnv 覆盖参数值，位置参数也不被清空或改动
    REQUIRE( yy::flag::parseEnv() );
    CHECK( FLG_e_port == 8133 );
    REQUIRE( yy::flag::args().size() == 2 );
    CHECK( yy::flag::args()[ 0 ] == "input.txt" );
    CHECK( yy::flag::args()[ 1 ] == "-x" );
}

TEST_CASE( "flag env parse is atomic on invalid value" )
{
    EnvCleanGuard guard;
    // e_port 注册在 e_ratio 之前：若边读边写，e_port 会先被改掉
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_PORT", "8123" ) );
    REQUIRE( yy::YOs::envSet( "YY_TEST_ENV_RATIO", "not_a_number" ) );
    FLG_e_port  = 4321;
    FLG_e_ratio = 3.5;

    std::string err;
    CHECK_FALSE( yy::flag::parseEnv( &err ) );
    CHECK( err.find( "YY_TEST_ENV_RATIO" ) != std::string::npos );
    CHECK( err.find( "--e_ratio" ) != std::string::npos );
    CHECK( FLG_e_port == 4321 );
    CHECK( FLG_e_ratio == Approx( 3.5 ) );
}

TEST_CASE( "flag help text shows bound env name" )
{
    const std::string help = yy::flag::helpText();
    CHECK( help.find( "env=YY_TEST_ENV_PORT" ) != std::string::npos );
    CHECK( help.find( "env=YY_TEST_ENV_BIND" ) != std::string::npos );
    CHECK( help.find( "env=YY_TEST_ENV_ONLY" ) != std::string::npos );
}
