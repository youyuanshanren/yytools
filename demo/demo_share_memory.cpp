/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   attach 方：读取数据
 * @file    demo_share_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

#if !defined( _WIN32 )
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "yy/YLibraryGuard.h"
#include "yy/YShareMemory.h"

/************************************************************************
 * @brief   命名共享内存测试（YPosixShareMemory，Linux/QNX 可用）
 * **********************************************************************
 * @remarks
 * 演示跨进程共享指定名称的共享内存：
 *          1. 创建方以 O_EXCL 创建并写入数据
 *          2. attach 方以同一名字打开并读取
 *          3. attach 方 release 只解除自己的映射，不会删除段；
 *             只有创建方 release 才 shm_unlink
 ************************************************************************/
void demoNamedPosixShm()
{
#if !defined( _WIN32 ) && !defined( __ANDROID__ )
    std::cout << "=== ShareMemory Demo (Posix Named) ===\n" << std::endl;

    const char* kName = "yy_demo_named";

    // ---- 创建方：写入数据 ----
    yy::YPosixShareMemory creator;
    auto* pwriter = static_cast<char*>( creator.init( kName, 256 ) );
    if ( pwriter == nullptr )
    {
        std::cout << "[Creator] init failed!" << std::endl;
        return;
    }
    std::snprintf( pwriter, 256, "hello from creator, pid=%d", (int)getpid() );
    std::cout << "[Creator] wrote: " << pwriter
              << " (size=" << creator.getSize() << ")" << std::endl;

    // ---- attach 方：读取数据 ----
    {
        yy::YPosixShareMemory attacher;
        auto* preader = static_cast<char*>( attacher.init( kName, 256 ) );
        if ( preader == nullptr )
        {
            std::cout << "[Attacher] init failed!" << std::endl;
        }
        else
        {
            std::cout << "[Attacher] read : " << preader
                      << " (isCreate=" << attacher.isCreate() << ")"
                      << std::endl;
        }
        // attach 方释放：不 unlink，段继续存活
        attacher.release();
        std::cout << "[Attacher] released (segment still alive)" << std::endl;
    }

    // ---- 创建方释放：真正删除段 ----
    creator.release();
    std::cout << "\n=== Posix named demo completed! ===\n" << std::endl;
#endif
}

/************************************************************************
 * @brief   匿名共享内存测试（YAnonymousShareMemory）
 * **********************************************************************
 * @remarks
 * 匿名段没有全局名字：Linux 用 memfd_create、Android 用
 *          ASharedMemory、QNX 用"创建即 unlink"的 shm_open。
 *          initFromFd 演示接管同一个 fd（等价于对端拿到 fd 后的场景）
 ************************************************************************/
void demoAnonymousShm()
{
    std::cout << "=== ShareMemory Demo (Anonymous) ===\n" << std::endl;

    yy::YAnonymousShareMemory owner;
    auto* powner = static_cast<char*>( owner.init( 256, "yy_demo_anon" ) );
    if ( powner == nullptr )
    {
        std::cout << "[Owner] init failed!" << std::endl;
        return;
    }
    std::snprintf( powner, 256, "anonymous data, fd=%d", owner.getFd() );
    std::cout << "[Owner] wrote: " << powner << std::endl;

    // 模拟对端：接管 fd 后映射同一块内存（Windows 无 fd 传递，跳过）
#if !defined( _WIN32 )
    yy::YAnonymousShareMemory peer;
    auto* ppeer = static_cast<char*>( peer.initFromFd( owner.getFd() ) );
    if ( ppeer == nullptr )
    {
        std::cout << "[Peer] initFromFd failed!" << std::endl;
    }
    else
    {
        std::cout << "[Peer] mapped same fd: " << ppeer << std::endl;
    }
#else
    std::cout << "[Peer] initFromFd 不支持 Windows，跳过" << std::endl;
#endif

    std::cout << "\n=== Anonymous demo completed! ===\n" << std::endl;
}

/************************************************************************
 * @brief   跨进程 fd 传递测试（YShmFdTransfer，非 Windows）
 * **********************************************************************
 * @remarks
 * 匿名段/DMA 段没有全局名字，跨进程必须传递 fd：
 *          服务端 createServer("@name") + accept + sendFd；
 *          客户端 connect("@name") + recvFd + initFromFd。
 *          这里用 fork 出的子进程扮演客户端
 ************************************************************************/
void demoFdTransfer()
{
#if !defined( _WIN32 )
    std::cout << "=== ShareMemory Demo (Fd Transfer) ===\n" << std::endl;

    yy::YAnonymousShareMemory shm;
    auto* pdata = static_cast<char*>( shm.init( 256, "yy_demo_fdpass" ) );
    if ( pdata == nullptr )
    {
        std::cout << "[Server] init failed!" << std::endl;
        return;
    }
    std::snprintf( pdata, 256, "data passed by SCM_RIGHTS" );

    const int listen_fd = yy::YShmFdTransfer::createServer( "@yy_demo_fdpass" );
    if ( listen_fd < 0 )
    {
        std::cout << "[Server] createServer failed!" << std::endl;
        return;
    }

    const pid_t pid = fork();
    if ( pid == 0 )
    {
        // ---- 子进程（客户端）----
        int conn = yy::YShmFdTransfer::connect( "@yy_demo_fdpass" );
        int fd   = yy::YShmFdTransfer::recvFd( conn );
        if ( fd < 0 )
        {
            std::cout << "[Client] recvFd failed!" << std::endl;
            _exit( 1 );
        }

        yy::YAnonymousShareMemory client;
        auto* pclient =
            static_cast<char*>( client.initFromFd( fd, shm.getSize() ) );
        std::cout << "[Client] got fd=" << fd
                  << " data=" << ( pclient != nullptr ? pclient : "null" )
                  << std::endl;
        _exit( pclient != nullptr
                       && std::strcmp( pclient, "data passed by SCM_RIGHTS" )
                              == 0
                   ? 0
                   : 1 );
    }

    // ---- 父进程（服务端）----
    const int conn_fd = yy::YShmFdTransfer::accept( listen_fd );
    if ( !yy::YShmFdTransfer::sendFd( conn_fd, shm.getFd() ) )
    {
        std::cout << "[Server] sendFd failed!" << std::endl;
        return;
    }

    int status = 0;
    waitpid( pid, &status, 0 );
    std::cout << "[Server] child exit code=" << WEXITSTATUS( status )
              << ( WEXITSTATUS( status ) == 0 ? " (passed)" : " (failed)" )
              << std::endl;

    std::cout << "\n=== Fd transfer demo completed! ===\n" << std::endl;
#endif
}

/************************************************************************
 * @brief   DMA 共享内存测试（YDmaShareMemory）
 * **********************************************************************
 * @remarks
 * Linux/Android 从 dma-heap 分配 dmabuf（需要权限/硬件支持，
 *          分配失败属正常现象）；QNX 用 typed memory。
 *          本机无 dma-heap 时演示外部 fd 接管（initFromFd）作为回退
 ************************************************************************/
void demoDmaShm()
{
    std::cout << "=== ShareMemory Demo (DMA) ===\n" << std::endl;

    yy::YDmaShareMemory dma;
    auto* pdma = dma.init( 4096 );  // 默认 /dev/dma_heap/system
    if ( pdma != nullptr )
    {
        std::cout << "[Dma] allocated from dma-heap, fd=" << dma.getFd()
                  << " size=" << dma.getSize()
                  << " (dmabuf fd 可直交 Vulkan/EGL/V4L2 零拷贝)" << std::endl;
        dma.release();
    }
    else
    {
        std::cout << "[Dma] dma-heap unavailable on this machine "
                     "(expected on host PC)"
                  << std::endl;

        // 回退演示：接管外部 fd（此处用匿名段的 memfd 冒充 dmabuf）
#if !defined( _WIN32 )
        yy::YAnonymousShareMemory ext;
        if ( ext.init( 128, "yy_demo_dma_ext" ) != nullptr )
        {
            yy::YDmaShareMemory take_over;
            auto* p = take_over.initFromFd( ext.getFd() );
            std::cout << "[Dma] initFromFd(external fd): "
                      << ( p != nullptr ? "ok" : "failed" ) << std::endl;
        }
#else
        std::cout << "[Dma] Windows 无 initFromFd，跳过 fd 接管演示"
                  << std::endl;
#endif
    }

    std::cout << "\n=== DMA demo completed! ===\n" << std::endl;
}

/************************************************************************
 * @brief   SystemV 共享内存测试（YSysvShareMemory，Linux/Android/Windows）
 * **********************************************************************
 * @remarks
 * 以整型 key 标识，跨进程共享；Windows 下内部走命名文件映射
 ************************************************************************/
void demoSysvShm()
{
    std::cout << "=== ShareMemory Demo (Sysv) ===\n" << std::endl;

#if defined( __ANDROID__ ) || defined( __QNX__ ) || defined( __QNXNTO__ )
    // System V 共享内存（shmget/shmat/shmctl）在 Android bionic 与 QNX 7.1
    // 均不存在，库侧提供的是"不可用"桩（init 恒返回 nullptr），此处跳过。
    std::cout << "[skip] System V shared memory is not supported on this platform"
              << std::endl;
    std::cout << "\n=== Sysv demo completed! ===\n" << std::endl;
    return;
#else
    const int kKey = 0x5944544D;  // "YDTM"

    yy::YSysvShareMemory writer;
    auto* pwriter = static_cast<char*>( writer.init( kKey, 128 ) );
    if ( pwriter == nullptr )
    {
        std::cout << "[Writer] init failed!" << std::endl;
        return;
    }
    std::snprintf( pwriter, 128, "sysv shm, key=0x%X", kKey );
    std::cout << "[Writer] wrote: " << pwriter
              << " (shmid=" << writer.getShmid() << ")" << std::endl;

    yy::YSysvShareMemory reader;
    auto* preader = static_cast<char*>( reader.init( kKey, 128 ) );
    if ( preader != nullptr )
    {
        std::cout << "[Reader] read : " << preader
                  << " (isCreate=" << reader.isCreate() << ")" << std::endl;
    }

    writer.release();
    reader.release();

    std::cout << "\n=== Sysv demo completed! ===\n" << std::endl;
#endif
}

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    demoNamedPosixShm();
    demoAnonymousShm();
    demoFdTransfer();
    demoDmaShm();
    demoSysvShm();

    std::cout << "=== All ShareMemory demos completed! ===" << std::endl;
    return 0;
}
