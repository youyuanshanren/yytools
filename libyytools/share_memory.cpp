/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    share_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:28
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/share_memory.h"

#ifndef _WIN32

// POSIX shm_open 仅在非 Android 平台可用
#if !defined( __ANDROID__ )
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#endif

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "crash_exit.h"

#include "yy/debug_log.h"

namespace yy {

#if !defined( __ANDROID__ )
using MemoryPtr = std::shared_ptr<PosixShareMemoryData>;

const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666

struct PosixShareMemoryData
{
    DELETE_COPY_MOVE( PosixShareMemoryData )

    //==============================================================
    // 成员函数
    //==============================================================
    PosixShareMemoryData() = default;

    ~PosixShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    std::string _name {};

    void* init( const char* name, size_t size )
    {
        _buffSize = size;
        _name     = name;

        // 检查文件是否存在
        _fd = shm_open( name, O_CREAT | O_RDWR | O_EXCL, gReadWriteFlag );
        if ( _fd < 0 )
        {
            yyWarning( "shm_open error:%s", strerror( errno ) );
            _bCreate = false;

            _fd = shm_open( name, O_CREAT | O_RDWR, gReadWriteFlag );
            if ( _fd < 0 )
            {
                yyError( "shmget error:%s", strerror( errno ) );
                return nullptr;
            }
        }

        ftruncate( _fd, TO_ULONG( _buffSize ) );
        _shmptr = mmap(
            nullptr, _buffSize, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );

        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            return nullptr;
        }

        if ( _shmptr != nullptr )
        {
            auto shm_exit = [ this ]( int ) { release(); };
            CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );
        }

        return _shmptr;
    }

    void release()
    {
        if ( _shmptr == nullptr )
        {
            return;
        }

        if ( ( munmap( _shmptr, _buffSize ) < 0 ) )
        {
            yyError( "munmap error:%s", strerror( errno ) );
            return;
        }

        // 删除共享内存
        shm_unlink( _name.c_str() );

        if ( _fd >= 0 )
        {
            close( _fd );
        }

        // 清空数据
        _name     = {};
        _fd       = -1;
        _buffSize = 0;
        _shmptr   = nullptr;
        _bCreate  = true;
    }

    //==============================================================
    // 成员数据
    //==============================================================
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    int _fd          = 0;
    bool _bCreate    = true;

    static std::mutex mMutex;
};

std::mutex PosixShareMemoryData::mMutex;

//==============================================================================

PosixShareMemory::PosixShareMemory()
    : DATA_NEW_UNIQUE( PosixShareMemory )
{
}

PosixShareMemory::~PosixShareMemory() = default;

void* PosixShareMemory::init( const char* name, size_t size )
{
    std::lock_guard<std::mutex> lg( PosixShareMemoryData::mMutex );
    auto* ptr = _pdata->init( name, size );
    return ptr;
}

bool PosixShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void PosixShareMemory::release()
{
    std::lock_guard<std::mutex> lg( PosixShareMemoryData::mMutex );
    _pdata->release();
}

#endif  // !__ANDROID__

// Android 也需要这个常量（SysvShareMemory 用）
#if defined( __ANDROID__ )
const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666
#endif

//===================================================================

//===================================================================
#define SHM_FAILED ( reinterpret_cast<void*>( -1 ) )

struct SysvShareMemoryData
{
    DELETE_COPY_MOVE( SysvShareMemoryData )

    //===============
    SysvShareMemoryData() = default;

    ~SysvShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    //=============
    void* init( int key, size_t size )
    {
        _buffSize = size;
        _key      = key;
        _shmid =
            shmget( key, _buffSize, gReadWriteFlag | IPC_CREAT | IPC_EXCL );

        // 父进程
        if ( _shmid < 0 )
        {
            yyError( "shmget error:%s", strerror( errno ) );
            _bCreate = false;
            _shmid   = shmget( key, _buffSize, gReadWriteFlag | IPC_CREAT );

            if ( _shmid < 0 )
            {
                yyError( "shmget error:%s", strerror( errno ) );
                return nullptr;
            }
        }
        _shmptr = shmat( _shmid, nullptr, 0 );

        if ( _shmptr == SHM_FAILED )
        {
            yyError( "shmat error:%s", strerror( errno ) );
            return nullptr;
        }

        if ( _shmptr != nullptr )
        {
            auto shm_exit = [ this ]( int ) { release(); };
            CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );
        }

        return _shmptr;
    }

    void release()
    {
        if ( _shmptr == nullptr )
        {
            return;
        }

        // 先分离，否则映射会一直保持附着状态
        if ( ( shmdt( _shmptr ) < 0 ) )
        {
            yyError( "shmdt error:%s", strerror( errno ) );
        }

        if ( ( shmctl( _shmid, IPC_RMID, nullptr ) < 0 ) )
        {
            yyError( "shmctl error:%s", strerror( errno ) );
            // return;
        }

        _shmid    = 0;
        _key      = 0;
        _fd       = 0;
        _buffSize = 0;

        _shmptr  = nullptr;
        _bCreate = true;
    }

    //========================
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    int _shmid       = 0;
    int _key         = 0;
    int _fd          = 0;
    bool _bCreate    = true;
};

SysvShareMemory::SysvShareMemory()
    : DATA_NEW_UNIQUE( SysvShareMemory )
{
}

SysvShareMemory::~SysvShareMemory() = default;

void* SysvShareMemory::init( int key, size_t size )
{
    return _pdata->init( key, size );
}

int SysvShareMemory::getShmid() const
{
    return _pdata->_shmid;
}

int SysvShareMemory::getKey() const
{
    return _pdata->_key;
}

bool SysvShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void SysvShareMemory::release()
{
    _pdata->release();
}

}  // namespace yy

#else  // _WIN32

#include <cstdio>
#include <cstring>
#include <string>
#include <windows.h>

#include "crash_exit.h"

#include "yy/debug_log.h"

namespace yy {

// Windows 只有一种共享内存机制（File Mapping 文件映射）。
// PosixShareMemory 不可用；请使用 SysvShareMemory 代替。

// =========================================================================
// SysvShareMemory — Windows 下基于 File Mapping 的实现（key → name）
// =========================================================================

struct SysvShareMemoryData
{
    DELETE_COPY_MOVE( SysvShareMemoryData )

    SysvShareMemoryData() = default;

    ~SysvShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    void* init( int key, size_t size )
    {
        _buffSize = size;
        _key      = key;

        // 由 key 生成唯一的映射名称
        char nameBuf[ 64 ] = {};
        std::snprintf( nameBuf, sizeof( nameBuf ), "Local\\SysvShm_%d", key );

        // 先尝试打开已存在的映射
        _hMap = ::OpenFileMappingA( FILE_MAP_ALL_ACCESS, FALSE, nameBuf );

        if ( _hMap == nullptr )
        {
            _bCreate = true;

            _hMap = ::CreateFileMappingA( INVALID_HANDLE_VALUE,
                                          nullptr,
                                          PAGE_READWRITE,
                                          0,
                                          static_cast<DWORD>( size ),
                                          nameBuf );

            if ( _hMap == nullptr )
            {
                yyError( "CreateFileMapping(key=%d) failed, err=%lu",
                         key,
                         ::GetLastError() );
                return nullptr;
            }
        }
        else
        {
            _bCreate = false;
        }

        _shmptr = ::MapViewOfFile( _hMap, FILE_MAP_ALL_ACCESS, 0, 0, size );

        if ( _shmptr == nullptr )
        {
            yyError( "MapViewOfFile(key=%d) failed, err=%lu",
                     key,
                     ::GetLastError() );
            ::CloseHandle( _hMap );
            _hMap = nullptr;
            return nullptr;
        }

        if ( _shmptr != nullptr )
        {
            auto shm_exit = [ this ]( int ) { release(); };
            CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );
        }

        return _shmptr;
    }

    void release()
    {
        if ( _shmptr != nullptr )
        {
            ::UnmapViewOfFile( _shmptr );
            _shmptr = nullptr;
        }

        if ( _hMap != nullptr )
        {
            ::CloseHandle( _hMap );
            _hMap = nullptr;
        }

        _key      = 0;
        _buffSize = 0;
        _bCreate  = true;
    }

    // ---- 数据 ----
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    HANDLE _hMap     = nullptr;  // 文件映射句柄
    int _key         = 0;
    bool _bCreate    = true;
};

// ---------------------------------------------------------------------

SysvShareMemory::SysvShareMemory()
    : DATA_NEW_UNIQUE( SysvShareMemory )
{
}

SysvShareMemory::~SysvShareMemory() = default;

void* SysvShareMemory::init( int key, size_t size )
{
    return _pdata->init( key, size );
}

int SysvShareMemory::getShmid() const
{
    // Windows 上没有 shmid；返回由句柄派生的哈希值。
    return static_cast<int>( reinterpret_cast<uintptr_t>( _pdata->_hMap )
                             & 0x7FFFFFFF );
}

int SysvShareMemory::getKey() const
{
    return _pdata->_key;
}

bool SysvShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void SysvShareMemory::release()
{
    _pdata->release();
}

}  // namespace yy

#endif  // _WIN32
