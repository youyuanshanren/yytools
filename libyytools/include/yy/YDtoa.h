/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   快速浮点转字符串（dtoa）：最短往返、平台自适应
 * @file    dtoa.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * - 目标：替代 `snprintf("%g"/"%.17g")` 逐次 locale/浮点解析开销，
 *   用于日志 / 序列化热点路径；语义与 nlohmann/json 序列化对齐
 *   （最短、保证 double 往返）。
 * - 平台策略（纯头实现，不新增 .cpp）：
 *   · 现代平台（`std::to_chars` 支持浮点，GCC 11+ / Clang 14+ libc++ /
 *     MSVC 19.20+）直接转发标准库，零额外依赖；
 *   · QNX 7.1 GCC 8.3 的 libstdc++ 无浮点 `std::to_chars`，回退
 *     `snprintf("%.17g")` 保证正确性，性能不劣于直接 snprintf。
 * - 判定方式：仅当 `__GLIBCXX__` 已定义（即使用 GNU libstdc++）且版本
 *   早于 GCC 11（`__GLIBCXX__ < 20210428`）时走回退；libc++（Android
 *   NDK / macOS）与 MSVC 不受此宏影响，始终走标准路径。
 * - 与 `yy::toDouble`（解析方向）配对：两者往返精度一致。
 ************************************************************************/
#pragma once

#include <charconv>
#include <cstdio>
#include <string>
#include <system_error>

#include "yy/export.h"

// GCC 11（2021-04）起 libstdc++ 提供浮点 std::to_chars；此前只有整型重载。
// __GLIBCXX__ 仅在使用 GNU libstdc++ 时定义，libc++ / MSVC 不受影响。
#if defined( __GLIBCXX__ ) && __GLIBCXX__ < 20210428L
#define YY_DTOA_NEED_FALLBACK 1
#else
#define YY_DTOA_NEED_FALLBACK 0
#endif

namespace yy {

/************************************************************************
 * @brief   double 转最短往返字符串
 * @param   v 待转换浮点（含 inf/nan 按 snprintf 语义输出）
 * @return  std::string 最短可往返十进制表示
 * **********************************************************************
 * @remarks
 * - 输出保证 `YString::toDouble(out, 0.0) == v`（往返一致）；
 * - 负数带 '-' 前缀；inf -> "inf"、nan -> "nan"（与 nlohmann 一致）；
 * - 不抛异常；任何路径都返回非空字符串。
 ************************************************************************/
inline std::string dtoa( double v )
{
#if !YY_DTOA_NEED_FALLBACK
    {
        char buf[ 32 ];
        const std::to_chars_result r =
            std::to_chars( buf, buf + sizeof( buf ), v );
        if ( r.ec == std::errc() )
        {
            return std::string( buf, r.ptr );
        }
    }
#endif
    // 回退路径（QNX GCC 8.3 / 老 libstdc++）：17 位有效数字保证往返
    char buf[ 32 ];
    const int n = std::snprintf( buf, sizeof( buf ), "%.17g", v );
    if ( n <= 0 )
    {
        return "0";
    }
    return std::string( buf, n );
}

/************************************************************************
 * @brief   float 转最短往返字符串
 * @param   v 待转换浮点
 * @return  std::string 最短可往返十进制表示
 * **********************************************************************
 * @remarks
 * float 精度仅 6~9 位有效数字，回退路径按 %.9g 格式化以保证往返。
 ************************************************************************/
inline std::string dtoa( float v )
{
#if !YY_DTOA_NEED_FALLBACK
    {
        char buf[ 32 ];
        const std::to_chars_result r =
            std::to_chars( buf, buf + sizeof( buf ), v );
        if ( r.ec == std::errc() )
        {
            return std::string( buf, r.ptr );
        }
    }
#endif
    char buf[ 32 ];
    const int n = std::snprintf( buf, sizeof( buf ), "%.9g", v );
    if ( n <= 0 )
    {
        return "0";
    }
    return std::string( buf, n );
}

}  // namespace yy
