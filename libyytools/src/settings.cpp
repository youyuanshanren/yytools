/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   INI 键值持久化实现（解析/序列化 + SaveFile 原子写盘）
 * @file    settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/settings.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

#include "yy/fs.h"
#include "yy/save_file.h"

namespace yy {

namespace {

std::string trim( const std::string& s )
{
    const size_t b = s.find_first_not_of( " \t\r\n" );
    if ( b == std::string::npos )
    {
        return {};
    }
    const size_t e = s.find_last_not_of( " \t\r\n" );
    return s.substr( b, e - b + 1 );
}

std::string toLower( const std::string& s )
{
    std::string out( s );
    for ( auto& c : out )
    {
        c = static_cast<char>( ::tolower( static_cast<unsigned char>( c ) ) );
    }
    return out;
}

bool parseBool( const std::string& value, bool def )
{
    const std::string v = toLower( value );
    if ( v == "true" || v == "1" || v == "yes" || v == "on" || v == "y"
         || v == "t" )
    {
        return true;
    }
    if ( v == "false" || v == "0" || v == "no" || v == "off" || v == "n"
         || v == "f" )
    {
        return false;
    }
    return def;
}

}  // namespace

IniSettings::IniSettings( const std::string& path )
{
    load( path );
}

bool IniSettings::splitKey( const std::string& key,
                            std::string& section,
                            std::string& name )
{
    const size_t pos = key.find( '.' );
    if ( pos == std::string::npos )
    {
        section.clear();
        name = key;
    }
    else
    {
        section = key.substr( 0, pos );
        name    = key.substr( pos + 1 );
    }
    return !name.empty();
}

const std::string* IniSettings::findValue( const std::string& key ) const
{
    std::string section;
    std::string name;
    if ( !splitKey( key, section, name ) )
    {
        return nullptr;
    }
    const auto sit = _data.find( section );
    if ( sit == _data.end() )
    {
        return nullptr;
    }
    const auto kit = sit->second.find( name );
    if ( kit == sit->second.end() )
    {
        return nullptr;
    }
    return &kit->second;
}

bool IniSettings::load( const std::string& path )
{
    _path = path;  // 无论文件是否存在都记录路径，便于后续 save()
    _data.clear();

    fs::file f;
    if ( !f.open( path, 'r' ) )
    {
        return false;  // 文件不存在/打不开：返回空配置
    }
    const std::string content = f.readAll();

    std::string section;
    size_t start = 0;
    while ( start < content.size() )
    {
        const size_t eol = content.find( '\n', start );
        const size_t end = ( eol == std::string::npos ) ? content.size() : eol;
        std::string line = trim( content.substr( start, end - start ) );
        start = ( eol == std::string::npos ) ? content.size() : eol + 1;

        if ( line.empty() )
        {
            continue;
        }
        if ( line[ 0 ] == ';' || line[ 0 ] == '#' )
        {
            continue;  // 注释行：解析时忽略，保存时会丢失（文档化限制）
        }
        if ( line[ 0 ] == '[' )
        {
            const size_t close = line.find( ']' );
            if ( close != std::string::npos )
            {
                section = trim( line.substr( 1, close - 1 ) );
            }
            continue;
        }
        const size_t eq = line.find( '=' );
        if ( eq == std::string::npos )
        {
            continue;
        }
        const std::string key   = trim( line.substr( 0, eq ) );
        const std::string value = trim( line.substr( eq + 1 ) );
        if ( key.empty() )
        {
            continue;
        }
        _data[ section ][ key ] = value;
    }
    return true;
}

std::string IniSettings::buildText() const
{
    std::string text;
    // 默认节（无节头）先输出
    const auto it = _data.find( "" );
    if ( it != _data.end() && !it->second.empty() )
    {
        for ( const auto& kv : it->second )
        {
            text += kv.first + "=" + kv.second + "\n";
        }
        text += "\n";
    }
    // 具名节按字典序输出
    for ( const auto& sec : _data )
    {
        if ( sec.first.empty() || sec.second.empty() )
        {
            continue;
        }
        text += "[" + sec.first + "]\n";
        for ( const auto& kv : sec.second )
        {
            text += kv.first + "=" + kv.second + "\n";
        }
        text += "\n";
    }
    return text;
}

bool IniSettings::save()
{
    if ( _path.empty() )
    {
        return false;
    }
    // 目录不存在时自动创建
    const std::string dir = fs::dirname( _path );
    if ( !dir.empty() && dir != "." && !fs::isDir( dir ) )
    {
        if ( !fs::makeDirs( dir ) )
        {
            return false;
        }
    }
    const std::string text = buildText();

    SaveFile sf;
    if ( !sf.open( _path ) )
    {
        return false;
    }
    if ( !sf.write( text ) )
    {
        return false;  // 析构自动 cancel，目标文件不受影响
    }
    return sf.commit();
}

std::string IniSettings::getString( const std::string& key,
                                    const std::string& default_value ) const
{
    const std::string* v = findValue( key );
    return v != nullptr ? *v : default_value;
}

int64_t IniSettings::getInt( const std::string& key,
                             int64_t default_value ) const
{
    const std::string* v = findValue( key );
    if ( v == nullptr || v->empty() )
    {
        return default_value;
    }
    char* end         = nullptr;
    const long long r = ::strtoll( v->c_str(), &end, 10 );
    if ( end == v->c_str() )
    {
        return default_value;
    }
    while ( *end == ' ' )
    {
        ++end;
    }
    if ( *end != '\0' )
    {
        return default_value;  // 存在未解析完的尾随字符
    }
    return static_cast<int64_t>( r );
}

bool IniSettings::getBool( const std::string& key, bool default_value ) const
{
    const std::string* v = findValue( key );
    if ( v == nullptr )
    {
        return default_value;
    }
    return parseBool( *v, default_value );
}

double IniSettings::getDouble( const std::string& key,
                               double default_value ) const
{
    const std::string* v = findValue( key );
    if ( v == nullptr || v->empty() )
    {
        return default_value;
    }
    char* end      = nullptr;
    const double r = ::strtod( v->c_str(), &end );
    if ( end == v->c_str() )
    {
        return default_value;
    }
    while ( *end == ' ' )
    {
        ++end;
    }
    if ( *end != '\0' )
    {
        return default_value;
    }
    return r;
}

void IniSettings::setString( const std::string& key, const std::string& value )
{
    std::string section;
    std::string name;
    if ( !splitKey( key, section, name ) )
    {
        return;  // 键名为空（如 "section."）：忽略
    }
    _data[ section ][ name ] = value;
}

void IniSettings::setInt( const std::string& key, int64_t value )
{
    setString( key, std::to_string( value ) );
}

void IniSettings::setBool( const std::string& key, bool value )
{
    setString( key, value ? "true" : "false" );
}

void IniSettings::setDouble( const std::string& key, double value )
{
    char buf[ 48 ] = { 0 };
    ::snprintf( buf, sizeof( buf ), "%.17g", value );
    setString( key, buf );
}

bool IniSettings::remove_key( const std::string& key )
{
    std::string section;
    std::string name;
    if ( !splitKey( key, section, name ) )
    {
        return false;
    }
    const auto sit = _data.find( section );
    if ( sit == _data.end() )
    {
        return false;
    }
    const auto kit = sit->second.find( name );
    if ( kit == sit->second.end() )
    {
        return false;
    }
    sit->second.erase( kit );
    if ( sit->second.empty() )
    {
        _data.erase( sit );  // 空节一并移除
    }
    return true;
}

StringList IniSettings::sections() const
{
    StringList out;
    for ( const auto& sec : _data )
    {
        if ( !sec.first.empty() && !sec.second.empty() )
        {
            out.push_back( sec.first );
        }
    }
    return out;
}

bool IniSettings::contains( const std::string& key ) const
{
    return findValue( key ) != nullptr;
}

}  // namespace yy
