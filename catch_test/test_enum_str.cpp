/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   enum_str 单测：枚举 <-> 字符串往返、未注册值、边界条目数
 * @file    test_enum_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * YY_ENUM_DEFINE 生成的 EnumTraits 特化必须写在全局作用域（与库头文件
 * 的命名空间 yy 平级），因此测试枚举定义在本文件顶层。
 ************************************************************************/
#include <string>

#include "yy/enum_str.h"

#include "catch.hpp"

YY_ENUM_DEFINE( TestColor, (Red, 1), (Green, 2), (Blue, 3) )
YY_ENUM_DEFINE( TestSign, (Neg, -1), (Zero, 0), (Pos, 1) )
YY_ENUM_DEFINE( TestSingle, (Only, 7) )
YY_ENUM_DEFINE( TestWide,
                (E01, 1),
                (E02, 2),
                (E03, 3),
                (E04, 4),
                (E05, 5),
                (E06, 6),
                (E07, 7),
                (E08, 8),
                (E09, 9),
                (E10, 10),
                (E11, 11),
                (E12, 12),
                (E13, 13),
                (E14, 14),
                (E15, 15),
                (E16, 16),
                (E17, 17),
                (E18, 18),
                (E19, 19),
                (E20, 20),
                (E21, 21),
                (E22, 22),
                (E23, 23),
                (E24, 24),
                (E25, 25),
                (E26, 26),
                (E27, 27),
                (E28, 28),
                (E29, 29),
                (E30, 30),
                (E31, 31),
                (E32, 32) )

TEST_CASE( "enumToString maps every registered value" )
{
    CHECK( std::string( yy::enumToString( TestColor::Red ) ) == "Red" );
    CHECK( std::string( yy::enumToString( TestColor::Green ) ) == "Green" );
    CHECK( std::string( yy::enumToString( TestColor::Blue ) ) == "Blue" );
    CHECK( yy::enumCount<TestColor>() == 3 );

    // 负值 / 0 值也能正确映射
    CHECK( std::string( yy::enumToString( TestSign::Neg ) ) == "Neg" );
    CHECK( std::string( yy::enumToString( TestSign::Zero ) ) == "Zero" );
    CHECK( std::string( yy::enumToString( TestSign::Pos ) ) == "Pos" );

    // 单条目枚举
    CHECK( std::string( yy::enumToString( TestSingle::Only ) ) == "Only" );
    CHECK( yy::enumCount<TestSingle>() == 1 );
}

TEST_CASE( "enumToString returns empty string for unregistered value" )
{
    CHECK( std::string( yy::enumToString( static_cast<TestColor>( 99 ) ) )
           == "" );
    CHECK( std::string( yy::enumToString( static_cast<TestColor>( 0 ) ) ) == "" );
}

TEST_CASE( "stringToEnum roundtrip and failure" )
{
    // 往返一致
    const TestColor all[] = { TestColor::Red, TestColor::Green,
                              TestColor::Blue };
    for ( const auto& v : all )
    {
        const std::string name = yy::enumToString( v );
        const auto back        = yy::stringToEnum<TestColor>( name );
        REQUIRE( back.has_value() );
        CHECK( *back == v );
    }

    // 未注册名字返回 nullopt
    CHECK_FALSE( yy::stringToEnum<TestColor>( "" ).has_value() );
    CHECK_FALSE( yy::stringToEnum<TestColor>( "red" ).has_value() );  // 区分大小写
    CHECK_FALSE( yy::stringToEnum<TestColor>( "Purple" ).has_value() );

    // 非抛出式 bool 版本
    TestColor out = TestColor::Red;
    CHECK( yy::enumFromString( "Blue", out ) );
    CHECK( out == TestColor::Blue );
    CHECK_FALSE( yy::enumFromString( "Nope", out ) );
    CHECK( out == TestColor::Blue );  // 失败时不修改输出
}

TEST_CASE( "enum defined with 32 entries" )
{
    CHECK( yy::enumCount<TestWide>() == 32 );
    CHECK( std::string( yy::enumToString( TestWide::E01 ) ) == "E01" );
    CHECK( std::string( yy::enumToString( TestWide::E16 ) ) == "E16" );
    CHECK( std::string( yy::enumToString( TestWide::E31 ) ) == "E31" );
    CHECK( std::string( yy::enumToString( TestWide::E32 ) ) == "E32" );

    const auto v = yy::stringToEnum<TestWide>( "E32" );
    REQUIRE( v.has_value() );
    CHECK( static_cast<int>( *v ) == 32 );
}
