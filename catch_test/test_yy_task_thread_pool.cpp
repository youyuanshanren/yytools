/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_yy_task_thread_pool.cpp
 * @file    test_yy_task_thread_pool.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <thread>

#include "yy/debug_log.h"
#include "yy/task_thread_pool.h"

#ifdef DEFINE_MOD_NAME
#undef DEFINE_MOD_NAME  // 头文件已给过默认值 "M"，这里覆盖为本模块名
#endif
#define DEFINE_MOD_NAME "test_thread_pool"
#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

void fun1( int slp )
{
    printf( "  hello, fun1 !  \n" );
    if ( slp > 0 )
    {
        printf( " ======= fun1 sleep %d  =========  \n", slp );
        std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
    }
}

struct gfun
{
    int operator()( int n )
    {
        printf( "%d  hello, gfun !  \n", n );
        return 42;
    }
};

class A
{
public:
    static int afun( int n = 0 )
    {
        std::cout << n << "  hello, afun !  " << std::endl;
        return n;
    }

    static std::string bfun( int n, std::string str, char c )
    {
        std::cout << n << "  hello, bfun !  " << str.c_str() << "  " << (int)c
                  << "  " << std::endl;
        return str;
    }

    static int cfun()
    {
        std::random_device r;
        std::default_random_engine e1( r() );
        std::uniform_int_distribution<int> uniformDist( 1, 6666 );
        return uniformDist( e1 );
    }
};

TEST_CASE( "case 1" )
{
    string test = "abcdefdhighj";
    auto& pool  = TaskThreadPool::getDefaultQueue();
    pool.startRun( 2 );

    auto f1 = []() { fun1( 100 ); };
    TaskWork task1;
    task1 = f1;

    pool.pushBack( task1 );
    pool.pushBack( []() { fun1( 200 ); } );
    pool.pushBack( f1 );

    for ( char i = 0; i < 10; i++ )
    {
        test[ i ] = i;
        pool.pushBack(
            [ = ]()
            {
                this_thread::sleep_for( chrono::microseconds( 1 ) );
                auto str = to_string( i );
                yyInfo( "%s %s", str.c_str(), test.c_str() );
            } );
    }
    this_thread::sleep_for( chrono::microseconds( 100 ) );

    auto ff = pool.commit( gfun {}, 0 );
    auto gg = pool.commit( &A::cfun );

    for ( int i = 0; i < 50; i++ )
    {
        pool.pushBack( [ = ]() { fun1( i * 100 ); } );
    }

    yyInfo( "gg.get: %d, ff.get : %d", gg.get(), ff.get() );
    future<std::string> gh = pool.commit( A::bfun, 9998, "mult args", 123 );
    yyInfo( "gh: %s", gh.get().c_str() );
    auto zz = pool.commit( []() -> int { return A::cfun(); } );
    yyInfo( "zz:%d", zz.get() );
    pool.waitStop();
    CHECK( 1 == 1 );
}