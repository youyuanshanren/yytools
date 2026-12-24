/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack XML 编解码主入口
 *          一行 include 同时获得 YY_PACK_JSON 宏与 yypack::xml_pack API。
 * @file    yypack_xml.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * 与 yypack_json.h 对称：YY_PACK_JSON 宏生成的编码/解码函数本就与
 * 后端解耦（__yy_pack_encode_out / __yy_pack_decode_out 模板参数
 * 为 __YY_DOC&），同一份结构体声明可同时被 json_pack 与 xml_pack
 * 驱动，无需重复声明；用 YY_PACK_JSON_X 派生的声明同样可直接驱动
 * xml_pack。
 *
 * 使用示例：
 *   #include "yy/yypack_xml.h"
 *
 *   struct DeviceConfig
 *   {
 *       int              id;
 *       std::string      name;
 *       std::vector<int> channels;
 *   };
 *   YY_PACK_JSON( DeviceConfig,
 *                 O(id),
 *                 X(F(OE), name),
 *                 X(F(SL), channels) );
 *
 *   DeviceConfig cfg { 1, "cam0", { 1, 2, 3 } };
 *   // XML 必须单根：encode 第二参数传根元素名
 *   std::string text = yypack::xml_pack::encode( cfg, "DeviceConfig" );
 *   DeviceConfig out;
 *   std::string  err;
 *   bool ok = yypack::xml_pack::decode( text, out, &err );
 *
 * XML 专属字段修饰（FLAG / 别名，与 xpack XML 语义一致）：
 *   - F(ATTR)：编码为属性 <node attr="v">；解码时元素缺失回退查属性；
 *   - F(XML_CONTENT)：编码为当前元素文本内容；
 *   - 别名 "xml:elem,vl@item"：数组元素标签（默认与容器同名）；
 *   - 别名 "xml:...,sbs"：数组无容器标签、元素平铺；
 *   - 别名 "xml:...,cdata"：值走 CDATA 节点。
 ************************************************************************/
#ifndef YY_YYPACK_XML_H
#define YY_YYPACK_XML_H

#include "yy/yypack/yypack_macro.h"
#include "yy/yypack/yypack_xml_pack.h"

#endif  // YY_YYPACK_XML_H
