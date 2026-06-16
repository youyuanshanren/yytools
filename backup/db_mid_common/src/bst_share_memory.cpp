/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    bst_share_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 17:28
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "bst_share_memory.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

#include "bst_debug_log.h"
#include "crash_exit.h"

namespace db {

using MemoryPtr = std::shared_ptr<PosixShareMemoryData>;

const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666

struct PosixShareMemoryData
{
    DELETE_COPY_MOVE(PosixShareMemoryData)

    //==============================================================
    // member fun
    //==============================================================
    PosixShareMemoryData() = default;

    ~PosixShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork(this);
        release();
    }

    std::string _name{};

    void* init(const char* name, size_t size)
    {
        _buffSize = size;
        _name = name;

        // check file exist
        _fd = shm_open(name, O_CREAT | O_RDWR | O_EXCL, gReadWriteFlag);
        if (_fd < 0)
        {
            bstWarning("shm_open error:%s", strerror(errno));
            _bCreate = false;

            _fd = shm_open(name, O_CREAT | O_RDWR, gReadWriteFlag);
            if (_fd < 0)
            {
                bstError("shmget error:%s", strerror(errno));
                return nullptr;
            }
        }

        ftruncate(_fd, TO_ULONG(_buffSize));
        _shmptr = mmap(nullptr, _buffSize, PROT_READ | PROT_WRITE, MAP_SHARED,
                       _fd, 0);

        if (_shmptr == MAP_FAILED)
        {
            bstError("mmap error:%s", strerror(errno));
            return nullptr;
        }

        if (_shmptr != nullptr)
        {
            auto shm_exit = [this](int) { release(); };
            CrashExit::getCrashExit().regeditSigalWork(this, shm_exit);
        }

        return _shmptr;
    }

    void release()
    {
        if (_shmptr == nullptr)
        {
            return;
        }

        if ((munmap(_shmptr, _buffSize) < 0))
        {
            bstError("munmap error:%s", strerror(errno));
            return;
        }

        // delete sharememory
        shm_unlink(_name.c_str());

        // clear data
        _name = {};
        _fd = 0;
        _buffSize = 0;
        _shmptr = nullptr;
        _bCreate = true;
    }

    //==============================================================
    // member data
    //==============================================================
    size_t _buffSize = 0;
    void* _shmptr = nullptr;
    int _fd = 0;
    bool _bCreate = true;

    static std::mutex mMutex;
};

std::mutex PosixShareMemoryData::mMutex;

//==============================================================================

PosixShareMemory::PosixShareMemory()
    : DATA_NEW_UNIQUE(PosixShareMemory)
{}

PosixShareMemory::~PosixShareMemory() = default;

void* PosixShareMemory::init(const char* name, size_t size)
{
    std::lock_guard<std::mutex> lg(PosixShareMemoryData::mMutex);
    auto* ptr = _pdata->init(name, size);
    return ptr;
}

bool PosixShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void PosixShareMemory::release()
{
    std::lock_guard<std::mutex> lg(PosixShareMemoryData::mMutex);
    _pdata->release();
}

//===================================================================

//===================================================================
#define SHM_FAILED (reinterpret_cast<void*>(-1))

struct SysvShareMemoryData
{
    DELETE_COPY_MOVE(SysvShareMemoryData)

    //===============
    SysvShareMemoryData() = default;

    ~SysvShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork(this);
        release();
    }

    //=============
    void* init(int key, size_t size)
    {
        _buffSize = size;
        _key = key;
        _shmid = shmget(key, _buffSize, gReadWriteFlag | IPC_CREAT | IPC_EXCL);

        // parent
        if (_shmid < 0)
        {
            bstError("shmget error:%s", strerror(errno));
            _bCreate = false;
            _shmid = shmget(key, _buffSize, gReadWriteFlag | IPC_CREAT);

            if (_shmid < 0)
            {
                bstError("shmget error:%s", strerror(errno));
                return nullptr;
            }
        }
        _shmptr = shmat(_shmid, nullptr, 0);

        if (_shmptr == SHM_FAILED)
        {
            bstError("shmat error:%s", strerror(errno));
            return nullptr;
        }

        if (_shmptr != nullptr)
        {
            auto shm_exit = [this](int) { release(); };
            CrashExit::getCrashExit().regeditSigalWork(this, shm_exit);
        }

        return _shmptr;
    }

    void release()
    {
        if (_shmptr == nullptr)
        {
            return;
        }

        if ((shmctl(_shmid, IPC_RMID, nullptr) < 0))
        {
            bstError("shmctl error:%s", strerror(errno));
            // return;
        }

        _shmid = 0;
        _key = 0;
        _fd = 0;
        _buffSize = 0;

        _shmptr = nullptr;
        _bCreate = true;
    }

    //========================
    size_t _buffSize = 0;
    void* _shmptr = nullptr;
    int _shmid = 0;
    int _key = 0;
    int _fd = 0;
    bool _bCreate = true;
};

SysvShareMemory::SysvShareMemory()
    : DATA_NEW_UNIQUE(SysvShareMemory)
{}

SysvShareMemory::~SysvShareMemory() = default;

void* SysvShareMemory::init(int key, size_t size)
{
    return _pdata->init(key, size);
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

}  // namespace db
