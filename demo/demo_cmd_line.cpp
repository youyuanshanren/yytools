/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   测试1: 使用命令行参数初始化
 * @file    demo_cmd_line.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>

#include "yy/YCmdLine.h"
#include "yy/YLibraryGuard.h"

int main( int argc, const char** argv )
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== YCmdLineParser Demo ===\n" << std::endl;

    // 测试1: 使用命令行参数初始化
    std::cout << "[Test 1] Parse command line arguments" << std::endl;
    yy::YCmdLineParser args( argc, argv );

    std::cout << "  Argument count: " << args.size() << std::endl;
    std::cout << "  Command line: " << args.cmdLine() << std::endl;
    std::cout << std::endl;

    // 测试2: 检查参数是否存在
    std::cout << "[Test 2] Check if arguments exist" << std::endl;
    std::cout << "  Has '-h': " << std::boolalpha << args.has( "-h" )
              << std::endl;
    std::cout << "  Has '--help': " << std::boolalpha << args.has( "--help" )
              << std::endl;
    std::cout << "  Has '--version': " << std::boolalpha
              << args.has( "--version" ) << std::endl;
    std::cout << std::endl;

    // 测试3: 使用 getArg 获取参数值
    std::cout << "[Test 3] Get argument values with defaults" << std::endl;
    bool help   = args.getArg( false, "-h", "--help", "-?" );
    int verbose = args.getArg( 0, "-v", "--verbose" );
    std::string file =
        args.getArg( std::string( "default.txt" ), "-f", "--file" );

    std::cout << "  help: " << std::boolalpha << help << std::endl;
    std::cout << "  verbose: " << verbose << std::endl;
    std::cout << "  file: " << file << std::endl;
    std::cout << std::endl;

    // 测试4: 使用 [] 运算符获取参数（不存在时返回空串，不会插入空项）
    std::cout << "[Test 4] Get arguments using [] operator" << std::endl;
    std::string val = args[ "--test" ];
    std::cout << "  args[\"--test\"]: '" << val << "'" << std::endl;
    std::cout << std::endl;

    // 测试5: 使用字符串初始化（首 token 视为程序名）
    std::cout << "[Test 5] Parse from string" << std::endl;
    yy::YCmdLineParser args2( "prog --name John --age 30 --debug" );
    std::cout << "  Has '--name': " << std::boolalpha << args2.has( "--name" )
              << std::endl;
    std::cout << "  name value: " << args2[ "--name" ] << std::endl;
    int age = yy::as<int>( args2[ "--age" ] );
    std::cout << "  age (int): " << age << std::endl;
    std::cout << "  args:" << std::endl;
    for ( const auto& arg : args2.args() )
    {
        std::cout << "    '" << arg << "'" << std::endl;
    }
    std::cout << std::endl;

    // 测试6: 获取系统命令行
    std::cout << "[Test 6] Get system command line" << std::endl;
    const yy::YCmdLineParser& sysArgs =
        yy::YCmdLineParser::getSysDefaultCmdLine();
    std::cout << "  System cmd line: " << sysArgs.cmdLine() << std::endl;
    std::cout << std::endl;

    std::cout << "=== YCmdLineParser demo completed! ===" << std::endl;
    return 0;
}