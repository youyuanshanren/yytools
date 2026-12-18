/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_struct_str.cpp（C++17 结构体打印测试）
 * @file    test_struct_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-18
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <string>

#include "yy/yypack_reflect.h"
#include "yy/yypack_struct_str.h"

#include "catch.hpp"

struct TestPerson
{
    int         id;
    std::string name;
    float       score;
    bool        active;
};
YY_PACK_REFLECT( TestPerson, id, name, score, active );

struct TestDepartment
{
    int         dept_id;
    std::string dept_name;
    TestPerson  manager;
};
YY_PACK_REFLECT( TestDepartment, dept_id, dept_name, manager );

struct TestCompany
{
    std::string  name;
    int          employee_count;
    TestDepartment departments[ 2 ];
    int          codes[ 3 ];
};
YY_PACK_REFLECT( TestCompany, name, employee_count, departments, codes );

struct TestThirdParty
{
    int    x;
    char   tag;
    double values[ 2 ];
};
YY_PACK_REFLECT( TestThirdParty, x, tag, values );

TEST_CASE( "struct str basic and api" )
{
    TestPerson p { 1, "John Doe", 95.5F, true };

    std::string txt;
    YY_STRUCT_STR( p, txt );
    std::string fnTxt = yy::structToStr( p, "p" );

    CHECK( txt == fnTxt );
    CHECK( txt.find( "TestPerson p = {" ) != std::string::npos );
    CHECK( txt.find( ".id = 1," ) != std::string::npos );
    CHECK( txt.find( ".name = \"John Doe\"," ) != std::string::npos );
    CHECK( txt.find( ".score = 95.5000," ) != std::string::npos );
    CHECK( txt.find( ".active = 1," ) != std::string::npos );
    CHECK( txt.find( "};" ) != std::string::npos );

    std::string noName = yy::structToStr( p );
    CHECK( noName.find( "TestPerson = {" ) != std::string::npos );
    CHECK( noName.find( "TestPerson p" ) == std::string::npos );
}

TEST_CASE( "struct str nested and arrays" )
{
    TestDepartment dept {
        101,
        "Engineering",
        TestPerson { 1001, "Jane Smith", 98.0F, true }
    };
    std::string txt;
    YY_STRUCT_STR( dept, txt );
    CHECK( txt.find( "TestDepartment dept = {" ) != std::string::npos );
    CHECK( txt.find( ".dept_id = 101," ) != std::string::npos );
    CHECK( txt.find( ".dept_name = \"Engineering\"," ) != std::string::npos );
    CHECK( txt.find( ".manager = {" ) != std::string::npos );
    CHECK( txt.find( ".id = 1001," ) != std::string::npos );
    CHECK( txt.find( ".score = 98.0000," ) != std::string::npos );

    TestCompany company {
        "Tech Corp",
        500,
        { TestDepartment { 1, "R&D",
                           TestPerson { 101, "Dr. Alan", 99.0F, true } },
          TestDepartment { 2, "Marketing",
                           TestPerson { 102, "Ms. Lisa", 92.5F, false } } },
        { 7, 8, 9 }
    };
    std::string txt2;
    YY_STRUCT_STR( company, txt2 );
    CHECK( txt2.find( "TestCompany company = {" ) != std::string::npos );
    CHECK( txt2.find( ".name = \"Tech Corp\"," ) != std::string::npos );
    CHECK( txt2.find( ".departments = {" ) != std::string::npos );
    CHECK( txt2.find( ".codes = { 7, 8, 9 }" ) != std::string::npos );
    CHECK( txt2.find( "\"Marketing\"" ) != std::string::npos );

    TestThirdParty tp { 100, 'Z', { 2.5, 3.75 } };
    std::string     txt3;
    YY_STRUCT_STR( tp, txt3 );
    CHECK( txt3.find( ".x = 100," ) != std::string::npos );
    CHECK( txt3.find( ".tag = 90," ) != std::string::npos );
    CHECK( txt3.find( ".values = { 2.5, 3.75 }" ) != std::string::npos );
}
