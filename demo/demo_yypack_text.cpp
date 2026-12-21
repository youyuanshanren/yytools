/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack TEXT / PRINT 族演示（yypack_text.h / yypack_print.h）
 * @file    demo_yypack_text.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. TEXT 族：结构体 → 可读字符串（yy::text::toString）；
 *   2. TEXT 族：结构体 → 代码声明（yy::text::toDeclaration）；
 *   3. PRINT 族：重载 operator<<，std::cout << obj 单行紧凑打印；
 *   4. 成员自定义格式化 C( func, member )：把 double 成员格式化成金额；
 *   5. 嵌套结构体：嵌套类型各自声明对应族的宏才会被递归处理。
 *
 * 说明：TEXT / PRINT 两族语法完全一致，只有 C 组的参数个数相同（都是
 * 「函数 + 成员」），但两族的 C 函数彼此独立 —— 想让两个族输出不同形态，
 * 就写两个不同的格式化函数（本例 formatAmount / formatAmountCompact）。
 ************************************************************************/
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "yy/yypack_print.h"
#include "yy/yypack_text.h"

/************************************************************************
 * @brief   TEXT 族成员自定义格式化：金额（可读形态）
 * @param   value     成员值
 * @param   fieldName 字段名（宏传入，便于同一函数处理多个成员）
 * @return  std::string 格式化后的文本
 ************************************************************************/
static std::string formatAmount( const double& value, const char* fieldName )
{
    std::ostringstream os;
    os << std::fixed << std::setprecision( 2 ) << value << " CNY ("
       << ( fieldName != nullptr ? fieldName : "" ) << ")";
    return os.str();
}

/************************************************************************
 * @brief   PRINT 族成员自定义格式化：金额（紧凑形态）
 * @param   value     成员值
 * @param   fieldName 字段名
 * @return  std::string 格式化后的文本
 ************************************************************************/
static std::string formatAmountCompact( const double& value, const char* fieldName )
{
    std::ostringstream os;
    os << std::fixed << std::setprecision( 2 ) << value << "CNY";
    (void)fieldName;
    return os.str();
}

// 嵌套结构体：TEXT / PRINT 两族各自声明一次
struct TextChannel
{
    int         index;
    std::string name;
    bool        enabled;
};
YY_PACK_TEXT( TextChannel, index, name, enabled );
YY_PACK_PRINT( TextChannel, index, name, enabled );

// 主结构体：TEXT / PRINT 两族各自声明一次
struct TextDeviceConfig
{
    int                 id;
    std::string         name;
    double              price;
    std::vector<int>    channels;
    TextChannel         primary;
};
YY_PACK_TEXT_MEMBER( TextDeviceConfig,
                     O(id),
                     O(name),
                     C( formatAmount, price ),  // 只有 price 走自定义格式化
                     O(channels),
                     O(primary) );
YY_PACK_PRINT_MEMBER( TextDeviceConfig,
                      O(id),
                      O(name),
                      C( formatAmountCompact, price ),
                      O(channels),
                      O(primary) );

static bool check( bool cond, const char* what )
{
    if ( !cond )
    {
        std::cout << "[FAIL] " << what << std::endl;
    }
    return cond;
}

int main()
{
    std::cout << "=== yypack TEXT / PRINT Demo ===" << std::endl;
    bool ok = true;

    TextDeviceConfig cfg { 7, "cam0", 12.5, { 1, 2, 3 }, { 0, "ch0", true } };

    // 1. TEXT 族：可读值（多行、带字段名与类型名）
    std::string readable = yy::text::toString( cfg, "cfg" );
    std::cout << "[toString]\n" << readable << std::endl;
    ok = check( readable.find( "TextDeviceConfig cfg = {" ) != std::string::npos,
                "toString contains type and variable name" )
         && check( readable.find( ".price = 12.50 CNY (price)," ) != std::string::npos,
                   "toString uses custom format for price" )
         && check( readable.find( ".primary = {" ) != std::string::npos,
                   "toString renders nested struct" )
         && ok;

    // 2. TEXT 族：可读值（不传变量名）
    std::cout << "[toString no-name]\n" << yy::text::toString( cfg ) << std::endl;
    ok = check( yy::text::toString( cfg ).find( "cfg" ) == std::string::npos,
                "toString without name omits variable name" )
         && ok;

    // 3. TEXT 族：代码声明形态（供代码生成器消费）
    std::string decl = yy::text::toDeclaration( cfg, "cfg" );
    std::cout << "[toDeclaration]\n" << decl << std::endl;
    ok = check( decl.find( "TextDeviceConfig cfg" ) != std::string::npos,
                "toDeclaration contains type and variable name" )
         && check( decl.find( "id = 7;" ) != std::string::npos,
                   "toDeclaration contains field assignment" )
         && ok;

    // 4. PRINT 族：std::cout << obj 直接打印（单行紧凑）
    std::ostringstream printed;
    printed << cfg;
    std::cout << "[print] " << printed.str() << std::endl;
    ok = check( printed.str().find( "TextDeviceConfig{" ) == 0,
                "print output starts with type name" )
         && check( printed.str().find( "price=12.50CNY" ) != std::string::npos,
                   "print uses compact custom format for price" )
         && check( printed.str().find( "primary={index=0,name=\"ch0\",enabled=1}" )
                       != std::string::npos,
                   "print renders nested struct compactly" )
         && ok;

    // 5. 嵌套类型单独打印（各自声明宏后才可被递归处理）
    TextChannel ch { 0, "ch0", true };
    std::ostringstream printedCh;
    printedCh << ch;
    std::cout << "[print nested] " << printedCh.str() << std::endl;
    ok = check( printedCh.str() == "TextChannel{index=0,name=\"ch0\",enabled=1}",
                "nested type prints itself" )
         && ok;

    std::cout << "=== yypack TEXT / PRINT Demo " << ( ok ? "PASS" : "FAIL" )
              << " ===" << std::endl;
    return ok ? 0 : 1;
}
