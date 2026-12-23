/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   小工具演示：UUID 生成 + 版本号
 * @file    demo_small_tools.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <iostream>
#include <string>

#include "yy/YUuid.h"
#include "yy/YVersion.h"

using namespace yy;

int main()
{
    std::cout << "=== Small Tools demo ===" << std::endl;

    // UUID
    std::cout << "  UUID: " << std::endl;
    for ( int i = 0; i < 3; ++i )
    {
        const std::string u = YUuid::uuidGenerate();
        std::cout << "    " << u
                  << " (valid: " << ( YUuid::isUuid( u ) ? "yes" : "no" )
                  << ")" << std::endl;
    }
    std::cout << "  isUuid(\"not-a-uuid\"): "
              << ( YUuid::isUuid( "not-a-uuid" ) ? "yes" : "no" ) << std::endl;

    // Version
    std::cout << "  Version:" << std::endl;
    YVersion v1, v2;
    v1.setVersion( 1, 2, 3 );
    v2.setVersion( 1, 2, 4 );
    std::cout << "    v1=" << v1.getVersion() << " v2=" << v2.getVersion() << std::endl;
    std::cout << "    v1 < v2: " << ( v1 < v2 ? "yes" : "no" ) << std::endl;
    std::cout << "    v1 == v2: " << ( v1 == v2 ? "yes" : "no" ) << std::endl;

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
