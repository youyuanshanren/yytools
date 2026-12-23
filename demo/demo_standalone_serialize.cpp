/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   定义一个简单的结构体（使用xpack风格）
 * @file    serialize_demo.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "yy/YLibraryGuard.h"
#include "yy/standalone/serialize.h"

// 定义一个简单的结构体（使用xpack风格）
struct Person
{
    int id;
    std::string name;
    double score;
};

// 在结构体外部声明序列化 - 使用 XSER_OUT (一个宏适配任意数量成员)
XSER_OUT( Person, id, name, score )

// 定义一个嵌套结构体
struct School
{
    std::string name;
    std::vector<Person> students;
    std::map<int, std::string> departments;
};

XSER_OUT( School, name, students, departments )

// 定义一个简单的书结构体
struct Book
{
    std::string title;
    int pages;
    std::vector<std::string> authors;
};

XSER_OUT( Book, title, pages, authors )

// 定义一个单成员结构体
struct Simple
{
    int value;
};

XSER_OUT( Simple, value )

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Serialization Demo (xpack style) ===\n" << std::endl;

    // 测试1: 简单结构体序列化（使用write/read静态函数）
    std::cout << "[Test 1] Simple struct serialization (write/read API)"
              << std::endl;
    Person p1 = { 1, "Alice", 95.5 };

    std::vector<char> buf1;
    if ( serialize::write( p1, buf1 ) )  // 直接调用write静态函数
    {
        Person p2;
        if ( serialize::read( p2, buf1 ) )  // 直接调用read静态函数
        {
            std::cout << "  Original: id=" << p1.id << ", name=" << p1.name
                      << ", score=" << p1.score << std::endl;
            std::cout << "  Deserialized: id=" << p2.id << ", name=" << p2.name
                      << ", score=" << p2.score << std::endl;
            std::cout << "  Size: " << buf1.size() << " bytes" << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试2: 嵌套结构体序列化（使用write/read API）
    std::cout << "[Test 2] Nested struct serialization (vector + map)"
              << std::endl;
    School school;
    school.name = "Sunny High";
    school.students.push_back( { 101, "Bob", 88.0 } );
    school.students.push_back( { 102, "Charlie", 92.5 } );
    school.students.push_back( { 103, "Diana", 96.0 } );
    school.departments[ 1 ] = "Math";
    school.departments[ 2 ] = "Science";
    school.departments[ 3 ] = "Art";

    std::vector<char> buf2;
    if ( serialize::write( school, buf2 ) )
    {
        School school2;
        if ( serialize::read( school2, buf2 ) )
        {
            std::cout << "  Original school: " << school.name << std::endl;
            std::cout << "  Deserialized school: " << school2.name << std::endl;
            std::cout << "  Number of students: " << school2.students.size()
                      << std::endl;
            std::cout << "  Number of departments: "
                      << school2.departments.size() << std::endl;
            std::cout << "  Size: " << buf2.size() << " bytes" << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试3: Book结构体序列化（使用write/read API）
    std::cout << "[Test 3] Book struct serialization" << std::endl;
    Book book;
    book.title = "The Great Adventure";
    book.pages = 320;
    book.authors.push_back( "John Smith" );
    book.authors.push_back( "Jane Doe" );

    std::vector<char> buf3;
    if ( serialize::write( book, buf3 ) )
    {
        Book book2;
        if ( serialize::read( book2, buf3 ) )
        {
            std::cout << "  Original book: " << book.title << " (" << book.pages
                      << " pages)" << std::endl;
            std::cout << "  Deserialized book: " << book2.title << " ("
                      << book2.pages << " pages)" << std::endl;
            std::cout << "  Number of authors: " << book2.authors.size()
                      << std::endl;
            std::cout << "  Size: " << buf3.size() << " bytes" << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试4: 单成员结构体（使用write/read API）
    std::cout << "[Test 4] Single member struct" << std::endl;
    Simple s1 = { 42 };

    std::vector<char> buf4;
    if ( serialize::write( s1, buf4 ) )
    {
        Simple s2;
        if ( serialize::read( s2, buf4 ) )
        {
            std::cout << "  Original: value=" << s1.value << std::endl;
            std::cout << "  Deserialized: value=" << s2.value << std::endl;
            std::cout << "  Size: " << buf4.size() << " bytes" << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试5: 压缩功能测试
#ifdef SERIALIZE_COMPRESS
    std::cout << "[Test 5] Compression test" << std::endl;

    std::string longStr( 1000, 'A' );
    serialize::serializer ser5;
    ser5.serialize( longStr );

    serialize::pack pack_data;
    pack_data.data() = ser5.getBuffer();

    std::cout << "  Original size: " << pack_data.data().size() << " bytes"
              << std::endl;

    if ( pack_data.compressData() )
    {
        std::cout << "  Compressed size: " << pack_data.data().size()
                  << " bytes" << std::endl;

        if ( pack_data.decompressData() )
        {
            std::cout << "  Decompressed size: " << pack_data.data().size()
                      << " bytes" << std::endl;
        }
    }
#else
    std::cout
        << "[Test 5] Compression is disabled (SERIALIZE_COMPRESS not defined)"
        << std::endl;
#endif
    std::cout << std::endl;

    // 测试6: C++版本检查 (自动检测 + 手动指定)
    std::cout << "[Test 6] C++ Standard YVersion Detection:" << std::endl;
#if defined( SERIALIZE_CPP20 )
    std::cout << "  Mode: C++20 (with concepts & std::span support)"
              << std::endl;
#elif defined( SERIALIZE_CPP17 )
    std::cout << "  Mode: C++17 (with if constexpr support)" << std::endl;
#elif defined( SERIALIZE_CPP14 )
    std::cout << "  Mode: C++14" << std::endl;
#elif defined( SERIALIZE_CPP03 )
    std::cout << "  Mode: C++03 (forced compatibility)" << std::endl;
#elif defined( SERIALIZE_MSVC2010 )
    std::cout << "  Mode: C++03 (MSVC2010 detected, incomplete C++11)"
              << std::endl;
#else
    std::cout << "  Mode: C++11 (default baseline)" << std::endl;
#endif
#if defined( _MSC_VER )
    std::cout << "  Compiler: MSVC " << _MSC_VER << std::endl;
#elif defined( __GNUC__ )
    std::cout << "  Compiler: GCC " << __GNUC__ << "." << __GNUC_MINOR__
              << std::endl;
#elif defined( __clang__ )
    std::cout << "  Compiler: Clang " << __clang_major__ << "."
              << __clang_minor__ << std::endl;
#endif
#if defined( __cplusplus )
    std::cout << "  __cplusplus = " << __cplusplus << std::endl;
#endif
#if defined( _MSVC_LANG )
    std::cout << "  _MSVC_LANG  = " << _MSVC_LANG << std::endl;
#endif

    // 测试7: 使用新API - 序列化到std::vector
    std::cout << "[Test 7] New API: serialize to std::vector" << std::endl;
    Person p7 = { 7, "TestPerson", 77.7 };
    std::vector<char> vec_buf;

    if ( serialize::serializeToVector( p7, vec_buf ) )
    {
        std::cout << "  Serialize to vector success, size: " << vec_buf.size()
                  << " bytes" << std::endl;

        Person p8;
        if ( serialize::deserializeFromVector( p8, vec_buf ) )
        {
            std::cout << "  Deserialize from vector success: id=" << p8.id
                      << ", name=" << p8.name << ", score=" << p8.score
                      << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试8: 使用新API - 序列化到外部buffer
    std::cout << "[Test 8] New API: serialize to external buffer" << std::endl;
    Person p9 = { 8, "BufferPerson", 88.8 };
    char external_buf[ 1024 ];
    size_t out_size = 0;

    if ( serialize::serializeToBuffer(
             p9, external_buf, sizeof( external_buf ), out_size ) )
    {
        std::cout << "  Serialize to buffer success, size: " << out_size
                  << " bytes" << std::endl;

        Person p10;
        if ( serialize::deserializeFromBuffer( p10, external_buf, out_size ) )
        {
            std::cout << "  Deserialize from buffer success: id=" << p10.id
                      << ", name=" << p10.name << ", score=" << p10.score
                      << std::endl;
        }
    }
    std::cout << std::endl;

    // 测试9: 使用新API - std::vector序列化到buffer
    std::cout << "[Test 9] New API: serialize std::vector to buffer"
              << std::endl;
    std::vector<Person> person_list;
    person_list.push_back( { 101, "A", 1.1 } );
    person_list.push_back( { 102, "B", 2.2 } );
    person_list.push_back( { 103, "C", 3.3 } );

    char vec_buffer[ 1024 ];
    size_t vec_out_size = 0;

    if ( serialize::serializeVectorToBuffer(
             person_list, vec_buffer, sizeof( vec_buffer ), vec_out_size ) )
    {
        std::cout << "  Serialize vector to buffer success, size: "
                  << vec_out_size << " bytes" << std::endl;

        std::vector<Person> restored_list;
        if ( serialize::deserializeBufferToVector(
                 restored_list, vec_buffer, vec_out_size ) )
        {
            std::cout << "  Deserialize buffer to vector success, count: "
                      << restored_list.size() << std::endl;
            for ( const auto& p : restored_list )
            {
                std::cout << "    - id=" << p.id << ", name=" << p.name
                          << ", score=" << p.score << std::endl;
            }
        }
    }
    std::cout << std::endl;

    // 测试10: C++20 std::span API
#if defined( SERIALIZE_CPP20 )
    std::cout << "[Test 10] C++20: std::span-based serialization" << std::endl;
    {
        Person p20 = { 20, "SpanPerson", 99.9 };
        char span_buf[ 512 ];
        std::span<char> outSpan( span_buf, sizeof( span_buf ) );
        size_t span_out_size = 0;

        if ( serialize::write( p20, outSpan, span_out_size ) )
        {
            std::cout << "  write to span success, size: " << span_out_size
                      << " bytes" << std::endl;

            Person p21;
            std::span<const char> inSpan( span_buf, span_out_size );
            if ( serialize::read( p21, inSpan ) )
            {
                std::cout << "  read from span success: id=" << p21.id
                          << ", name=" << p21.name << ", score=" << p21.score
                          << std::endl;
            }
        }
    }
    std::cout << std::endl;
#endif

    std::cout << "\n=== All tests completed successfully! ===" << std::endl;

    return 0;
}
