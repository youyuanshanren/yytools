/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   模板版 flag 宏（DEF_FIELD）测试
 * @file    test_flag_field.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-16
 * **********************************************************************
 * @remarks
 * 覆盖：结构体成员绑定、类型推导（bool/整数/浮点/字符串）、别名、
 *       默认值快照、"--" 位置参数、未知参数、类型错误。
 ************************************************************************/

#include <string>

#include "catch.hpp"

#include "yy/YFlag.h"
#include "yy/YOs.h"

namespace {

struct TestConfig
{
    bool verbose      = false;
    int port          = 8080;
    int32_t small     = 7;
    int64_t big       = -1;
    double ratio      = 1.5;
    std::string cfg   = "app.conf";
    char level        = 'a';
    uint16_t ushort_v = 300;
};

TestConfig g_cfg;

}  // namespace

DEF_FIELD( verbose, g_cfg.verbose, "test bool", "v" );
DEF_FIELD( port, g_cfg.port, "test int", "p" );
DEF_FIELD( small, g_cfg.small, "test int32" );
DEF_FIELD( big, g_cfg.big, "test int64", "b" );
DEF_FIELD( ratio, g_cfg.ratio, "test double", "r" );
DEF_FIELD( cfg, g_cfg.cfg, "test string", "c" );
DEF_FIELD( level, g_cfg.level, "test char" );
DEF_FIELD( ushort_v, g_cfg.ushort_v, "test uint16" );

BIND_ENV( g_cfg.port, "YY_TEST_FIELD_PORT" );

TEST_CASE( "flag field defaults from struct" )
{
    // 默认值来自结构体声明处，注册（构造）时即快照
    CHECK_FALSE( g_cfg.verbose );
    CHECK( g_cfg.port == 8080 );
    CHECK( g_cfg.small == 7 );
    CHECK( g_cfg.big == -1 );
    CHECK( g_cfg.ratio == Approx( 1.5 ) );
    CHECK( g_cfg.cfg == "app.conf" );
    CHECK( g_cfg.level == 'a' );
    CHECK( g_cfg.ushort_v == 300 );
}

TEST_CASE( "flag field value forms" )
{
    {
        const char* argv[] = { "prog", "--port=9000" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.port == 9000 );
    }
    {
        const char* argv[] = { "prog", "-port", "9001" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.port == 9001 );
    }
    {
        const char* argv[] = { "prog", "--small", "42" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.small == 42 );
    }
    {
        const char* argv[] = { "prog", "--ratio=2.5" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.ratio == Approx( 2.5 ) );
    }
    {
        const char* argv[] = { "prog", "--cfg=a=b=c" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.cfg == "a=b=c" );
    }
    {
        // char 成员按数值解析（与 cmd_line.h 的 as<char> 不同）
        const char* argv[] = { "prog", "--level", "66" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.level == 'B' );
    }
    {
        // DEF_FIELD 的无符号类型按有符号解析后截断（注册表不区分有/无符号，
        // 见 flag.cpp 的 kInt 分支注释）；65535 在 uint16 内合法
        const char* argv[] = { "prog", "--ushort_v", "65535" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.ushort_v == 65535 );
    }
}

TEST_CASE( "flag field bool forms" )
{
    {
        const char* argv[] = { "prog", "-verbose" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.verbose );
    }
    {
        const char* argv[] = { "prog", "--verbose=false" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK_FALSE( g_cfg.verbose );
    }
    {
        const char* argv[] = { "prog", "-verbose", "0" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK_FALSE( g_cfg.verbose );
    }
}

TEST_CASE( "flag field aliases" )
{
    {
        // 别名 p 等价于 port
        const char* argv[] = { "prog", "-p", "9100" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.port == 9100 );
    }
    {
        const char* argv[] = { "prog", "--p=9101" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.port == 9101 );
    }
    {
        // 别名 v 等价于 verbose
        const char* argv[] = { "prog", "-v" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.verbose );
    }
    {
        // 别名 c 等价于 cfg
        const char* argv[] = { "prog", "-c", "x.conf" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.cfg == "x.conf" );
    }
    {
        // 别名 r 等价于 ratio
        const char* argv[] = { "prog", "--r=3.5" };
        CHECK( yy::flag::parse( 2, argv ) );
        CHECK( g_cfg.ratio == Approx( 3.5 ) );
    }
    {
        // 主名与别名同时出现：主名命中即可（按注册顺序先查主名）
        const char* argv[] = { "prog", "--port=9200", "-p=9201" };
        CHECK( yy::flag::parse( 3, argv ) );
        CHECK( g_cfg.port == 9200 );
    }
}

TEST_CASE( "flag field positional args" )
{
    const char* argv[] = { "prog", "--port", "9000",    "in.txt",
                           "--",   "-x",     "--port=1" };
    CHECK( yy::flag::parse( 7, argv ) );
    CHECK( g_cfg.port == 9000 );  // "--" 之后的 --port=1 不再生效

    const auto& rest = yy::flag::args();
    REQUIRE( rest.size() == 3 );
    CHECK( rest[ 0 ] == "in.txt" );
    CHECK( rest[ 1 ] == "-x" );
    CHECK( rest[ 2 ] == "--port=1" );
}

TEST_CASE( "flag field unknown and invalid" )
{
    std::string err;

    const char* unknown[] = { "prog", "--nope" };
    CHECK_FALSE( yy::flag::parse( 2, unknown, &err ) );
    CHECK( err.find( "--nope" ) != std::string::npos );

    const char* invalid[] = { "prog", "--port=abc" };
    CHECK_FALSE( yy::flag::parse( 2, invalid, &err ) );
    CHECK( err.find( "port" ) != std::string::npos );

    const char* ratio[] = { "prog", "--ratio=abc" };
    CHECK_FALSE( yy::flag::parse( 2, ratio, &err ) );
    CHECK( err.find( "ratio" ) != std::string::npos );

    // 负数整数值
    const char* negative[] = { "prog", "--big", "-1234567890123" };
    CHECK( yy::flag::parse( 3, negative ) );
    CHECK( g_cfg.big == -1234567890123LL );
}

TEST_CASE( "flag field help text" )
{
    const std::string help = yy::flag::helpText();
    CHECK( help.find( "Usage:" ) != std::string::npos );
    CHECK( help.find( "-port" ) != std::string::npos );
    CHECK( help.find( "8080" ) != std::string::npos );
    CHECK( help.find( "test int" ) != std::string::npos );
    // 别名应显示在帮助文本中（coost 风格：-port,-p）
    CHECK( help.find( "-p" ) != std::string::npos );
    CHECK( help.find( "app.conf" ) != std::string::npos );
    CHECK( help.find( "env=YY_TEST_FIELD_PORT" ) != std::string::npos );
}

TEST_CASE( "flag field env binding and alias priority" )
{
    yy::YOs::envDel( "YY_TEST_FIELD_PORT" );
    REQUIRE( yy::YOs::envSet( "YY_TEST_FIELD_PORT", "8801" ) );

    // 命令行用别名 -p 指定时同样覆盖环境变量
    REQUIRE( yy::flag::parseEnv() );
    CHECK( g_cfg.port == 8801 );

    const char* argv[] = { "prog", "-p", "8802" };
    REQUIRE( yy::flag::parse( 3, argv ) );
    CHECK( g_cfg.port == 8802 );

    // 交换顺序：后调用的 parseEnv 覆盖命令行别名设置的值
    REQUIRE( yy::flag::parseEnv() );
    CHECK( g_cfg.port == 8801 );

    yy::YOs::envDel( "YY_TEST_FIELD_PORT" );
    g_cfg.port = 8080;
}