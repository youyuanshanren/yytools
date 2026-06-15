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

#include "yy/fifo.h"

#include "yy/debug_log.h"

#ifndef _WIN32

#include <atomic>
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

CFifoWrite::~CFifoWrite()
{
    if ( _fd != 0 )
    {
        NO_USED( send( eixtstr ) );
        close( _fd );
        _fd = 0;
    }
}

bool CFifoWrite::init( const char* name )
{
    if ( ( name == nullptr ) || ( strlen( name ) == 0 ) )
    {
        yyError( "fifo name error! init false!" );
        return false;
    }

    remove( name );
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
    _fd = open( name, O_WRONLY | O_NONBLOCK );
    if ( _fd < 0 )
    {
        yyError( "open fifo error!" );
        return false;
    }
    return true;
}

bool CFifoWrite::send( const void* buff, uint32_t len ) const
{
    if ( ( _fd == 0 ) || ( buff == nullptr ) || ( len == 0 ) )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    write( _fd, buff, len );
    return true;
}

bool CFifoWrite::send( const std::string& buff ) const
{
    if ( ( _fd == 0 ) || buff.empty() )
    {
        yyError( "parameter invalid!" );
        return false;
    }

    write( _fd, buff.data(), buff.size() );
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
    // member data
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

// FIFO (named pipe) is not supported on Windows with POSIX API.
// Windows has its own named pipe mechanism (CreateNamedPipe, etc.).
// This implementation is disabled on Windows.

namespace yy {

// Stub data struct for Windows (required by DATA_NEW_UNIQUE macro)
struct CFifoReadData
{
    DELETE_COPY_MOVE( CFifoReadData )
    CFifoReadData()  = default;
    ~CFifoReadData() = default;
};

CFifoWrite::~CFifoWrite()
{
}

bool CFifoWrite::init( const char* name )
{
    yyError( "FIFO is not supported on Windows!" );
    return false;
}

bool CFifoWrite::send( const void* buff, uint32_t len ) const
{
    yyError( "FIFO is not supported on Windows!" );
    return false;
}

bool CFifoWrite::send( const std::string& buff ) const
{
    yyError( "FIFO is not supported on Windows!" );
    return false;
}

CFifoRead::CFifoRead()
    : DATA_NEW_UNIQUE( CFifoRead )
{
}

CFifoRead::~CFifoRead()
{
}

bool CFifoRead::init( const char* name,
                      const pfReadCallback& pf,
                      uint32_t maxLen )
{
    yyError( "FIFO is not supported on Windows!" );
    return false;
}

bool CFifoRead::isConnected()
{
    return false;
}

bool CFifoRead::waitForConnect()
{
    return false;
}

void CFifoRead::stopReadThread()
{
}

}  // namespace yy

#endif  // _WIN32
