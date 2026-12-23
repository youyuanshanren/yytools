/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    debug_log_save.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-05-25 15:13
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "debug_log_save.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>

#include "yy/YDateTime.h"
#include "yy/YDebugLog.h"
#include "yy/YFs.h"
#include "yy/YString.h"

namespace yy {

namespace stdfs = std::filesystem;

struct LogFile
{
    DELETE_COPY_MOVE( LogFile )

    LogFile() = default;

    ~LogFile() { outfile.close(); }

    void setFileName( std::string&& fullFileName )
    {
        if ( filename != fullFileName )
        {
            filename = fullFileName;
        }
        else
        {
            return;
        }

        static uint32_t num = 0;
        yyInfo( "set file name:%s, times:%u", fullFileName.c_str(), ++num );
        if ( outfile.is_open() )
        {
            outfile.flush();
            outfile.close();
        }

        outfile.open( fullFileName, std::ios::out | std::ios::app );
        std::string filehead = "\n##########################\n"
                               "#log file begin\n"
                               "##########################\n";

        current_size = stdfs::file_size( fullFileName ) + filehead.size();
        outfile << filehead;
    }

    void write( const char* buff, uint64_t len )
    {
        if ( outfile.is_open() )
        {
            outfile.write( buff, TO_LONG( len ) );
            current_size += len;
        }
    }

    void flush()
    {
        if ( outfile.is_open() )
        {
            outfile.flush();
        }
    }

    std::string filename;
    std::ofstream outfile;
    uint64_t current_size { 0 };
};

LogSaveCtrl::LogSaveCtrl() noexcept
    : _file( new LogFile )
{
}

LogSaveCtrl::~LogSaveCtrl()
{
    flush();
    delete _file;
}

bool LogSaveCtrl::init()
{
    if ( _bInit )
    {
        return true;
    }

    if ( !yy::exists( _cfg.file_path ) )
    {
        auto err = stdfs::create_directories( _cfg.file_path );
        if ( !err )
        {
            yyError( "log file save path create error!" );
            return false;
        }
    }

    switch ( _cfg.name_type )
    {
        case Name_Fixed :
            _file->setFileName( _cfg.file_path + "/" + getCurrentFileName() );
            _check_size     = false;
            _check_file_num = false;
            yyInfo(
                "The log file name is fixed. The size and number of files are"
                "not checked" );
            return _bInit = true;

        case Name_Date :
            _check_size = false;
            yyInfo( "The log file name by date. The size of files are not "
                    "checked" );
            initDataType();
            timeChangeFile();
            break;

        case Name_FixedOrder :
        case Name_DateTime :
            _check_size = _cfg.max_file_size > 0;
            _file->setFileName( _cfg.file_path + "/" + getCurrentFileName() );
            break;

        default :
            break;
    }

    if ( _cfg.max_files_num > 1 )
    {
        _check_file_num = true;
        checkLogFileNum();
    }

    return _bInit = true;
}

void LogSaveCtrl::saveMessage( const char* buff, uint64_t len )
{
    if ( _check_size && _file->current_size + len > _cfg.max_file_size )
    {
        _file->setFileName( _cfg.file_path + "/" + getCurrentFileName() );

        if ( _check_file_num )
        {
            checkLogFileNum();
        }
    }

    _file->write( buff, len );
}

void LogSaveCtrl::flush()
{
    _file->flush();
}

std::string LogSaveCtrl::getCurrentFileName()
{
    std::string data;  // = getCurrentTimestamp("");
    if ( _cfg.file_name_prefix.empty() )
    {
        _cfg.file_name_prefix = YString::getSelfProcessName() + ".log";
    }

    switch ( _cfg.name_type )
    {
        case Name_Fixed :
            return _cfg.file_name_prefix;

        case Name_FixedOrder :
            if ( _file_max_id < 0 )
            {
                checkCurrentLogList();
                FileIdInfo info = getMaxFileID();
                _file_max_id    = info.id;
                if ( info.size >= _cfg.max_file_size )
                {
                    ++_file_max_id;
                }
            }
            else
            {
                ++_file_max_id;
            }
            return _cfg.file_name_prefix + "_" + std::to_string( _file_max_id )
                   + ".log";

        case Name_Date :
            data = YDateTime::getCurrentTimestamp( "%Y%m%d" );
            break;

        case Name_DateTime :
            data = YDateTime::getCurrentTimestamp( "%Y%m%d%H%M%S" );
            break;

        default :
            break;
    }

    return _cfg.file_name_prefix + "_" + data + ".log";
}

void LogSaveCtrl::checkCurrentLogList()
{
    stdfs::directory_iterator entry( _cfg.file_path );
    _logList.clear();

    for ( const auto& it : entry )
    {
        const auto& path = it.path();
        if ( path.extension() == ".log" )
        {
            auto time =
                YDateTime::getWriteReadTimeSecondCount( path.string().c_str() );
            _logList.emplace( time, path.string() );
        }
    }

    yyInfo( "check log file num:%ld", _logList.size() );
}

void LogSaveCtrl::deleteLogFile()
{
    if ( _cfg.max_files_num < _logList.size() )
    {
        uint32_t delete_num =
            static_cast<uint32_t>( _logList.size() ) - _cfg.max_files_num;

        for ( uint32_t i = 0; i < delete_num; ++i )
        {
            auto it = _logList.begin();
            yyInfo( "Too many log files. Delete the earliest log files:[%s]",
                    it->second.c_str() );
            stdfs::remove( it->second );
            _logList.erase( it );
        }
    }
}

void LogSaveCtrl::checkLogFileNum()
{
    checkCurrentLogList();
    deleteLogFile();
}

void LogSaveCtrl::timeChangeFile()
{
    // TODO (wyl): 按日期自动重命名文件
    // 重启次日定时器
    _file->setFileName( _cfg.file_path + "/" + getCurrentFileName() );
}

void LogSaveCtrl::initDataType()
{
    // TODO (wyl):添加定时器，连接超时信号与槽
}

FileIdInfo LogSaveCtrl::getMaxFileID()
{
    FileIdInfo info;
    const std::regex ver_reg( R"(_\d+)" );
    std::smatch pieces_match;
    std::string name;

    for ( const auto& it : _logList )
    {
        // auto name = it.second
        if ( std::regex_search( it.second, pieces_match, ver_reg ) )
        {
            int32_t id = 0;
            auto str   = pieces_match[ 0 ].str();
            std::from_chars( str.data() + 1, str.data() + str.length(), id );

            if ( id > info.id )
            {
                info.id = id;
                name    = it.second;
            }
        }
    }

    if ( info.id < 0 )
    {
        info.size = 0;
        info.id   = 0;
    }
    else
    {
        info.size = stdfs::file_size( name );
    }

    return info;
}

}  // namespace yy
