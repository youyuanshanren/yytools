/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   日志落盘降级实现（仅无文件系统能力平台按需使用）
 * @file    debug_log_save_stub.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 * 新版 debug_log_save.cpp 已改为纯 POSIX/Win32 实现（不再依赖
 * std::filesystem），QNX 直接使用正常实现；本文件保留为空降级备选，
 * 默认不参与构建。
 ************************************************************************/
#include "debug_log_save.h"

namespace yy {

LogSaveCtrl::LogSaveCtrl() noexcept
    : _impl( nullptr )
{
}

LogSaveCtrl::~LogSaveCtrl() = default;

bool LogSaveCtrl::init()
{
    return false;
}

void LogSaveCtrl::saveMessage( const char* buff, uint64_t len )
{
    (void)buff;
    (void)len;
}

void LogSaveCtrl::flush()
{
}

std::string LogSaveCtrl::getLastError() const
{
    return std::string();
}

void LogSaveCtrl::setLogCfg( const MsgLogCfg& cfg )
{
    (void)cfg;
}

void LogSaveCtrl::setLogCfg( MsgLogCfg&& cfg )
{
    (void)cfg;
}

}  // namespace yy
