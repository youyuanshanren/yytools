#include <string>
#include <vector>

#include "yy/string.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

TEST_CASE("string find test")
{
    using namespace yy;
    CHECK( contains( "hello world", "lo w" ) );
    CHECK( contains( "hello", "" ) );  // 空子串视为包含
    CHECK_FALSE( contains( "hello", "xyz" ) );
    CHECK_FALSE( contains( "", "a" ) );

    CHECK( starts_with( "hello", "he" ) );
    CHECK( starts_with( "hello", "" ) );
    CHECK_FALSE( starts_with( "he", "hello" ) );
    CHECK_FALSE( starts_with( "ello", "he" ) );

    CHECK( ends_with( "data.bin", ".bin" ) );
    CHECK( ends_with( "data.bin", "" ) );
    CHECK_FALSE( ends_with( "bin", ".bin" ) );

    CHECK( index_of( "banana", "an" ) == 1 );
    CHECK( index_of( "banana", "an", 2 ) == 3 );
    CHECK( index_of( "banana", "zz" ) == std::string::npos );
    CHECK( index_of( "banana", "", 3 ) == 3 );

    CHECK( last_index_of( "banana", "an" ) == 3 );
    CHECK( last_index_of( "banana", "an", 2 ) == 1 );
    CHECK( last_index_of( "banana", "zz" ) == std::string::npos );
}

TEST_CASE("string join replace test")
{
    using namespace yy;
    CHECK( join( std::vector<std::string>{ "a", "b", "c" }, "," ) == "a,b,c" );
    CHECK( join( std::vector<std::string>{ "only" }, "," ) == "only" );
    CHECK( join( std::vector<std::string>{}, "," ) == "" );

    const char* arr[] = { "x", "y" };
    CHECK( join( arr, "-" ) == "x-y" );
    CHECK( join( arr, "" ) == "xy" );

    CHECK( replace_all( "aXbXc", "X", "-" ) == "a-b-c" );
    CHECK( replace_all( "aaa", "aa", "b" ) == "ba" );  // 非重叠替换
    CHECK( replace_all( "abc", "", "-" ) == "abc" );   // 空 from 原样返回
    CHECK( replace_all( "abc", "X", "Y" ) == "abc" );
    CHECK( replace_all( "abc", "abc", "" ) == "" );
    CHECK( replace_all( "aaaa", "aa", "bb" ) == "bbbb" );
}

TEST_CASE("string split test")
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

TEST_CASE("string trim pad case test")
{
    using namespace yy;
    CHECK( trim( "  hi  " ) == "hi" );
    CHECK( trim( "\t\n x \r\n" ) == "x" );
    CHECK( trim( "" ) == "" );
    CHECK( trim( "   " ) == "" );
    CHECK( trim( "xxhixx", "x" ) == "hi" );
    CHECK( trim( "abhiab", "ab" ) == "hi" );

    CHECK( trim_left( "  hi  " ) == "hi  " );
    CHECK( trim_left( "xxhixx", "x" ) == "hixx" );
    CHECK( trim_right( "  hi  " ) == "  hi" );
    CHECK( trim_right( "xxhixx", "x" ) == "xxhi" );

    CHECK( pad_left( "7", 3, '0' ) == "007" );
    CHECK( pad_right( "7", 3, '0' ) == "700" );
    CHECK( pad_left( "12345", 3 ) == "12345" );  // 已超宽
    CHECK( pad_right( "12345", 3 ) == "12345" );
    CHECK( pad_left( "", 2, '*' ) == "**" );
    CHECK( pad_right( "", 2, '*' ) == "**" );

    CHECK( to_lower( "Hello WORLD" ) == "hello world" );
    CHECK( to_upper( "Hello world" ) == "HELLO WORLD" );
    CHECK( to_lower( "" ) == "" );
    // 多字节字节（≥0x80）不受影响
    const std::string utf8_cn = "\xE4\xB8\xAD";  // 中
    CHECK( to_upper( utf8_cn ) == utf8_cn );
    CHECK( to_lower( utf8_cn ) == utf8_cn );
}

TEST_CASE("string numeric test")
{
    using namespace yy;
    CHECK( to_int( "42" ) == 42 );
    CHECK( to_int( "  -7  " ) == -7 );
    CHECK( to_int( "+15" ) == 15 );
    CHECK( to_int( "abc" ) == 0 );
    CHECK( to_int( "abc", -1 ) == -1 );
    CHECK( to_int( "12x" ) == 0 );  // 尾部非法字符
    CHECK( to_int( "" ) == 0 );
    CHECK( to_int( "99999999999999" ) == 0 );  // 越界
    CHECK( to_int( "2147483648" ) == 0 );      // 超 int 上限
    CHECK( to_int( "2147483647" ) == 2147483647 );

    CHECK( to_double( "3.14" ) == 3.14 );
    CHECK( to_double( "-2.5e2" ) == -250.0 );
    CHECK( to_double( "  0.5  " ) == 0.5 );
    CHECK( to_double( "xyz", 1.5 ) == 1.5 );
    CHECK( to_double( "1.2.3" ) == 0.0 );
    CHECK( to_double( "" ) == 0.0 );
    CHECK( to_double( "1e999" ) == 0.0 );  // 越界溢出
}

TEST_CASE("string view lifetime test")
{
    using namespace yy;
    // trim 返回视图：源字符串存活期间使用
    const std::string src = "  padded  ";
    std::string_view v = trim( src );
    CHECK( v == "padded" );
    CHECK( v.data() >= src.data() );
    CHECK( v.data() + v.size() <= src.data() + src.size() );
}
