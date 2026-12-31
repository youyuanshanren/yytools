/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   日志文件落盘实现（原生 POSIX/Win32，不依赖 std::filesystem）
 * @file    debug_log_save.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * - 使用 FILE* + libc 缓冲批量写入，避免逐行 ofstream 开销。
 * - 目录创建、遍历、文件大小/时间均走原生 API，QNX 可用。
 * - 保留旧命名/轮转语义，并修复 Name_Date 跨天不切文件的问题。
 ************************************************************************/
#include "debug_log_save.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "yy/YString.h"

namespace yy {

namespace {

struct StatInfo
{
    bool exists   = false;
    uint64_t size = 0;
    int64_t mtime = 0;
};

StatInfo statPath( const std::string& path )
{
    StatInfo info;
#ifdef _WIN32
    struct _stat st;
    if ( _stat( path.c_str(), &st ) == 0 )
    {
        info.exists = true;
        info.size   = static_cast<uint64_t>( st.st_size );
        info.mtime  = static_cast<int64_t>( st.st_mtime );
    }
#else
    struct stat st;
    if ( ::stat( path.c_str(), &st ) == 0 )
    {
        info.exists = true;
        info.size   = static_cast<uint64_t>( st.st_size );
        info.mtime  = static_cast<int64_t>( st.st_mtime );
    }
#endif
    return info;
}

bool pathExists( const std::string& path )
{
    return statPath( path ).exists;
}

void makeDirectory( const std::string& path )
{
    if ( path.empty() )
    {
        return;
    }
#ifdef _WIN32
    _mkdir( path.c_str() );
#else
    ::mkdir( path.c_str(), 0755 );
#endif
}

void makeDirectories( const std::string& path )
{
    if ( path.empty() )
    {
        return;
    }
    std::string cur;
    cur.reserve( path.size() );
    for ( size_t i = 0; i < path.size(); ++i )
    {
        const char c = path[ i ];
        cur.push_back( c );
        if ( c == '/' || c == '\\' )
        {
            if ( cur.size() > 1 && !( cur.size() == 3 && cur[ 1 ] == ':' ) )
            {
                makeDirectory( cur );
            }
        }
    }
    makeDirectory( cur );
}

std::string formatLocalTime( const char* format )
{
    const std::time_t now = std::time( nullptr );
    std::tm tm {};
#ifdef _WIN32
    localtime_s( &tm, &now );
#else
    localtime_r( &now, &tm );
#endif
    char buf[ 64 ];
    buf[ 0 ] = '\0';
    std::strftime( buf, sizeof( buf ), format, &tm );
    return std::string( buf );
}

struct DirItem
{
    std::string name;
    std::string fullPath;
    int64_t mtime = 0;
    uint64_t size = 0;
};

std::vector<DirItem> listDirectory( const std::string& dir )
{
    std::vector<DirItem> items;
#ifdef _WIN32
    const std::string pattern = dir + "\\*";
    WIN32_FIND_DATAA fd {};
    HANDLE h = FindFirstFileA( pattern.c_str(), &fd );
    if ( h == INVALID_HANDLE_VALUE )
    {
        return items;
    }
    do
    {
        const std::string name = fd.cFileName;
        if ( name == "." || name == ".." )
        {
            continue;
        }
        DirItem item;
        item.name         = name;
        item.fullPath     = dir + "\\" + name;
        const StatInfo st = statPath( item.fullPath );
        item.mtime        = st.mtime;
        item.size         = st.size;
        items.push_back( std::move( item ) );
    }
    while ( FindNextFileA( h, &fd ) );
    FindClose( h );
#else
    DIR* d = ::opendir( dir.c_str() );
    if ( d == nullptr )
    {
        return items;
    }
    struct dirent* ent = nullptr;
    while ( ( ent = ::readdir( d ) ) != nullptr )
    {
        const std::string name = ent->d_name;
        if ( name == "." || name == ".." )
        {
            continue;
        }
        DirItem item;
        item.name         = name;
        item.fullPath     = dir + "/" + name;
        const StatInfo st = statPath( item.fullPath );
        item.mtime        = st.mtime;
        item.size         = st.size;
        items.push_back( std::move( item ) );
    }
    ::closedir( d );
#endif
    return items;
}

bool endsWith( const std::string& s, const std::string& suffix )
{
    return s.size() >= suffix.size()
           && s.compare( s.size() - suffix.size(), suffix.size(), suffix ) == 0;
}

const char* kFileHead = "\n##########################\n"
                        "#log file begin\n"
                        "##########################\n";

}  // namespace

struct LogSaveCtrl::Impl
{
    DELETE_COPY_MOVE( Impl )

    Impl() = default;

    ~Impl() { closeFile(); }

    static bool isDigits( const std::string& s, size_t pos, size_t len )
    {
        if ( len == 0 || pos + len > s.size() )
        {
            return false;
        }
        for ( size_t i = 0; i < len; ++i )
        {
            const char c = s[ pos + i ];
            if ( c < '0' || c > '9' )
            {
                return false;
            }
        }
        return true;
    }

    static int32_t parseIntAt( const std::string& s, size_t pos, size_t len )
    {
        int64_t value = 0;
        for ( size_t i = 0; i < len; ++i )
        {
            value = value * 10 + ( s[ pos + i ] - '0' );
            if ( value > 2147483647LL )
            {
                value = 2147483647LL;
                break;
            }
        }
        return static_cast<int32_t>( value );
    }

    static std::string basenameOf( const std::string& full )
    {
        const size_t slash = full.find_last_of( "/\\" );
        return ( slash == std::string::npos ) ? full : full.substr( slash + 1 );
    }

    void closeFile()
    {
        if ( fp != nullptr )
        {
            std::fflush( fp );
            std::fclose( fp );
            fp = nullptr;
        }
    }

    bool openFile( const std::string& fullName )
    {
        closeFile();
        FILE* f = std::fopen( fullName.c_str(), "ab" );
        if ( f == nullptr )
        {
            last_error = "open log file failed: " + fullName + ": "
                         + std::strerror( errno );
            return false;
        }
        fp       = f;
        filename = fullName;
        // 使用 libc 缓冲批量写入
        std::setvbuf( fp, nullptr, _IOFBF, 64 * 1024 );
        const StatInfo st       = statPath( fullName );
        const uint64_t existing = st.exists ? st.size : 0;
        std::fwrite( kFileHead, 1, std::strlen( kFileHead ), fp );
        current_size        = existing + std::strlen( kFileHead );
        file_date_str       = formatLocalTime( "%Y%m%d" );
        last_date_check_sec = 0;
        return true;
    }

    void setCfg( const MsgLogCfg& c ) { cfg = c; }

    void resolvePrefix()
    {
        if ( cfg.file_name_prefix.empty() )
        {
            prefix_default = true;
            prefix_base    = YString::getSelfProcessName();
        }
        else
        {
            prefix_default = false;
            prefix_base    = cfg.file_name_prefix;
        }
        prefix_with_us = prefix_base + "_";
    }

    std::string makeFixedName() const
    {
        return prefix_default ? prefix_base + ".log" : prefix_base;
    }

    std::string makeOrderName( int32_t id ) const
    {
        return prefix_base + "_" + std::to_string( id ) + ".log";
    }

    static std::string seqSuffix( int32_t seq )
    {
        return seq > 0 ? "_" + std::to_string( seq ) : std::string();
    }

    std::string makeDateName( const std::string& date, int32_t seq ) const
    {
        return prefix_base + "_" + date + seqSuffix( seq ) + ".log";
    }

    std::string makeDateTimeName( const std::string& base, int32_t seq ) const
    {
        return prefix_base + "_" + base + seqSuffix( seq ) + ".log";
    }

    /// 只识别属于当前前缀与命名模式的托管日志文件，避免误删其它日志
    bool matchesManagedFile( const std::string& name ) const
    {
        if ( cfg.name_type == Name_Fixed )
        {
            return false;
        }
        const size_t pLen = prefix_with_us.size();
        if ( name.size() <= pLen + 4
             || name.compare( 0, pLen, prefix_with_us ) != 0
             || !endsWith( name, ".log" ) )
        {
            return false;
        }
        const size_t midLen = name.size() - pLen - 4;
        switch ( cfg.name_type )
        {
            case Name_FixedOrder :
                return isDigits( name, pLen, midLen );

            case Name_Date :
                if ( midLen == 8 && isDigits( name, pLen, 8 ) )
                {
                    return true;
                }
                if ( midLen > 9 && isDigits( name, pLen, 8 )
                     && name[ pLen + 8 ] == '_'
                     && isDigits( name, pLen + 9, midLen - 9 ) )
                {
                    return true;
                }
                return false;

            case Name_DateTime :
                if ( midLen == 14 && isDigits( name, pLen, 14 ) )
                {
                    return true;
                }
                if ( midLen > 15 && isDigits( name, pLen, 14 )
                     && name[ pLen + 14 ] == '_'
                     && isDigits( name, pLen + 15, midLen - 15 ) )
                {
                    return true;
                }
                return false;

            default :
                return false;
        }
    }

    bool parseDateSeq( const std::string& name,
                       const std::string& date,
                       int32_t& seqOut ) const
    {
        const std::string p = prefix_with_us + date;
        if ( name.size() <= p.size() + 4 || name.compare( 0, p.size(), p ) != 0
             || !endsWith( name, ".log" ) )
        {
            return false;
        }
        const size_t pLen   = p.size();
        const size_t midLen = name.size() - pLen - 4;
        if ( midLen == 0 )
        {
            seqOut = 0;
            return true;
        }
        if ( midLen >= 2 && name[ pLen ] == '_'
             && isDigits( name, pLen + 1, midLen - 1 ) )
        {
            seqOut = parseIntAt( name, pLen + 1, midLen - 1 );
            return true;
        }
        return false;
    }

    void scanLogList()
    {
        logList.clear();
        const auto items = listDirectory( cfg.file_path );
        for ( const auto& item : items )
        {
            if ( matchesManagedFile( item.name ) )
            {
                logList.emplace( item.mtime, item.fullPath );
            }
        }
    }

    void deleteLogFile()
    {
        while ( logList.size() > cfg.max_files_num )
        {
            auto it = logList.begin();
            if ( it == logList.end() )
            {
                break;
            }
            // 永不删除当前正在写入的活动文件
            if ( it->second == filename )
            {
                ++it;
                if ( it == logList.end() )
                {
                    break;
                }
            }
            std::remove( it->second.c_str() );
            logList.erase( it );
        }
    }

    void checkLogFileNum()
    {
        scanLogList();
        deleteLogFile();
    }

    FileIdInfo getMaxFileID()
    {
        FileIdInfo info;
        info.id   = -1;
        info.size = 0;
        std::string bestPath;

        const size_t pLen = prefix_with_us.size();
        for ( const auto& kv : logList )
        {
            const std::string name = basenameOf( kv.second );
            if ( name.size() <= pLen + 4
                 || name.compare( 0, pLen, prefix_with_us ) != 0
                 || !endsWith( name, ".log" ) )
            {
                continue;
            }
            const size_t midLen = name.size() - pLen - 4;
            if ( !isDigits( name, pLen, midLen ) )
            {
                continue;
            }
            const int32_t value = parseIntAt( name, pLen, midLen );
            if ( value > info.id )
            {
                info.id  = value;
                bestPath = kv.second;
            }
        }

        if ( info.id < 0 )
        {
            info.id   = 0;
            info.size = 0;
        }
        else
        {
            const StatInfo st = statPath( bestPath );
            info.size         = st.exists ? static_cast<size_t>( st.size ) : 0;
        }
        return info;
    }

    bool init()
    {
        if ( initialized )
        {
            return true;
        }
        last_error.clear();
        if ( cfg.file_path.empty() )
        {
            last_error = "log file_path is empty";
            return false;
        }
        if ( !pathExists( cfg.file_path ) )
        {
            makeDirectories( cfg.file_path );
        }
        if ( !pathExists( cfg.file_path ) )
        {
            last_error = "create log directory failed: " + cfg.file_path;
            return false;
        }

        resolvePrefix();
        check_size     = false;
        check_file_num = false;

        std::string fullName;
        switch ( cfg.name_type )
        {
            case Name_Fixed :
                check_size     = false;
                check_file_num = false;
                fullName       = cfg.file_path + "/" + makeFixedName();
                break;

            case Name_FixedOrder :
            {
                scanLogList();
                FileIdInfo info = getMaxFileID();
                file_max_id     = info.id;
                if ( cfg.max_file_size > 0 && info.size >= cfg.max_file_size )
                {
                    ++file_max_id;
                }
                check_size = cfg.max_file_size > 0;
                fullName   = cfg.file_path + "/" + makeOrderName( file_max_id );
                break;
            }

            case Name_Date :
            {
                const std::string today = formatLocalTime( "%Y%m%d" );
                check_size              = cfg.max_file_size > 0;
                date_seq                = 0;
                if ( check_size )
                {
                    scanLogList();
                    int32_t maxSeq = -1;
                    for ( const auto& kv : logList )
                    {
                        const std::string name = basenameOf( kv.second );
                        int32_t seq            = 0;
                        if ( parseDateSeq( name, today, seq ) && seq > maxSeq )
                        {
                            maxSeq = seq;
                        }
                    }
                    if ( maxSeq >= 0 )
                    {
                        date_seq = maxSeq;
                        const StatInfo st =
                            statPath( cfg.file_path + "/"
                                      + makeDateName( today, date_seq ) );
                        if ( st.exists && st.size >= cfg.max_file_size )
                        {
                            ++date_seq;
                        }
                    }
                }
                fullName =
                    cfg.file_path + "/" + makeDateName( today, date_seq );
                break;
            }

            case Name_DateTime :
            default :
            {
                check_size    = cfg.max_file_size > 0;
                datetime_base = formatLocalTime( "%Y%m%d%H%M%S" );
                datetime_seq  = 0;
                if ( check_size )
                {
                    // 同一秒内已存在且达到上限时顺延序号
                    while ( datetime_seq < 100000 )
                    {
                        const StatInfo st = statPath(
                            cfg.file_path + "/"
                            + makeDateTimeName( datetime_base, datetime_seq ) );
                        if ( !st.exists || st.size < cfg.max_file_size )
                        {
                            break;
                        }
                        ++datetime_seq;
                    }
                }
                fullName = cfg.file_path + "/"
                           + makeDateTimeName( datetime_base, datetime_seq );
                break;
            }
        }

        if ( !openFile( fullName ) )
        {
            initialized = false;
            return false;
        }

        if ( cfg.name_type != Name_Fixed && cfg.max_files_num > 1 )
        {
            check_file_num = true;
            checkLogFileNum();
        }
        initialized = true;
        return true;
    }

    void saveMessage( const char* buff, uint64_t len )
    {
        if ( !initialized || fp == nullptr || buff == nullptr || len == 0 )
        {
            return;
        }

        bool need_rotate = false;
        std::string fullName;

        if ( cfg.name_type == Name_Date )
        {
            std::string today;
            const std::time_t now = std::time( nullptr );
            if ( now != last_date_check_sec )
            {
                last_date_check_sec = now;
                today               = formatLocalTime( "%Y%m%d" );
                if ( today != file_date_str )
                {
                    date_seq    = 0;
                    need_rotate = true;
                }
            }
            if ( !need_rotate && check_size
                 && current_size + len > cfg.max_file_size )
            {
                ++date_seq;
                need_rotate = true;
            }
            if ( need_rotate )
            {
                if ( today.empty() )
                {
                    today = file_date_str;
                }
                fullName =
                    cfg.file_path + "/" + makeDateName( today, date_seq );
            }
        }
        else if ( cfg.name_type == Name_FixedOrder )
        {
            if ( check_size && current_size + len > cfg.max_file_size )
            {
                ++file_max_id;
                need_rotate = true;
                fullName = cfg.file_path + "/" + makeOrderName( file_max_id );
            }
        }
        else if ( cfg.name_type == Name_DateTime )
        {
            if ( check_size && current_size + len > cfg.max_file_size )
            {
                const std::string base = formatLocalTime( "%Y%m%d%H%M%S" );
                if ( base == datetime_base )
                {
                    ++datetime_seq;
                }
                else
                {
                    datetime_base = base;
                    datetime_seq  = 0;
                }
                need_rotate = true;
                fullName    = cfg.file_path + "/"
                              + makeDateTimeName( datetime_base, datetime_seq );
            }
        }

        if ( need_rotate && !fullName.empty() && fullName != filename )
        {
            if ( openFile( fullName ) && check_file_num )
            {
                checkLogFileNum();
            }
        }

        if ( fp != nullptr )
        {
            const size_t written =
                std::fwrite( buff, 1, static_cast<size_t>( len ), fp );
            current_size += written;
        }
    }

    void flush()
    {
        if ( fp != nullptr )
        {
            std::fflush( fp );
        }
    }

    MsgLogCfg cfg;
    std::string filename;
    std::string file_date_str;
    std::string last_error;
    std::string prefix_base;
    std::string prefix_with_us;
    std::string datetime_base;
    bool prefix_default { true };
    std::time_t last_date_check_sec { 0 };
    FILE* fp { nullptr };
    uint64_t current_size { 0 };
    bool check_size { false };
    bool check_file_num { false };
    bool initialized { false };
    int32_t file_max_id { -1 };
    int32_t date_seq { 0 };
    int32_t datetime_seq { 0 };
    LogFileList logList;
    std::mutex mutex;
};

LogSaveCtrl::LogSaveCtrl() noexcept
    : _impl( new Impl() )
{
}

LogSaveCtrl::~LogSaveCtrl()
{
    flush();
    delete _impl;
    _impl = nullptr;
}

bool LogSaveCtrl::init()
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    return _impl->init();
}

void LogSaveCtrl::saveMessage( const char* buff, uint64_t len )
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    _impl->saveMessage( buff, len );
}

void LogSaveCtrl::flush()
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    _impl->flush();
}

std::string LogSaveCtrl::getLastError() const
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    return _impl->last_error;
}

void LogSaveCtrl::setLogCfg( const MsgLogCfg& cfg )
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    _impl->setCfg( cfg );
    _impl->initialized = false;
}

void LogSaveCtrl::setLogCfg( MsgLogCfg&& cfg )
{
    std::lock_guard<std::mutex> lk( _impl->mutex );
    _impl->setCfg( cfg );
    _impl->initialized = false;
}

}  // namespace yy
