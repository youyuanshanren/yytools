/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   编码检测与转换演示
 * @file    demo_encoding.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <iostream>
#include <string>

#include "yy/YEncoding.h"

using namespace yy;

int main()
{
    std::cout << "=== YEncoding demo ===" << std::endl;

    // 编码名称
    std::cout << "  encodingName(UTF8) = " << YEncoding::encodingName( YTextEncoding::UTF8 )
              << std::endl;
    std::cout << "  encodingName(GBK)  = " << YEncoding::encodingName( YTextEncoding::GBK )
              << std::endl;

    // 检测
    std::string utf8 = "Hello, \xe4\xb8\xad\xe6\x96\x87!";  // UTF-8 "Hello, 中文!"
    std::cout << "  detect(utf8) = "
              << YEncoding::encodingName( YEncoding::detect( utf8.data(), utf8.size() ) )
              << std::endl;

    std::string gbk = "\xd6\xd0\xce\xc4";  // GBK "中文"
    std::cout << "  detect(gbk) = "
              << YEncoding::encodingName( YEncoding::detect( gbk.data(), gbk.size() ) )
              << std::endl;

    // 转换 GBK -> UTF-8
    std::string out;
    std::string err;
    bool ok = YEncoding::convert( gbk, out, YTextEncoding::GBK, YTextEncoding::UTF8, &err );
    if ( ok )
    {
        std::cout << "  GBK->UTF8: " << out << std::endl;
    }
    else
    {
        std::cout << "  GBK->UTF8 failed: " << err << std::endl;
    }

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
