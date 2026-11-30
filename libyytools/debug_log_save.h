/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    debug_log_save.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-05-25 13:36
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once

#include <map>
#include <string>

#include "yy/debug_log.h"
#include "yy/global_macro.h"

using LogFileList = std::multimap<int64_t, std::string>;

namespace yy {

struct FileIdInfo
{
    int32_t id  = -1;
    size_t size = 0;
};

class LogSaveCtrl
{
    DELETE_COPY_MOVE( LogSaveCtrl )

public:
    LogSaveCtrl() noexcept;
    ~LogSaveCtrl();

    bool init();

    void saveMessage( const char* buff, uint64_t len );

    void flush();

    void setLogCfg( const MsgLogCfg& cfg ) { _cfg = cfg; };

    void setLogCfg( MsgLogCfg&& cfg ) { _cfg = std::move( cfg ); };

protected:
    std::string getCurrentFileName();

    void checkCurrentLogList();

    void deleteLogFile();

    void checkLogFileNum();

    void timeChangeFile();

    void initDataType();

    FileIdInfo getMaxFileID();

private:
    struct LogFile* _file;

    bool _bInit          = false;
    bool _check_size     = false;
    bool _check_file_num = false;

    int32_t _file_max_id = -1;

    MsgLogCfg _cfg;
    LogFileList _logList;
};
}  // namespace yy
