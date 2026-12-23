/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   CSV 读写演示
 * @file    demo_csv.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <iostream>
#include <string>
#include <vector>

#include "yy/YCsv.h"

using namespace yy;

int main()
{
    std::cout << "=== YCsv demo ===" << std::endl;

    // 写 CSV
    std::string path = "/tmp/demo_csv.csv";
    std::vector<CsvRow> rows;
    std::vector<std::string> header = { "name", "age", "city" };
    rows.push_back( { "Alice", "30", "Beijing" } );
    rows.push_back( { "Bob", "25", "Shanghai" } );
    rows.push_back( { "Charlie", "35", "Guangzhou" } );

    bool ok = YCsv::csvWrite( path, rows, header );
    std::cout << "  csvWrite: " << ( ok ? "ok" : "failed" ) << std::endl;

    // 读 CSV
    std::vector<CsvRow> readBack;
    ok = YCsv::csvRead( path, readBack, true );
    std::cout << "  csvRead: " << ( ok ? "ok" : "failed" ) << std::endl;
    std::cout << "  rows: " << readBack.size() << std::endl;
    for ( const auto& row : readBack )
    {
        std::cout << "    ";
        for ( size_t i = 0; i < row.size(); ++i )
        {
            std::cout << row[ i ];
            if ( i + 1 < row.size() )
            {
                std::cout << ", " ;
            }
        }
        std::cout << std::endl;
    }

    // 解析单行
    CsvRow parsed;
    ok = YCsv::csvParseLine( "\"hello,world\",\"with \"\"quote\"\"\"", parsed );
    std::cout << "  csvParseLine: " << ( ok ? "ok" : "failed" ) << std::endl;
    if ( ok )
    {
        std::cout << "    fields: " << parsed.size() << std::endl;
        for ( const auto& f : parsed )
        {
            std::cout << "      [" << f << "]" << std::endl;
        }
    }

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
