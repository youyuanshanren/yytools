/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack TOML 编解码主入口
 *          一行 include 同时获得 YY_PACK_TOML 宏与 yypack::toml_pack API。
 * @file    yypack_toml.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * TOML 族使用独立的 YY_PACK_TOML 宏（非 YY_PACK_JSON）：
 * - YY_PACK_TOML 特化 is_yypack_toml_out<T>（非 is_yypack_out<T>），
 *   生成 __yy_pack_toml_decode_out / __yy_pack_toml_encode_out（非
 *   __yy_pack_*_out）；TomlDecoder/TomlEncoder 只识别
 *   is_yypack_toml_out<T> 标记，json_pack/xml_pack 只识别
 *   is_yypack_out<T> 标记；两者互不干扰、各自独立驱动；
 * - 同一类型若需同时支持 TOML 与 JSON，需分别声明 YY_PACK_TOML 与
 *   YY_PACK_JSON 两个宏（两套编解码函数各自独立）；
 * - 分组语法（O/M/X/A/AF/I/B/C/E）与 FLAG（OE/EN/M/SL）与 JSON 族一致；
 * - 若成员已用 YY_PACK_MEMBERS 登记（见 yy/yypack_member.h），可用
 *   YY_PACK_TOML_X( TYPE ) 派生全 O 组声明，无需重复书写成员列表；
 *   同类型同时声明 JSON 与 TOML 时按后端选择对应族，互不干扰。
 *
 * 使用示例：
 *   #include "yy/yypack_toml.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_TOML( DeviceConfig,
 *                 O( id, name ),
 *                 O( channels ) );
 *
 *   DeviceConfig cfg { 1, "cam0", { 1, 2, 3 } };
 *   std::string text = yypack::toml_pack::encode( cfg );
 *   DeviceConfig out;
 *   std::string  err;
 *   bool ok = yypack::toml_pack::decode( text, out, &err );
 *
 * 与 JSON/XML 后端的差异（设计决策，非缺陷）：
 *   - TOML 无 null 类型：EN 语义退化为不输出；
 *   - 注释与原始格式会丢失（toml++ 序列化固有行为）；
 *   - 日期时间统一按字符串直存，不解构为 toml 原生日期时间类型。
 ************************************************************************/
#ifndef YY_YYPACK_TOML_H
#define YY_YYPACK_TOML_H

#include "yy/yypack/yypack_macro.h"
#include "yy/yypack/yypack_toml_pack.h"

#endif  // YY_YYPACK_TOML_H
