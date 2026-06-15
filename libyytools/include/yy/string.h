/************************************************************************
 * @copyright Copyright (c) 2023 Chengdu BTS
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
YY_API size_t StringSplit( StringList& tokens,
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
YY_API size_t StringSplitChar( StringList& tokens,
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
YY_API std::string_view GetFileBaseName( const char* filename );

/************************************************************************
 * @brief   获取当前进程名称
 * @return  std::string
 * @date    2023-05-11 10:39
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API std::string GetSelfProcessName();

}  // namespace yy
