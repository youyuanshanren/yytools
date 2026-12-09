/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::Process 使用演示：同步运行命令、捕获输出、超时控制
 * @file    demo_process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <string>

#include "yy/process.h"

int main()
{
    // 1) 同步便捷方法：一步拿到输出与退出码
    std::string out, err;
    int code = -1;
    if ( yy::Process::run( "sh", { "-c", "echo hello; uname -a" }, &out, &err,
                           &code ) )
    {
        std::printf( "[run] exit=%d\nstdout:\n%s", code, out.c_str() );
    }

    // 2) 手动控制：启动、等待、读取
    std::printf( "\n[manual] run 'date':\n" );
    yy::Process p;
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
    bool ok = yy::Process::run( "sh", { "-c", "sleep 2" }, &o2, &e2, &c2, 300 );
    std::printf( "ok=%d (expect 0, timeout), exit=%d (expect -1)\n", ok ? 1 : 0,
                 c2 );

    return 0;
}
