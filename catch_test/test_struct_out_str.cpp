/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_struct_out_str.cpp
 * @file    test_struct_out_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/standalone/struct_out_str.h 的 C++17 退化行为：
 * 本头依赖 concepts 与 std::format，是 C++20 专属调试工具；工程按
 * C++17 编译，整个实现被 YY_HAS_CXX20 隔离，STR_STRU 退化为
 * 「只清空目标字符串」，XPACK_EXT_STR 退化为空宏。
 * C++20 下的真实结构化输出（"TestStruct{ field: value }" 等）需以
 * -std=c++20 单独构建验证，不在本测试范围。
 ************************************************************************/

#include <string>

#include "yy/standalone/struct_out_str.h"

#include "catch.hpp"

using namespace std;
// 注：yy/standalone/struct_out_str.h 独立于 yy 命名空间，
// 本文件不引入 using namespace yy。

//-------------------------------------------------------------------------
// C++17 退化模式下：XPACK_EXT_STR 是空宏，结构体保持普通定义即可
//-------------------------------------------------------------------------

struct SosStruct
{
    int         module_id;
    std::string str;
};

XPACK_EXT_STR( SosStruct, module_id, str )

struct SosThirdParty
{
    int    x;
    double d[ 2 ];
};

XPACK_EXT_STR( SosThirdParty, x, d )

TEST_CASE( "struct_out_str C++17 fallback compiles and clears target" )
{
    SosStruct obj;
    obj.module_id = 1;
    obj.str       = "abc";

    std::string txt = "will be cleared";
    STR_STRU( obj, txt );

    // C++17 退化行为：STR_STRU 只 clear 目标字符串，不产出内容
    CHECK( txt.empty() );

    // 再次调用仍为空，不崩溃
    STR_STRU( obj, txt );
    CHECK( txt.empty() );
}

TEST_CASE( "struct_out_str C++17 fallback accepts third party struct" )
{
    SosThirdParty tps;
    tps.x = 100;
    tps.d[ 0 ] = 2.5;
    tps.d[ 1 ] = 3.5;

    std::string txt;
    STR_STRU( tps, txt );
    CHECK( txt.empty() );
}

TEST_CASE( "struct_out_str C++17 fallback over existing content" )
{
    SosStruct obj;
    obj.module_id = 7;
    obj.str       = "whatever";

    std::string txt( 1024, 'x' );
    REQUIRE( txt.size() == 1024 );

    STR_STRU( obj, txt );
    CHECK( txt.empty() );
    CHECK( txt.capacity() >= 1024 );  // clear 不释放容量，仅清内容
}
