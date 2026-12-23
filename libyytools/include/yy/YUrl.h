/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   URL 解析、重组与百分号编解码
 *          支持 scheme://user:pass@host:port/path?query#fragment 结构，
 *          覆盖 HTTP/HTTPS/MQTT/TCP/自定义 scheme 及相对路径等常见场景。
 * @file    url.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - parseUrl 将 user/password/path 做百分号解码后存入结构体（path 中 '+' 视为
 *   字面量）；query 保留原始串，由 parseQuery 按需解码。
 * - urlEncode 默认保留 '/'（适合编码 path 段或整段 path），encodeSlash=true
 *   时连 '/' 一起编码（适合编码单个 query 值）。
 * - 无第三方依赖，纯 C++ 标准库。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <map>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   解析后的 URL 各分量
 * @date    2026-12-09
 ************************************************************************/
struct YUrlParts
{
    std::string scheme;    ///< 协议名（已小写，不含 "://"）
    std::string user;      ///< 用户名（已解码）
    std::string password;  ///< 密码（已解码）
    std::string host;      ///< 主机名/IP（IPv6 不含方括号）
    uint16_t port { 0 };   ///< 端口；0 表示未指定
    std::string path;      ///< 路径（已解码，含前导 '/'）
    std::string query;     ///< 查询串原始内容（不含前导 '?'）
    std::string fragment;  ///< 片段（已解码，不含前导 '#'）
    bool valid { false };  ///< 解析是否成功
};

/************************************************************************
 * @brief   解析 URL 字符串到 YUrlParts 结构体
 * @param   url 原始 URL 字符串
 * @return  YUrlParts 解析结果；无法解析时 valid=false
 * @date    2026-12-09
 ************************************************************************/
class YUrl
{
public:
    static YY_API YUrlParts parseUrl( const std::string& url );

    /************************************************************************
     * @brief   将 YUrlParts 重组为 URL 字符串
     * @param   u 已解析的 YUrlParts
     * @return  std::string 重组后的 URL
     * @date    2026-12-09
     ************************************************************************/
    static YY_API std::string urlToString( const YUrlParts& u );

    /************************************************************************
     * @brief   百分号编码（RFC 3986 unreserved 保留，其余 %XX）
     * @param   s 待编码字符串
     * @param   encodeSlash true 时连 '/' 也编码（用于 query 单值）；默认保留
     * '/'
     * @return  std::string 编码后字符串
     * @date    2026-12-09
     ************************************************************************/
    static YY_API std::string urlEncode( const std::string& s,
                                         bool encodeSlash = false );

    /************************************************************************
     * @brief   百分号解码
     * @param   s 待解码字符串
     * @param   plusToSpace true 时 '+' 解码为空格（form/query 语义）；path
     * 场景传 false
     * @return  std::string 解码后字符串
     * @date    2026-12-09
     ************************************************************************/
    static YY_API std::string urlDecode( const std::string& s,
                                         bool plusToSpace = true );

    /************************************************************************
     * @brief   构造 query 字符串：k1=v1&k2=v2（key/value 均做百分号编码）
     * @param   params 键值对
     * @return  std::string query 串（不含前导 '?'）
     * @date    2026-12-09
     ************************************************************************/
    static YY_API std::string buildQuery(
        const std::map<std::string, std::string>& params );

    /************************************************************************
     * @brief   解析 query 字符串为键值对（key/value 均做百分号解码，'+' →
     * 空格）
     * @param   query query 串（可含或不含前导 '?'）
     * @return  std::map<key,value> 同名 key 后者覆盖前者
     * @date    2026-12-09
     ************************************************************************/
    static YY_API std::map<std::string, std::string> parseQuery(
        const std::string& query );
};

}  // namespace yy
