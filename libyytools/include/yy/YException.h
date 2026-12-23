/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   异常信息打印：把 C++ 标准异常统一转成可读日志输出
 *          提供 processCatchException()，在 catch 块中调用即可按异常
 *          类型分派并输出详细信息；另提供 TRY_CATCH 宏做一层包装。
 * @file exception.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:17
 * **********************************************************************
 * @remarks
 * - processCatchException() 内部使用 `throw;` 重新抛出当前异常，
 *   因此**必须在 catch 块内调用**，否则行为未定义（无当前异常可重抛）。
 * - 覆盖 std::exception 派生体系中的常见类型：invalid_argument /
 *   domain_error / length_error / out_of_range / future_error /
 *   ios_base::failure / filesystem_error / system_error / range_error /
 *   overflow_error / regex_error / bad_typeid / bad_cast / bad_weak_ptr /
 *   bad_function_call / bad_alloc / bad_exception，以及兜底的
 *   std::exception 与 `catch(...)`。
 * - filesystem_error 的捕获受平台与宏影响：QNX（libc++ 8）缺少
 *   std::filesystem::filesystem_error 的 typeinfo，QNX 下整段
 *   filesystem 支持被隔离（见 src/exception.cpp）。
 * - 输出走 yyCritica 日志通道，因此需要先初始化日志模块才能看到内容。
 ************************************************************************/
#pragma once
#include "yy/export.h"

#define TRY_CATCH( fun )                         \
    try                                          \
    {                                            \
        fun                                      \
    }                                            \
    catch ( ... )                                \
    {                                            \
        yy::YException::processCatchException(); \
    }

namespace yy {

/************************************************************************
 * @brief   获取异常信息并打印
 * **********************************************************************
 * @remarks
 * @remarks 该函数要放在catch块中执行，这样它就不会影响其他代码
 ************************************************************************/
class YException
{
public:
    static YY_API void processCatchException();
};

}  // namespace yy
