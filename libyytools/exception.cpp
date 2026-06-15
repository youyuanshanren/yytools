/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    exception.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:15
 * **********************************************************************
 * @remarks
 *  * 閺嶅洤鍣鍌氱埗
    logic_error
        invalid_argument
        domain_error
        length_error
        out_of_range
        future_error (C++11 鐠?
    runtime_error
        system_error (C++11 鐠?
            ios_base::failure (C++11 鐠?
            filesystem::filesystem_error (C++17 鐠?
        range_error
        overflow_error
        underflow_error
        regex_error (C++11 鐠?
        tx_exception (TM TS)
        nonexistent_local_time (C++20 鐠?
        ambiguous_local_time (C++20 鐠?
        format_error (C++20 鐠?
    bad_typeid
    bad_cast
        bad_any_cast (C++17 鐠?
    bad_optional_access (C++17 鐠?
    bad_expected_access (C++23 鐠?
    bad_weak_ptr (C++11 鐠?
    bad_function_call (C++11 鐠?
    bad_alloc
        bad_array_new_length (C++11 鐠?
    bad_exception
    ios_base::failure (C++11 閸?
    bad_variant_access (C++17 鐠?
 ************************************************************************/
#include "yy/exception.h"

#include <exception>
#include <filesystem>
#include <future>
#include <ios>
#include <regex>
#include <stdexcept>

#include "yy/debug_log.h"

namespace yy {

template <typename T>
void SysExceptionCode( const T& e )
{
    auto c = e.code();
    std::cerr << "[category]:" << c.category().name() << "[value]:" << c.value()
              << "[msg]:" << c.message();
    std::cerr << "[def category]:"
              << c.default_error_condition().category().name()
              << "[def value]:" << c.default_error_condition().value()
              << "[def msg]:" << c.default_error_condition().message();
}

void ProcessCatchExeption()
{
    // using namespace std;
    try
    {
        throw;
    }

    //==========================================================================
    // logic_error
    //     invalid_argument
    //     domain_error
    //     length_error
    //     out_of_range
    //     future_error (C++11 鐠?
    //==========================================================================
    catch ( const std::invalid_argument& e )
    {
        yyCritica( "invalid_argument exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::domain_error& e )
    {
        yyCritica( "domain exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::length_error& e )
    {
        yyCritica( "length_error exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::out_of_range& e )
    {
        yyCritica( "out_of_range exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::future_error& e )
    {
        yyCritica( "out_of_range exception:"
                   "%s",
                   e.what() );
    }

    //==========================================================================
    // runtime_error
    //     system_error (C++11 鐠?
    //         ios_base::failure (C++11 鐠?
    //         filesystem::filesystem_error (C++17 鐠?
    //     range_error
    //     overflow_error
    //     underflow_error
    //     regex_error (C++11 鐠?
    //     tx_exception (TM TS)
    //     nonexistent_local_time (C++20 鐠?
    //     ambiguous_local_time (C++20 鐠?
    //     format_error (C++20 鐠?
    //==========================================================================
    catch ( const std::ios_base::failure& e )
    {
        yyCritica( "IO exception:"
                   "%s",
                   e.what() );
        SysExceptionCode( e );
    }
    catch ( const std::filesystem::filesystem_error& e )
    {
        yyCritica( "filesystem::filesystem_error:"
                   "%s",
                   e.what() );
        SysExceptionCode( e );
    }

    catch ( const std::system_error& e )
    {
        yyCritica( "system exception:"
                   "%s",
                   e.what() );
        SysExceptionCode( e );
    }
    catch ( const std::range_error& e )
    {
        yyCritica( "range_error exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::overflow_error& e )
    {
        yyCritica( "overflow_error exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::underflow_error& e )
    {
        yyCritica( "underflow_error exception:"
                   "%s",
                   e.what() );
    }
    catch ( const std::regex_error& e )
    {
        yyCritica( "regex_error exception:"
                   "%s",
                   e.what() );
    }

    //==========================================================================
    // other
    //==========================================================================
    catch ( const std::bad_typeid& e )
    {
        yyCritica( "bad_typeid exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::bad_cast& e )
    {
        yyCritica( "bad_cast exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::bad_weak_ptr& e )
    {
        yyCritica( "bad_weak_ptr exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::bad_function_call& e )
    {
        yyCritica( "bad_function_call exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::bad_alloc& e )
    {
        yyCritica( "bad_alloc exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::bad_exception& e )
    {
        yyCritica( "bad_exception exception:"
                   "%s",
                   e.what() );
    }

    catch ( const std::exception& e )
    {
        yyCritica( "exception:"
                   "%s",
                   e.what() );
    }
    catch ( ... )
    {
        yyCritica( "exception unkown" );
    }
}
}  // namespace yy
