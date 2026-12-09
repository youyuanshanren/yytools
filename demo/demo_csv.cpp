/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::csvRead / csvWrite / csvParseLine 使用演示
 * @file    demo_csv.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * @remarks 演示内容：
 *   1. 写出含逗号 / 双引号 / 换行 / 中文 的字段，再读回并逐字段比对；
 *   2. 表头行（header=true）与数据行的区分；
 *   3. 行尾多余逗号产生的空字段；
 *   4. CRLF 换行文件与 csvParseLine 单行解析。
 ************************************************************************/
#include <cstdio>
#include <string>
#include <vector>

#include "yy/csv.h"
#include "yy/fs.h"
#include "yy/os.h"

/************************************************************************
 * @brief   获取系统临时目录（优先环境变量，失败时回退当前目录）
 * @return  std::string 临时目录路径
 * ************************************************************************/
static std::string tempBaseDir()
{
    const char* keys[] = { "TMPDIR", "TEMP", "TMP" };
    for ( const char* key : keys )
    {
        const std::string v = yy::os::envGet( key );
        if ( !v.empty() )
        {
            return v;
        }
    }
#if defined( _WIN32 )
    return "C:/Windows/Temp";
#else
    return "/tmp";
#endif
}

/************************************************************************
 * @brief   打印一行字段（用于比对展示）
 * @param   row 字段集合
 * ************************************************************************/
static void printRow( const yy::CsvRow& row )
{
    std::printf( "  [" );
    for ( size_t i = 0; i < row.size(); ++i )
    {
        std::printf( "%s<%s>", i == 0 ? "" : " | ", row[ i ].c_str() );
    }
    std::printf( "]\n" );
}

/************************************************************************
 * @brief   比较两行是否完全一致
 * @param   a 行 A
 * @param   b 行 B
 * @return  true 表示完全一致
 * ************************************************************************/
static bool sameRow( const yy::CsvRow& a, const yy::CsvRow& b )
{
    return a.size() == b.size() && a == b;
}

int yyDemoCsvMain();

#if defined( __GNUC__ ) || defined( __clang__ )
__attribute__( ( weak ) ) int yyDemoCacheMain();
__attribute__( ( weak ) ) int yyDemoRateLimitMain();
#endif

int main()
{
    int rc = yyDemoCsvMain();
#if defined( __GNUC__ ) || defined( __clang__ )
    // 多个 demo 一起链接时（命令行手工编译场景）顺带跑另外两个 demo，
    // 弱符号不存在时自动跳过；CMake 单独构建每个 demo 时同样成立。
    if ( yyDemoCacheMain )
    {
        rc += yyDemoCacheMain();
    }
    if ( yyDemoRateLimitMain )
    {
        rc += yyDemoRateLimitMain();
    }
#endif
    return rc;
}

int yyDemoCsvMain()
{
    std::printf( "=== CSV Demo ===\n" );

    yy::fs::TempDir tmp( tempBaseDir(), "yycsv_" );
    if ( !tmp.ok() )
    {
        std::printf( "创建临时目录失败\n" );
        return 1;
    }
    const std::string path = tmp.path() + "/demo.csv";

    // 构造含逗号 / 双引号 / 换行 / 中文 的字段
    const yy::CsvRow row0 = { "普通字段", "含,逗号", "含\"引号\"",
                              "第一行\n第二行" };
    const yy::CsvRow row1 = { "中文", "emoji 😀", "尾部空字段", "" };

    std::vector<yy::CsvRow> rows;
    rows.push_back( row0 );
    rows.push_back( row1 );

    const std::vector<std::string> header = { "名称", "描述", "备注", "额外" };

    if ( !yy::csvWrite( path, rows, header ) )
    {
        std::printf( "写入 CSV 失败\n" );
        return 1;
    }
    std::printf( "已写入 : %s\n", path.c_str() );

    // 读回
    std::vector<yy::CsvRow> back;
    if ( !yy::csvRead( path, back, true ) )
    {
        std::printf( "读取 CSV 失败\n" );
        return 1;
    }

    std::printf( "读回行数 : %zu（含表头）\n", back.size() );
    for ( const auto& r : back )
    {
        printRow( r );
    }

    bool ok = true;
    if ( back.size() != 3 )
    {
        std::printf( "[FAIL] 行数不符：期望 3，实际 %zu\n", back.size() );
        ok = false;
    }
    if ( !sameRow( back[ 0 ], yy::CsvRow( header.begin(), header.end() ) ) )
    {
        std::printf( "[FAIL] 表头行不符\n" );
        ok = false;
    }
    if ( back.size() >= 2 && !sameRow( back[ 1 ], row0 ) )
    {
        std::printf( "[FAIL] 数据行 0 往返不一致\n" );
        ok = false;
    }
    if ( back.size() >= 3 && !sameRow( back[ 2 ], row1 ) )
    {
        std::printf( "[FAIL] 数据行 1 往返不一致\n" );
        ok = false;
    }
    std::printf( "[%s] CSV 往返一致性（含逗号/引号/换行/中文/空字段）\n",
                 ok ? "PASS" : "FAIL" );

    // 无表头模式
    std::vector<yy::CsvRow> noHeader;
    if ( !yy::csvRead( path, noHeader, false ) || noHeader.size() != 3 )
    {
        std::printf( "[FAIL] header=false 读取行数异常\n" );
        ok = false;
    }
    else
    {
        std::printf( "[PASS] header=false 读取 3 行，首行为 %s\n",
                     noHeader[ 0 ][ 0 ].c_str() );
    }

    // 行尾多余逗号产生的空字段
    const std::string tailPath = tmp.path() + "/tail.csv";
    {
        yy::fs::file tf;
        tf.open( tailPath, 'w' );
        tf.write( "a,b,\nc,d,\n", 10 );
        tf.close();
    }
    std::vector<yy::CsvRow> tailRows;
    yy::csvRead( tailPath, tailRows, false );
    if ( tailRows.size() == 2 && tailRows[ 0 ].size() == 3
         && tailRows[ 0 ][ 2 ].empty() )
    {
        std::printf( "[PASS] 行尾多余逗号保留空字段：行1字段数=%zu\n",
                     tailRows[ 0 ].size() );
    }
    else
    {
        std::printf( "[FAIL] 行尾空字段处理异常\n" );
        ok = false;
    }

    // CRLF 文件读取
    const std::string crlfPath = tmp.path() + "/crlf.csv";
    {
        yy::fs::file cf;
        cf.open( crlfPath, 'w' );
        cf.write( "x,y\r\nz,w\r\n", 10 );
        cf.close();
    }
    std::vector<yy::CsvRow> crlfRows;
    yy::csvRead( crlfPath, crlfRows, false );
    if ( crlfRows.size() == 2 && crlfRows[ 1 ][ 0 ] == "z"
         && crlfRows[ 1 ][ 1 ] == "w" )
    {
        std::printf( "[PASS] CRLF 换行解析正常\n" );
    }
    else
    {
        std::printf( "[FAIL] CRLF 换行解析异常\n" );
        ok = false;
    }

    // 单行解析
    yy::CsvRow one;
    if ( yy::csvParseLine( "\"a,b\",\"c\"\"d\"", one ) && one.size() == 2
         && one[ 0 ] == "a,b" && one[ 1 ] == "c\"d" )
    {
        std::printf( "[PASS] csvParseLine 单行解析正常\n" );
    }
    else
    {
        std::printf( "[FAIL] csvParseLine 单行解析异常\n" );
        ok = false;
    }

    std::printf( "=== CSV Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
