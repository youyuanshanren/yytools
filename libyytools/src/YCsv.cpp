/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   CSV 读写实现（RFC 4180 风格，纯标准库实现）
 * @file    csv.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/YCsv.h"

#include <cstddef>

#include "yy/YDebugLog.h"
#include "yy/YFs.h"

namespace yy {

namespace {

/************************************************************************
 * @brief   解析一条 CSV 记录（从 i 处开始，直到行结束或文本结尾）
 * @param   text 待解析文本
 * @param   i 输入输出游标（解析后指向记录之后的第一个字符）
 * @param   row 输出字段集合（解析前清空）
 * @param   blank 输出标志：该记录是否为完全空白行
 * @param   unterminated 输出标志：记录是否因引号未闭合而提前结束
 * @return  始终返回 true（引号未闭合时按宽容策略处理）
 * **********************************************************************
 * @remarks
 * @remarks 状态机规则：
 *   - 字段以 '"' 开头视为引号包裹字段，其内 ',' 与换行为普通字符；
 *   - 引号字段内 ">" 表示一个 '"'；
 *   - 裸引号（非字段起始处）按普通字符处理；
 *   - 引号闭合后出现的普通字符仍追加到当前字段（宽容策略）。
 ************************************************************************/
bool parseRecord( const std::string& text,
                  size_t& i,
                  CsvRow& row,
                  bool& blank,
                  bool& unterminated )
{
    row.clear();
    blank        = true;
    unterminated = false;

    const size_t n = text.size();
    std::string field;
    bool inQuotes    = false;
    bool quotedField = false;
    bool anyChar     = false;
    bool ended       = false;

    while ( i < n )
    {
        const char c = text[ i ];
        if ( inQuotes )
        {
            if ( c == '"' )
            {
                if ( i + 1 < n && text[ i + 1 ] == '"' )
                {
                    field.push_back( '"' );
                    anyChar = true;
                    i += 2;
                    continue;
                }
                inQuotes = false;
                ++i;
                continue;
            }
            field.push_back( c );
            anyChar = true;
            ++i;
            continue;
        }

        if ( c == '"' )
        {
            if ( field.empty() && !quotedField )
            {
                quotedField = true;
                inQuotes    = true;
                anyChar     = true;
                ++i;
                continue;
            }
            field.push_back( c );
            anyChar = true;
            ++i;
            continue;
        }

        if ( c == ',' )
        {
            row.push_back( field );
            field.clear();
            quotedField = false;
            ++i;
            continue;
        }

        if ( c == '\r' || c == '\n' )
        {
            ++i;
            if ( c == '\r' && i < n && text[ i ] == '\n' )
            {
                ++i;
            }
            row.push_back( field );
            field.clear();
            ended = true;
            break;
        }

        field.push_back( c );
        anyChar = true;
        ++i;
    }

    if ( !ended )
    {
        if ( inQuotes )
        {
            unterminated = true;
        }
        row.push_back( field );
    }

    if ( row.size() == 1 && row[ 0 ].empty() && !anyChar )
    {
        blank = true;
    }
    else
    {
        blank = false;
    }
    return true;
}

/************************************************************************
 * @brief   判断字段是否需要加引号包裹
 * @param   field 字段内容
 * @return  true 表示需要加引号
 * ************************************************************************/
bool needQuote( const std::string& field )
{
    if ( field.find( '"' ) != std::string::npos )
    {
        return true;
    }
    if ( field.find( ',' ) != std::string::npos )
    {
        return true;
    }
    if ( field.find( '\n' ) != std::string::npos )
    {
        return true;
    }
    if ( field.find( '\r' ) != std::string::npos )
    {
        return true;
    }
    return false;
}

/************************************************************************
 * @brief   将字段序列化为一行 CSV 文本（不含行结束符）
 * @param   row 字段集合
 * @return  std::string 序列化结果
 * ************************************************************************/
std::string encodeRow( const CsvRow& row )
{
    std::string out;
    if ( row.empty() )
    {
        // 退化行（0 个字段）按单个空字段写出，保证写后还能读回一个字段
        return "\"\"";
    }
    for ( size_t i = 0; i < row.size(); ++i )
    {
        if ( i > 0 )
        {
            out.push_back( ',' );
        }
        const std::string& field = row[ i ];
        if ( !needQuote( field ) )
        {
            // 单个空字段写成空行会与"空白行"混淆，特殊处理为 ""
            if ( field.empty() && row.size() == 1 )
            {
                out += "\"\"";
                continue;
            }
            out += field;
            continue;
        }
        out.push_back( '"' );
        for ( const char c : field )
        {
            if ( c == '"' )
            {
                out.push_back( '"' );
            }
            out.push_back( c );
        }
        out.push_back( '"' );
    }
    return out;
}

}  // namespace

bool YCsv::csvRead( const std::string& path,
                    std::vector<CsvRow>& rows,
                    bool header )
{
    rows.clear();

    YFile f;
    if ( !f.open( path, 'r' ) )
    {
        yyError( "csv: 无法打开文件 %s", path.c_str() );
        return false;
    }
    const std::string content = f.readAll();

    size_t i = 0;
    while ( i < content.size() )
    {
        CsvRow row;
        bool blank        = false;
        bool unterminated = false;
        parseRecord( content, i, row, blank, unterminated );
        if ( unterminated )
        {
            yyError( "csv: 文件 %s 中存在未闭合的双引号", path.c_str() );
        }
        if ( blank )
        {
            continue;  // 跳过完全空白行
        }
        rows.push_back( row );
    }

    // header=true 时 rows[0] 即表头，表头不会重复作为数据行，
    // 因此无需额外处理，两种模式读到的行数一致。
    (void)header;
    return true;
}

bool YCsv::csvWrite( const std::string& path,
                     const std::vector<CsvRow>& rows,
                     const std::vector<std::string>& header )
{
    std::string text;
    if ( !header.empty() )
    {
        text += encodeRow( CsvRow( header.begin(), header.end() ) );
        text += "\n";
    }
    for ( const CsvRow& row : rows )
    {
        text += encodeRow( row );
        text += "\n";
    }

    YFile f;
    if ( !f.open( path, 'w' ) )
    {
        yyError( "csv: 无法写入文件 %s", path.c_str() );
        return false;
    }
    if ( f.write( text.data(), text.size() ) != text.size() )
    {
        yyError( "csv: 文件 %s 写入不完整", path.c_str() );
        return false;
    }
    return true;
}

bool YCsv::csvParseLine( const std::string& line, CsvRow& row )
{
    // 容忍行尾的 CRLF / LF 结束符
    std::string text = line;
    if ( !text.empty() && text.back() == '\n' )
    {
        text.pop_back();
        if ( !text.empty() && text.back() == '\r' )
        {
            text.pop_back();
        }
    }
    else if ( !text.empty() && text.back() == '\r' )
    {
        text.pop_back();
    }

    size_t i          = 0;
    bool blank        = false;
    bool unterminated = false;
    parseRecord( text, i, row, blank, unterminated );
    if ( unterminated )
    {
        return false;
    }
    if ( i != text.size() )
    {
        // 文本中包含未加引号保护的行结束符：不是合法的单行 CSV
        return false;
    }
    return true;
}

}  // namespace yy
