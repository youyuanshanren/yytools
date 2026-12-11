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
