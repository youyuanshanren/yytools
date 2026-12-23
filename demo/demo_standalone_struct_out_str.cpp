/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 简单结构体
 * @file    demo_struct_out_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <string>

#include "yy/YLibraryGuard.h"
#include "yy/standalone/struct_out_str.h"

struct Person
{
    int id;
    std::string name;
    float score;
    bool active;
};

XPACK_EXT_STR( Person, id, name, score, active );

struct Department
{
    int dept_id;
    std::string dept_name;
    Person manager;
};

XPACK_EXT_STR( Department, dept_id, dept_name, manager );

struct Company
{
    std::string name;
    int employee_count;
    Department departments[ 2 ];
};

XPACK_EXT_STR( Company, name, employee_count, departments );

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Struct to String Demo ===\n" << std::endl;

    // 测试1: 简单结构体
    std::cout << "[Test 1] Simple struct" << std::endl;
    Person p = { 1, "John Doe", 95.5f, true };
    std::string str1;
    STR_STRU( p, str1 );
    std::cout << str1 << std::endl;
    std::cout << std::endl;

    // 测试2: 嵌套结构体
    std::cout << "[Test 2] Nested struct" << std::endl;
    Department dept = {
        101, "Engineering", { 1001, "Jane Smith", 98.0f, true }
    };
    std::string str2;
    STR_STRU( dept, str2 );
    std::cout << str2 << std::endl;
    std::cout << std::endl;

    // 测试3: 包含数组的结构体
    std::cout << "[Test 3] Struct with array" << std::endl;
    Company company = {
        "Tech Corp",
        500,
        { { 1, "R&D", { 101, "Dr. Alan", 99.0f, true } },
          { 2, "Marketing", { 102, "Ms. Lisa", 92.5f, false } } }
    };
    std::string str3;
    STR_STRU( company, str3 );
    std::cout << str3 << std::endl;
    std::cout << std::endl;

    std::cout << "=== Struct to String demo completed! ===" << std::endl;
    return 0;
}