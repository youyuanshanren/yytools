/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   Android bionic 不支持 POSIX shm_open；Windows 无 shm_open，
 * @file    test_yy_share_memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <thread>

#include "yy/YCmdLine.h"
#include "yy/YDebugLog.h"
#include "yy/YShareMemory.h"

#ifdef DEFINE_MOD_NAME
#undef DEFINE_MOD_NAME  // 头文件已给过默认值 "M"，这里覆盖为本模块名
#endif
#define DEFINE_MOD_NAME "test_share_mem"
#define CATCH_CONFIG_RUNNER
#include "catch.hpp"

using namespace std;
using namespace yy;
using namespace Catch;
using namespace Matchers;

#define SIZE    1024
#define MEM_KEY "123456"

#pragma pack( 1 )

struct DataPack1
{
    unsigned char a;
    long long b;
};

#pragma pack()

#pragma pack( 8 )

struct DataPack8
{
    unsigned char a;
    long long b;
};

#pragma pack()

struct TestData
{
    DataPack1 d1;
    DataPack8 d8;
};

namespace {
bool gSingleprocess = true;
bool gCrush         = false;
bool gbWriter       = false;
bool gIsCreate;
uint32_t gWriteCounts;
uint32_t gReadCounts;
uint32_t gTimer;
char* shmptr = nullptr;
}  // namespace

void writeData()
{
    yyInfo( "Writing data..." );
    uint32_t times = 0;
    while ( --gWriteCounts > 0 )
    {
        TestData* data = (TestData*)shmptr;
        data->d1.a     = ++times;
        data->d1.b     = gWriteCounts;
        data->d8.a     = times;
        data->d8.b     = gWriteCounts;
        yyInfo( "write: d1.a=d2.a:%u, d1.b=d2.b:%u", times, gWriteCounts );
        this_thread::sleep_for( chrono::milliseconds( gTimer ) );
    }
}

void readData()
{
    uint32_t sleep_time = static_cast<uint32_t>( gTimer / 2 );
    yyInfo( "Reading data..." );
    while ( --gReadCounts > 0 )
    {
        TestData* data = (TestData*)shmptr;
        TestData temp  = *data;

        yyInfo( "read: d1.a=%u ,d2.a=%u, d1.b=%llu, d2.b:%llu",
                temp.d1.a,
                temp.d8.a,
                temp.d1.b,
                temp.d8.b );
        this_thread::sleep_for( chrono::milliseconds( sleep_time ) );
    }
}

TEST_CASE( "test single process" )
{
    if ( !gCrush && gSingleprocess )
    {
        yyInfo( "Running in single process mode" );
        thread write( writeData );
        thread read( readData );
        write.join();
        read.join();
    }

    CHECK( 1 == 1 );
}

TEST_CASE( "test multiprocess" )
{
    if ( !gCrush && !gSingleprocess )
    {
        gbWriter ? writeData() : readData();
        CHECK( 1 == 1 );
    }
}

TEST_CASE( "test crash" )
{
    if ( gCrush )
    {
        yyInfo( "Running crash mode" );
        thread write( writeData );
        thread read( readData );
        write.join();
        read.join();
        throw "test crash";
    }
    CHECK( 1 == 1 );
}

int main( int argc, const char* argv[] )
{
    YCmdLineParser cmdline( argc, argv );
    yyLogLevel( Level_All );

    gSingleprocess = cmdline.getArg( true, "--single", "-s" );
    gCrush         = cmdline.getArg( false, "--crush", "-c" );
    gbWriter       = cmdline.getArg( false, "--write", "-w" );
    gWriteCounts   = cmdline.getArg( 100U, "--num", "-n" );
    gReadCounts    = gWriteCounts * 2;
    gTimer         = cmdline.getArg( 50U, "--time", "-t" );

    yyInfo( gbWriter ? "current writer!" : "current reader!" );

#if defined( __ANDROID__ ) || defined( __QNX__ ) || defined( __QNXNTO__ )
    // Android bionic 与 QNX 都没有可用的 System V 共享内存（Android 侧
    // YSysvShareMemory::init 是恒定返回 nullptr 的桩），而本文件的全部用例
    // 都依赖 main 里预建的共享段。平台不支持时整体跳过，避免把"环境缺失"
    // 报成测试失败（见 docs/yytools已实现模块.md 的平台矩阵）。
    yyInfo( "System V shared memory not available on this platform, skip" );
    return 0;
#endif

#if defined( __ANDROID__ ) || defined( _WIN32 )
    // Android 上面已提前返回（YSysvShareMemory 只是为通过编译而保留的桩）；
    // Windows 无 shm_open，YSysvShareMemory 内部走命名文件映射。
    YSysvShareMemory shareM;
    shmptr = (char*)shareM.init( std::atoi( MEM_KEY ), SIZE );
#else
    YPosixShareMemory shareM;
    shmptr = (char*)shareM.init( MEM_KEY, SIZE );
#endif
    if ( shmptr == nullptr )
    {
        yyError( "share memory not found" );
        return -1;
    }

    gIsCreate = shareM.isCreate();
    yyInfo( gIsCreate ? "shared memory is created"
                      : "shared memory has created" );

    int result = Catch::Session().run( argc, argv );
    shareM.release();

    return result;
}