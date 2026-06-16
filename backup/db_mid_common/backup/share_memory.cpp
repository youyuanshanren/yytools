#include "share_memory.h"
#include "debug_message.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
//#include <pthread.h>

struct ShareMemoryLockInfo
{
    pthread_mutex_t lock;
    pthread_mutexattr_t lock_attr;
};

CShareMemory::~CShareMemory() { Release(); }

void* CShareMemory::Init( const char* name, size_t size )
{
    _buffSize = size;
    _name = name;

    // check file exist
    if ( ( _fd = shm_open( name, O_CREAT | O_RDWR | O_EXCL, 0666 ) ) < 0 )
    {
        MSG_OUT( "shm_open error:%s\n", strerror( errno ) );
        _bCreate = false;

        if ( ( _fd = shm_open( name, O_CREAT | O_RDWR, 0666 ) ) < 0 )
        {
            MSG_OUT( "shmget error:%s\n", strerror( errno ) );
            return nullptr;
        }
    }

    ftruncate( _fd, _buffSize );
    if ( ( _shmptr = mmap( nullptr, _buffSize, PROT_READ | PROT_WRITE,
               MAP_SHARED, _fd, 0 ) )
         < (void*) 0 )
    {
        MSG_OUT( "mmap error:%s\n", strerror( errno ) );
        return nullptr;
    }

    //    if ( useLock )
    //    {
    //        _lock = (ShareMemoryLockInfo*) _shmptr;
    //        // 初始化锁状态，设置状态状态为——进程共享
    //        pthread_mutexattr_init( &( _lock->lock_attr ) );
    //        pthread_mutexattr_setpshared(
    //            &( _lock->lock_attr ), PTHREAD_PROCESS_SHARED );
    //        // 用锁状态来初始化锁
    //        pthread_mutex_init( &( _lock->lock ), &( _lock->lock_attr ) );
    //        return (char*) _shmptr + offset;
    //    }

    return _shmptr;
}

bool CShareMemory::Release()
{
    //    if ( _lock != nullptr )
    //    {
    //        pthread_mutex_destroy( &_lock->lock );
    //        pthread_mutexattr_destroy( &_lock->lock_attr );
    //    }

    if ( ( munmap( _shmptr, _buffSize ) < 0 ) )
    {
        MSG_OUT( "munmap error:%s\n", strerror( errno ) );
        return false;
    }

    // delete sharememory
    shm_unlink( _name.c_str() );
    return true;
}
