/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   日志文件落盘行为测试：分片大小、保留数量、前缀隔离清理、
 *          Name_Date 当天分片、Name_DateTime 同秒序号、默认前缀命名、
 *          初始化失败错误可查询
 * @file    test_yy_savelog_behavior.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 ************************************************************************/

#ifndef _WIN32
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <direct.h>
#include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#define DEFINE_MOD_NAME "test_savelog_behavior"
#include "yy/YDebugLog.h"
#include "yy/YString.h"

#include "catch.hpp"

using namespace yy;

namespace {

struct TestFileInfo
{
    std::string name;
    uint64_t size { 0 };
};

std::string tempBase()
{
#ifdef _WIN32
    const char* env = std::getenv( "TEMP" );
    if ( env == nullptr )
    {
        env = std::getenv( "TMP" );
    }
    return ( env != nullptr ) ? std::string( env ) : std::string( "." );
#else
    const char* env = std::getenv( "TMPDIR" );
    return ( env != nullptr ) ? std::string( env ) : std::string( "/tmp" );
#endif
}

int currentPid()
{
#ifdef _WIN32
    return static_cast<int>( GetCurrentProcessId() );
#else
    return static_cast<int>( ::getpid() );
#endif
}

std::string uniqueDir( const char* tag )
{
    static int counter = 0;
    ++counter;
    return tempBase() + "/yylog_behavior_" + tag + "_"
           + std::to_string( currentPid() ) + "_"
           + std::to_string( counter );
}

bool pathExists( const std::string& path )
{
    FILE* f = std::fopen( path.c_str(), "rb" );
    if ( f == nullptr )
    {
        return false;
    }
    std::fclose( f );
    return true;
}

void makeDirSimple( const std::string& path )
{
#ifdef _WIN32
    _mkdir( path.c_str() );
#else
    ::mkdir( path.c_str(), 0755 );
#endif
}

void removeFileQuiet( const std::string& path )
{
    std::remove( path.c_str() );
}

void removeDirQuiet( const std::string& path )
{
#ifdef _WIN32
    _rmdir( path.c_str() );
#else
    ::rmdir( path.c_str() );
#endif
}

void writeTextFile( const std::string& path, const std::string& content )
{
    FILE* f = std::fopen( path.c_str(), "wb" );
    if ( f != nullptr )
    {
        std::fwrite( content.data(), 1, content.size(), f );
        std::fclose( f );
    }
}

uint64_t fileSize( const std::string& path )
{
    FILE* f = std::fopen( path.c_str(), "rb" );
    if ( f == nullptr )
    {
        return 0;
    }
    std::fseek( f, 0, SEEK_END );
    const long sz = std::ftell( f );
    std::fclose( f );
    return ( sz > 0 ) ? static_cast<uint64_t>( sz ) : 0;
}

std::vector<TestFileInfo> listDir( const std::string& dir )
{
    std::vector<TestFileInfo> result;
#ifdef _WIN32
    const std::string pattern = dir + "\\*";
    WIN32_FIND_DATAA fd {};
    HANDLE h = FindFirstFileA( pattern.c_str(), &fd );
    if ( h == INVALID_HANDLE_VALUE )
    {
        return result;
    }
    do
    {
        const std::string name = fd.cFileName;
        if ( name == "." || name == ".." )
        {
            continue;
        }
        TestFileInfo info;
        info.name = name;
        info.size = fileSize( dir + "\\" + name );
        result.push_back( info );
    } while ( FindNextFileA( h, &fd ) );
    FindClose( h );
#else
    DIR* d = ::opendir( dir.c_str() );
    if ( d == nullptr )
    {
        return result;
    }
    struct dirent* ent = nullptr;
    while ( ( ent = ::readdir( d ) ) != nullptr )
    {
        const std::string name = ent->d_name;
        if ( name == "." || name == ".." )
        {
            continue;
        }
        TestFileInfo info;
        info.name = name;
        info.size = fileSize( dir + "/" + name );
        result.push_back( info );
    }
    ::closedir( d );
#endif
    return result;
}

void cleanDir( const std::string& dir )
{
    const auto files = listDir( dir );
    for ( const auto& f : files )
    {
        removeFileQuiet( dir + "/" + f.name );
    }
    removeDirQuiet( dir );
}

std::string dateStamp( const char* fmt )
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
    std::strftime( buf, sizeof( buf ), fmt, &tm );
    return std::string( buf );
}

bool startsWith( const std::string& s, const std::string& p )
{
    return s.size() >= p.size() && s.compare( 0, p.size(), p ) == 0;
}

bool endsWith( const std::string& s, const std::string& suffix )
{
    return s.size() >= suffix.size()
           && s.compare( s.size() - suffix.size(), suffix.size(), suffix ) == 0;
}

bool allDigits( const std::string& s )
{
    if ( s.empty() )
    {
        return false;
    }
    for ( char c : s )
    {
        if ( c < '0' || c > '9' )
        {
            return false;
        }
    }
    return true;
}

bool isOrderName( const std::string& name, const std::string& prefix )
{
    const std::string p = prefix + "_";
    if ( !startsWith( name, p ) || !endsWith( name, ".log" )
         || name.size() <= p.size() + 4 )
    {
        return false;
    }
    return allDigits( name.substr( p.size(), name.size() - p.size() - 4 ) );
}

bool isDateName( const std::string& name,
                 const std::string& prefix,
                 const std::string& date )
{
    const std::string p = prefix + "_" + date;
    if ( !startsWith( name, p ) || !endsWith( name, ".log" ) )
    {
        return false;
    }
    const std::string mid = name.substr( p.size(), name.size() - p.size() - 4 );
    if ( mid.empty() )
    {
        return true;
    }
    return mid.size() >= 2 && mid[ 0 ] == '_' && allDigits( mid.substr( 1 ) );
}

bool isDateTimeName( const std::string& name, const std::string& prefix )
{
    const std::string p = prefix + "_";
    if ( !startsWith( name, p ) || !endsWith( name, ".log" )
         || name.size() <= p.size() + 4 )
    {
        return false;
    }
    const std::string mid = name.substr( p.size(), name.size() - p.size() - 4 );
    if ( mid.size() == 14 && allDigits( mid ) )
    {
        return true;
    }
    return mid.size() > 15 && allDigits( mid.substr( 0, 14 ) )
           && mid[ 14 ] == '_' && allDigits( mid.substr( 15 ) );
}

}  // namespace

TEST_CASE( "FixedOrder rotates, limits count, and cleans only own prefix" )
{
    const std::string dir = uniqueDir( "order" );
    makeDirSimple( dir );
    writeTextFile( dir + "/other.log", "keep-other" );
    writeTextFile( dir + "/app_extra.log", "keep-extra" );

    MsgLogCfg cfg;
    cfg.file_path        = dir;
    cfg.file_name_prefix = "app";
    cfg.name_type        = Name_FixedOrder;
    cfg.max_file_size    = 600;
    cfg.max_files_num    = 3;
    YMessageLoggerCtrl::setOutType( Out_File );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setMsgLogCfg( cfg );
    CHECK( YMessageLoggerCtrl::getLastFileLogError().empty() );

    const std::string payload( 100, 'x' );
    for ( int i = 0; i < 30; ++i )
    {
        yyInfo( "line %d %s", i, payload.c_str() );
    }
    YMessageLoggerCtrl::flush();

    const auto files = listDir( dir );
    int managed = 0;
    for ( const auto& f : files )
    {
        if ( isOrderName( f.name, "app" ) )
        {
            ++managed;
            CHECK( f.size <= 600 );
        }
    }
    CHECK( managed == 3 );
    CHECK( pathExists( dir + "/other.log" ) );
    CHECK( pathExists( dir + "/app_extra.log" ) );
    cleanDir( dir );
}

TEST_CASE( "Name_Date limits count, ignores unrelated logs, and supports size slice" )
{
    // 1) 数量清理与隔离
    const std::string dir = uniqueDir( "dateclean" );
    makeDirSimple( dir );
    writeTextFile( dir + "/dapp_20240101.log", "old1" );
    writeTextFile( dir + "/dapp_20240101_1.log", "old2" );
    writeTextFile( dir + "/dapp_20240202.log", "old3" );
    writeTextFile( dir + "/dapp_notmatching.log", "keep-unmatched" );
    writeTextFile( dir + "/other.log", "keep-other" );

    MsgLogCfg cfg;
    cfg.file_path        = dir;
    cfg.file_name_prefix = "dapp";
    cfg.name_type        = Name_Date;
    cfg.max_file_size    = 0;
    cfg.max_files_num    = 2;
    YMessageLoggerCtrl::setOutType( Out_File );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setMsgLogCfg( cfg );
    CHECK( YMessageLoggerCtrl::getLastFileLogError().empty() );
    yyInfo( "date cleanup line" );
    YMessageLoggerCtrl::flush();

    const std::string today = dateStamp( "%Y%m%d" );
    {
        const auto files = listDir( dir );
        int managed = 0;
        for ( const auto& f : files )
        {
            // 任意日期文件都属于本前缀托管范围（清理时应被计入）
            const std::string p = "dapp_";
            if ( startsWith( f.name, p ) && endsWith( f.name, ".log" )
                 && f.name != "dapp_notmatching.log" )
            {
                ++managed;
            }
        }
        CHECK( managed <= 2 );
        CHECK( pathExists( dir + "/other.log" ) );
        CHECK( pathExists( dir + "/dapp_notmatching.log" ) );
        CHECK( pathExists( dir + "/dapp_" + today + ".log" ) );
    }
    cleanDir( dir );

    // 2) 当天内按大小分片
    const std::string dir2 = uniqueDir( "datesize" );
    makeDirSimple( dir2 );
    MsgLogCfg cfg2;
    cfg2.file_path        = dir2;
    cfg2.file_name_prefix = "ds";
    cfg2.name_type        = Name_Date;
    cfg2.max_file_size    = 600;
    cfg2.max_files_num    = 20;
    YMessageLoggerCtrl::setMsgLogCfg( cfg2 );
    CHECK( YMessageLoggerCtrl::getLastFileLogError().empty() );

    const std::string payload( 100, 'y' );
    for ( int i = 0; i < 12; ++i )
    {
        yyInfo( "date size %d %s", i, payload.c_str() );
    }
    YMessageLoggerCtrl::flush();

    const auto files2 = listDir( dir2 );
    int managed2      = 0;
    bool sawSeq       = false;
    for ( const auto& f : files2 )
    {
        if ( isDateName( f.name, "ds", today ) )
        {
            ++managed2;
            CHECK( f.size <= 600 );
            if ( f.name != "ds_" + today + ".log" )
            {
                sawSeq = true;
            }
        }
    }
    CHECK( managed2 >= 2 );
    CHECK( sawSeq );
    cleanDir( dir2 );
}

TEST_CASE( "Name_DateTime rotates within same second using sequence suffix" )
{
    const std::string dir = uniqueDir( "datetime" );
    makeDirSimple( dir );

    MsgLogCfg cfg;
    cfg.file_path        = dir;
    cfg.file_name_prefix = "dt";
    cfg.name_type        = Name_DateTime;
    cfg.max_file_size    = 600;
    cfg.max_files_num    = 50;
    YMessageLoggerCtrl::setOutType( Out_File );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setMsgLogCfg( cfg );
    CHECK( YMessageLoggerCtrl::getLastFileLogError().empty() );

    const std::string payload( 100, 'z' );
    for ( int i = 0; i < 10; ++i )
    {
        yyInfo( "dt line %d %s", i, payload.c_str() );
    }
    YMessageLoggerCtrl::flush();

    const auto files = listDir( dir );
    int managed      = 0;
    bool sawSeq      = false;
    for ( const auto& f : files )
    {
        if ( isDateTimeName( f.name, "dt" ) )
        {
            ++managed;
            CHECK( f.size <= 600 );
            const std::string mid = f.name.substr( 3, f.name.size() - 7 );
            if ( mid.size() > 14 )
            {
                sawSeq = true;
            }
        }
    }
    CHECK( managed >= 2 );
    CHECK( sawSeq );
    cleanDir( dir );
}

TEST_CASE( "default prefix naming and init failure error visibility" )
{
    // 1) 默认前缀：进程名_0.log，而非 进程名.log_0.log
    const std::string dir = uniqueDir( "defaultprefix" );
    makeDirSimple( dir );
    MsgLogCfg cfg;
    cfg.file_path     = dir;
    cfg.name_type     = Name_FixedOrder;
    cfg.max_file_size = 10000;
    cfg.max_files_num = 1;
    YMessageLoggerCtrl::setOutType( Out_File );
    YMessageLoggerCtrl::setSyncType();
    YMessageLoggerCtrl::setMsgLogCfg( cfg );
    CHECK( YMessageLoggerCtrl::getLastFileLogError().empty() );

    yyInfo( "default prefix line" );
    YMessageLoggerCtrl::flush();

    const std::string proc = YString::getSelfProcessName();
    CHECK( pathExists( dir + "/" + proc + "_0.log" ) );
    CHECK_FALSE( pathExists( dir + "/" + proc + ".log_0.log" ) );
    cleanDir( dir );

    // 2) 初始化失败可查询错误
    const std::string blocker = tempBase() + "/yylog_blocker_"
                                 + std::to_string( currentPid() );
    writeTextFile( blocker, "not a dir" );
    MsgLogCfg badCfg;
    badCfg.file_path        = blocker + "/sub";
    badCfg.file_name_prefix = "bad";
    badCfg.name_type        = Name_FixedOrder;
    badCfg.max_file_size    = 1024;
    badCfg.max_files_num    = 2;
    YMessageLoggerCtrl::setMsgLogCfg( badCfg );
    CHECK_FALSE( YMessageLoggerCtrl::getLastFileLogError().empty() );
    // 失败后继续打日志不应崩溃
    yyInfo( "after init failure" );
    YMessageLoggerCtrl::flush();
    removeFileQuiet( blocker );
}
