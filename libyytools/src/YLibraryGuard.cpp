/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   预先创建默认线程池，把惰性构造提前到已知时机
 * @file    library_guard.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YLibraryGuard.h"

#include "yy/YDebugLog.h"
#include "yy/YTaskThreadPool.h"
#include "yy/YTimer.h"

#ifndef YY_TOOLS_DBG_LEV
#define YY_TOOLS_DBG_LEV yy::Level_Error
#endif

namespace yy {

LibraryGuard::LibraryGuard()
{
    // 日志默认配置
    YMessageLoggerCtrl::setGlobalCategory( "YyTools" );
    YMessageLoggerCtrl::setLevel( YY_TOOLS_DBG_LEV );

    // 预先创建默认线程池，把惰性构造提前到已知时机
    YTaskThreadPool::getDefaultQueue();
}

LibraryGuard::~LibraryGuard()
{
    // 顺序：先停任务源头（定时器系统），再停任务执行者（线程池），
    // 最后冲刷日志。默认池对象有意泄漏、不 delete，晚到的任务只会
    // 入队无人消费，不会崩溃（见 task_thread_pool.cpp getDefaultQueue）。
    stopTimerSystem();
    YTaskThreadPool::getDefaultQueue().waitStop();
    YMessageLoggerCtrl::flush();
}

}  // namespace yy
