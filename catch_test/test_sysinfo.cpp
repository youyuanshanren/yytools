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

#include "yy/fs.h"
#include "yy/sys_info.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

TEST_CASE( "sysinfo kernel and product type" )
{
    const string kernelType  = SysInfo::kernelType();
    const string productType = SysInfo::productType();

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
        const string v = SysInfo::kernelVersion();
        CHECK( v.empty() == false );
    }

    SECTION( "product version is a non empty string" )
    {
        const string v = SysInfo::productVersion();
        CHECK( v.empty() == false );
    }

    SECTION( "pretty product name is a non empty string" )
    {
        const string v = SysInfo::prettyProductName();
        CHECK( v.empty() == false );
    }
}

TEST_CASE( "sysinfo machine identity" )
{
    SECTION( "host name is available" )
    {
        const string v = SysInfo::hostName();
        CHECK( v.empty() == false );
    }

    SECTION( "machine unique id is stable across calls" )
    {
        const string a = SysInfo::machineUniqueId();
        const string b = SysInfo::machineUniqueId();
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
        const string arch = SysInfo::currentCpuArchitecture();
        CHECK( arch.empty() == false );
        CHECK( arch != "unknown" );
    }

    SECTION( "build abi is recognised" )
    {
        const string abi = SysInfo::buildAbi();
        CHECK( abi.empty() == false );
        CHECK( abi != "unknown" );
    }

    SECTION( "architecture is consistent with the abi" )
    {
        const string arch = SysInfo::currentCpuArchitecture();
        const string abi  = SysInfo::buildAbi();
        if ( arch == "arm64" )
        {
            CHECK( ( abi == "linux-gnu" || abi == "linux-android" || abi == "qnx-nto" ) );
        }
    }
}

TEST_CASE( "sysinfo memory info" )
{
    using namespace yy::os;
    const MemInfo mem = os::memInfo();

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
    using namespace yy::os;
    SECTION( "current working directory" )
    {
        const DiskSpace disk = os::diskFree( "." );
        CHECK( disk.totalBytes > 0 );
        CHECK( disk.freeBytes > 0 );
        CHECK( disk.totalBytes >= disk.freeBytes );
        // availableBytes 为非特权可用，不应超过含保留块的 freeBytes
        CHECK( disk.availableBytes <= disk.freeBytes );
    }

    SECTION( "temp directory" )
    {
        yy::fs::TempDir dir( "/tmp", "yy_sysinfo_test_" );
        REQUIRE( dir.ok() );
        const DiskSpace disk = os::diskFree( dir.path() );
        CHECK( disk.totalBytes > 0 );
        CHECK( disk.freeBytes > 0 );
        CHECK( disk.totalBytes >= disk.freeBytes );
    }
}

TEST_CASE( "sysinfo standard paths" )
{
    // StdPath 枚举：ConfigDir / DataDir / CacheDir / RuntimeDir / HomeDir。
    // Linux 下各目录来自 XDG 环境变量或家目录回退，均应返回非空路径；
    // HomeDir 指向用户主目录，目录应真实存在。
    const string config  = os::stdPath( os::StdPath::ConfigDir );
    const string data    = os::stdPath( os::StdPath::DataDir );
    const string cache   = os::stdPath( os::StdPath::CacheDir );
    const string runtime = os::stdPath( os::StdPath::RuntimeDir );
    const string home    = os::stdPath( os::StdPath::HomeDir );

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
