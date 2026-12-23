/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   HTML / XML / shell 转义工具演示
 * @file    demo_escape.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 演示内容：
 * 1. HTML 转义 / 反转义（含数字实体）与往返一致性；
 * 2. XML 转义（控制字符过滤）与反转义；
 * 3. shell 单引号转义 / Windows 双引号转义；
 * 4. 把注入样例交给真实 shell 执行，验证转义后不具备可执行语义。
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/YString.h"

#ifndef _WIN32
#include "yy/YProcess.h"
#endif

namespace {

/************************************************************************
 * @brief   打印字符串（控制字符可视化，便于观察转义效果）
 * @param   label 标签
 * @param   s 待打印字符串
 ************************************************************************/
void show( const char* label, const std::string& s )
{
    std::printf( "  %-14s |", label );
    for ( const char c : s )
    {
        const unsigned char u = static_cast<unsigned char>( c );
        if ( u < 0x20 || u == 0x7F )
        {
            std::printf( "\\x%02X", u );
        }
        else
        {
            std::printf( "%c", c );
        }
    }
    std::printf( "|\n" );
}

}  // namespace

int main()
{
    std::printf( "==== HTML / XML / shell 转义演示 ====\n" );

    // ---------------------------------------------------------------
    // 1) HTML
    // ---------------------------------------------------------------
    std::printf( "\n[1] HTML 转义 / 反转义\n" );
    const std::string html = "<script>alert('x&y')</script>";
    const std::string html_esc = yy::YString::htmlEscape( html );
    show( "原文", html );
    show( "转义", html_esc );
    show( "反转义", yy::YString::htmlUnescape( html_esc ) );
    std::printf( "  往返一致: %s\n",
                 yy::YString::htmlUnescape( html_esc ) == html ? "OK" : "FAIL" );
    std::printf( "  数字实体: %s\n",
                 yy::YString::htmlUnescape( "&#65;&#x42;&#X43;" ).c_str() );
    std::printf( "  未知实体保留: %s\n",
                 yy::YString::htmlUnescape( "&unknown; &amp" ).c_str() );

    // ---------------------------------------------------------------
    // 2) XML
    // ---------------------------------------------------------------
    std::printf( "\n[2] XML 转义（非法控制字符被丢弃）\n" );
    const std::string xml =
        std::string( "a\x01" ) + "b<c>&\"'d\n\t";
    const std::string xml_esc = yy::YString::xmlEscape( xml );
    show( "原文", xml );
    show( "转义", xml_esc );
    show( "反转义", yy::YString::xmlUnescape( xml_esc ) );
    std::printf( "  往返一致: %s\n",
                 yy::YString::xmlUnescape( xml_esc ) == "ab<c>&\"'d\n\t" ? "OK"
                                                                : "FAIL" );

    // ---------------------------------------------------------------
    // 3) shell 引号
    // ---------------------------------------------------------------
    std::printf( "\n[3] shell 转义\n" );
    const char* payloads[] = { "plain", "a b", "a'b", "$(rm -rf /)", "`id`",
                               "a;b|c&d", "$HOME",   "a\nb" };
    for ( const char* p : payloads )
    {
        std::printf( "  %-14s -> %s\n", p, yy::shellQuote( p ).c_str() );
    }
    std::printf( "  Windows 方言: %s\n",
                 yy::shellEscape( "a b%PATH%\"c",
                                  yy::YShellFlavor::Windows )
                     .c_str() );

#ifndef _WIN32
    // ---------------------------------------------------------------
    // 4) 注入样例经真实 shell 处理：必须原样回显
    // ---------------------------------------------------------------
    std::printf( "\n[4] 交给 sh -c 'printf %%s <quoted>' 验证\n" );
    int fails = 0;
    for ( const char* p : payloads )
    {
        const std::string cmd = "printf %s " + yy::shellQuote( p );
        std::string out, err;
        int code = -1;
        const bool ok = yy::YProcess::run( "sh", { "-c", cmd }, &out, &err,
                                          &code, 5000 );
        const bool same = ok && code == 0 && out == p;
        if ( !same )
        {
            ++fails;
        }
        std::printf( "  payload=%-14s 回显一致=%s\n", p,
                     same ? "OK" : "FAIL" );
    }
    std::printf( "  注入样例全部安全: %s\n", fails == 0 ? "OK" : "FAIL" );
#endif

    std::printf( "\n==== 转义演示完成 ====\n" );
    return 0;
}
