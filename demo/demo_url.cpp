/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   URL 解析/重组/编解码演示
 * @file    demo_url.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <iostream>
#include <string>

#include "yy/YUrl.h"

using namespace yy;

int main()
{
    std::cout << "=== YUrl demo ===" << std::endl;

    // 解析
    std::string raw = "http://user:pass@example.com:8080/path/to/file?a=1&b=2#frag";
    YUrlParts u = YUrl::parseUrl( raw );
    std::cout << "  scheme: " << u.scheme << std::endl;
    std::cout << "  user: " << u.user << std::endl;
    std::cout << "  password: " << u.password << std::endl;
    std::cout << "  host: " << u.host << std::endl;
    std::cout << "  port: " << u.port << std::endl;
    std::cout << "  path: " << u.path << std::endl;
    std::cout << "  query: " << u.query << std::endl;
    std::cout << "  fragment: " << u.fragment << std::endl;

    // 重组
    std::cout << "  rebuilt: " << YUrl::urlToString( u ) << std::endl;

    // 解析 query
    auto q = YUrl::parseQuery( u.query );
    std::cout << "  query pairs: " << q.size() << std::endl;
    for ( const auto& kv : q )
    {
        std::cout << "    " << kv.first << " = " << kv.second << std::endl;
    }

    // 编码/解码
    std::string enc = YUrl::urlEncode( "a b/c?d=中文", true );
    std::cout << "  urlEncode: " << enc << std::endl;
    std::cout << "  urlDecode: " << YUrl::urlDecode( enc ).c_str() << std::endl;

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
