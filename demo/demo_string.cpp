#include <iostream>
#include <vector>

#include "yy/string.h"

int main()
{
    std::cout << "=== String Utilities Demo ===\n" << std::endl;

    // 测试1: StringSplit - 使用多字符分隔符
    std::cout << "[Test 1] StringSplit with multi-character delimiter" << std::endl;
    std::string str1 = "apple,banana;cherry orange";
    yy::StringList tokens1;
    size_t count1 = yy::StringSplit(tokens1, str1, ",; ");
    std::cout << "  Input: '" << str1 << "'" << std::endl;
    std::cout << "  Split count: " << count1 << std::endl;
    for (size_t i = 0; i < tokens1.size(); ++i) {
        std::cout << "  Token " << i << ": '" << tokens1[i] << "'" << std::endl;
    }
    std::cout << std::endl;

    // 测试2: StringSplitChar - 使用单字符分隔符
    std::cout << "[Test 2] StringSplitChar with single character delimiter" << std::endl;
    std::string str2 = "one-two-three-four-five";
    yy::StringList tokens2;
    size_t count2 = yy::StringSplitChar(tokens2, str2, '-');
    std::cout << "  Input: '" << str2 << "'" << std::endl;
    std::cout << "  Split count: " << count2 << std::endl;
    for (size_t i = 0; i < tokens2.size(); ++i) {
        std::cout << "  Token " << i << ": '" << tokens2[i] << "'" << std::endl;
    }
    std::cout << std::endl;

    // 测试3: GetFileBaseName
    std::cout << "[Test 3] GetFileBaseName" << std::endl;
    const char* path1 = "/home/user/documents/report.txt";
    std::cout << "  Path: " << path1 << std::endl;
    std::cout << "  Base name: '" << yy::GetFileBaseName(path1) << "'" << std::endl;

    const char* path2 = "image.jpg";
    std::cout << "  Path: " << path2 << std::endl;
    std::cout << "  Base name: '" << yy::GetFileBaseName(path2) << "'" << std::endl;

    const char* path3 = "/var/log/syslog";
    std::cout << "  Path: " << path3 << std::endl;
    std::cout << "  Base name: '" << yy::GetFileBaseName(path3) << "'" << std::endl;
    std::cout << std::endl;

    // 测试4: GetSelfProcessName
    std::cout << "[Test 4] GetSelfProcessName" << std::endl;
    std::string procName = yy::GetSelfProcessName();
    std::cout << "  Process name: '" << procName << "'" << std::endl;
    std::cout << std::endl;

    std::cout << "=== String Utilities demo completed! ===" << std::endl;
    return 0;
}