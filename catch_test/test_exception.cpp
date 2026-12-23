/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_exception.cpp
 * @file    test_exception.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/YException.h：TRY_CATCH 宏包裹各类标准异常（在 catch(...)
 * 中调用 YException::processCatchException()）不崩溃；TRY_CATCH 正常路径
 * 不影响返回值与执行顺序。processCatchException 内部依赖 throw; 重抛，
 * 只能验证「不崩溃」，输出内容依赖日志模块，不做断言。
 ************************************************************************/

#include <stdexcept>
#include <string>

#include "yy/YException.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

namespace {

/************************************************************************
 * @brief   抛出指定类型的标准异常
 ************************************************************************/
int throwStdException( int kind )
{
    switch ( kind )
    {
        case 0:
            throw std::invalid_argument( "invalid arg" );
        case 1:
            throw std::out_of_range( "out of range" );
        case 2:
            throw std::runtime_error( "runtime error" );
        case 3:
            throw std::logic_error( "logic error" );
        case 4:
            throw std::bad_alloc();
        default:
            break;
    }
    return 0;
}

}  // namespace

TEST_CASE( "exception TRY_CATCH swallows standard exceptions" )
{
    SECTION( "invalid_argument" )
    {
        TRY_CATCH( throwStdException( 0 ); )
        SUCCEED( "no crash on invalid_argument" );
    }

    SECTION( "out_of_range" )
    {
        TRY_CATCH( throwStdException( 1 ); )
        SUCCEED( "no crash on out_of_range" );
    }

    SECTION( "runtime_error" )
    {
        TRY_CATCH( throwStdException( 2 ); )
        SUCCEED( "no crash on runtime_error" );
    }

    SECTION( "logic_error" )
    {
        TRY_CATCH( throwStdException( 3 ); )
        SUCCEED( "no crash on logic_error" );
    }

    SECTION( "bad_alloc" )
    {
        TRY_CATCH( throwStdException( 4 ); )
        SUCCEED( "no crash on bad_alloc" );
    }

    SECTION( "custom exception via catch all" )
    {
        TRY_CATCH( throw 42; )
        SUCCEED( "no crash on non std exception" );
    }
}

TEST_CASE( "exception TRY_CATCH keeps normal path result" )
{
    int result = 0;
    TRY_CATCH( result = throwStdException( 99 ); )
    CHECK( result == 0 );  // throwStdException 正常返回 0

    string text;
    TRY_CATCH( text = string( "ok" ); )
    CHECK( text == "ok" );
}

TEST_CASE( "exception TRY_CATCH skips code after throw" )
{
    bool reached = true;
    TRY_CATCH(
        throwStdException( 2 );
        reached = false; )
    // 异常被宏吞掉，throw 之后的赋值不应执行
    CHECK( reached );
}

TEST_CASE( "exception processCatchException in nested catch" )
{
    int caught = 0;
    TRY_CATCH(
        try
        {
            throw std::range_error( "range error" );
        }
        catch ( const std::length_error& )
        {
            caught = 1;
        } )
    // 内层 catch 类型不匹配，异常逃逸到外层 catch(...)，
    // processCatchException 按异常类型分派输出，不应崩溃
    CHECK( caught == 0 );
}
