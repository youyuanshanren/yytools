/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    bst_exception.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:15
 * **********************************************************************
 * @remarks
 *  * 标准异常
    logic_error
        invalid_argument
        domain_error
        length_error
        out_of_range
        future_error (C++11 起)
    runtime_error
        system_error (C++11 起)
            ios_base::failure (C++11 起)
            filesystem::filesystem_error (C++17 起)
        range_error
        overflow_error
        underflow_error
        regex_error (C++11 起)
        tx_exception (TM TS)
        nonexistent_local_time (C++20 起)
        ambiguous_local_time (C++20 起)
        format_error (C++20 起)
    bad_typeid
    bad_cast
        bad_any_cast (C++17 起)
    bad_optional_access (C++17 起)
    bad_expected_access (C++23 起)
    bad_weak_ptr (C++11 起)
    bad_function_call (C++11 起)
    bad_alloc
        bad_array_new_length (C++11 起)
    bad_exception
    ios_base::failure (C++11 前)
    bad_variant_access (C++17 起)
 ************************************************************************/
#include <exception>
#include <filesystem>
#include <future>
#include <ios>
#include <regex>
#include <stdexcept>

#include "bst_debug_log.h"
#include "bst_exception.h"

namespace db {

template <typename T>
void SysExceptionCode(const T& e)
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
    //     future_error (C++11 起)
    //==========================================================================
    catch (const std::invalid_argument& e)
    {
        bstCritica(
            "invalid_argument exception:"
            "%s",
            e.what());
    }
    catch (const std::domain_error& e)
    {
        bstCritica(
            "domain exception:"
            "%s",
            e.what());
    }
    catch (const std::length_error& e)
    {
        bstCritica(
            "length_error exception:"
            "%s",
            e.what());
    }
    catch (const std::out_of_range& e)
    {
        bstCritica(
            "out_of_range exception:"
            "%s",
            e.what());
    }
    catch (const std::future_error& e)
    {
        bstCritica(
            "out_of_range exception:"
            "%s",
            e.what());
    }

    //==========================================================================
    // runtime_error
    //     system_error (C++11 起)
    //         ios_base::failure (C++11 起)
    //         filesystem::filesystem_error (C++17 起)
    //     range_error
    //     overflow_error
    //     underflow_error
    //     regex_error (C++11 起)
    //     tx_exception (TM TS)
    //     nonexistent_local_time (C++20 起)
    //     ambiguous_local_time (C++20 起)
    //     format_error (C++20 起)
    //==========================================================================
    catch (const std::ios_base::failure& e)
    {
        bstCritica(
            "IO exception:"
            "%s",
            e.what());
        SysExceptionCode(e);
    }
    catch (const std::filesystem::filesystem_error& e)
    {
        bstCritica(
            "filesystem::filesystem_error:"
            "%s",
            e.what());
        SysExceptionCode(e);
    }

    catch (const std::system_error& e)
    {
        bstCritica(
            "system exception:"
            "%s",
            e.what());
        SysExceptionCode(e);
    }
    catch (const std::range_error& e)
    {
        bstCritica(
            "range_error exception:"
            "%s",
            e.what());
    }
    catch (const std::overflow_error& e)
    {
        bstCritica(
            "overflow_error exception:"
            "%s",
            e.what());
    }
    catch (const std::underflow_error& e)
    {
        bstCritica(
            "underflow_error exception:"
            "%s",
            e.what());
    }
    catch (const std::regex_error& e)
    {
        bstCritica(
            "regex_error exception:"
            "%s",
            e.what());
    }

    //==========================================================================
    // other
    //==========================================================================
    catch (const std::bad_typeid& e)
    {
        bstCritica(
            "bad_typeid exception:"
            "%s",
            e.what());
    }

    catch (const std::bad_cast& e)
    {
        bstCritica(
            "bad_cast exception:"
            "%s",
            e.what());
    }

    catch (const std::bad_weak_ptr& e)
    {
        bstCritica(
            "bad_weak_ptr exception:"
            "%s",
            e.what());
    }

    catch (const std::bad_function_call& e)
    {
        bstCritica(
            "bad_function_call exception:"
            "%s",
            e.what());
    }

    catch (const std::bad_alloc& e)
    {
        bstCritica(
            "bad_alloc exception:"
            "%s",
            e.what());
    }

    catch (const std::bad_exception& e)
    {
        bstCritica(
            "bad_exception exception:"
            "%s",
            e.what());
    }

    catch (const std::exception& e)
    {
        bstCritica(
            "exception:"
            "%s",
            e.what());
    }
    catch (...)
    {
        bstCritica("exception unkown");
    }
}
}  // namespace db
