/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   枚举 <-> 字符串双向映射演示
 * @file    demo_enum_str.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 演示内容：
 * 1. YY_ENUM_DEFINE 注册枚举并打印全部条目；
 * 2. 值 -> 名字（含未注册值返回空串）；
 * 3. 名字 -> 值（optional 与 bool 两种接口）；
 * 4. 日志 / 配置场景的典型用法。
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/YEnumStr.h"
#include "yy/YString.h"

// 枚举与映射表同时生成（条目最多 32 个）
YY_ENUM_DEFINE( LogLevel, (Trace, 0), (Debug, 1), (Info, 2), (Warn, 3),
                (Error, 4), (Fatal, 5) )

YY_ENUM_DEFINE( Color, (Red, 1), (Green, 2), (Blue, 3) )

namespace {

/// 按名字解析日志级别，失败时回落到 Info
LogLevel parseLevel( const std::string& text )
{
    const std::string lower = yy::YString::toLower( text );
    // 演示：小写输入也能匹配（调用方自行归一化，映射表本身区分大小写）
    if ( const auto v = yy::stringToEnum<LogLevel>( text ) )
    {
        return *v;
    }
    for ( int i = 0; i < static_cast<int>( yy::enumCount<LogLevel>() ); ++i )
    {
        const LogLevel lv = static_cast<LogLevel>( i );
        if ( yy::YString::toLower( yy::enumToString( lv ) ) == lower )
        {
            return lv;
        }
    }
    return LogLevel::Info;
}

}  // namespace

int main()
{
    std::printf( "==== 枚举字符串映射演示 ====\n" );

    // ---------------------------------------------------------------
    // 1) 打印全部条目
    // ---------------------------------------------------------------
    std::printf( "\n[1] LogLevel（共 %zu 项）\n", yy::enumCount<LogLevel>() );
    for ( int i = 0; i < static_cast<int>( yy::enumCount<LogLevel>() ); ++i )
    {
        const LogLevel lv = static_cast<LogLevel>( i );
        std::printf( "  %d -> %s\n", i, yy::enumToString( lv ) );
    }

    // ---------------------------------------------------------------
    // 2) 值 -> 名字
    // ---------------------------------------------------------------
    std::printf( "\n[2] 值 -> 名字\n" );
    std::printf( "  enumToString(Color::Red)  = %s\n",
                 yy::enumToString( Color::Red ) );
    std::printf( "  enumToString(未注册值 99) = \"%s\"\n",
                 yy::enumToString( static_cast<Color>( 99 ) ) );

    // ---------------------------------------------------------------
    // 3) 名字 -> 值
    // ---------------------------------------------------------------
    std::printf( "\n[3] 名字 -> 值\n" );
    const auto blue = yy::stringToEnum<Color>( "Blue" );
    std::printf( "  stringToEnum<Color>(\"Blue\") = %s (%d)\n",
                 blue ? yy::enumToString( *blue ) : "nullopt",
                 blue ? static_cast<int>( *blue ) : -1 );
    std::printf( "  stringToEnum<Color>(\"blue\") = %s\n",
                 yy::stringToEnum<Color>( "blue" ) ? "命中" : "nullopt" );

    Color out = Color::Red;
    const bool hit = yy::enumFromString( "Green", out );
    std::printf( "  enumFromString(\"Green\") = %d, out = %s\n", hit ? 1 : 0,
                 yy::enumToString( out ) );

    // ---------------------------------------------------------------
    // 4) 配置 / 日志典型用法
    // ---------------------------------------------------------------
    std::printf( "\n[4] 配置字符串解析（大小写不敏感由调用方归一化）\n" );
    const char* inputs[] = { "warn", "ERROR", "Info", "verbose" };
    for ( const char* in : inputs )
    {
        const LogLevel lv = parseLevel( in );
        std::printf( "  \"%s\" -> %s (级别 %d)\n", in, yy::enumToString( lv ),
                     static_cast<int>( lv ) );
    }

    std::printf( "\n==== 枚举字符串映射演示完成 ====\n" );
    return 0;
}
