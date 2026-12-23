/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 使用 TRY_CATCH 宏
 * @file    demo_exception.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <stdexcept>

#include "yy/YException.h"
#include "yy/YLibraryGuard.h"

using namespace yy;

void riskyOperation( int value )
{
    if ( value < 0 )
    {
        throw std::invalid_argument( "Negative value not allowed" );
    }
    if ( value == 0 )
    {
        throw std::runtime_error( "Zero value error" );
    }
    std::cout << "Operation successful with value: " << value << std::endl;
}

void nestedRisky()
{
    riskyOperation( -1 );
}

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Exception Handling Demo ===\n" << std::endl;

    // 测试1: 使用 TRY_CATCH 宏
    std::cout << "[Test 1] Using TRY_CATCH macro" << std::endl;
    TRY_CATCH( {
        std::cout << "  Trying risky operation..." << std::endl;
        riskyOperation( -5 );
    } );
    std::cout << "  After TRY_CATCH block" << std::endl;
    std::cout << std::endl;

    // 测试2: 正常操作
    std::cout << "[Test 2] Normal operation" << std::endl;
    TRY_CATCH( { riskyOperation( 42 ); } );
    std::cout << std::endl;

    // 测试3: 嵌套函数调用
    std::cout << "[Test 3] Nested function call" << std::endl;
    TRY_CATCH( {
        std::cout << "  Calling nestedRisky..." << std::endl;
        nestedRisky();
    } );
    std::cout << "  After nested call" << std::endl;
    std::cout << std::endl;

    // 测试4: 手动调用 processCatchException
    std::cout << "[Test 4] Manual exception handling" << std::endl;
    try
    {
        riskyOperation( 0 );
    }
    catch ( ... )
    {
        std::cout << "  Caught exception, calling processCatchException..."
                  << std::endl;
        YException::processCatchException();
    }
    std::cout << std::endl;

    std::cout << "=== Exception Handling demo completed! ===" << std::endl;
    return 0;
}
