/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::File / yy::YFileInfo 使用演示（类 QFile / QFileInfo 风格）
 * @file    demo_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 写文件 → 读回（readAll / readLine）；
 *   2. YFileInfo 的路径派生信息（baseName / completeBaseName / suffix /
 *      completeSuffix / absolutePath）；
 *   3. 追加写与定位读；
 *   4. 错误路径：打开不存在的文件。
 ************************************************************************/
#include <cstdio>
#include <string>
#include <vector>

#include "yy/YFile.h"
#include "yy/YFs.h"

int yyDemoFileMain();

int main()
{
    return yyDemoFileMain();
}

/************************************************************************
 * @brief   文件类演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoFileMain()
{
    std::printf( "=== File Demo ===\n" );

    bool ok = true;

    yy::YTempDir tmp( "", "yytools_demo_" );
    if ( !tmp.ok() )
    {
        std::printf( "[FAIL] 创建临时目录失败\n" );
        return 1;
    }
    const std::string path = yy::pathJoin( tmp.path(), "demo.txt" );

    // -----------------------------------------------------------------
    // 1. 写 → 读
    // -----------------------------------------------------------------
    {
        yy::File f;
        if ( !f.open( path, yy::FileMode::WriteOnly | yy::FileMode::Truncate ) )
        {
            std::printf( "[FAIL] 打开写文件失败：%s\n", f.errorString().c_str() );
            ok = false;
        }
        else
        {
            f.writeLine( "第一行" );
            f.writeLine( "second line" );
            f.write( "no newline at end" );
            f.flush();
            f.close();

            yy::File r;
            r.open( path );
            const std::string all = r.readAll();
            r.close();

            if ( all.find( "第一行" ) == std::string::npos
                 || all.find( "second line" ) == std::string::npos
                 || all.find( "no newline at end" ) == std::string::npos )
            {
                std::printf( "[FAIL] readAll 内容不完整\n" );
                ok = false;
            }
            else
            {
                std::printf( "[PASS] 写入并读回完整内容（%zu 字节）\n", all.size() );
            }
        }
    }

    // -----------------------------------------------------------------
    // 2. readLine
    // -----------------------------------------------------------------
    {
        yy::File f;
        f.open( path );
        const std::string l1 = f.readLine();
        const std::string l2 = f.readLine();
        const std::string l3 = f.readLine();
        f.close();

        if ( l1 != "第一行" || l2 != "second line" || l3 != "no newline at end" )
        {
            std::printf( "[FAIL] readLine 结果错误：[%s] [%s] [%s]\n",
                         l1.c_str(), l2.c_str(), l3.c_str() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] readLine 逐行读取正确（含末行无换行）\n" );
        }
    }

    // -----------------------------------------------------------------
    // 3. YFileInfo 路径派生信息
    // -----------------------------------------------------------------
    {
        yy::YFileInfo info( path );
        if ( !info.exists() || !info.isFile() )
        {
            std::printf( "[FAIL] YFileInfo exists/isFile 判断错误\n" );
            ok = false;
        }
        else if ( info.fileName() != "demo.txt" || info.baseName() != "demo"
                  || info.completeBaseName() != "demo" || info.suffix() != "txt"
                  || info.completeSuffix() != "txt" )
        {
            std::printf( "[FAIL] 名称派生错误：name=%s base=%s cbase=%s suffix=%s csuffix=%s\n",
                         info.fileName().c_str(), info.baseName().c_str(),
                         info.completeBaseName().c_str(), info.suffix().c_str(),
                         info.completeSuffix().c_str() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] YFileInfo 名称派生正确：file=%s base=%s suffix=%s\n",
                         info.fileName().c_str(), info.baseName().c_str(),
                         info.suffix().c_str() );
        }

        // 多级后缀：archive.tar.gz
        yy::YFileInfo multi( "/tmp/archive.tar.gz" );
        if ( multi.baseName() != "archive" || multi.completeBaseName() != "archive.tar"
             || multi.suffix() != "gz" || multi.completeSuffix() != "tar.gz" )
        {
            std::printf( "[FAIL] 多级后缀派生错误：base=%s cbase=%s suffix=%s csuffix=%s\n",
                         multi.baseName().c_str(), multi.completeBaseName().c_str(),
                         multi.suffix().c_str(), multi.completeSuffix().c_str() );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 多级后缀派生正确：base=%s cbase=%s csuffix=%s\n",
                         multi.baseName().c_str(), multi.completeBaseName().c_str(),
                         multi.completeSuffix().c_str() );
        }

        if ( info.absolutePath().empty() || info.size() <= 0 )
        {
            std::printf( "[FAIL] absolutePath / size 返回异常\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] absolutePath=%s size=%lld\n",
                         info.absolutePath().c_str(),
                         static_cast<long long>( info.size() ) );
        }
    }

    // -----------------------------------------------------------------
    // 4. 追加与定位读
    // -----------------------------------------------------------------
    {
        yy::File f;
        f.open( path, yy::FileMode::WriteOnly | yy::FileMode::Append );
        f.writeLine( "appended" );
        f.close();

        yy::File r;
        r.open( path );
        r.seek( 0 );
        const std::string all = r.readAll();
        r.close();

        if ( all.find( "appended" ) == std::string::npos )
        {
            std::printf( "[FAIL] 追加写未生效\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 追加写生效\n" );
        }
    }

    // -----------------------------------------------------------------
    // 5. 错误路径
    // -----------------------------------------------------------------
    {
        yy::File f;
        if ( f.open( "/definitely/not/exist/path.bin" ) )
        {
            std::printf( "[FAIL] 打开不存在的文件竟然成功\n" );
            ok = false;
        }
        else if ( f.errorString().empty() )
        {
            std::printf( "[FAIL] 打开失败但 errorString 为空\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 打开失败被正确报告：%s\n", f.errorString().c_str() );
        }
    }

    std::printf( "=== File Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
