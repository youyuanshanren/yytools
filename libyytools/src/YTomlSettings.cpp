/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::YTomlSettings 实现：toml++ 非抛式适配
 * @file    toml_settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * toml++ 只在本 TU 内包含；头文件仅前置声明 Impl，消费方 TU 不被
 * 48 万行单头文件拖慢编译。
 ************************************************************************/

#include "yy/YTomlSettings.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include "tomlpp/toml.hpp"
#include "yy/YFs.h"
#include "yy/YSaveFile.h"
#include "yy/YString.h"

namespace yy {

struct YTomlSettingsData
{
    DELETE_COPY_MOVE( YTomlSettingsData )

    YTomlSettingsData() = default;

    explicit YTomlSettingsData( const std::string& path )
        : _path( path )
    {
    }

    toml::table root;
    std::string _path;
};

namespace {

/// 把 "section.key" 拆成 (节名, 键名)；无 '.' 时节名为空（默认节 = 根表）
bool splitKey( const std::string& key, std::string& section, std::string& name )
{
    const auto dot = key.find( '.' );
    if ( dot == std::string::npos )
    {
        section.clear();
        name = key;
    }
    else
    {
        section = key.substr( 0, dot );
        name    = key.substr( dot + 1 );
    }
    return !name.empty();
}

/// 按节名取（或创建）子表；返回该表指针
toml::table* subTable( toml::table& root, const std::string& section )
{
    if ( section.empty() )
    {
        return &root;
    }
    auto node = root[ section ];
    if ( !node.is_table() )
    {
        root.insert_or_assign( section, toml::table {} );
    }
    return root[ section ].as_table();
}

/// 按节名取子表（只读）；不存在返回 nullptr
const toml::table* subTable( const toml::table& root,
                             const std::string& section )
{
    if ( section.empty() )
    {
        return &root;
    }
    const auto node = root.get( section );
    return ( node != nullptr && node->is_table() ) ? node->as_table() : nullptr;
}

/// 从 toml::node 安全转 int64（int 直返 / float 截断 / 其余 0）
bool nodeToInt( const toml::node* n, int64_t& out )
{
    if ( n == nullptr )
    {
        return false;
    }
    if ( n->is_integer() )
    {
        out = n->as_integer()->get();
        return true;
    }
    if ( n->is_floating_point() )
    {
        out = static_cast<int64_t>( n->as_floating_point()->get() );
        return true;
    }
    if ( n->is_string() )
    {
        const std::string s = n->as_string()->get();
        char* end           = nullptr;
        const long long v   = std::strtoll( s.c_str(), &end, 10 );
        if ( end != s.c_str() + s.size() )
        {
            return false;
        }
        out = static_cast<int64_t>( v );
        return true;
    }
    return false;
}

/// 从 toml::node 安全转 double
bool nodeToDouble( const toml::node* n, double& out )
{
    if ( n == nullptr )
    {
        return false;
    }
    if ( n->is_floating_point() )
    {
        out = n->as_floating_point()->get();
        return true;
    }
    if ( n->is_integer() )
    {
        out = static_cast<double>( n->as_integer()->get() );
        return true;
    }
    if ( n->is_string() )
    {
        const std::string s = n->as_string()->get();
        char* end           = nullptr;
        const double v      = std::strtod( s.c_str(), &end );
        if ( end != s.c_str() + s.size() )
        {
            return false;
        }
        out = v;
        return true;
    }
    return false;
}

/// 从 toml::node 安全转 bool（对齐 YIniSettings 的 true 字面量集合）
bool nodeToBool( const toml::node* n, bool& out )
{
    if ( n == nullptr )
    {
        return false;
    }
    if ( n->is_boolean() )
    {
        out = n->as_boolean()->get();
        return true;
    }
    if ( n->is_string() )
    {
        const std::string s         = YString::toLower( n->as_string()->get() );
        static const char* kTrue[]  = { "true", "1", "yes", "on", "y", "t" };
        static const char* kFalse[] = { "false", "0", "no", "off", "n", "f" };
        for ( const char* k : kTrue )
        {
            if ( s == k )
            {
                out = true;
                return true;
            }
        }
        for ( const char* k : kFalse )
        {
            if ( s == k )
            {
                out = false;
                return true;
            }
        }
        return false;
    }
    return false;
}

/// toml::node -> 字符串字面量（string 原样 / 其他类型转十进制文本）
std::string nodeToString( const toml::node* n )
{
    if ( n == nullptr )
    {
        return {};
    }
    if ( n->is_string() )
    {
        return std::string( n->as_string()->get() );
    }
    if ( n->is_integer() )
    {
        return std::to_string( n->as_integer()->get() );
    }
    if ( n->is_floating_point() )
    {
        // 复用 dtoa 的最短往返语义
        char buf[ 32 ];
        const int len = std::snprintf(
            buf, sizeof( buf ), "%.17g", n->as_floating_point()->get() );
        return ( len > 0 ) ? std::string( buf, len ) : std::string();
    }
    if ( n->is_boolean() )
    {
        return n->as_boolean()->get() ? "true" : "false";
    }
    // array / table / date 等不参与 YIniSettings 兼容语义
    return {};
}

}  // namespace

YTomlSettings::YTomlSettings()
    : DATA_NEW_UNIQUE( YTomlSettings )
{
}

YTomlSettings::~YTomlSettings() = default;

YTomlSettings::YTomlSettings( const std::string& path )
    : DATA_INIT_UNIQUE( YTomlSettings, path )
{
    std::string err;
    load( path, &err );
}

bool YTomlSettings::load( const std::string& path, std::string* err )
{
    _pdata->_path = path;
    _pdata->root  = toml::table {};

    std::ifstream in( path );
    if ( !in )
    {
        if ( err != nullptr )
        {
            *err = "cannot open file: " + path;
        }
        return false;
    }
    std::ostringstream oss;
    oss << in.rdbuf();

    auto result = toml::parse( oss.str() );
    if ( result.failed() )
    {
        if ( err != nullptr )
        {
            std::ostringstream e;
            const auto& pe = result.error();
            e << "toml parse error at line " << pe.source().begin.line
              << " column " << pe.source().begin.column << ": "
              << pe.description();
            *err = e.str();
        }
        return false;
    }
    _pdata->root = std::move( result ).table();
    if ( err != nullptr )
    {
        err->clear();
    }
    return true;
}

bool YTomlSettings::save( std::string* err )
{
    if ( _pdata->_path.empty() )
    {
        if ( err != nullptr )
        {
            *err = "no path set";
        }
        return false;
    }
    // 目录不存在自动创建（与 YIniSettings 一致）
    const std::string dir = yy::dirname( _pdata->_path );
    if ( !dir.empty() && dir != "." && !yy::isDir( dir ) )
    {
        if ( !yy::makeDirs( dir ) )
        {
            if ( err != nullptr )
            {
                *err = "cannot create directory: " + dir;
            }
            return false;
        }
    }

    std::ostringstream oss;
    oss << _pdata->root;
    const std::string text = oss.str();

    YSaveFile sf;
    if ( !sf.open( _pdata->_path ) )
    {
        if ( err != nullptr )
        {
            *err = "cannot open temp file for: " + _pdata->_path;
        }
        return false;
    }
    if ( !sf.write( text ) )
    {
        if ( err != nullptr )
        {
            *err = "write failed: " + _pdata->_path;
        }
        return false;  // 析构自动 cancel，目标文件不受影响
    }
    if ( !sf.commit() )
    {
        if ( err != nullptr )
        {
            *err = "commit failed: " + _pdata->_path;
        }
        return false;
    }
    if ( err != nullptr )
    {
        err->clear();
    }
    return true;
}

std::string YTomlSettings::getString( const std::string& key,
                                      const std::string& default_value ) const
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return default_value;
    }
    const toml::table* t = subTable( _pdata->root, section );
    if ( t == nullptr )
    {
        return default_value;
    }
    const toml::node* n = t->get( name );
    if ( n == nullptr )
    {
        return default_value;
    }
    return nodeToString( n );
}

int64_t YTomlSettings::getInt( const std::string& key,
                               int64_t default_value ) const
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return default_value;
    }
    const toml::table* t = subTable( _pdata->root, section );
    if ( t == nullptr )
    {
        return default_value;
    }
    int64_t out = default_value;
    return nodeToInt( t->get( name ), out ) ? out : default_value;
}

bool YTomlSettings::getBool( const std::string& key, bool default_value ) const
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return default_value;
    }
    const toml::table* t = subTable( _pdata->root, section );
    if ( t == nullptr )
    {
        return default_value;
    }
    bool out = default_value;
    return nodeToBool( t->get( name ), out ) ? out : default_value;
}

double YTomlSettings::getDouble( const std::string& key,
                                 double default_value ) const
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return default_value;
    }
    const toml::table* t = subTable( _pdata->root, section );
    if ( t == nullptr )
    {
        return default_value;
    }
    double out = default_value;
    return nodeToDouble( t->get( name ), out ) ? out : default_value;
}

void YTomlSettings::setString( const std::string& key,
                               const std::string& value )
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return;
    }
    toml::table* t = subTable( _pdata->root, section );
    t->insert_or_assign( name, value );
}

void YTomlSettings::setInt( const std::string& key, int64_t value )
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return;
    }
    toml::table* t = subTable( _pdata->root, section );
    t->insert_or_assign( name, static_cast<int64_t>( value ) );
}

void YTomlSettings::setBool( const std::string& key, bool value )
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return;
    }
    toml::table* t = subTable( _pdata->root, section );
    t->insert_or_assign( name, value );
}

void YTomlSettings::setDouble( const std::string& key, double value )
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return;
    }
    toml::table* t = subTable( _pdata->root, section );
    t->insert_or_assign( name, value );
}

bool YTomlSettings::remove_key( const std::string& key )
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return false;
    }
    toml::table* t = subTable( _pdata->root, section );
    if ( t == nullptr || t->get( name ) == nullptr )
    {
        return false;
    }
    t->erase( name );
    // 节空则从父表移除（默认节无根父表，跳过）
    if ( !section.empty() && t->empty() )
    {
        _pdata->root.erase( section );
    }
    return true;
}

bool YTomlSettings::contains( const std::string& key ) const
{
    std::string section, name;
    if ( !splitKey( key, section, name ) )
    {
        return false;
    }
    const toml::table* t = subTable( _pdata->root, section );
    return t != nullptr && t->get( name ) != nullptr;
}

void YTomlSettings::clear()
{
    _pdata->root = toml::table {};
}

const std::string& YTomlSettings::path() const
{
    return _pdata->_path;
}

}  // namespace yy
