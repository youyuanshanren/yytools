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

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <string>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "crash_exit.h"

#include "yy/debug_log.h"

namespace yy {

using MemoryPtr = std::shared_ptr<PosixShareMemoryData>;

const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666

struct PosixShareMemoryData
{
    DELETE_COPY_MOVE( PosixShareMemoryData )

    //==============================================================
    // member fun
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

        // check file exist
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

        // delete sharememory
        shm_unlink( _name.c_str() );

        // clear data
        _name     = {};
        _fd       = 0;
        _buffSize = 0;
        _shmptr   = nullptr;
        _bCreate  = true;
    }

    //==============================================================
    // member data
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

        // parent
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

// Windows only has one shared memory mechanism (File Mapping).
// PosixShareMemory is not available; use SysvShareMemory instead.

// =========================================================================
// SysvShareMemory  — Windows implementation via File Mapping (key → name)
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

        // Generate a unique mapping name from the key
        char nameBuf[ 64 ] = {};
        std::snprintf( nameBuf, sizeof( nameBuf ), "Local\\SysvShm_%d", key );

        // Try to open an existing mapping first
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

    // ---- data ----
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    HANDLE _hMap     = nullptr;  // file-mapping handle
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
    // On Windows there is no shmid; return a hash derived from the handle.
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
