#include <iostream>
#include <stdexcept>

#include "yy/exception.h"

void risky_operation( int value )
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

void nested_risky()
{
    risky_operation( -1 );
}

int main()
{
    std::cout << "=== Exception Handling Demo ===\n" << std::endl;

    // 测试1: 使用 TRY_CATCH 宏
    std::cout << "[Test 1] Using TRY_CATCH macro" << std::endl;
    TRY_CATCH( {
        std::cout << "  Trying risky operation..." << std::endl;
        risky_operation( -5 );
    } );
    std::cout << "  After TRY_CATCH block" << std::endl;
    std::cout << std::endl;

    // 测试2: 正常操作
    std::cout << "[Test 2] Normal operation" << std::endl;
    TRY_CATCH( { risky_operation( 42 ); } );
    std::cout << std::endl;

    // 测试3: 嵌套函数调用
    std::cout << "[Test 3] Nested function call" << std::endl;
    TRY_CATCH( {
        std::cout << "  Calling nested_risky..." << std::endl;
        nested_risky();
    } );
    std::cout << "  After nested call" << std::endl;
    std::cout << std::endl;

    // 测试4: 手动调用 ProcessCatchExeption
    std::cout << "[Test 4] Manual exception handling" << std::endl;
    try
    {
        risky_operation( 0 );
    }
    catch ( ... )
    {
        std::cout << "  Caught exception, calling ProcessCatchExeption..."
                  << std::endl;
        yy::ProcessCatchExeption();
    }
    std::cout << std::endl;

    std::cout << "=== Exception Handling demo completed! ===" << std::endl;
    return 0;
}
