/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    fifo.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 16:58
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YFifo.h"

#include "yy/YDebugLog.h"

#ifndef _WIN32

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>

namespace yy {

const std::string eixtstr { "@exit" };

// =========================================================================
// CFifoWriteData（实现隐藏于本 .cpp 文件）
// =========================================================================
struct CFifoWriteData
{
    DELETE_COPY_MOVE( CFifoWriteData )

    CFifoWriteData() = default;

    ~CFifoWriteData()
    {
        if ( fd != 0 )
        {
            close( fd );
            fd = 0;
        }
    }

    int fd = 0;
};

CFifoWrite::CFifoWrite()
    : DATA_NEW_UNIQUE( CFifoWrite )
{
}

CFifoWrite::~CFifoWrite()
{
    if ( _pdata->fd != 0 )
    {
        NO_USED( send( eixtstr ) );
        close( _pdata->fd );
        _pdata->fd = 0;
    }
}

bool CFifoWrite::init( const char* name )
{
    if ( ( name == nullptr ) || ( strlen( name ) == 0 ) )
    {
        yyError( "fifo name error! init false!" );
        return false;
    }

    // 注意：这里不能无条件 remove + mkfifo 重建 FIFO（历史缺陷，单测
    // test_fifo 的 init 时序用例抓到）：读端线程若已阻塞在旧 inode 的
    // open() 上，重建后写端的 O_WRONLY|O_NONBLOCK open 会因新 inode 无
    // 读端而永远 ENXIO（内核 fifo_open 对同一 inode 计数 readers）。
    // 正确语义：FIFO 已存在（读端已创建）就复用；缺失才创建。
    if ( access( name, F_OK ) == -1 )
    {
        yyInfo( "Create the fifo pipe" );
        int ret = mkfifo( name, S_IRUSR | S_IWUSR );  // 0666;

        if ( ret != 0 )
        {
            yyError( "Could not create fifo %s", name );
            return false;
        }
    }

    //_fd = open(name, O_WRONLY /*O_RDWR | O_NONBLOCK*/);
    _pdata->fd = open( name, O_WRONLY | O_NONBLOCK );
    if ( _pdata->fd < 0 )
    {
        yyError( "open fifo error!" );
        return false;
    }
    return true;
}

bool CFifoWrite::send( const void* buff, uint32_t len ) const
{
    if ( ( _pdata->fd == 0 ) || ( buff == nullptr ) || ( len == 0 ) )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    // 管道写可能被对端关闭（EPIPE）或缓冲区阻塞，失败必须上报，
    // 否则调用方会把"数据没送出去"误判为发送成功。
    const ssize_t n = ::write( _pdata->fd, buff, len );
    if ( n != static_cast<ssize_t>( len ) )
    {
        yyError( "CFifoWrite::send failed: %s", strerror( errno ) );
        return false;
    }
    return true;
}

bool CFifoWrite::send( const std::string& buff ) const
{
    if ( ( _pdata->fd == 0 ) || buff.empty() )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    const ssize_t n = ::write( _pdata->fd, buff.data(), buff.size() );
    if ( n != static_cast<ssize_t>( buff.size() ) )
    {
        yyError( "CFifoWrite::send failed: %s", strerror( errno ) );
        return false;
    }
    return true;
}

struct CFifoReadData
{
    DELETE_COPY_MOVE( CFifoReadData )

    CFifoReadData() = default;

    ~CFifoReadData()
    {
        if ( fd != 0 )
        {
            flag_run = false;
            closeFifo();
            if ( td.joinable() )
            {
                td.join();
            }

            if ( buff != nullptr )
            {
                delete[] buff;
                buff = nullptr;
            }

            //            close(fd);
            //            fd = 0;
        }
    }

    void closeFifo()
    {
        close( fd );
        fd       = 0;
        bConnect = false;
    }

    void startReadThread()
    {
        if ( !flag_stop )
        {
            yyError( "thread " );
            return;
        }

        td = std::thread(
            [ this ]()
            {
                flag_stop = false;
                flag_run  = true;

                while ( flag_run )
                {
                    waitForConnect();

                    while ( flag_run && bConnect )
                    {
                        auto size = read( fd, buff, buff_len );
                        if ( size > 0 )
                        {
                            callback( buff, size );
                        }
                        else if ( size == 0 )
                        {
                            usleep( 1000 * 1000 );
                        }
                        else
                        {
                            bConnect = false;
                            yyError( "read error!" );
                            closeFifo();
                        }
                    }
                }

                flag_stop = true;
            } );
    }

    bool init( const char* name, const pfReadCallback& pf, uint32_t maxLen )
    {
        if ( ( name == nullptr ) || ( pf == nullptr ) )
        {
            return false;
        }

        if ( access( name, F_OK ) == -1 )
        {
            yyInfo( "Create the fifo pipe." );
            int ret = mkfifo( name, S_IRUSR | S_IWUSR );

            if ( ret != 0 )
            {
                yyError( "Could not create fifo %s", name );
                return false;
            }
        }

        fifo_name = name;

        buff = new uint8_t[ maxLen ];
        if ( buff == nullptr )
        {
            return false;
        }

        callback = pf;
        buff_len = maxLen;

        yyInfo( "fifo read creak ok!" );
        startReadThread();
        return true;
    }

    bool waitForConnect()
    {
        if ( fd == 0 )
        {
            yyInfo( "Connecting, waiting...." );
            // fd = open(fifo_name.c_str(), O_RDONLY | O_NONBLOCK);
            fd = open( fifo_name.c_str(), O_RDONLY );
            if ( fd < 0 )
            {
                yyError( "open fifo error!" );
                bConnect = false;
                return false;
            }
            yyInfo( "Connecting ok!" );
            bConnect = true;
        }
        return true;
    }

    //==============================================================
    // 成员数据
    //==============================================================
    pfReadCallback callback = nullptr;
    int fd                  = 0;

    uint8_t* buff     = nullptr;
    uint32_t buff_len = 0;

    std::atomic_bool flag_run  = false;
    std::atomic_bool flag_stop = true;
    std::thread td;
    std::string fifo_name;
    bool bConnect = false;
};

CFifoRead::CFifoRead()
    : DATA_NEW_UNIQUE( CFifoRead )
{
}

CFifoRead::~CFifoRead()
{
    stopReadThread();
}

bool CFifoRead::init( const char* name,
                      const pfReadCallback& pf,
                      uint32_t maxLen )
{
    return _pdata->init( name, pf, maxLen );
}

bool CFifoRead::isConnected()
{
    return _pdata->bConnect;
}

bool CFifoRead::waitForConnect()
{
    return _pdata->waitForConnect();
}

void CFifoRead::stopReadThread()
{
    _pdata->flag_run = false;
}
}  // namespace yy

#else  // _WIN32

#include <atomic>
#include <cstring>
#include <string>
#include <thread>
#include <windows.h>

namespace yy {

const std::string eixtstr { "@exit" };

// =========================================================================
// CFifoWriteData — Windows：命名管道客户端句柄隐藏于此
// =========================================================================
struct CFifoWriteData
{
    DELETE_COPY_MOVE( CFifoWriteData )

    CFifoWriteData() = default;

    ~CFifoWriteData()
    {
        if ( hPipe != INVALID_HANDLE_VALUE )
        {
            ::CloseHandle( hPipe );
            hPipe = INVALID_HANDLE_VALUE;
        }
    }

    HANDLE hPipe = INVALID_HANDLE_VALUE;
};

CFifoWrite::CFifoWrite()
    : DATA_NEW_UNIQUE( CFifoWrite )
{
}

CFifoWrite::~CFifoWrite()
{
    if ( _pdata->hPipe != INVALID_HANDLE_VALUE )
    {
        NO_USED( send( eixtstr ) );
        ::CloseHandle( _pdata->hPipe );
        _pdata->hPipe = INVALID_HANDLE_VALUE;
    }
}

bool CFifoWrite::init( const char* name )
{
    if ( ( name == nullptr ) || ( strlen( name ) == 0 ) )
    {
        yyError( "fifo name error! init false!" );
        return false;
    }

    // 构造完整管道路径：\\.\pipe\<name>
    std::string pipePath = R"(\\.\pipe\)";
    pipePath += name;

    // 等待服务端创建管道
    if ( !::WaitNamedPipeA( pipePath.c_str(), NMPWAIT_USE_DEFAULT_WAIT ) )
    {
        yyError( "WaitNamedPipe(%s) failed, err=%lu", name, ::GetLastError() );
        return false;
    }

    _pdata->hPipe = ::CreateFileA( pipePath.c_str(),  // lpFileName
                                   GENERIC_WRITE,     // dwDesiredAccess
                                   0,                 // dwShareMode（独占）
                                   nullptr,           // lpSecurityAttributes
                                   OPEN_EXISTING,     // dwCreationDisposition
                                   0,                 // dwFlagsAndAttributes
                                   nullptr );         // hTemplateFile

    if ( _pdata->hPipe == INVALID_HANDLE_VALUE )
    {
        yyError(
            "CreateFile(pipe %s) failed, err=%lu", name, ::GetLastError() );
        return false;
    }

    // 与服务端字节流模式保持一致（PIPE_READMODE_BYTE）
    DWORD mode = PIPE_READMODE_BYTE | PIPE_WAIT;
    ::SetNamedPipeHandleState( _pdata->hPipe, &mode, nullptr, nullptr );

    return true;
}

bool CFifoWrite::send( const void* buff, uint32_t len ) const
{
    if ( ( _pdata->hPipe == INVALID_HANDLE_VALUE ) || ( buff == nullptr )
         || ( len == 0 ) )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    DWORD written = 0;
    BOOL ok       = ::WriteFile(
        _pdata->hPipe, buff, static_cast<DWORD>( len ), &written, nullptr );

    if ( !ok )
    {
        yyError( "WriteFile failed, err=%lu", ::GetLastError() );
        return false;
    }
    return true;
}

bool CFifoWrite::send( const std::string& buff ) const
{
    if ( ( _pdata->hPipe == INVALID_HANDLE_VALUE ) || buff.empty() )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    return send( buff.data(), static_cast<uint32_t>( buff.size() ) );
}

// =========================================================================
// CFifoRead — Windows 命名管道服务端
// =========================================================================

struct CFifoReadData
{
    DELETE_COPY_MOVE( CFifoReadData )

    CFifoReadData() = default;

    ~CFifoReadData()
    {
        if ( hPipe != INVALID_HANDLE_VALUE )
        {
            flag_run = false;
            ::CancelIoEx( hPipe, nullptr );  // 解除挂起 I/O 的阻塞
            closePipe();
            if ( td.joinable() )
            {
                td.join();
            }

            if ( buff != nullptr )
            {
                delete[] buff;
                buff = nullptr;
            }
        }
    }

    void closePipe()
    {
        ::DisconnectNamedPipe( hPipe );
        ::CloseHandle( hPipe );
        hPipe    = INVALID_HANDLE_VALUE;
        bConnect = false;
    }

    void startReadThread()
    {
        if ( !flag_stop )
        {
            yyError( "read thread already running" );
            return;
        }

        td = std::thread(
            [ this ]()
            {
                flag_stop = false;
                flag_run  = true;

                while ( flag_run )
                {
                    waitForConnect();

                    while ( flag_run && bConnect )
                    {
                        DWORD bytesRead = 0;
                        BOOL ok = ::ReadFile( hPipe,
                                              buff,
                                              static_cast<DWORD>( buff_len ),
                                              &bytesRead,
                                              nullptr );

                        if ( ok && bytesRead > 0 )
                        {
                            callback( buff, bytesRead );
                        }
                        else
                        {
                            DWORD err = ::GetLastError();
                            if ( err == ERROR_BROKEN_PIPE
                                 || err == ERROR_NO_DATA )
                            {
                                // 客户端已断开
                                bConnect = false;
                                yyInfo( "pipe client disconnected" );
                            }
                            else if ( err != ERROR_OPERATION_ABORTED )
                            {
                                yyError( "ReadFile failed, err=%lu", err );
                                bConnect = false;
                            }
                            closePipe();
                        }
                    }
                }

                flag_stop = true;
            } );
    }

    bool init( const char* name, const pfReadCallback& pf, uint32_t maxLen )
    {
        if ( ( name == nullptr ) || ( pf == nullptr ) )
        {
            return false;
        }

        fifo_name = name;

        buff = new uint8_t[ maxLen ];
        if ( buff == nullptr )
        {
            return false;
        }

        callback = pf;
        buff_len = maxLen;

        yyInfo( "fifo read create ok!" );
        startReadThread();
        return true;
    }

    bool waitForConnect()
    {
        if ( hPipe == INVALID_HANDLE_VALUE )
        {
            yyInfo( "Connecting, waiting...." );

            // 构造完整管道路径：\\.\pipe\<name>
            std::string pipePath = R"(\\.\pipe\)";
            pipePath += fifo_name;

            hPipe = ::CreateNamedPipeA(
                pipePath.c_str(),     // lpName
                PIPE_ACCESS_INBOUND,  // dwOpenMode
                PIPE_TYPE_BYTE |      // 字节流模式：与 Linux FIFO read()
                                      // 语义一致，ReadFile 每次返回
                                      // <= buff_len 字节，maxLen 作分片
                                      // 大小生效（消息模式下单条消息
                                      // 超过 buff_len 会 ERROR_MORE_DATA）
                    PIPE_READMODE_BYTE | PIPE_WAIT,
                PIPE_UNLIMITED_INSTANCES,        // nMaxInstances
                static_cast<DWORD>( buff_len ),  // nOutBufferSize
                static_cast<DWORD>( buff_len ),  // nInBufferSize
                0,                               // nDefaultTimeOut
                nullptr );                       // lpSecurityAttributes

            if ( hPipe == INVALID_HANDLE_VALUE )
            {
                yyError( "CreateNamedPipe(%s) failed, err=%lu",
                         fifo_name.c_str(),
                         ::GetLastError() );
                bConnect = false;
                return false;
            }

            // 阻塞直到客户端连接
            BOOL connected = ::ConnectNamedPipe( hPipe, nullptr );
            if ( !connected && ::GetLastError() != ERROR_PIPE_CONNECTED )
            {
                yyError( "ConnectNamedPipe failed, err=%lu", ::GetLastError() );
                ::CloseHandle( hPipe );
                hPipe    = INVALID_HANDLE_VALUE;
                bConnect = false;
                return false;
            }

            yyInfo( "Connecting ok!" );
            bConnect = true;
        }
        return true;
    }

    // ---- 数据 ----
    pfReadCallback callback = nullptr;
    HANDLE hPipe            = INVALID_HANDLE_VALUE;

    uint8_t* buff     = nullptr;
    uint32_t buff_len = 0;

    std::atomic_bool flag_run  = false;
    std::atomic_bool flag_stop = true;
    std::thread td;
    std::string fifo_name;
    bool bConnect = false;
};

CFifoRead::CFifoRead()
    : DATA_NEW_UNIQUE( CFifoRead )
{
}

CFifoRead::~CFifoRead()
{
    stopReadThread();
}

bool CFifoRead::init( const char* name,
                      const pfReadCallback& pf,
                      uint32_t maxLen )
{
    return _pdata->init( name, pf, maxLen );
}

bool CFifoRead::isConnected()
{
    return _pdata->bConnect;
}

bool CFifoRead::waitForConnect()
{
    return _pdata->waitForConnect();
}

void CFifoRead::stopReadThread()
{
    _pdata->flag_run = false;
}

}  // namespace yy

#endif  // _WIN32
