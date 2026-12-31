/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   TOML 支持入口：直接透出 toml++（TOML_EXCEPTIONS=0 非抛式）
 * @file    YToml.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * 底层复用 libyytools/include/yy/3rd/tomlplusplus/tomlpp/toml.hpp
 * （toml++ v3.4.0，MIT，单头文件），构建时全局定义 TOML_EXCEPTIONS=0：
 * 解析失败经 parse_result 状态返回而非抛异常，用法即 toml++ 原生接口：
 *   toml::parse(text)  -> parse_result（failed()/error()/table()）
 *   toml::table        -> 键值读写、序列化（operator<<）
 * 本头仅做包含与别名，不再封装一套配置类。
 ************************************************************************/
#pragma once

#include "yy/3rd/tomlplusplus/tomlpp/toml.hpp"

namespace yy {

using TomlTable = toml::table;

}  // namespace yy
