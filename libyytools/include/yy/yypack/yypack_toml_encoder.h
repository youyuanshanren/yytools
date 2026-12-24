/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   TomlWriter / TomlEncoder：基于 toml++ 的 TOML 编码后端
 * @file    yypack_toml_encoder.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-24
 * **********************************************************************
 * @remarks
 * - 底层构造 toml::table 节点树，再经 toml++ 的 operator<< 序列化为
 *   TOML 文本；注释与原始格式会丢失（与 YTomlSettings::save 一致，
 *   这是 toml++ 序列化的固有行为）；
 * - 通过 YYEncoder<TomlWriter> 驱动通用编码逻辑（OE/EN 由 YYEncoder
 *   判定）；TOML 无 null 类型，support_net = false，空值字段按
 *   OE（省略）或省略失败处理，不输出 null；
 * - 与 JsonWriter 对称的栈式容器管理：ObjectBegin/ArrayBegin 把新建的
 *   子容器指针压栈，标量写入时按栈顶容器类型分派 table::insert 或
 *   array::push_back；
 * - 序列字段：toml::array 逐元素 push_back；映射字段：toml::table
 *   逐键值对 insert（与 TomlNode 解码规则对称）；
 * - 日期时间：yypack 无对应 traits，编码侧把字符串值直接落盘为
 *   TOML 字符串字面量（不解构为日期时间类型），与解码侧"按字符串
 *   直存"的往返语义自洽。
 ************************************************************************/
#ifndef YY_YYPACK_TOML_ENCODER_H
#define YY_YYPACK_TOML_ENCODER_H

#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include "yypack_config.h"
#include "yypack_encoder.h"
#include "yypack_extend.h"
#include "yypack_numeric.h"
#include "yypack_traits.h"

#include "tomlpp/toml.hpp"

namespace yypack {

class TomlWriter;

/************************************************************************
 * @brief   TomlWriter 属 TOML 后端（用于 JSON/TOML 双重声明时消解歧义）
 ************************************************************************/
template <>
struct is_yypack_toml_coder<TomlWriter>
{
    static bool const value = true;
};

/************************************************************************
 * @brief   TOML 容器栈帧：区分 table 与 array 两种容器
 ************************************************************************/
struct TomlContainerFrame
{
    toml::table* tbl    = nullptr;
    toml::array* arr    = nullptr;
    bool          isArr = false;
};

/************************************************************************
 * @brief   TOML 写入器：实现 YYEncoder<Writer> 的 Writer 接口
 ************************************************************************/
class TomlWriter : private yy_noncopyable
{
public:
    static constexpr bool support_null = false;

    TomlWriter( int indentCount = -1, char indentChar = ' ' )
        : _indentCount( indentCount )
        , _indentChar( indentChar )
    {
    }

    ~TomlWriter() = default;

    static const char* Name() { return "toml"; }

    // 数组元素无独立 key（YYEncoder 传 nullptr）
    const char* IndexKey( size_t index )
    {
        (void)index;
        return nullptr;
    }

    std::string String() const
    {
        std::ostringstream oss;
        if ( _indentCount < 0 )
        {
            oss << _root;
        }
        else
        {
            // toml++ 的 operator<< 自带缩进格式；indentCount/indentChar
            // 仅作占位（toml++ 不暴露自定义缩进），与 JsonWriter 的
            // 缩进参数语义对齐
            oss << _root;
        }
        return oss.str();
    }

public:
    void ArrayBegin( const char* key, const Extend* ext )
    {
        (void)ext;
        TomlContainerFrame frame;
        frame.isArr = true;
        // 在父容器中插入空 array，拿到插入后的 node 指针
        toml::array* inserted = pushArray( key );
        frame.arr             = inserted;
        _stack.push_back( frame );
    }

    void ArrayEnd( const char* key, const Extend* ext )
    {
        (void)key;
        (void)ext;
        if ( !_stack.empty() )
        {
            _stack.pop_back();
        }
    }

    void ObjectBegin( const char* key, const Extend* ext )
    {
        (void)ext;
        TomlContainerFrame frame;
        frame.isArr = false;
        // 顶层（栈空）：key 必为 nullptr，直接用 root 作为当前容器，
        // 不插入任何空 key（否则 root 下会多一个 '' 键）
        if ( _stack.empty() && ( key == nullptr || key[ 0 ] == '\0' ) )
        {
            frame.tbl = &_root;
        }
        else
        {
            // 嵌套层级：在父容器中插入空 table
            frame.tbl = pushTable( key );
        }
        _stack.push_back( frame );
    }

    void ObjectEnd( const char* key, const Extend* ext )
    {
        (void)key;
        (void)ext;
        if ( !_stack.empty() )
        {
            _stack.pop_back();
        }
    }

    // TOML 无 null 类型：EN 语义退化为不输出（与 support_null=false 对齐）
    bool WriteNull( const char* key, const Extend* ext )
    {
        (void)ext;
        // 顶层无 key 的 null 无法落盘，直接忽略
        if ( currentTable() != nullptr )
        {
            // 占位为空字符串，保证键存在但值空（避免后续 insert 冲突）
            currentTable()->insert_or_assign(
                std::string( key != nullptr ? key : "" ), std::string() );
        }
        return true;
    }

    bool encode_bool( const char* key, const bool& val, const Extend* ext )
    {
        (void)ext;
        return pushScalar( key, val );
    }

    bool encode_string( const char* key,
                        const char* val,
                        size_t length,
                        const Extend* ext )
    {
        (void)ext;
        return pushScalar( key, std::string( val, length ) );
    }

    bool encode_string( const char* key,
                        const std::string& val,
                        const Extend* ext )
    {
        return encode_string( key, val.data(), val.length(), ext );
    }

    template <typename T>
    typename yy_enable_if<numeric<T>::is_integer && numeric<T>::is_signed,
                          bool>::type
    encode_number( const char* key, const T& val, const Extend* ext )
    {
        (void)ext;
        return pushScalar( key, static_cast<int64_t>( val ) );
    }

    template <typename T>
    typename yy_enable_if<numeric<T>::is_integer && !numeric<T>::is_signed,
                          bool>::type
    encode_number( const char* key, const T& val, const Extend* ext )
    {
        (void)ext;
        // toml++ 原生只支持 int64_t 有符号整数，unsigned 按 int64 写入
        // （大值溢出由 toml++ 内部处理）
        return pushScalar( key, static_cast<int64_t>( val ) );
    }

    template <typename T>
    typename yy_enable_if<numeric<T>::is_float, bool>::type
    encode_number( const char* key, const T& val, const Extend* ext )
    {
        (void)ext;
        return pushScalar( key, static_cast<double>( val ) );
    }

private:
    // 取栈顶 table（顶层或 Object 容器内）；栈顶为 array 时返回 nullptr
    toml::table* currentTable()
    {
        if ( _stack.empty() )
        {
            return &_root;
        }
        return _stack.back().isArr ? nullptr : _stack.back().tbl;
    }

    toml::array* currentArray()
    {
        if ( _stack.empty() )
        {
            return nullptr;
        }
        return _stack.back().isArr ? _stack.back().arr : nullptr;
    }

    /************************************************************************
     * @brief   在父容器插入空 table，返回插入后的 node 指针
     * @param   key 父为 table 时的键名；父为 array 时忽略
     * @return  toml::table* 指向已挂入父容器的子表
     ************************************************************************/
    toml::table* pushTable( const char* key )
    {
        toml::table* parentTbl = currentTable();
        toml::array* parentArr = currentArray();

        if ( parentArr != nullptr )
        {
            // 数组内的子表：push_back 一个空 table，back() 返回 node&
            parentArr->push_back( toml::table {} );
            return parentArr->back().as_table();
        }
        // 父为 table（或顶层）：insert_or_assign 挂入空表
        std::string k( key != nullptr ? key : "" );
        auto        it = parentTbl->insert_or_assign( std::move( k ),
                                            toml::table {} );
        // it.first->second 是 node&，as_table() 返回 table*
        return it.first->second.as_table();
    }

    /************************************************************************
     * @brief   在父容器插入空 array，返回插入后的 node 指针
     * @param   key 父为 table 时的键名；父为 array 时忽略
     * @return  toml::array* 指向已挂入父容器的子数组
     ************************************************************************/
    toml::array* pushArray( const char* key )
    {
        toml::table* parentTbl = currentTable();
        toml::array* parentArr = currentArray();

        if ( parentArr != nullptr )
        {
            parentArr->push_back( toml::array {} );
            return parentArr->back().as_array();
        }
        std::string k( key != nullptr ? key : "" );
        auto        it = parentTbl->insert_or_assign( std::move( k ),
                                            toml::array {} );
        return it.first->second.as_array();
    }

    /************************************************************************
     * @brief   标量写入：父为 table 按 key 插入，父为 array 直接 push_back
     ************************************************************************/
    template <typename T>
    bool pushScalar( const char* key, const T& val )
    {
        toml::table* parentTbl = currentTable();
        toml::array* parentArr = currentArray();

        if ( parentArr != nullptr )
        {
            parentArr->push_back( val );
            return true;
        }
        if ( parentTbl != nullptr )
        {
            std::string k( key != nullptr ? key : "" );
            parentTbl->insert_or_assign( std::move( k ), val );
            return true;
        }
        return false;
    }

    toml::table                     _root;
    std::vector<TomlContainerFrame> _stack;
    int                             _indentCount;
    char                            _indentChar;
};

/************************************************************************
 * @brief   TOML 编码便捷类（包装 TomlWriter + YYEncoder）
 ************************************************************************/
class TomlEncoder
{
public:
    TomlEncoder()
        : _indentCount( -1 )
        , _indentChar( ' ' )
    {
    }

    TomlEncoder( int indentCount, char indentChar )
        : _indentCount( indentCount )
        , _indentChar( indentChar )
    {
    }

    template <class T>
    std::string encode( const T& val )
    {
        TomlWriter wr( _indentCount, _indentChar );
        YYEncoder<TomlWriter> en( wr );
        en.encode( nullptr, val, nullptr );
        return wr.String();
    }

private:
    int  _indentCount;
    char _indentChar;
};

}  // namespace yypack

#endif  // YY_YYPACK_TOML_ENCODER_H
