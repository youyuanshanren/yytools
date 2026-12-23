/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件锁实现（O_CREAT|O_EXCL + pid 存活检测 + mtime 心跳超时）
 * @file    lock_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks POSIX: kill(pid, 0) 判断进程存活；Windows: OpenProcess。
 *          抢占陈旧锁 = 删除旧锁文件后重新 O_EXCL 创建（原子竞争）
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/YLockFile.h"

#include "yy/YDateTime.h"
#include "yy/YDebugLog.h"
#include "yy/YFs.h"
#include "yy/YOs.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#ifndef PROCESS_QUERY_LIMITED_INFORMATION
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#endif
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef O_BINARY
#define O_BINARY 0
#endif
#endif

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace yy {

/************************************************************************
 * @brief   YLockFile 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 路径 / 陈旧超时 / 持锁标志下沉至此，头文件只见 unique_ptr<_pdata>。
 ************************************************************************/
struct YLockFileData
{
    DELETE_COPY_MOVE( YLockFileData )

    explicit YLockFileData( const std::string& path )
        : _path( path )
    {
    }

    std::string _path;            ///< 锁文件路径
    int64_t _stale_ms { 10000 };  ///< 陈旧锁心跳超时（毫秒）
    bool _locked { false };       ///< 本实例是否持锁
};

namespace {

// attempt() 的结果码
enum AttemptResult
{
    kAcquired = 0,  // 本轮已成功创建锁文件
    kBusy     = 1,  // 锁被他人持有，需外层继续等待/放弃
    kError    = 2,  // 无关错误（权限/路径等）
};

constexpr int kMaxStealRetry = 8;  // 单次 attempt 内抢占后的重试上限

int open_excl( const char* path )
{
#ifdef _WIN32
    return ::_open( path,
                    _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY,
                    _S_IREAD | _S_IWRITE );
#else
    return ::open( path, O_CREAT | O_EXCL | O_WRONLY | O_BINARY, 0644 );
#endif
}

int open_trunc( const char* path )
{
#ifdef _WIN32
    return ::_open( path, _O_WRONLY | _O_TRUNC | _O_BINARY );
#else
    return ::open( path, O_WRONLY | O_TRUNC | O_BINARY );
#endif
}

int closeFd( int fd )
{
#ifdef _WIN32
    return ::_close( fd );
#else
    return ::close( fd );
#endif
}

int writeFd( int fd, const char* buf, size_t len )
{
#ifdef _WIN32
    return ::_write( fd, buf, static_cast<unsigned int>( len ) );
#else
    return static_cast<int>( ::write( fd, buf, len ) );
#endif
}

std::string lock_content( int64_t pid )
{
    char buf[ 64 ] = { 0 };
    snprintf( buf,
              sizeof( buf ),
              "%lld %lld\n",
              static_cast<long long>( pid ),
              static_cast<long long>( ::time( nullptr ) ) );
    return buf;
}

// 读取锁文件内容，解析持有者 pid
bool readLockPid( const std::string& path, int64_t& pid )
{
    YFile f;
    if ( !f.open( path, 'r' ) )
    {
        return false;
    }
    const std::string data = f.readAll();
    if ( data.empty() )
    {
        return false;
    }
    char* end         = nullptr;
    const long long v = ::strtoll( data.c_str(), &end, 10 );
    if ( end == data.c_str() )
    {
        return false;
    }
    pid = static_cast<int64_t>( v );
    return true;
}

// 持有进程是否存活
bool processAlive( int64_t pid )
{
    if ( pid <= 0 )
    {
        return false;
    }
#ifdef _WIN32
    HANDLE h = ::OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>( pid ) );
    if ( h == nullptr )
    {
        return false;
    }
    DWORD code    = 0;
    const BOOL ok = ::GetExitCodeProcess( h, &code );
    ::CloseHandle( h );
    return ok != 0 && code == STILL_ACTIVE;  // STILL_ACTIVE 兼顾 pid 复用
#else
    if ( ::kill( static_cast<pid_t>( pid ), 0 ) == 0 )
    {
        return true;
    }
    return errno == EPERM;  // 存在但无权限发信号，视为存活
#endif
}

}  // namespace

YLockFile::YLockFile( const std::string& path )
    : DATA_INIT_UNIQUE( YLockFile, path )
{
}

YLockFile::~YLockFile()
{
    unlock();
}

int YLockFile::attempt()
{
    const int64_t self        = YOs::pid();
    const std::string content = lock_content( self );

    for ( int i = 0; i < kMaxStealRetry; ++i )
    {
        const int fd = open_excl( _pdata->_path.c_str() );
        if ( fd >= 0 )
        {
            writeFd( fd, content.c_str(), content.size() );
            closeFd( fd );
            return kAcquired;
        }
        if ( errno != EEXIST )
        {
            return kError;
        }

        // 锁文件已存在：判定是否陈旧可抢占
        int64_t holder     = 0;
        int64_t mtime      = 0;
        const bool info_ok = readLockPid( _pdata->_path, holder );
        if ( info_ok )
        {
            mtime = yy::mtime( _pdata->_path );
        }
        const int64_t now = static_cast<int64_t>( ::time( nullptr ) );
        // 心跳是否过期（mtime 距今超过 stale 超时）
        const bool heartbeat_expired =
            _pdata->_stale_ms > 0 && mtime > 0
            && ( now - mtime ) * 1000 >= _pdata->_stale_ms;

        bool steal = false;
        if ( !info_ok )
        {
            steal = true;  // 内容为空/损坏/读取失败
        }
        else if ( holder == self )
        {
            // 同 pid：仅心跳过期才判定为崩溃遗留的陈锁；
            // 否则视为同进程其他实例持有
            steal = heartbeat_expired;
        }
        else if ( !processAlive( holder ) )
        {
            steal = true;  // 持有进程已退出
        }
        else
        {
            steal = heartbeat_expired;  // 持有进程存活但心跳超时
        }

        if ( !steal )
        {
            return kBusy;
        }

        yyError( "lock file %s held by dead/stale process %lld, try steal",
                 _pdata->_path.c_str(),
                 static_cast<long long>( holder ) );

        // 抢占：删除陈旧锁文件后重试创建；删除失败说明被他人抢先处理
        if ( !yy::removeFile( _pdata->_path ) )
        {
            return kBusy;
        }
    }
    return kBusy;  // 竞争激烈，交由外层按 timeout 决定
}

bool YLockFile::tryLock( int64_t timeout_ms )
{
    if ( _pdata->_locked )
    {
        return true;
    }
    if ( _pdata->_path.empty() )
    {
        return false;
    }

    const int64_t deadline = YDateTime::getMilliSecondsCount() + timeout_ms;
    while ( true )
    {
        const int ret = attempt();
        if ( ret == kAcquired )
        {
            _pdata->_locked = true;
            return true;
        }
        if ( ret == kError || timeout_ms <= 0 )
        {
            return false;
        }
        if ( YDateTime::getMilliSecondsCount() >= deadline )
        {
            return false;
        }
        YOs::sleepMs( 10 );
    }
}

bool YLockFile::touch()
{
    if ( !_pdata->_locked )
    {
        return false;
    }
    // 先确认锁仍属于本进程，避免重写他人锁文件
    int64_t holder = 0;
    if ( !readLockPid( _pdata->_path, holder ) || holder != YOs::pid() )
    {
        _pdata->_locked = false;  // 锁已被抢占，同步状态
        return false;
    }
    const int fd = open_trunc( _pdata->_path.c_str() );
    if ( fd < 0 )
    {
        return false;
    }
    const std::string content = lock_content( YOs::pid() );
    writeFd( fd, content.c_str(), content.size() );
    closeFd( fd );
    return true;
}

void YLockFile::unlock()
{
    if ( !_pdata->_locked )
    {
        return;
    }
    // 仅当锁文件仍属于本进程时删除，避免误删抢占者的锁
    int64_t holder = 0;
    if ( readLockPid( _pdata->_path, holder ) && holder == YOs::pid() )
    {
        yy::removeFile( _pdata->_path );
    }
    _pdata->_locked = false;
}

bool YLockFile::isLocked() const
{
    return _pdata->_locked;
}

void YLockFile::setStaleTimeout( int64_t ms )
{
    _pdata->_stale_ms = ms;
}

const std::string& YLockFile::path() const
{
    return _pdata->_path;
}

}  // namespace yy
