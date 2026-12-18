/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   C++17 结构体可读字符串打印演示（yypack_struct_str.h）
 * @file    demo_struct_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-18
 * **********************************************************************
 * @remarks
 * 演示自有结构体、嵌套结构体、结构体数组、C 数值数组与第三方结构体的
 * 类外反射声明及 YY_STRUCT_STR 打印。
 ************************************************************************/
#include <iostream>
#include <string>

#include "yy/yypack_reflect.h"
#include "yy/yypack_struct_str.h"

struct Person
{
    int         id;
    std::string name;
    float       score;
    bool        active;
};
YY_PACK_REFLECT( Person, id, name, score, active );

struct Department
{
    int         dept_id;
    std::string dept_name;
    Person      manager;
};
YY_PACK_REFLECT( Department, dept_id, dept_name, manager );

struct Company
{
    std::string name;
    int         employee_count;
    Department  departments[ 2 ];
    int         codes[ 3 ];
};
YY_PACK_REFLECT( Company, name, employee_count, departments, codes );

// 第三方结构体：不修改定义，类外声明即可
struct ThirdPartyPoint
{
    int    x;
    char   tag;
    double values[ 2 ];
};
YY_PACK_REFLECT( ThirdPartyPoint, x, tag, values );

int main()
{
    Person p { 1, "John Doe", 95.5F, true };
    std::string txt1;
    YY_STRUCT_STR( p, txt1 );
    std::cout << txt1 << "\n\n";

    Department dept {
        101,
        "Engineering",
        Person { 1001, "Jane Smith", 98.0F, true }
    };
    std::string txt2 = yy::structToStr( dept, "dept" );
    std::cout << txt2 << "\n\n";

    Company company {
        "Tech Corp",
        500,
        { Department { 1, "R&D", Person { 101, "Dr. Alan", 99.0F, true } },
          Department { 2, "Marketing",
                       Person { 102, "Ms. Lisa", 92.5F, false } } },
        { 7, 8, 9 }
    };
    std::string txt3;
    YY_STRUCT_STR( company, txt3 );
    std::cout << txt3 << "\n\n";

    ThirdPartyPoint pt { 100, 'Z', { 2.5, 3.75 } };
    std::string txt4;
    YY_STRUCT_STR( pt, txt4 );
    std::cout << txt4 << "\n";

    return 0;
}
