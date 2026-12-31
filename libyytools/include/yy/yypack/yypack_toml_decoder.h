/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   TomlNode / TomlDecoder：基于 toml++ 的 TOML 解码后端
 * @file    yypack_toml_decoder.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * - 复用 libyytools/include/yy/3rd/tomlplusplus/tomlpp/toml.hpp（toml++ v3.4.0，MIT，
 *   单头文件）；与 YToml.h 同走 TOML_EXCEPTIONS=0 的 no-exception
 *   模式，parse 返回 parse_result（含行/列错误描述），与本库
 *   "bool + err 出参"的非抛式风格一致；
 * - TomlNode 持有 const toml::node*，实现 YYDecoder<Node> 所需接口
 *   （Name/operator bool/IsNull/Find/At/Size/Next/Get），与 JsonNode 对称；
 * - 字段读取规则（与 TomlWriter 编码规则对称）：
 *   - 普通字段：按子表键名查找（toml::table）；
 *   - 序列字段：toml::array 逐元素；
 *   - 映射字段：toml::table 逐键值对（map 遍历）；
 * - TOML 原生日期时间（local_date / local_time / local_datetime /
 *   offset_datetime）：yypack 类型体系无对应 traits，统一按
 *   std::string 直存（经 toml::node::operator std::string() 的
 *   toml 字面量文本）；写入时同样以字符串形式落盘；
 * - TOML 无 null 类型：IsNull() 恒 false，YYPACK_WRITE_EMPTY 的
 *   空值省略语义由 YYEncoder 判定，本后端无需特殊处理；
 * - 必填字段（M FLAG）缺失、类型不符、TOML 语法错误抛
 *   std::runtime_error（带路径/错误描述）；对外便捷 API 位于
 *   yypack_toml_pack.h，使用 try/catch 转 bool + err 字符串。
 ************************************************************************/
#ifndef YY_YYPACK_TOML_DECODER_H
#define YY_YYPACK_TOML_DECODER_H

#include <cstddef>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "yypack_config.h"
#include "yypack_decoder.h"
#include "yypack_extend.h"
#include "yypack_numeric.h"
#include "yypack_traits.h"
#include "yypack_util.h"

#include "yy/3rd/tomlplusplus/tomlpp/toml.hpp"

namespace yypack {

class TomlNode;

/************************************************************************
 * @brief   TomlNode 属 TOML 后端（用于 JSON/TOML 双重声明时消解歧义）
 ************************************************************************/
template <>
struct is_yypack_toml_coder<TomlNode>
{
    static bool const value = true;
};

/************************************************************************
 * @brief   TOML 节点适配器
 ************************************************************************/
class TomlNode
{
public:
    typedef YYDecoder<TomlNode> decoder;
    typedef toml::table::const_iterator YIterator;

    explicit TomlNode( const toml::node* val = nullptr )
        : v( val )
    {
    }

    static const char* Name() { return "toml"; }

    operator bool() const { return v != nullptr; }

    // TOML 无 null 类型：恒 false，缺失键直接返回空节点（operator bool）
    bool IsNull() const { return false; }

    TomlNode Find( decoder& de, const char* key, const Extend* ext )
    {
        (void)ext;
        if ( v == nullptr )
        {
            return TomlNode();
        }
        if ( !v->is_table() )
        {
            de.decode_exception( "not table", nullptr );
        }
        if ( key == nullptr )
        {
            return TomlNode();
        }
        const toml::table* t = v->as_table();
        auto iter            = t->find( toml::key( key ) );
        if ( iter != t->end() )
        {
            return TomlNode( &( iter->second ) );
        }
        return TomlNode();
    }

    size_t Size( decoder& de )
    {
        if ( v == nullptr )
        {
            return 0;
        }
        if ( !v->is_array() )
        {
            de.decode_exception( "not array", nullptr );
        }
        return v->as_array()->size();
    }

    TomlNode At( size_t index )
    {
        if ( v == nullptr || !v->is_array() || index >= v->as_array()->size() )
        {
            return TomlNode();
        }
        return TomlNode( &( v->as_array()->at( index ) ) );
    }

    TomlNode Next( decoder& de,
                   const TomlNode& parent,
                   YIterator& iter,
                   std::string& key )
    {
        if ( parent.v == nullptr || !parent.v->is_table() )
        {
            de.decode_exception( "not table", nullptr );
        }
        const toml::table* t = parent.v->as_table();

        if ( v != parent.v )
        {
            ++iter;
        }
        else
        {
            iter = t->begin();
        }

        if ( iter != t->end() )
        {
            key = std::string( iter->first.str() );
            return TomlNode( &( iter->second ) );
        }
        return TomlNode();
    }

    bool Get( decoder& de, std::string& val, const Extend* ext )
    {
        (void)ext;
        if ( v == nullptr )
        {
            return false;
        }
        if ( v->is_string() )
        {
            val = v->as_string()->get();
        }
        else if ( v->is_integer() || v->is_floating_point() || v->is_boolean()
                  || v->is_date() || v->is_time() || v->is_date_time() )
        {
            // 非字符串标量（含日期时间）：经 toml 字面量文本直存。
            // node 本身无 ostream 重载，按类型分派取字面量文本。
            if ( v->is_integer() )
            {
                val = std::to_string( v->as_integer()->get() );
            }
            else if ( v->is_floating_point() )
            {
                val = std::to_string( v->as_floating_point()->get() );
            }
            else if ( v->is_boolean() )
            {
                val = v->as_boolean()->get() ? "true" : "false";
            }
            else
            {
                // 日期时间：用 toml 节点的字面量文本（operator ostream
                // 对 date_time 有重载，但 node 基类无——转 cast 后输出）
                std::ostringstream oss;
                if ( v->is_date() )
                {
                    oss << *v->as_date();
                }
                else if ( v->is_time() )
                {
                    oss << *v->as_time();
                }
                else
                {
                    oss << *v->as_date_time();
                }
                val = oss.str();
            }
        }
        else
        {
            de.decode_exception( "not string", nullptr );
        }
        return true;
    }

    bool Get( decoder& de, bool& val, const Extend* ext )
    {
        (void)ext;
        if ( v == nullptr )
        {
            return false;
        }
        if ( v->is_boolean() )
        {
            val = v->as_boolean()->get();
        }
        else if ( v->is_integer() )
        {
            val = v->as_integer()->get() != 0;
        }
        else
        {
            de.decode_exception( "not bool or integer", nullptr );
        }
        return true;
    }

    template <class T>
    typename yy_enable_if<numeric<T>::is_integer, bool>::type
    Get( decoder& de, T& val, const Extend* ext )
    {
        (void)ext;
        if ( v == nullptr )
        {
            return false;
        }
        if ( v->is_integer() )
        {
            val = static_cast<T>( v->as_integer()->get() );
        }
        else if ( v->is_floating_point() )
        {
            // float 截断为整数（与 JsonNode 的 int 分支对齐）
            val = static_cast<T>( v->as_floating_point()->get() );
        }
        else
        {
            de.decode_exception( "not integer", nullptr );
        }
        return true;
    }

    template <class T>
    typename yy_enable_if<numeric<T>::is_float, bool>::type
    Get( decoder& de, T& val, const Extend* ext )
    {
        (void)ext;
        if ( v == nullptr )
        {
            return false;
        }
        if ( v->is_floating_point() )
        {
            val = static_cast<T>( v->as_floating_point()->get() );
        }
        else if ( v->is_integer() )
        {
            // int 提升为 double
            val = static_cast<T>( v->as_integer()->get() );
        }
        else
        {
            de.decode_exception( "not number", nullptr );
        }
        return true;
    }

private:
    const toml::node* v;
};

/************************************************************************
 * @brief   TOML 解码器
 ************************************************************************/
class TomlDecoder
{
public:
    template <class T>
    bool decode( const std::string& str, T& val )
    {
        toml::parse_result doc = toml::parse( str );
        if ( doc.failed() )
        {
            std::ostringstream oss;
            const auto& e = doc.error();
            oss << "toml parse error at line " << e.source().begin.line
                << " column " << e.source().begin.column << ": "
                << e.description();
            throw std::runtime_error( "Parse toml fail. err=" + oss.str() );
        }
        // doc.table() 返回内部根表引用；doc 在本函数作用域内存活，
        // TomlNode 持有的指针安全
        return this->decode( doc.table(), val );
    }

    template <class T>
    bool decode( const toml::table& root, T& val )
    {
        TomlNode node( &root );
        (void)YYDecoder<TomlNode>(
            nullptr, static_cast<const char*>( nullptr ), node )
            .decode( val, nullptr );
        return true;
    }

    template <class T>
    bool decode_file( const std::string& fname, T& val )
    {
        std::string data;
        if ( !Util::readfile( fname, data ) )
        {
            throw std::runtime_error( "read toml file fail. path=" + fname );
        }
        return this->decode( data, val );
    }
};

}  // namespace yypack

#endif  // YY_YYPACK_TOML_DECODER_H
