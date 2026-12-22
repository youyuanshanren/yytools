/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   单字符分隔符，默认丢弃空段
 * @file    test_string_ext.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>
#include <string_view>
#include <vector>

#include "yy/process.h"
#include "yy/string.h"

#include "catch.hpp"

TEST_CASE( "string find test" )
{
    using namespace yy;
    CHECK( contains( "hello world", "lo w" ) );
    CHECK( contains( "hello", "" ) );  // 空子串视为包含
    CHECK_FALSE( contains( "hello", "xyz" ) );
    CHECK_FALSE( contains( "", "a" ) );

    CHECK( startsWith( "hello", "he" ) );
    CHECK( startsWith( "hello", "" ) );
    CHECK_FALSE( startsWith( "he", "hello" ) );
    CHECK_FALSE( startsWith( "ello", "he" ) );

    CHECK( endsWith( "data.bin", ".bin" ) );
    CHECK( endsWith( "data.bin", "" ) );
    CHECK_FALSE( endsWith( "bin", ".bin" ) );

    CHECK( indexOf( "banana", "an" ) == 1 );
    CHECK( indexOf( "banana", "an", 2 ) == 3 );
    CHECK( indexOf( "banana", "zz" ) == std::string::npos );
    CHECK( indexOf( "banana", "", 3 ) == 3 );

    CHECK( lastIndexOf( "banana", "an" ) == 3 );
    CHECK( lastIndexOf( "banana", "an", 2 ) == 1 );
    CHECK( lastIndexOf( "banana", "zz" ) == std::string::npos );
}

TEST_CASE( "StringMatcher horspool test" )
{
    using namespace yy;

    // 基本命中与 npos 语义
    StringMatcher m1( "Content-Length:" );
    CHECK( m1.indexIn( "Content-Length: 128\r\n" ) == 0 );
    CHECK( m1.indexIn( "X\r\nContent-Length: 64\r\n" ) == 3 );
    CHECK( m1.indexIn( "Content-" ) == std::string_view::npos );
    CHECK( m1.indexIn( "content-length: 1" ) == std::string_view::npos );  // 大小写敏感

    // from 偏移与 std::string::find 逐位置一致
    const std::string body = "abXabYabZab";
    StringMatcher m2( "ab" );
    for ( size_t from = 0; from <= body.size(); ++from )
    {
        CHECK( m2.indexIn( body, from ) == body.find( "ab", from ) );
    }
    // body: a b X a b Y a b Z a b
    //  idx: 0 1 2 3 4 5 6 7 8 9 10
    CHECK( m2.indexIn( body, 2 ) == 3 );   // 跳过首处 (0)，命中 3
    CHECK( m2.indexIn( body, 3 ) == 3 );   // from 落在命中点上
    CHECK( m2.indexIn( body, 5 ) == 6 );   // 跳过 3，命中 6

    // 边界：空模式、模式长于文本
    StringMatcher empty( "" );
    CHECK( empty.indexIn( "abc" ) == 0 );
    CHECK( empty.indexIn( "abc", 2 ) == 2 );
    CHECK( empty.indexIn( "abc", 5 ) == std::string_view::npos );
    StringMatcher longer( "abcd" );
    CHECK( longer.indexIn( "ab" ) == std::string_view::npos );
    CHECK( longer.indexIn( "" ) == std::string_view::npos );
    CHECK( longer.indexIn( "abcd" ) == 0 );

    // 重叠出现（"aa" 在 "aaa" 中首现于 0）
    StringMatcher aa( "aa" );
    CHECK( aa.indexIn( "aaa" ) == 0 );
    CHECK( aa.indexIn( "aaa", 1 ) == 1 );

    // 模式含 '\0'：按 string_view 长度语义（构造侧需显式给长度）
    const std::string pat_with_nul( "a\0b", 3 );
    StringMatcher m3( pat_with_nul );
    const std::string text_with_nul( "xay" );
    CHECK( m3.indexIn( text_with_nul ) == std::string_view::npos );
    const std::string text2( "xa\0b", 4 );
    CHECK( m3.indexIn( text2 ) == 1 );

    // 随机大文本全位置对比：与 std::string::find 逐位置完全一致
    std::string big;
    big.reserve( 5000 );
    for ( size_t i = 0; i < 5000; ++i )
    {
        big.push_back( "abracadabra Content-Length: xyz"[ i % 30 ] );
    }
    StringMatcher big_matcher( "Content-Length:" );
    for ( size_t from = 0; from < big.size(); from += 37 )
    {
        CHECK( big_matcher.indexIn( big, from ) == big.find( "Content-Length:", from ) );
    }
    // 模式不在文本中时返回 npos
    StringMatcher nope( "ZZZZZZZZZZZZ" );
    CHECK( nope.indexIn( big ) == std::string_view::npos );
}

TEST_CASE( "string join replace test" )
{
    using namespace yy;
    CHECK( join( std::vector<std::string> { "a", "b", "c" }, "," ) == "a,b,c" );
    CHECK( join( std::vector<std::string> { "only" }, "," ) == "only" );
    CHECK( join( std::vector<std::string> {}, "," ) == "" );

    const char* arr[] = { "x", "y" };
    CHECK( join( arr, "-" ) == "x-y" );
    CHECK( join( arr, "" ) == "xy" );

    CHECK( replaceAll( "aXbXc", "X", "-" ) == "a-b-c" );
    CHECK( replaceAll( "aaa", "aa", "b" ) == "ba" );  // 非重叠替换
    CHECK( replaceAll( "abc", "", "-" ) == "abc" );   // 空 from 原样返回
    CHECK( replaceAll( "abc", "X", "Y" ) == "abc" );
    CHECK( replaceAll( "abc", "abc", "" ) == "" );
    CHECK( replaceAll( "aaaa", "aa", "bb" ) == "bbbb" );
}

TEST_CASE( "string split test" )
{
    using namespace yy;
    // 单字符分隔符，默认丢弃空段
    StringList s1 = split( "a,b,c", ',' );
    REQUIRE( s1.size() == 3 );
    CHECK( s1[ 0 ] == "a" );
    CHECK( s1[ 1 ] == "b" );
    CHECK( s1[ 2 ] == "c" );

    // 空段默认丢弃
    StringList s2 = split( "a,,c", ',' );
    CHECK( s2.size() == 2 );
    CHECK( s2[ 1 ] == "c" );

    // 保留空段
    StringList s3 = split( "a,,c", ',', 0, true );
    REQUIRE( s3.size() == 3 );
    CHECK( s3[ 1 ] == "" );

    // limit：最多 3 段，剩余并入最后一段
    StringList s4 = split( "a,b,,c", ',', 3 );
    REQUIRE( s4.size() == 3 );
    CHECK( s4[ 2 ] == ",c" );

    StringList s8 = split( "one", ',', 1 );
    REQUIRE( s8.size() == 1 );
    CHECK( s8[ 0 ] == "one" );

    // 多字符分隔符
    StringList s5 = split( "a->b->c", "->" );
    REQUIRE( s5.size() == 3 );
    CHECK( s5[ 2 ] == "c" );

    StringList s6 = split( "a::b::c", "::" );
    REQUIRE( s6.size() == 3 );
    CHECK( s6[ 1 ] == "b" );

    // 空串
    StringList s7 = split( "", ',' );
    CHECK( s7.empty() );
    StringList s9 = split( "", ',', 0, true );
    REQUIRE( s9.size() == 1 );
    CHECK( s9[ 0 ] == "" );
}

TEST_CASE( "string trim pad case test" )
{
    using namespace yy;
    CHECK( trim( "  hi  " ) == "hi" );
    CHECK( trim( "\t\n x \r\n" ) == "x" );
    CHECK( trim( "" ) == "" );
    CHECK( trim( "   " ) == "" );
    CHECK( trim( "xxhixx", "x" ) == "hi" );
    CHECK( trim( "abhiab", "ab" ) == "hi" );

    CHECK( trimLeft( "  hi  " ) == "hi  " );
    CHECK( trimLeft( "xxhixx", "x" ) == "hixx" );
    CHECK( trimRight( "  hi  " ) == "  hi" );
    CHECK( trimRight( "xxhixx", "x" ) == "xxhi" );

    CHECK( padLeft( "7", 3, '0' ) == "007" );
    CHECK( padRight( "7", 3, '0' ) == "700" );
    CHECK( padLeft( "12345", 3 ) == "12345" );  // 已超宽
    CHECK( padRight( "12345", 3 ) == "12345" );
    CHECK( padLeft( "", 2, '*' ) == "**" );
    CHECK( padRight( "", 2, '*' ) == "**" );

    CHECK( toLower( "Hello WORLD" ) == "hello world" );
    CHECK( toUpper( "Hello world" ) == "HELLO WORLD" );
    CHECK( toLower( "" ) == "" );
    // 多字节字节（≥0x80）不受影响
    const std::string utf8_cn = "\xE4\xB8\xAD";  // 中
    CHECK( toUpper( utf8_cn ) == utf8_cn );
    CHECK( toLower( utf8_cn ) == utf8_cn );
}

TEST_CASE( "string numeric test" )
{
    using namespace yy;
    CHECK( toInt( "42" ) == 42 );
    CHECK( toInt( "  -7  " ) == -7 );
    CHECK( toInt( "+15" ) == 15 );
    CHECK( toInt( "abc" ) == 0 );
    CHECK( toInt( "abc", -1 ) == -1 );
    CHECK( toInt( "12x" ) == 0 );  // 尾部非法字符
    CHECK( toInt( "" ) == 0 );
    CHECK( toInt( "99999999999999" ) == 0 );  // 越界
    CHECK( toInt( "2147483648" ) == 0 );      // 超 int 上限
    CHECK( toInt( "2147483647" ) == 2147483647 );

    CHECK( toDouble( "3.14" ) == 3.14 );
    CHECK( toDouble( "-2.5e2" ) == -250.0 );
    CHECK( toDouble( "  0.5  " ) == 0.5 );
    CHECK( toDouble( "xyz", 1.5 ) == 1.5 );
    CHECK( toDouble( "1.2.3" ) == 0.0 );
    CHECK( toDouble( "" ) == 0.0 );
    CHECK( toDouble( "1e999" ) == 0.0 );  // 越界溢出
}

TEST_CASE( "string view lifetime test" )
{
    using namespace yy;
    // trim 返回视图：源字符串存活期间使用
    const std::string src = "  padded  ";
    std::string_view v    = trim( src );
    CHECK( v == "padded" );
    CHECK( v.data() >= src.data() );
    CHECK( v.data() + v.size() <= src.data() + src.size() );
}

TEST_CASE( "html escape / unescape" )
{
    using namespace yy;
    CHECK( htmlEscape( "" ) == "" );
    CHECK( htmlEscape( "plain text" ) == "plain text" );
    CHECK( htmlEscape( "<script>alert(1)</script>" )
           == "&lt;script&gt;alert(1)&lt;/script&gt;" );
    CHECK( htmlEscape( "a&b" ) == "a&amp;b" );
    CHECK( htmlEscape( "\"a'b\"" ) == "&quot;a&#39;b&quot;" );

    // 命名实体与数字实体（十进制 / 十六进制）
    CHECK( htmlUnescape( "&lt;b&gt;&amp;&quot;&#39;&apos;" ) == "<b>&\"''" );
    CHECK( htmlUnescape( "&#65;&#x42;&#X43;" ) == "ABC" );
    // 未知实体、缺少结尾分号的片段原样保留
    CHECK( htmlUnescape( "&unknown; &amp" ) == "&unknown; &amp" );
    CHECK( htmlUnescape( "a & b" ) == "a & b" );
    // 非法码点保持原样（不写入 NUL / 代理区字符）
    CHECK( htmlUnescape( "&#0;" ) == "&#0;" );
    CHECK( htmlUnescape( "&#xD800;" ) == "&#xD800;" );

    // 转义 -> 反转义往返
    const std::string raw = "a<b>&\"'c";
    CHECK( htmlUnescape( htmlEscape( raw ) ) == raw );
}

TEST_CASE( "xml escape / unescape with control char filtering" )
{
    using namespace yy;
    CHECK( xmlEscape( "a<b>&\"'" ) == "a&lt;b&gt;&amp;&quot;&apos;" );

    // 除 \t \n \r 外的控制字符被丢弃
    const std::string with_ctrl = std::string( "a\x01" ) + "b\tc\nd\re";
    CHECK( xmlEscape( with_ctrl ) == "ab\tc\nd\re" );

    CHECK( xmlUnescape( "&lt;a&gt;&#65;&#x42;&apos;" ) == "<a>AB'" );
    // 数字实体解出的非法 XML 字符被丢弃
    CHECK( xmlUnescape( std::string( "a&#1;" ) + "b" ) == "ab" );
    // 输入里的裸控制字符同样被丢弃
    CHECK( xmlUnescape( std::string( "a\x02" ) + "b" ) == "ab" );

    const std::string raw = "x<y>&\"'z";
    CHECK( xmlUnescape( xmlEscape( raw ) ) == raw );
}

TEST_CASE( "shell quote / escape" )
{
    using namespace yy;
    CHECK( shellQuote( "" ) == "''" );
    CHECK( shellQuote( "abc" ) == "'abc'" );
    CHECK( shellQuote( "a b" ) == "'a b'" );
    CHECK( shellQuote( "a'b" ) == "'a'\\''b'" );
    CHECK( shellQuote( "a\nb" ) == "'a\nb'" );
    CHECK( shellQuote( "$(rm -rf /)" ) == "'$(rm -rf /)'" );

    CHECK( shellEscape( "abc" ) == "'abc'" );
    CHECK( shellEscape( "abc", ShellFlavor::Posix ) == "'abc'" );
    CHECK( shellEscape( "a b%c\"d", ShellFlavor::Windows )
           == "\"a b%%c\\\"d\"" );
}

#ifndef _WIN32
TEST_CASE( "shellQuote neutralizes injection payloads" )
{
    // 把注入样例交给真实 shell 处理：转义后必须原样回显，不能被执行
    const char* payloads[] = { "$(rm -rf /)",
                               "`id`",
                               "a'b",
                               "\"quoted\"",
                               "a;b|c&d",
                               "a\nb",
                               "$HOME",
                               "*",
                               "\\\\",
                               "" };
    for ( const char* p : payloads )
    {
        std::string out, err;
        int code = -1;
        const std::string cmd =
            "printf %s " + yy::shellQuote( p );
        const bool ok = yy::Process::run( "sh", { "-c", cmd }, &out, &err,
                                          &code, 5000 );
        INFO( "payload=\"" << p << "\" cmd=" << cmd );
        REQUIRE( ok );
        CHECK( code == 0 );
        CHECK( out == p );
    }
}
#endif
