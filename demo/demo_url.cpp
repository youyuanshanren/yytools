/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::parseUrl / urlEncode / parseQuery 使用演示
 * @file    demo_url.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <map>
#include <string>

#include "yy/url.h"

int main()
{
    const char* raw =
        "mqtt://dev%401:p%40ss@broker.example.com:1883/topic/a%20b?retain=1&qos=1#tail";
    yy::Url u = yy::parseUrl( raw );
    if ( !u.valid )
    {
        std::printf( "parse failed\n" );
        return 1;
    }
    std::printf( "原始 URL : %s\n", raw );
    std::printf( "scheme   : %s\n", u.scheme.c_str() );
    std::printf( "user     : %s\n", u.user.c_str() );
    std::printf( "password : %s\n", u.password.c_str() );
    std::printf( "host     : %s\n", u.host.c_str() );
    std::printf( "port     : %u\n", u.port );
    std::printf( "path     : %s\n", u.path.c_str() );
    std::printf( "query    : %s\n", u.query.c_str() );
    std::printf( "fragment : %s\n", u.fragment.c_str() );
    std::printf( "重组     : %s\n", yy::urlToString( u ).c_str() );

    std::printf( "\n---- query 解析 ----\n" );
    auto q = yy::parseQuery( u.query );
    for ( const auto& kv : q )
    {
        std::printf( "  %s = %s\n", kv.first.c_str(), kv.second.c_str() );
    }

    std::printf( "\n---- 编解码 ----\n" );
    std::string enc = yy::urlEncode( "a b/c?d=中文", true );
    std::printf( "encode: %s\n", enc.c_str() );
    std::printf( "decode: %s\n", yy::urlDecode( enc ).c_str() );

    return 0;
}
