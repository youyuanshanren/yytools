/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YSysInfo 使用演示（类 QSysInfo 风格）
 * @file    demo_platform_info.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：打印当前平台标识信息，并做基本一致性校验
 *   （kernelType / productType 非空且互相匹配、架构非 unknown、
 *    主机名非空）。
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/YSysInfo.h"

int yyDemoPlatformInfoMain();

int main()
{
    return yyDemoPlatformInfoMain();
}

/************************************************************************
 * @brief   系统信息演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoPlatformInfoMain()
{
    std::printf( "=== YSysInfo Demo ===\n" );

    bool ok = true;

    const std::string kernelType  = yy::YSysInfo::kernelType();
    const std::string kernelVer   = yy::YSysInfo::kernelVersion();
    const std::string productType = yy::YSysInfo::productType();
    const std::string productVer  = yy::YSysInfo::productVersion();
    const std::string pretty      = yy::YSysInfo::prettyProductName();
    const std::string machineId   = yy::YSysInfo::machineUniqueId();
    const std::string host        = yy::YSysInfo::hostName();
    const std::string arch        = yy::YSysInfo::currentCpuArchitecture();
    const std::string abi         = yy::YSysInfo::buildAbi();

    std::printf( "  kernelType            = %s\n", kernelType.c_str() );
    std::printf( "  kernelVersion         = %s\n", kernelVer.c_str() );
    std::printf( "  productType           = %s\n", productType.c_str() );
    std::printf( "  productVersion        = %s\n", productVer.c_str() );
    std::printf( "  prettyProductName     = %s\n", pretty.c_str() );
    std::printf( "  machineUniqueId       = %s\n", machineId.c_str() );
    std::printf( "  hostName              = %s\n", host.c_str() );
    std::printf( "  currentCpuArchitecture= %s\n", arch.c_str() );
    std::printf( "  buildAbi              = %s\n", abi.c_str() );

    if ( kernelType.empty() || kernelType == "unknown" )
    {
        std::printf( "[FAIL] kernelType 无效\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] kernelType 有效\n" );
    }

    if ( productType.empty() || productType == "unknown" )
    {
        std::printf( "[FAIL] productType 无效\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] productType 有效\n" );
    }

    // kernelType 与 productType 的匹配关系：
    //   android → kernelType 也是 android（见 sys_info.h 注释）
    //   其余平台两者应一致
    if ( productType != "android" && kernelType != productType )
    {
        std::printf( "[FAIL] kernelType(%s) 与 productType(%s) 不匹配\n",
                     kernelType.c_str(), productType.c_str() );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] kernelType 与 productType 匹配\n" );
    }

    if ( arch.empty() || arch == "unknown" )
    {
        std::printf( "[FAIL] currentCpuArchitecture 无效\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] CPU 架构识别成功：%s\n", arch.c_str() );
    }

    if ( host.empty() )
    {
        std::printf( "[FAIL] hostName 为空\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] 主机名获取成功\n" );
    }

    if ( abi.empty() || abi == "unknown" )
    {
        std::printf( "[FAIL] buildAbi 无效\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] ABI 标识有效：%s\n", abi.c_str() );
    }

    // 机器唯一标识在部分受限环境（容器 / Android）可能取不到，
    // 只做"非空则长度合理"的宽松校验，不作为硬性失败条件
    if ( !machineId.empty() && machineId.size() < 4 )
    {
        std::printf( "[FAIL] machineUniqueId 长度异常：%s\n", machineId.c_str() );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] machineUniqueId 可用（%s）\n",
                     machineId.empty() ? "<不可用，容器/受限环境属正常>" : machineId.c_str() );
    }

    std::printf( "=== YSysInfo Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
