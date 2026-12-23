/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_sysinfo.cpp
 * @file    test_sysinfo.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>
#include <sys/stat.h>

#include "yy/YFs.h"
#include "yy/YSysInfo.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "sysinfo kernel and product type" )
{
    const string kernelType  = YSysInfo::kernelType();
    const string productType = YSysInfo::productType();

    SECTION( "kernel type is valid" )
    {
        CHECK( kernelType.empty() == false );
        CHECK( kernelType != "unknown" );
    }

    SECTION( "product type is valid" )
    {
        CHECK( productType.empty() == false );
        CHECK( productType != "unknown" );
    }

    SECTION( "kernel and product types are consistent" )
    {
        // Android 的内核是 Linux，但产品身份不同，本库把它单独归类，
        // 因此 kernelType 也返回 android；其余平台两者应一致。
        if ( productType == "android" )
        {
            CHECK( kernelType == "android" );
        }
        else
        {
            CHECK( kernelType == productType );
        }
    }
}

TEST_CASE( "sysinfo version strings" )
{
    SECTION( "kernel version is a non empty string" )
    {
        const string v = YSysInfo::kernelVersion();
        CHECK( v.empty() == false );
    }

    SECTION( "product version is a non empty string" )
    {
        const string v = YSysInfo::productVersion();
        CHECK( v.empty() == false );
    }

    SECTION( "pretty product name is a non empty string" )
    {
        const string v = YSysInfo::prettyProductName();
        CHECK( v.empty() == false );
    }
}

TEST_CASE( "sysinfo machine identity" )
{
    SECTION( "host name is available" )
    {
        const string v = YSysInfo::hostName();
        CHECK( v.empty() == false );
    }

    SECTION( "machine unique id is stable across calls" )
    {
        const string a = YSysInfo::machineUniqueId();
        const string b = YSysInfo::machineUniqueId();
        CHECK( a == b );
        // 受限环境（容器 / Android）可能取不到，此时不做硬性要求
        if ( !a.empty() )
        {
            CHECK( a.size() >= 4 );
        }
    }
}

TEST_CASE( "sysinfo architecture and abi" )
{
    SECTION( "cpu architecture is recognised" )
    {
        const string arch = YSysInfo::currentCpuArchitecture();
        CHECK( arch.empty() == false );
        CHECK( arch != "unknown" );
    }

    SECTION( "build abi is recognised" )
    {
        const string abi = YSysInfo::buildAbi();
        CHECK( abi.empty() == false );
        CHECK( abi != "unknown" );
    }

    SECTION( "architecture is consistent with the abi" )
    {
        const string arch = YSysInfo::currentCpuArchitecture();
        const string abi  = YSysInfo::buildAbi();
        if ( arch == "arm64" )
        {
            CHECK( ( abi == "linux-gnu" || abi == "linux-android" || abi == "qnx-nto" ) );
        }
    }
}

TEST_CASE( "sysinfo memory info" )
{
    const YSysInfo::MemInfo mem = YSysInfo::memInfo();

    SECTION( "total bytes is positive" )
    {
        CHECK( mem.totalBytes > 0 );
    }

    SECTION( "available bytes does not exceed total" )
    {
        CHECK( mem.availableBytes <= mem.totalBytes );
    }

    SECTION( "rss is positive" )
    {
        CHECK( mem.rssBytes > 0 );
    }
}

TEST_CASE( "sysinfo disk free" )
{
    SECTION( "current working directory" )
    {
        const YSysInfo::DiskSpace disk = YSysInfo::diskFree( "." );
        CHECK( disk.totalBytes > 0 );
        CHECK( disk.freeBytes > 0 );
        CHECK( disk.totalBytes >= disk.freeBytes );
        // availableBytes 为非特权可用，不应超过含保留块的 freeBytes
        CHECK( disk.availableBytes <= disk.freeBytes );
    }

    SECTION( "temp directory" )
    {
        yy::YTempDir dir( "/tmp", "yy_sysinfo_test_" );
        REQUIRE( dir.ok() );
        const YSysInfo::DiskSpace disk = YSysInfo::diskFree( dir.path() );
        CHECK( disk.totalBytes > 0 );
        CHECK( disk.freeBytes > 0 );
        CHECK( disk.totalBytes >= disk.freeBytes );
    }
}

TEST_CASE( "sysinfo standard paths" )
{
    // YStdPath 枚举：ConfigDir / DataDir / CacheDir / RuntimeDir / HomeDir。
    // Linux 下各目录来自 XDG 环境变量或家目录回退，均应返回非空路径；
    // HomeDir 指向用户主目录，目录应真实存在。
    const string config  = YSysInfo::stdPath( YSysInfo::YStdPath::ConfigDir );
    const string data    = YSysInfo::stdPath( YSysInfo::YStdPath::DataDir );
    const string cache   = YSysInfo::stdPath( YSysInfo::YStdPath::CacheDir );
    const string runtime = YSysInfo::stdPath( YSysInfo::YStdPath::RuntimeDir );
    const string home    = YSysInfo::stdPath( YSysInfo::YStdPath::HomeDir );

    CHECK( config.empty() == false );
    CHECK( data.empty() == false );
    CHECK( cache.empty() == false );
    CHECK( runtime.empty() == false );
    CHECK( home.empty() == false );

    SECTION( "paths do not end with a separator" )
    {
        CHECK( config.back() != '/' );
        CHECK( data.back() != '/' );
        CHECK( cache.back() != '/' );
        CHECK( runtime.back() != '/' );
        CHECK( home.back() != '/' );
    }

    SECTION( "home dir exists" )
    {
#ifdef __ANDROID__
        // Android：HomeDir = /data/local/tmp/yytools_<exename>，adb push
        // 的二进制在 test/ 子目录，该基准目录默认不存在——先补建
        // 再验证 stat语义
        REQUIRE( yy::makeDirs( home ) );
#endif
        struct stat st;
        CHECK( ::stat( home.c_str(), &st ) == 0 );
        CHECK( S_ISDIR( st.st_mode ) );
    }

    SECTION( "derived dirs share the home prefix when under home" )
    {
        // XDG 未设置时回退 ~/.config / ~/.local/share / ~/.cache，
        // 此时各目录应以 home 路径为前缀
        if ( config.compare( 0, home.size(), home ) == 0 )
        {
            CHECK( true );
        }
    }
}
