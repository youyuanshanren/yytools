/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: stringSplit - 使用多字符分隔符
 * @file    demo_string.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <vector>

#include "yy/YLibraryGuard.h"
#include "yy/YString.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== String Utilities Demo ===\n" << std::endl;

    // 测试1: stringSplit - 使用多字符分隔符
    std::cout << "[Test 1] stringSplit with multi-character delimiter"
              << std::endl;
    std::string str1 = "apple,banana;cherry orange";
    yy::StringList tokens1;
    size_t count1 = yy::YString::stringSplit( tokens1, str1, ",; " );
    std::cout << "  Input: '" << str1 << "'" << std::endl;
    std::cout << "  Split count: " << count1 << std::endl;
    for ( size_t i = 0; i < tokens1.size(); ++i )
    {
        std::cout << "  Token " << i << ": '" << tokens1[ i ] << "'"
                  << std::endl;
    }
    std::cout << std::endl;

    // 测试2: stringSplitChar - 使用单字符分隔符
    std::cout << "[Test 2] stringSplitChar with single character delimiter"
              << std::endl;
    std::string str2 = "one-two-three-four-five";
    yy::StringList tokens2;
    size_t count2 = yy::YString::stringSplitChar( tokens2, str2, '-' );
    std::cout << "  Input: '" << str2 << "'" << std::endl;
    std::cout << "  Split count: " << count2 << std::endl;
    for ( size_t i = 0; i < tokens2.size(); ++i )
    {
        std::cout << "  Token " << i << ": '" << tokens2[ i ] << "'"
                  << std::endl;
    }
    std::cout << std::endl;

    // 测试3: getFileBaseName
    std::cout << "[Test 3] getFileBaseName" << std::endl;
    const char* path1 = "/home/user/documents/report.txt";
    std::cout << "  Path: " << path1 << std::endl;
    std::cout << "  Base name: '" << yy::YString::getFileBaseName( path1 ) << "'"
              << std::endl;

    const char* path2 = "image.jpg";
    std::cout << "  Path: " << path2 << std::endl;
    std::cout << "  Base name: '" << yy::YString::getFileBaseName( path2 ) << "'"
              << std::endl;

    const char* path3 = "/var/log/syslog";
    std::cout << "  Path: " << path3 << std::endl;
    std::cout << "  Base name: '" << yy::YString::getFileBaseName( path3 ) << "'"
              << std::endl;
    std::cout << std::endl;

    // 测试4: getSelfProcessName
    std::cout << "[Test 4] getSelfProcessName" << std::endl;
    std::string procName = yy::YString::getSelfProcessName();
    std::cout << "  YProcess name: '" << procName << "'" << std::endl;
    std::cout << std::endl;

    std::cout << "=== String Utilities demo completed! ===" << std::endl;
    return 0;
}