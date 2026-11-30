/************************************************************************
 * @brief QNX 平台 LogSaveCtrl 空实现
 *
 * QNX libc++ 8 无 std::filesystem::filesystem_error 的 typeinfo（见
 * 3rd/README.md）， debug_log_save.cpp 无法在 QNX 编译；但 debug_log.cpp 的
 * MessageLogger 仍引用 LogSaveCtrl
 * 的构造/init/saveMessage/flush。这里提供空实现满足链接，日志文件 落盘功能在
 * QNX 上不可用（本工程三端都关闭 yytools 自带日志宏，实际不会调用）。
 ************************************************************************/
#include "debug_log_save.h"

namespace yy {

LogSaveCtrl::LogSaveCtrl() noexcept
    : _file( nullptr )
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

}  // namespace yy
