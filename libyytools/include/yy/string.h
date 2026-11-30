/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file string.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:18
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "yy/export.h"

namespace yy {
using StringList = std::vector<std::string>;

/************************************************************************
 * @brief   字符串分割函数
 * @param   tokens 分割后的字符串列表
 * @param   self   需要分割的字符串
 * @param   delimiters 分隔符字符串
 * @return  size_t 分割后的字符串列表的大小
 * @date    2023-05-04 15:49
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API size_t stringSplit( StringList& tokens,
                           const std::string& self,
                           const std::string& delimiters );

/************************************************************************
 * @brief   字符串分割函数
 * @param   tokens 分割后的字符串列表
 * @param   self    需要分割的字符串
 * @param   delim  分隔符
 * @return  size_t 分割后的字符串列表的大小
 * @date    2023-05-04 15:49
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API size_t stringSplitChar( StringList& tokens,
                               const std::string& self,
                               char delim );

/************************************************************************
 * @brief   获取不含路径的文件名
 * @param   filename
 * @return  std::string_view
 * @date    2023-05-11 10:39
 * **********************************************************************
 * @remarks
 *因为文件名一般在字符串最后，因此string_view类型返回的c指针可以直接用，
 *若字符串不在末端，则要小心
 ************************************************************************/
YY_API std::string_view getFileBaseName( const char* filename );

/************************************************************************
 * @brief   获取当前进程名称
 * @return  std::string
 * @date    2023-05-11 10:39
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string getSelfProcessName();

/************************************************************************
 * @brief   判断字符串是否包含子串
 * @param   str  原字符串
 * @param   sub  子串
 * @return  true  包含
 * @return  false 不包含
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 空子串视为包含。
 ************************************************************************/
YY_API bool contains( std::string_view str, std::string_view sub ) noexcept;

/************************************************************************
 * @brief   判断字符串是否以指定前缀开头
 * @param   str
 * @param   prefix
 * @return  true
 * @return  false
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API bool startsWith( std::string_view str,
                        std::string_view prefix ) noexcept;

/************************************************************************
 * @brief   判断字符串是否以指定后缀结尾
 * @param   str
 * @param   suffix
 * @return  true
 * @return  false
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API bool endsWith( std::string_view str, std::string_view suffix ) noexcept;

/************************************************************************
 * @brief   查找子串第一次出现的位置
 * @param   str
 * @param   sub
 * @param   pos 起始查找位置
 * @return  size_t 出现位置；未找到返回 std::string::npos
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API size_t indexOf( std::string_view str,
                       std::string_view sub,
                       size_t pos = 0 ) noexcept;

/************************************************************************
 * @brief   查找子串最后一次出现的位置
 * @param   str
 * @param   sub
 * @param   pos 由此位置向前查找（默认 npos 表示从末尾开始）
 * @return  size_t 出现位置；未找到返回 std::string::npos
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API size_t lastIndexOf( std::string_view str,
                           std::string_view sub,
                           size_t pos = std::string::npos ) noexcept;

/************************************************************************
 * @brief   将字符串中的所有 from 子串替换为 to
 * @param   str  原字符串
 * @param   from 被替换的子串（空串直接返回原串拷贝）
 * @param   to   替换内容
 * @return  std::string 替换后的新字符串
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string replaceAll( std::string_view str,
                               std::string_view from,
                               std::string_view to );

/************************************************************************
 * @brief   用分隔符拼接容器内元素
 * @param   container 元素为 std::string / std::string_view / const char* 的容器
 * @param   delim     分隔符
 * @return  std::string 拼接结果
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 模板实现（header-only），作用于 string 容器，例如：
 * yy::join( std::vector<std::string>{ "a", "b" }, "," ) == "a,b"。
 ************************************************************************/
template <typename Container>
std::string join( const Container& container, std::string_view delim )
{
    std::string out;
    bool first = true;
    for ( const auto& item : container )
    {
        if ( !first )
        {
            out.append( delim.data(), delim.size() );
        }
        first = false;
        const std::string_view sv( item );
        out.append( sv.data(), sv.size() );
    }
    return out;
}

/************************************************************************
 * @brief   字符串分割（便捷版，返回分割结果列表）
 * @param   str        原字符串
 * @param   delim      分隔符（单字符版本）
 * @param   limit      最大段数；0 表示不限；达到上限后剩余内容并入最后一段
 * @param   keep_empty 是否保留空段
 * @return  StringList 分割结果
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 与既有 stringSplit（按分隔符字符集逐字符切分、分隔符本身也作为段保留）并存，
 * 本函数按完整分隔符切分且默认丢弃空段。limit 按"分隔符切割次数"计算。
 ************************************************************************/
YY_API StringList split( std::string_view str,
                         char delim,
                         size_t limit    = 0,
                         bool keep_empty = false );

/************************************************************************
 * @brief   字符串分割（便捷版，多字符分隔符）
 * @param   str        原字符串
 * @param   delim      分隔符字符串（完整匹配，如 "," 或 "->"）
 * @param   limit      最大段数；0 表示不限；达到上限后剩余内容并入最后一段
 * @param   keep_empty 是否保留空段
 * @return  StringList 分割结果
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API StringList split( std::string_view str,
                         std::string_view delim,
                         size_t limit    = 0,
                         bool keep_empty = false );

/************************************************************************
 * @brief   去除字符串首尾的指定字符（默认空白字符）
 * @param   str
 * @param   chars 需要去除的字符集合
 * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string_view trim( std::string_view str,
                              std::string_view chars = " \t\n\r\f\v" ) noexcept;

/************************************************************************
 * @brief   去除字符串左侧的指定字符（默认空白字符）
 * @param   str
 * @param   chars 需要去除的字符集合
 * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string_view trimLeft(
    std::string_view str,
    std::string_view chars = " \t\n\r\f\v" ) noexcept;

/************************************************************************
 * @brief   去除字符串右侧的指定字符（默认空白字符）
 * @param   str
 * @param   chars 需要去除的字符集合
 * @return  std::string_view 修剪后的视图（零拷贝，生命周期与入参绑定）
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string_view trimRight(
    std::string_view str,
    std::string_view chars = " \t\n\r\f\v" ) noexcept;

/************************************************************************
 * @brief   左侧填充至指定宽度
 * @param   str
 * @param   width 目标宽度
 * @param   pad   填充字符
 * @return  std::string
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 原串长度不小于 width 时原样返回拷贝。
 ************************************************************************/
YY_API std::string padLeft( std::string_view str,
                            size_t width,
                            char pad = ' ' );

/************************************************************************
 * @brief   右侧填充至指定宽度
 * @param   str
 * @param   width 目标宽度
 * @param   pad   填充字符
 * @return  std::string
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 原串长度不小于 width 时原样返回拷贝。
 ************************************************************************/
YY_API std::string padRight( std::string_view str,
                             size_t width,
                             char pad = ' ' );

/************************************************************************
 * @brief   转小写（仅 ASCII 字母，多字节内容不受影响）
 * @param   str
 * @return  std::string
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 有意不使用 std::tolower 以规避负值 char 的未定义行为与 locale 差异。
 ************************************************************************/
YY_API std::string toLower( std::string_view str );

/************************************************************************
 * @brief   转大写（仅 ASCII 字母，多字节内容不受影响）
 * @param   str
 * @return  std::string
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string toUpper( std::string_view str );

/************************************************************************
 * @brief   字符串转 int（非法输入返回默认值，不抛异常）
 * @param   str
 * @param   default_val 转换失败（空串/含非法字符/越界）时的返回值
 * @return  int
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 先去除首尾空白，再要求整串完整匹配十进制整数（如 "-12"、"7"）。
 ************************************************************************/
YY_API int toInt( std::string_view str, int default_val = 0 );

/************************************************************************
 * @brief   字符串转 double（非法输入返回默认值，不抛异常）
 * @param   str
 * @param   default_val 转换失败（空串/含非法字符/越界）时的返回值
 * @return  double
 * @date    2026-11-26 16:19
 * **********************************************************************
 * @remarks
 * 先去除首尾空白，再要求整串完整匹配浮点数。基于 strtod 实现，
 * 不使用 std::stod（异常开销）与 from_chars（浮点版本在旧工具链/Android
 * libc++ 上不可用）。
 ************************************************************************/
YY_API double toDouble( std::string_view str, double default_val = 0.0 );

}  // namespace yy
