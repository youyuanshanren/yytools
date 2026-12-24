/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   TEXT 族 / PRINT 族单元测试
 * @file    test_yypack_text.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * ************************************************************************
 * @remarks
 * 覆盖：
 * - TEXT 族：toString 可读值、toDeclaration 代码声明、嵌套结构体、
 *   STL 容器、C 数组、成员自定义格式化；
 * - PRINT 族：operator<< 单行紧凑输出、嵌套、自定义格式化；
 * - 族自治：TEXT 族与 PRINT 族元数据互相独立。
 ************************************************************************/
#include <sstream>
#include <string>
#include <vector>

#include "yy/yypack_print.h"
#include "yy/yypack_text.h"

#include "catch.hpp"

// 注意：各族宏须在全局命名空间调用（模板显式特化要求），
// 故此处不使用匿名 namespace。
struct TextPoint
{
    int x;
    int y;
};
YY_PACK_TEXT( TextPoint, x, y );
YY_PACK_PRINT( TextPoint, x, y );

struct TextDeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
    TextPoint        origin;
    float            gains[2];
};
YY_PACK_TEXT( TextDeviceConfig,
              id,
              name,
              channels,
              origin,
              gains );
YY_PACK_PRINT( TextDeviceConfig,
               id,
               name,
               channels,
               origin,
               gains );

struct TextOrder
{
    int    id;
    double price;
    bool   paid;
};

std::string textFormatMoney( const double& value, const char* fieldName )
{
    if ( std::string( fieldName ) == "price" )
    {
        return std::to_string( static_cast<long long>( value ) ) + "CNY";
    }
    return std::to_string( static_cast<long long>( value ) );
}
YY_PACK_TEXT_MEMBER( TextOrder, O(id), C( textFormatMoney, price ), O(paid) );
YY_PACK_PRINT_MEMBER( TextOrder, O(id), C( textFormatMoney, price ), O(paid) );

TEST_CASE( "yy::text::toString 基础格式", "[yypack][text]" )
{
    TextDeviceConfig cfg { 7, "cam0", { 1, 2, 3 }, { 4, 5 }, { 1.5F, 2.5F } };

    const std::string txt = yy::text::toString( cfg, "cfg" );

    REQUIRE( txt ==
             "TextDeviceConfig cfg = {\n"
             "    .id = 7,\n"
             "    .name = \"cam0\",\n"
             "    .channels = { 1, 2, 3 },\n"
             "    .origin = {\n"
             "        .x = 4,\n"
             "        .y = 5,\n"
             "    },\n"
             "    .gains = { 1.5000, 2.5000 },\n"
             "}" );
}

TEST_CASE( "yy::text::toString 无变量名", "[yypack][text]" )
{
    TextPoint p { 1, 2 };
    const std::string txt = yy::text::toString( p );
    REQUIRE( txt ==
             "TextPoint = {\n"
             "    .x = 1,\n"
             "    .y = 2,\n"
             "}" );
}

TEST_CASE( "yy::text::toDeclaration 代码声明形态", "[yypack][text]" )
{
    TextDeviceConfig cfg { 7, "cam0", { 1, 2 }, { 4, 5 }, { 1.0F, 2.0F } };

    const std::string decl = yy::text::toDeclaration( cfg, "cfg" );

    REQUIRE( decl ==
             "TextDeviceConfig cfg\n"
             "{\n"
             "    id = 7;\n"
             "    name = \"cam0\";\n"
             "    channels = {1,2};\n"
             "    origin = {x=4,y=5};\n"
             "    gains = {1.0000,2.0000};\n"
             "};" );
}

TEST_CASE( "TEXT 族成员自定义格式化", "[yypack][text]" )
{
    TextOrder order { 42, 12.5, true };
    const std::string txt = yy::text::toString( order, "order" );

    REQUIRE( txt.find( ".price = 12CNY," ) != std::string::npos );
    REQUIRE( txt.find( ".paid = 1," ) != std::string::npos );
}

TEST_CASE( "PRINT 族 operator<< 单行紧凑输出", "[yypack][print]" )
{
    TextDeviceConfig cfg { 7, "cam0", { 1, 2, 3 }, { 4, 5 }, { 1.5F, 2.5F } };

    std::ostringstream os;
    os << cfg;

    REQUIRE( os.str() ==
             "TextDeviceConfig{id=7,name=\"cam0\",channels={1,2,3},"
             "origin={x=4,y=5},gains={1.5000,2.5000}}" );
}

TEST_CASE( "PRINT 族成员自定义格式化", "[yypack][print]" )
{
    TextOrder order { 42, 12.5, true };

    std::ostringstream os;
    os << order;

    REQUIRE( os.str() == "TextOrder{id=42,price=12CNY,paid=1}" );
}

TEST_CASE( "TEXT 族与 PRINT 族元数据互相独立", "[yypack][text][print]" )
{
    // 同一类型可同时声明两个族：元数据容器不同，互不干扰
    REQUIRE( yy::detail::is_yypack_text<TextDeviceConfig>::value );
    REQUIRE( yy::detail::is_yypack_print<TextDeviceConfig>::value );
    REQUIRE( !yy::detail::is_yypack_text<int>::value );
    REQUIRE( !yy::detail::is_yypack_print<int>::value );
}

//=============================================================================
// 健壮性：部分成员声明（单向转换不报错，未声明成员不参与输出）
//=============================================================================

struct TextPartial
{
    int         id;
    std::string name;
    int         hidden1;  // 未声明：不参与输出
    double      hidden2;  // 未声明：不参与输出
};
YY_PACK_TEXT( TextPartial, id, name );

TEST_CASE( "TEXT 族部分成员声明输出正常", "[yypack][text]" )
{
    TextPartial in { 7, "cam0", 42, 1.5 };
    const std::string txt = yy::text::toString( in );

    // 只输出已声明成员
    REQUIRE( txt.find( "id = 7" ) != std::string::npos );
    REQUIRE( txt.find( "name = \"cam0\"" ) != std::string::npos );
    CHECK( txt.find( "hidden1" ) == std::string::npos );
    CHECK( txt.find( "hidden2" ) == std::string::npos );

    // toDeclaration 同样只含已声明成员
    const std::string decl = yy::text::toDeclaration( in, "cfg" );
    REQUIRE( decl.find( "id = 7" ) != std::string::npos );
    CHECK( decl.find( "hidden1" ) == std::string::npos );
}
