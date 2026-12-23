/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief    共享内存实现：命名段 / 匿名段 / DMA 段 / 跨进程 fd 传递
 * @file    share_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.1.0
 * @date    2023-04-21 17:28
 * **********************************************************************
 * @remarks 平台后端参考 zmw/zshm 的多平台 shm 设计：
 *          - 命名段：posix shm_open（Linux/QNX）、SysV shmget、Windows FileMap
 *          - 匿名段：memfd_create（Linux）、ASharedMemory_create（Android）、
 *            shm_open+立即unlink（QNX）、无名文件映射（Windows）
 *          - DMA 段：dma-heap ioctl（Linux/Android）、
 *            posix_typed_mem_open + MAP_PHYS（QNX）
 *          - fd 传递：AF_UNIX + SCM_RIGHTS（参考 zmw 的 fd_channel）
 ************************************************************************/
#include "yy/YShareMemory.h"

#ifndef _WIN32

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <string>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <unistd.h>

// System V shm（shmget/shmat/shmctl）在 QNX 7.1 不存在；Android bionic
// 也不完整。 下面 YSysvShareMemoryData / YSysvShareMemory 的实现整块跳过。
#if !defined( __QNX__ ) && !defined( __QNXNTO__ ) && !defined( __ANDROID__ )
#include <sys/shm.h>
#include <sys/wait.h>
#define YY_HAS_SYSV_SHM 1
#endif

// Linux memfd：老 glibc/内核没有 libc 封装，统一走 syscall
#if defined( __linux__ )
#include <sys/syscall.h>
#endif

// Android：ASharedMemory API 兼容层需要 dlopen/dlsym（必须在文件作用域包含，
// 放在命名空间内会把声明带进 namespace，::dlopen 会找不到）
#if defined( __ANDROID__ )
#include <dlfcn.h>
#endif

#include "crash_exit.h"

#include "yy/YDebugLog.h"

namespace yy {

#if !defined( __ANDROID__ )
using MemoryPtr = std::shared_ptr<YPosixShareMemoryData>;

const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666

struct YPosixShareMemoryData
{
    DELETE_COPY_MOVE( YPosixShareMemoryData )

    //==============================================================
    // 成员函数
    //==============================================================
    YPosixShareMemoryData() = default;

    ~YPosixShareMemoryData()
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
                yyError( "shm_open error:%s", strerror( errno ) );
                return nullptr;
            }
        }

        // 创建方设定段大小；attach 方以实际段大小为准：
        // 段已存在且不小于请求值时保持原大小（只允许增长，不缩段），
        // 避免第二个进程把第一个进程的段截短
        struct stat st {};
        if ( ::fstat( _fd, &st ) == 0 && st.st_size > 0
             && static_cast<unsigned long long>( st.st_size ) >= size )
        {
            _buffSize = static_cast<size_t>( st.st_size );
        }
        else if ( ::ftruncate( _fd, static_cast<off_t>( _buffSize ) ) != 0 )
        {
            yyWarning( "ftruncate error:%s", strerror( errno ) );
        }

        _shmptr = mmap(
            nullptr, _buffSize, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );

        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            if ( _bCreate )
            {
                shm_unlink( _name.c_str() );
            }
            ::close( _fd );
            _fd     = -1;
            _shmptr = nullptr;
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
        }

        // 只有创建方才删除名字；attach 方只解除自己的映射，
        // 避免误删其他进程仍在使用的段（参考 zmw/zshm：最后一个持有者才移除）
        if ( _bCreate && !_name.empty() )
        {
            shm_unlink( _name.c_str() );
        }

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
    int _fd          = -1;
    bool _bCreate    = true;

    static std::mutex mMutex;
};

std::mutex YPosixShareMemoryData::mMutex;

//==============================================================================

YPosixShareMemory::YPosixShareMemory()
    : DATA_NEW_UNIQUE( YPosixShareMemory )
{
}

YPosixShareMemory::~YPosixShareMemory() = default;

void* YPosixShareMemory::init( const char* name, size_t size )
{
    std::lock_guard<std::mutex> lg( YPosixShareMemoryData::mMutex );
    auto* ptr = _pdata->init( name, size );
    return ptr;
}

bool YPosixShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

size_t YPosixShareMemory::getSize() const
{
    return _pdata->_buffSize;
}

int YPosixShareMemory::getFd() const
{
    return _pdata->_fd;
}

void YPosixShareMemory::release()
{
    std::lock_guard<std::mutex> lg( YPosixShareMemoryData::mMutex );
    _pdata->release();
}

#endif  // !__ANDROID__

#ifdef YY_HAS_SYSV_SHM
// Android 也需要这个常量（YSysvShareMemory 用）
#if defined( __ANDROID__ )
const auto gReadWriteFlag = S_IRUSR | S_IWUSR;  // 0666
#endif

//===================================================================

//===================================================================
#define SHM_FAILED ( reinterpret_cast<void*>( -1 ) )

struct YSysvShareMemoryData
{
    DELETE_COPY_MOVE( YSysvShareMemoryData )

    //===============
    YSysvShareMemoryData() = default;

    ~YSysvShareMemoryData()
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

        // 只有创建方才删除段；attach 方只分离，避免误删其他进程
        // 仍在使用的段（与 YPosixShareMemory 语义一致）
        if ( _bCreate && ( shmctl( _shmid, IPC_RMID, nullptr ) < 0 ) )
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

YSysvShareMemory::YSysvShareMemory()
    : DATA_NEW_UNIQUE( YSysvShareMemory )
{
}

YSysvShareMemory::~YSysvShareMemory() = default;

void* YSysvShareMemory::init( int key, size_t size )
{
    return _pdata->init( key, size );
}

int YSysvShareMemory::getShmid() const
{
    return _pdata->_shmid;
}

int YSysvShareMemory::getKey() const
{
    return _pdata->_key;
}

bool YSysvShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void YSysvShareMemory::release()
{
    _pdata->release();
}

#endif  // YY_HAS_SYSV_SHM

#ifndef YY_HAS_SYSV_SHM
//==============================================================
// YSysvShareMemory —— Android / QNX 不可用桩实现
//==============================================================
// System V 共享内存（shmget/shmat/shmctl）在 Android bionic 与 QNX 7.1
// 均不存在。头文件里 YSysvShareMemory 的声明是跨平台无条件的，若这里不提供
// 实现，任何引用该类的调用方都会在链接期报 undefined symbol（Android 上
// demo_share_memory 即因此链接失败）。
//
// 这里给出"不可用"桩：init 恒返回 nullptr（调用方按初始化失败处理），
// 其余接口返回安全默认值，保证链接通过且行为可预期。

struct YSysvShareMemoryData
{
    int _key         = 0;
    int _shmid       = -1;
    bool _bCreate    = false;
    size_t _buffSize = 0;
};

YSysvShareMemory::YSysvShareMemory()
    : DATA_NEW_UNIQUE( YSysvShareMemory )
{
}

YSysvShareMemory::~YSysvShareMemory() = default;

void* YSysvShareMemory::init( int key, size_t size )
{
    yyError(
        "YSysvShareMemory: System V shared memory is not supported on this "
        "platform" );
    _pdata->_key      = key;
    _pdata->_buffSize = size;
    return nullptr;
}

int YSysvShareMemory::getShmid() const
{
    return _pdata->_shmid;
}

int YSysvShareMemory::getKey() const
{
    return _pdata->_key;
}

bool YSysvShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void YSysvShareMemory::release()
{
    _pdata->_key      = 0;
    _pdata->_buffSize = 0;
}

#endif  // !YY_HAS_SYSV_SHM

//==============================================================================
// 匿名共享内存公共工具
//==============================================================================

namespace {

#if defined( __ANDROID__ )
// API 兼容：ASharedMemory_* 是 API 26 引入的，NDK 头里对低于 26 的编译目标
// 直接标成 unavailable（编译期报错）。低版本编译目标下改为 dlopen 取符号：
// 运行在 26+ 的设备上行为不变，24/25 上拿不到符号时返回 -1（上层回退）。
// （参考 zmw/zshm 的 ashmem 实现）
#if __ANDROID_API__ < 26
// dlfcn.h 已在文件作用域包含（见顶部）

using AshmemCreateFn  = int ( * )( const char*, size_t );
using AshmemGetSizeFn = size_t ( * )( int );

AshmemCreateFn ashmemCreateFn()
{
    static AshmemCreateFn fn = []() -> AshmemCreateFn
    {
        void* h = ::dlopen( "libandroid.so", RTLD_NOW | RTLD_LOCAL );
        return h ? reinterpret_cast<AshmemCreateFn>(
                       ::dlsym( h, "ASharedMemory_create" ) )
                 : nullptr;
    }();
    return fn;
}

AshmemGetSizeFn ashmemGetSizeFn()
{
    static AshmemGetSizeFn fn = []() -> AshmemGetSizeFn
    {
        void* h = ::dlopen( "libandroid.so", RTLD_NOW | RTLD_LOCAL );
        return h ? reinterpret_cast<AshmemGetSizeFn>(
                       ::dlsym( h, "ASharedMemory_getSize" ) )
                 : nullptr;
    }();
    return fn;
}

int ashmemCreateCompat( const char* name, size_t size )
{
    AshmemCreateFn fn = ashmemCreateFn();
    return fn ? fn( name, size ) : -1;
}

size_t ashmemGetSizeCompat( int fd )
{
    AshmemGetSizeFn fn = ashmemGetSizeFn();
    return fn ? fn( fd ) : 0;
}
#else
#include <android/sharedmem.h>
#endif  // __ANDROID_API__ < 26
#endif  // __ANDROID__

#if defined( __linux__ )
// memfd_create：老内核没有 libc 封装，走 syscall；失败时回退为
// "创建即 unlink" 的 posix shm（fd/映射存续期间对象由内核保持存活）。
// Android 的 shm_open 不存在，回退分支直接返回 -1。
int memfdCreateCompat( const char* name )
{
#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 1U
#endif
#if defined( __NR_memfd_create )
    const long r = ::syscall( __NR_memfd_create, name, MFD_CLOEXEC );
    if ( r >= 0 )
    {
        return static_cast<int>( r );
    }
#endif
#if !defined( __ANDROID__ )
    const int fd = ::shm_open( name, O_CREAT | O_RDWR | O_EXCL, 0600 );
    if ( fd >= 0 )
    {
        ::shm_unlink( name );
    }
    return fd;
#else
    return -1;
#endif
}
#endif  // __linux__

// 从 fd 获取真实大小：显式 size 优先；否则 Android 先取
// ASharedMemory_getSize，异常时统一回退 fstat
size_t shmSizeFromFd( int fd, size_t size )
{
    if ( size != 0 )
    {
        return size;
    }
    size_t total = 0;
#if defined( __ANDROID__ )
#if __ANDROID_API__ < 26
    total = ashmemGetSizeCompat( fd );
#else
    total = ASharedMemory_getSize( fd );
#endif
    // 部分平台/大尺寸下 ASharedMemory_getSize 会返回异常值，回退 fstat
    if ( total == 0 || total > ( 1ull << 40 ) )
    {
        total = 0;
    }
#endif
    struct stat st {};
    if ( total == 0 )
    {
        if ( ::fstat( fd, &st ) != 0 || st.st_size <= 0 )
        {
            return 0;
        }
        total = static_cast<size_t>( st.st_size );
    }
    return total;
}

}  // namespace

//==============================================================================
// YAnonymousShareMemory
//==============================================================================

struct YAnonymousShareMemoryData
{
    DELETE_COPY_MOVE( YAnonymousShareMemoryData )

    YAnonymousShareMemoryData() = default;

    ~YAnonymousShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    void* init( size_t size, const char* name )
    {
        if ( size == 0 )
        {
            yyError( "anonymous shm size is zero" );
            return nullptr;
        }
        release();

        _buffSize = size;
        _name     = ( name != nullptr && name[ 0 ] != '\0' ) ? name : "yy_anon";

        int fd          = -1;
        bool need_trunc = true;
#if defined( __ANDROID__ )
#if __ANDROID_API__ < 26
        fd = ashmemCreateCompat( _name.c_str(), size );
#else
        fd = ASharedMemory_create( _name.c_str(), size );
#endif
        // ASharedMemory 内部已设定大小，无需 ftruncate；拿不到符号
        // （API < 26 且无 libandroid）时回退 memfd
        if ( fd >= 0 )
        {
            need_trunc = false;
        }
        else
        {
            yyWarning( "ASharedMemory_create failed, fallback to memfd" );
            fd = memfdCreateCompat( _name.c_str() );
        }
#elif defined( __linux__ )
        fd = memfdCreateCompat( _name.c_str() );
#else
        // QNX / 其他 Unix：创建后立即 unlink → 匿名；
        // QNX 的 /dev/shmem 对象按引用计数回收，fd 存续期间对象存活
        fd = ::shm_open(
            _name.c_str(), O_CREAT | O_RDWR | O_EXCL, gReadWriteFlag );
        if ( fd >= 0 )
        {
            ::shm_unlink( _name.c_str() );
        }
#endif

        if ( fd < 0 )
        {
            yyError( "anonymous shm create error:%s", strerror( errno ) );
            return nullptr;
        }
        _fd = fd;

        if ( need_trunc
             && ::ftruncate( _fd, static_cast<off_t>( _buffSize ) ) != 0 )
        {
            yyError( "ftruncate error:%s", strerror( errno ) );
            ::close( _fd );
            _fd = -1;
            return nullptr;
        }

        _shmptr = ::mmap(
            nullptr, _buffSize, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );
        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            ::close( _fd );
            _fd     = -1;
            _shmptr = nullptr;
            return nullptr;
        }

        auto shm_exit = [ this ]( int ) { release(); };
        CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );

        return _shmptr;
    }

    void* initFromFd( int fd, size_t size )
    {
        if ( fd < 0 )
        {
            yyError( "initFromFd: invalid fd" );
            return nullptr;
        }
        release();

        const size_t total = shmSizeFromFd( fd, size );
        if ( total == 0 )
        {
            yyError( "initFromFd: cannot get segment size" );
            return nullptr;
        }

        _fd       = fd;
        _buffSize = total;
        _shmptr   = ::mmap(
            nullptr, total, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );
        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            ::close( _fd );
            _fd       = -1;
            _buffSize = 0;
            _shmptr   = nullptr;
            return nullptr;
        }

        auto shm_exit = [ this ]( int ) { release(); };
        CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );

        return _shmptr;
    }

    void release()
    {
        if ( _shmptr == nullptr )
        {
            return;
        }

        if ( ::munmap( _shmptr, _buffSize ) < 0 )
        {
            yyError( "munmap error:%s", strerror( errno ) );
        }

        if ( _fd >= 0 )
        {
            ::close( _fd );
        }

        _name     = {};
        _fd       = -1;
        _buffSize = 0;
        _shmptr   = nullptr;
    }

    // ---- 数据 ----
    std::string _name {};
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    int _fd          = -1;
};

YAnonymousShareMemory::YAnonymousShareMemory()
    : DATA_NEW_UNIQUE( YAnonymousShareMemory )
{
}

YAnonymousShareMemory::~YAnonymousShareMemory() = default;

void* YAnonymousShareMemory::init( size_t size, const char* name )
{
    return _pdata->init( size, name );
}

#if !defined( _WIN32 )
void* YAnonymousShareMemory::initFromFd( int fd, size_t size )
{
    return _pdata->initFromFd( fd, size );
}
#endif

int YAnonymousShareMemory::getFd() const
{
    return _pdata->_fd;
}

size_t YAnonymousShareMemory::getSize() const
{
    return _pdata->_buffSize;
}

bool YAnonymousShareMemory::isOpen() const
{
    return _pdata->_shmptr != nullptr;
}

void YAnonymousShareMemory::release()
{
    _pdata->release();
}

//==============================================================================
// YDmaShareMemory
//==============================================================================

#if !defined( __QNX__ ) && !defined( __QNXNTO__ )
// dma-heap uapi：手写常量，避开 glibc/bionic 头文件差异
// （对应内核 include/uapi/linux/dma-heap.h，参考 zmw/zshm）
namespace {

struct DmaHeapAllocationData
{
    std::uint64_t len;
    std::uint32_t fd;
    std::uint32_t fd_flags;
    std::uint64_t heap_flags;
};

#define DMA_HEAP_IOCTL_ALLOC _IOWR( 'H', 0x0, DmaHeapAllocationData )

/// dma-heap 默认堆节点；部分设备需改用厂商堆（如 qcom,display）
constexpr const char* kDefaultDmaHeapPath = "/dev/dma_heap/system";

}  // namespace
#endif  // !__QNX__

struct YDmaShareMemoryData
{
    DELETE_COPY_MOVE( YDmaShareMemoryData )

    YDmaShareMemoryData() = default;

    ~YDmaShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    void* init( size_t size, const char* device )
    {
        if ( size == 0 )
        {
            yyError( "dma shm size is zero" );
            return nullptr;
        }
        release();

#if defined( __QNX__ ) || defined( __QNXNTO__ )
        // QNX typed memory：device 必须显式指定（BSP 的 /dev/mem 布局）
        if ( device == nullptr || device[ 0 ] == '\0' )
        {
            yyError( "qnx typed memory needs device path, "
                     "e.g. /dev/mem/ram/contig-4M" );
            return nullptr;
        }
        _device = device;
        _fd     = ::posix_typed_mem_open(
            _device.c_str(), O_RDWR, POSIX_TYPED_MEM_ALLOCATE_CONTIG );
        if ( _fd < 0 )
        {
            yyError( "posix_typed_mem_open(%s) error:%s",
                     _device.c_str(),
                     strerror( errno ) );
            return nullptr;
        }

        // MAP_PHYS + offset 0：固定 contig 区域物理地址确定；
        // 对端用同一 typed path 各自 open + mmap(offset=0) 即共享同一块
        // 物理内存，无需 fd 传递
        _shmptr = ::mmap( nullptr,
                          size,
                          PROT_READ | PROT_WRITE,
                          MAP_SHARED | MAP_PHYS,
                          _fd,
                          0 );
        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap MAP_PHYS error:%s", strerror( errno ) );
            ::close( _fd );
            _fd = -1;
            return nullptr;
        }
        _buffSize = size;
#else
        const char* heap = ( device != nullptr && device[ 0 ] != '\0' )
                               ? device
                               : kDefaultDmaHeapPath;
        _device          = heap;

        // 打开 dma-heap 堆节点并分配 dmabuf
        const int heap_fd = ::open( heap, O_RDWR | O_CLOEXEC );
        if ( heap_fd < 0 )
        {
            yyError( "open dma-heap %s error:%s", heap, strerror( errno ) );
            return nullptr;
        }

        DmaHeapAllocationData alloc {};
        alloc.len        = size;
        alloc.fd         = 0;
        alloc.fd_flags   = O_RDWR;
        alloc.heap_flags = 0;
        if ( ::ioctl( heap_fd, DMA_HEAP_IOCTL_ALLOC, &alloc ) != 0 )
        {
            yyError( "DMA_HEAP_IOCTL_ALLOC error:%s", strerror( errno ) );
            ::close( heap_fd );
            return nullptr;
        }
        ::close( heap_fd );

        _fd = static_cast<int>( alloc.fd );
        if ( _fd < 0 )
        {
            yyError( "dma-heap alloc got invalid fd" );
            return nullptr;
        }

        // fstat 校验：dma-heap 的 st_size 即分配长度，对端靠它 mmap
        struct stat st {};
        size_t mapped = size;
        if ( ::fstat( _fd, &st ) == 0 && st.st_size > 0 )
        {
            mapped = static_cast<size_t>( st.st_size );
        }

        _shmptr = ::mmap(
            nullptr, mapped, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );
        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            ::close( _fd );
            _fd     = -1;
            _shmptr = nullptr;
            return nullptr;
        }
        _buffSize = mapped;
#endif

        auto shm_exit = [ this ]( int ) { release(); };
        CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );

        return _shmptr;
    }

    void* initFromFd( int fd, size_t size )
    {
        if ( fd < 0 )
        {
            yyError( "initFromFd: invalid fd" );
            return nullptr;
        }
        release();

        // dmabuf 以 fstat 的 st_size 为准（dma-heap 分配长度即映射长度）
        const size_t total = shmSizeFromFd( fd, size );
        if ( total == 0 )
        {
            yyError( "initFromFd: cannot get segment size" );
            return nullptr;
        }

        _fd       = fd;
        _buffSize = total;
        _shmptr   = ::mmap(
            nullptr, total, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0 );
        if ( _shmptr == MAP_FAILED )
        {
            yyError( "mmap error:%s", strerror( errno ) );
            ::close( _fd );
            _fd       = -1;
            _buffSize = 0;
            _shmptr   = nullptr;
            return nullptr;
        }

        auto shm_exit = [ this ]( int ) { release(); };
        CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );

        return _shmptr;
    }

    void release()
    {
        if ( _shmptr == nullptr )
        {
            return;
        }

        if ( ::munmap( _shmptr, _buffSize ) < 0 )
        {
            yyError( "munmap error:%s", strerror( errno ) );
        }

        if ( _fd >= 0 )
        {
            ::close( _fd );
        }

        // dmabuf 随最后一个 fd 关闭由内核回收；QNX typed object 是 BSP
        // 管理的持久资源，均不 unlink
        _device   = {};
        _fd       = -1;
        _buffSize = 0;
        _shmptr   = nullptr;
    }

    // ---- 数据 ----
    std::string _device {};
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    int _fd          = -1;
};

YDmaShareMemory::YDmaShareMemory()
    : DATA_NEW_UNIQUE( YDmaShareMemory )
{
}

YDmaShareMemory::~YDmaShareMemory() = default;

void* YDmaShareMemory::init( size_t size, const char* device )
{
    return _pdata->init( size, device );
}

#if !defined( _WIN32 )
void* YDmaShareMemory::initFromFd( int fd, size_t size )
{
    return _pdata->initFromFd( fd, size );
}
#endif

int YDmaShareMemory::getFd() const
{
    return _pdata->_fd;
}

size_t YDmaShareMemory::getSize() const
{
    return _pdata->_buffSize;
}

bool YDmaShareMemory::isOpen() const
{
    return _pdata->_shmptr != nullptr;
}

void YDmaShareMemory::release()
{
    _pdata->release();
}

//==============================================================================
// YShmFdTransfer — AF_UNIX + SCM_RIGHTS 跨进程 fd 传递
//==============================================================================

namespace {

socklen_t makeUnixAddr( const char* address, sockaddr_un& addr )
{
    std::memset( &addr, 0, sizeof( addr ) );
    addr.sun_family = AF_UNIX;
    if ( address[ 0 ] == '@' )
    {
        // 抽象 socket：首字节置 '\0'，地址长度不含结尾 '\0'
        const size_t n = std::strlen( address + 1 );
        if ( n + 1 >= sizeof( addr.sun_path ) )
        {
            return 0;
        }
        addr.sun_path[ 0 ] = '\0';
        std::memcpy( addr.sun_path + 1, address + 1, n );
        return static_cast<socklen_t>( offsetof( sockaddr_un, sun_path ) + 1
                                       + n );
    }
    std::strncpy( addr.sun_path, address, sizeof( addr.sun_path ) - 1 );
    return static_cast<socklen_t>( sizeof( addr.sun_path ) );
}

}  // namespace

int YShmFdTransfer::createServer( const char* address )
{
    if ( address == nullptr || address[ 0 ] == '\0' )
    {
        yyError( "YShmFdTransfer::createServer: empty address" );
        return -1;
    }

    const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
    if ( fd < 0 )
    {
        yyError( "socket error:%s", strerror( errno ) );
        return -1;
    }

    sockaddr_un addr {};
    const socklen_t len = makeUnixAddr( address, addr );
    if ( len == 0 )
    {
        yyError( "address too long: %s", address );
        ::close( fd );
        return -1;
    }

    // 文件系统路径：先清理残留的旧 socket 文件
    if ( address[ 0 ] != '@' )
    {
        ::unlink( address );
    }

    if ( ::bind( fd, reinterpret_cast<const sockaddr*>( &addr ), len ) < 0 )
    {
        yyError( "bind %s error:%s", address, strerror( errno ) );
        ::close( fd );
        return -1;
    }

    if ( ::listen( fd, 4 ) < 0 )
    {
        yyError( "listen error:%s", strerror( errno ) );
        ::close( fd );
        return -1;
    }

    return fd;
}

int YShmFdTransfer::accept( int listenFd )
{
    if ( listenFd < 0 )
    {
        return -1;
    }
    return ::accept( listenFd, nullptr, nullptr );
}

int YShmFdTransfer::connect( const char* address )
{
    if ( address == nullptr || address[ 0 ] == '\0' )
    {
        yyError( "YShmFdTransfer::connect: empty address" );
        return -1;
    }

    const int fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
    if ( fd < 0 )
    {
        yyError( "socket error:%s", strerror( errno ) );
        return -1;
    }

    sockaddr_un addr {};
    const socklen_t len = makeUnixAddr( address, addr );
    if ( len == 0 )
    {
        yyError( "address too long: %s", address );
        ::close( fd );
        return -1;
    }

    if ( ::connect( fd, reinterpret_cast<const sockaddr*>( &addr ), len ) < 0 )
    {
        yyError( "connect %s error:%s", address, strerror( errno ) );
        ::close( fd );
        return -1;
    }

    return fd;
}

bool YShmFdTransfer::sendFd( int connFd, int fd )
{
    if ( connFd < 0 || fd < 0 )
    {
        return false;
    }

    char dummy = 'F';
    iovec iov  = { &dummy, 1 };

    // union 保证 cmsghdr 对齐。QNX 的 CMSG_SPACE 含 __cmsg_alignbytes()
    // 函数调用， 不是整数常量表达式，不能作数组边界；单 fd 传递约需 32
    // 字节，用固定 64 足够。
    union
    {
        cmsghdr align;
        char buf[ 64 ];
    } ctrl {};

    msghdr msg      = {};
    msg.msg_iov     = &iov;
    msg.msg_iovlen  = 1;
    msg.msg_control = ctrl.buf;
    // 发送端 msg_controllen 必须是实际控制消息长度（CMSG_SPACE），不能填
    // 缓冲区大小：Linux 的 sendmsg 会校验 controllen 与实际 CMSG 长度是否
    // 匹配，偏大直接返回 EINVAL，导致 fd 传递静默失败。
    // 数组 ctrl 仍用固定 64 字节（QNX 的 CMSG_SPACE 非整数常量表达式，
    // 不能作数组边界）；CMSG_SPACE 是运行时表达式，用作 controllen 无此限制。
    msg.msg_controllen = CMSG_SPACE( sizeof( int ) );

    auto* cmsg       = CMSG_FIRSTHDR( &msg );
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type  = SCM_RIGHTS;
    cmsg->cmsg_len   = CMSG_LEN( sizeof( int ) );
    std::memcpy( CMSG_DATA( cmsg ), &fd, sizeof( fd ) );

    return ::sendmsg( connFd, &msg, 0 ) >= 0;
}

int YShmFdTransfer::recvFd( int connFd )
{
    if ( connFd < 0 )
    {
        return -1;
    }

    char dummy = 0;
    iovec iov  = { &dummy, 1 };

    // QNX 的 CMSG_SPACE 非整数常量表达式，单 fd 传递用固定 64 字节。
    union
    {
        cmsghdr align;
        char buf[ 64 ];
    } ctrl {};

    msghdr msg         = {};
    msg.msg_iov        = &iov;
    msg.msg_iovlen     = 1;
    msg.msg_control    = ctrl.buf;
    msg.msg_controllen = sizeof( ctrl.buf );

    if ( ::recvmsg( connFd, &msg, 0 ) < 0 )
    {
        yyError( "recvmsg error:%s", strerror( errno ) );
        return -1;
    }

    for ( auto* cmsg = CMSG_FIRSTHDR( &msg ); cmsg != nullptr;
          cmsg       = CMSG_NXTHDR( &msg, cmsg ) )
    {
        if ( cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS
             && cmsg->cmsg_len >= CMSG_LEN( sizeof( int ) ) )
        {
            int fd = -1;
            std::memcpy( &fd, CMSG_DATA( cmsg ), sizeof( fd ) );
            return fd;
        }
    }

    return -1;
}

}  // namespace yy

#else  // _WIN32

#include <cstdio>
#include <cstring>
#include <string>
#include <windows.h>

#include "crash_exit.h"

#include "yy/YDebugLog.h"

namespace yy {

// Windows 只有一种共享内存机制（File Mapping 文件映射）。
// YPosixShareMemory 不可用；命名段请使用 YSysvShareMemory 代替；
// 匿名段用 YAnonymousShareMemory（无名映射）；DMA 段无等价机制。

// =========================================================================
// YSysvShareMemory — Windows 下基于 File Mapping 的实现（key → name）
// =========================================================================

struct YSysvShareMemoryData
{
    DELETE_COPY_MOVE( YSysvShareMemoryData )

    YSysvShareMemoryData() = default;

    ~YSysvShareMemoryData()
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

YSysvShareMemory::YSysvShareMemory()
    : DATA_NEW_UNIQUE( YSysvShareMemory )
{
}

YSysvShareMemory::~YSysvShareMemory() = default;

void* YSysvShareMemory::init( int key, size_t size )
{
    return _pdata->init( key, size );
}

int YSysvShareMemory::getShmid() const
{
    // Windows 上没有 shmid；返回由句柄派生的哈希值。
    return static_cast<int>( reinterpret_cast<uintptr_t>( _pdata->_hMap )
                             & 0x7FFFFFFF );
}

int YSysvShareMemory::getKey() const
{
    return _pdata->_key;
}

bool YSysvShareMemory::isCreate() const
{
    return _pdata->_bCreate;
}

void YSysvShareMemory::release()
{
    _pdata->release();
}

// =========================================================================
// YAnonymousShareMemory — Windows 下基于无名文件映射的实现
// （name 传 nullptr 的 CreateFileMapping：页文件支撑，最后一个句柄关闭
//   即由内核回收，无名映射不进内核命名空间）
// =========================================================================

struct YAnonymousShareMemoryData
{
    DELETE_COPY_MOVE( YAnonymousShareMemoryData )

    YAnonymousShareMemoryData() = default;

    ~YAnonymousShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    void* init( size_t size, const char* name )
    {
        if ( size == 0 )
        {
            yyError( "anonymous shm size is zero" );
            return nullptr;
        }
        release();

        _buffSize = size;
        _name     = ( name != nullptr ) ? name : "";

        _hMap = ::CreateFileMappingA( INVALID_HANDLE_VALUE,
                                      nullptr,
                                      PAGE_READWRITE,
                                      0,
                                      static_cast<DWORD>( size ),
                                      nullptr );  // 无名 → 匿名

        if ( _hMap == nullptr )
        {
            yyError( "CreateFileMapping(anonymous) failed, err=%lu",
                     ::GetLastError() );
            return nullptr;
        }

        _shmptr = ::MapViewOfFile( _hMap, FILE_MAP_ALL_ACCESS, 0, 0, size );
        if ( _shmptr == nullptr )
        {
            yyError( "MapViewOfFile(anonymous) failed, err=%lu",
                     ::GetLastError() );
            ::CloseHandle( _hMap );
            _hMap = nullptr;
            return nullptr;
        }

        auto shm_exit = [ this ]( int ) { release(); };
        CrashExit::getCrashExit().regeditSigalWork( this, shm_exit );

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

        _name     = {};
        _buffSize = 0;
    }

    // ---- 数据 ----
    std::string _name {};
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
    HANDLE _hMap     = nullptr;
};

YAnonymousShareMemory::YAnonymousShareMemory()
    : DATA_NEW_UNIQUE( YAnonymousShareMemory )
{
}

YAnonymousShareMemory::~YAnonymousShareMemory() = default;

void* YAnonymousShareMemory::init( size_t size, const char* name )
{
    return _pdata->init( size, name );
}

int YAnonymousShareMemory::getFd() const
{
    // Windows 无 fd 概念
    return -1;
}

size_t YAnonymousShareMemory::getSize() const
{
    return _pdata->_buffSize;
}

bool YAnonymousShareMemory::isOpen() const
{
    return _pdata->_shmptr != nullptr;
}

void YAnonymousShareMemory::release()
{
    _pdata->release();
}

// =========================================================================
// YDmaShareMemory — Windows 无 dma-heap / typed memory 等价机制，恒不可用
// =========================================================================

struct YDmaShareMemoryData
{
    DELETE_COPY_MOVE( YDmaShareMemoryData )

    YDmaShareMemoryData() = default;

    ~YDmaShareMemoryData()
    {
        CrashExit::getCrashExit().removeSigaWork( this );
        release();
    }

    void* init( size_t size, const char* device )
    {
        NO_USED( size );
        NO_USED( device );
        yyError( "DMA shared memory is not supported on Windows" );
        return nullptr;
    }

    void release()
    {
        _buffSize = 0;
        _shmptr   = nullptr;
    }

    // ---- 数据 ----
    size_t _buffSize = 0;
    void* _shmptr    = nullptr;
};

YDmaShareMemory::YDmaShareMemory()
    : DATA_NEW_UNIQUE( YDmaShareMemory )
{
}

YDmaShareMemory::~YDmaShareMemory() = default;

void* YDmaShareMemory::init( size_t size, const char* device )
{
    return _pdata->init( size, device );
}

int YDmaShareMemory::getFd() const
{
    return -1;
}

size_t YDmaShareMemory::getSize() const
{
    return _pdata->_buffSize;
}

bool YDmaShareMemory::isOpen() const
{
    return _pdata->_shmptr != nullptr;
}

void YDmaShareMemory::release()
{
    _pdata->release();
}

}  // namespace yy

#endif  // _WIN32
