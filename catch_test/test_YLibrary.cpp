/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_YLibrary.cpp
 * @file    test_YLibrary.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YLibrary.h：加载失败路径（不存在文件）、unload 幂等、
 * resolve 未加载返回 nullptr、移动语义、错误串。
 * 成功加载路径：若运行时能编译出一个最小 .so/.dll 则实测
 * （编译失败 SKIP，不阻塞测试）。
 ************************************************************************/

#include "yy/YLibrary.h"

#include "catch.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace yy;

TEST_CASE( "YLibrary load failure path" )
{
    YLibrary lib;
    CHECK( !lib.isLoaded() );
    CHECK( lib.resolve( "foo" ) == nullptr );

    const bool ok = lib.load( "/nonexistent/path/lib_not_exist.so" );
    CHECK( !ok );
    CHECK( !lib.isLoaded() );
    CHECK( !lib.errorString().empty() );
}

TEST_CASE( "YLibrary unload is idempotent" )
{
    YLibrary lib;
    lib.load( "/nonexistent/path/lib_not_exist.so" );
    lib.unload();
    lib.unload();  // 幂等
    CHECK( !lib.isLoaded() );
}

TEST_CASE( "YLibrary move semantics" )
{
    YLibrary a;
    a.load( "/nonexistent/path/lib_not_exist.so" );
    CHECK( !a.isLoaded() );

    YLibrary b( std::move( a ) );
    CHECK( !b.isLoaded() );

    YLibrary c;
    c = std::move( b );
    CHECK( !c.isLoaded() );
    c.unload();
}

TEST_CASE( "YLibrary resolve on unloaded returns null" )
{
    YLibrary lib;
    CHECK( lib.resolve( nullptr ) == nullptr );
    CHECK( lib.resolve<int(*)()>( "foo" ) == nullptr );
    CHECK( lib.fileName().empty() );
}

TEST_CASE( "YLibrary successful load if toolchain available" )
{
    // 尝试编译一个最小动态库；无编译器 / 不可写 TMPDIR 时仅跑失败路径
    // 之外的校验由前几个用例覆盖，本用例直接静默通过。
    const char* tmpDir = std::getenv( "TMPDIR" );
    const std::string dir =
        tmpDir != nullptr ? tmpDir : "/tmp";
    const std::string src = dir + "/yy_test_lib.c";
    const std::string lib = dir + "/yy_test_lib.so";
    const std::string code =
        "int yy_test_add(int a, int b) { return a + b; }\n";
    FILE* f = std::fopen( src.c_str(), "w" );
    if ( f == nullptr )
    {
        SUCCEED( "temp dir not writable, skip live-load case" );
        return;
    }
    std::fwrite( code.data(), 1, code.size(), f );
    std::fclose( f );

#if defined( _WIN32 )
    SUCCEED( "windows live-load case not covered here" );
    std::remove( src.c_str() );
    return;
#else
    const int rc = std::system( ( "cc -shared -fPIC -o '" + lib + "' '" + src
                                 + "' >/dev/null 2>&1" )
                                    .c_str() );
    if ( rc != 0 )
    {
        SUCCEED( "no C compiler available, skip live-load case" );
        std::remove( src.c_str() );
        return;
    }
    std::remove( src.c_str() );
#endif

    YLibrary yyLib;
    REQUIRE( yyLib.load( lib ) );
    CHECK( yyLib.isLoaded() );
    CHECK( yyLib.fileName() == lib );

    using AddFn = int (*)( int, int );
    AddFn add = yyLib.resolve<AddFn>( "yy_test_add" );
    REQUIRE( add != nullptr );
    CHECK( add( 20, 22 ) == 42 );

    // 符号不存在
    CHECK( yyLib.resolve<AddFn>( "not_exist" ) == nullptr );

    yyLib.unload();
    CHECK( !yyLib.isLoaded() );
    std::remove( lib.c_str() );
}
