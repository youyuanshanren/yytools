/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack::xml_pack 便捷 API（非抛式 XML 编解码入口）
 * @file    yypack_xml_pack.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * - encode(val, indentCount, indentChar)：成功返回 XML 文本；异常时
 *   返回空串（合法 XML 输出不会为空串）；
 * - decode(text, val, err) / decode_file(file, val, err)：外层 try/catch
 *   捕获全部异常，失败返回 false 并将错误描述写入 *err；
 * - 风格与 yypack::json_pack / yy/YJson.h 的非抛式适配层一致。
 ************************************************************************/
#ifndef YY_YYPACK_XML_PACK_H
#define YY_YYPACK_XML_PACK_H

#include <exception>
#include <string>

#include "yypack_config.h"
#include "yypack_xml_decoder.h"
#include "yypack_xml_encoder.h"

namespace yypack {

/************************************************************************
 * @brief   XML 编解码便捷入口
 ************************************************************************/
class xml_pack
{
public:
    template <class T>
    static std::string encode( const T& val,
                               const std::string& root,
                               int indentCount = -1,
                               char indentChar = ' ' )
    {
        try
        {
            XmlEncoder en( indentCount, indentChar );
            return en.encode( val, root );
        }
        catch ( ... )
        {
            return std::string();
        }
    }

    template <class T>
    static bool decode( const std::string& text,
                        T& val,
                        std::string* err = nullptr )
    {
        if ( err != nullptr )
        {
            err->clear();
        }
        try
        {
            XmlDecoder de;
            bool ok = de.decode( text, val );
            if ( !ok && err != nullptr )
            {
                *err = "decode xml fail";
            }
            return ok;
        }
        catch ( const std::exception& e )
        {
            if ( err != nullptr )
            {
                *err = e.what();
            }
            return false;
        }
        catch ( ... )
        {
            if ( err != nullptr )
            {
                *err = "unknown exception while decoding xml";
            }
            return false;
        }
    }

    template <class T>
    static bool decode_file( const std::string& fname,
                             T& val,
                             std::string* err = nullptr )
    {
        if ( err != nullptr )
        {
            err->clear();
        }
        try
        {
            XmlDecoder de;
            bool ok = de.decode_file( fname, val );
            if ( !ok && err != nullptr )
            {
                *err = "decode xml file fail";
            }
            return ok;
        }
        catch ( const std::exception& e )
        {
            if ( err != nullptr )
            {
                *err = e.what();
            }
            return false;
        }
        catch ( ... )
        {
            if ( err != nullptr )
            {
                *err = "unknown exception while decoding xml file";
            }
            return false;
        }
    }
};

}  // namespace yypack

#endif  // YY_YYPACK_XML_PACK_H
