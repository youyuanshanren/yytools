/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YProcess 使用演示：同步运行命令、捕获输出、超时控制
 * @file    demo_process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/YOs.h"
#include "yy/YProcess.h"

int main()
{
    // 1) 同步便捷方法：一步拿到输出与退出码
    std::string out, err;
    int code = -1;
    if ( yy::YProcess::run( "sh", { "-c", "echo hello; uname -a" }, &out, &err,
                           &code ) )
    {
        std::printf( "[run] exit=%d\nstdout:\n%s", code, out.c_str() );
    }

    // 2) 手动控制：启动、等待、读取
    std::printf( "\n[manual] run 'date':\n" );
    yy::YProcess p;
    if ( p.start( "sh", { "-c", "date" } ) )
    {
        if ( p.waitForFinished( 2000 ) )
        {
            std::printf( "%s", p.readAllStdout().c_str() );
            std::printf( "exit code: %d\n", p.exitCode() );
        }
    }

    // 3) 超时：2 秒的命令给 300ms 超时
    std::printf( "\n[timeout] run 'sleep 2' with 300ms timeout:\n" );
    std::string o2, e2;
    int c2 = -1;
    bool ok = yy::YProcess::run( "sh", { "-c", "sleep 2" }, &o2, &e2, &c2, 300 );
    std::printf( "ok=%d (expect 0, timeout), exit=%d (expect -1)\n", ok ? 1 : 0,
                 c2 );

    // 4) 定制子进程环境变量（只影响子进程）
    std::printf( "\n[env] child-only environment override:\n" );
    yy::YProcess pe;
    pe.setEnvironment( { { "YY_DEMO_FOO", "bar baz" } } );
    if ( pe.start( "sh", { "-c", "echo FOO=$YY_DEMO_FOO; echo NUM=$YY_DEMO_NUM" } ) )
    {
        if ( pe.waitForFinished( 3000 ) )
        {
            std::printf( "%s", pe.readAllStdout().c_str() );
        }
    }
    std::printf( "parent still sees YY_DEMO_FOO=\"%s\" (expect empty)\n",
                 yy::YOs::envGet( "YY_DEMO_FOO" ).c_str() );

    // 5) 脱离会话启动：父进程立即返回，子进程继续跑
    std::printf( "\n[detached] spawn 'sleep 0.3; echo done':\n" );
    const std::string marker = "/tmp/yy_demo_detached.txt";
    std::remove( marker.c_str() );
    yy::YProcess pd;
    const bool det = pd.startDetached(
        "sh", { "-c", "sleep 0.3; echo detached-ok > " + marker } );
    std::printf( "startDetached returned %d (expect 1)\n", det ? 1 : 0 );
    bool written = false;
    for ( int i = 0; i < 60 && !written; ++i )
    {
        yy::YOs::sleepMs( 50 );
        FILE* fp = std::fopen( marker.c_str(), "rb" );
        if ( fp != nullptr )
        {
            std::fclose( fp );
            written = true;
        }
    }
    std::printf( "detached process wrote marker: %s\n",
                 written ? "OK" : "FAIL" );
    std::remove( marker.c_str() );

    return 0;
}
