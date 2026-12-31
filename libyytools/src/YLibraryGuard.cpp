/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   库生命周期 RAII 保护入口（内部转交运行时引用计数）
 * @file    YLibraryGuard.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YLibraryGuard.h"

#include "library_runtime.h"

namespace yy {

LibraryGuard::LibraryGuard()
{
    detail::libraryGuardAcquire();
}

LibraryGuard::~LibraryGuard()
{
    detail::libraryGuardRelease();
}

}  // namespace yy
