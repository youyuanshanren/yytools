/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   若无法完成转换，则抛出 invalid_argument
 * @file    version.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include "yy/YVersion.h"

#include <regex>
#include <sstream>
#include <vector>

#include "yy/YString.h"

namespace yy {

using std::string;
using std::vector;

YVersion::YVersion( int32_t major, int32_t minor )
    : _major( major )
    , _minor( minor )
{
    formatVersion();
}

YVersion::YVersion( int32_t major, int32_t minor, int32_t patch )
    : _type( YFormatType::MAJ_MIN_PAT )
    , _major( major )
    , _minor( minor )
    , _patch( patch )
{
    formatVersion();
}

YVersion::YVersion( int32_t major, int32_t minor, int32_t patch, int32_t build )
    : _type( YFormatType::MAJ_MIN_PAT_BUI )
    , _major( major )
    , _minor( minor )
    , _patch( patch )
    , _build( build )
{
    formatVersion();
}

void YVersion::setVersion( int32_t major, int32_t minor )
{
    _major = major;
    _minor = minor;
    _type  = YFormatType::MAJ_MIN;
    formatVersion();
}

void YVersion::setVersion( int32_t major, int32_t minor, int32_t patch )
{
    _major = major;
    _minor = minor;
    _patch = patch;
    _type  = YFormatType::MAJ_MIN_PAT;
    formatVersion();
}

void YVersion::setVersion( int32_t major,
                           int32_t minor,
                           int32_t patch,
                           int32_t build )
{
    _major = major;
    _minor = minor;
    _patch = patch;
    _build = build;
    _type  = YFormatType::MAJ_MIN_PAT_BUI;
    formatVersion();
}

bool YVersion::setVersion( const string& major,
                           const string& minor,
                           const string& patch )
{
    _type = YFormatType::MAJ_MIN_PAT;
    try
    {
        // 若无法完成转换，则抛出 invalid_argument
        _major = stoi( major );
        _minor = stoi( minor );
        _patch = stoi( patch );
        formatVersion();
        return true;
    }
    catch ( ... )
    {
        reset();
        return false;
    }
}

bool YVersion::setVersion( const string& str_ver )
{
    const std::regex ver_reg( R"(\d+(.\d+){0,4})" );
    std::smatch pieces_match;
    if ( regex_search( str_ver, pieces_match, ver_reg ) )
    {
        string ver = pieces_match[ 0 ].str();
        vector<string> out_vec;
        YString::stringSplitChar( out_vec, ver, '.' );

        // 若无法完成转换，则抛出 invalid_argument
        try
        {
            const auto outsize = out_vec.size();

            if ( out_vec.empty() )
            {
                goto END;
            }

            // 缺段修复：仅含主版本号时（如 "5"），其余段按 0 处理
            if ( outsize == 1 )
            {
                _major   = stoi( out_vec[ 0 ] );
                _minor   = 0;
                _type    = YFormatType::MAJ_MIN;
                _version = ver;
                return true;
            }

            if ( outsize > 1 )
            {
                _major = stoi( out_vec[ 0 ] );
                _minor = stoi( out_vec[ 1 ] );
                _type  = YFormatType::MAJ_MIN;
            }

            if ( outsize > 2 )
            {
                _patch = stoi( out_vec[ 2 ] );
                _type  = YFormatType::MAJ_MIN_PAT;
            }

            if ( outsize > 3 )
            {
                _build = stoi( out_vec[ 3 ] );
                _type  = YFormatType::MAJ_MIN_PAT_BUI;
            }

            _version = ver;
            return true;
        }
        catch ( ... )
        {
            goto END;
        }
    }

END:
    reset();
    return false;
}

bool YVersion::operator>( const YVersion& other ) const
{
    if ( _major != other._major )
    {
        return _major > other._major;
    }

    if ( _minor != other._minor )
    {
        return _minor > other._minor;
    }

    if ( _patch != other._patch )
    {
        return _patch > other._patch;
    }

    return _build > other._build;
}

bool YVersion::operator<( const YVersion& other ) const
{
    return other > *this;
}

bool YVersion::operator==( const YVersion& other ) const
{
    return ( _major == other._major && _minor == other._minor
             && _patch == other._patch && _build == other._build );
}

int YVersion::compare( const YVersion& a, const YVersion& b )
{
    if ( a._major != b._major )
    {
        return a._major < b._major ? -1 : 1;
    }

    if ( a._minor != b._minor )
    {
        return a._minor < b._minor ? -1 : 1;
    }

    if ( a._patch != b._patch )
    {
        return a._patch < b._patch ? -1 : 1;
    }

    if ( a._build != b._build )
    {
        return a._build < b._build ? -1 : 1;
    }

    return 0;
}

int YVersion::compare( const string& a, const string& b )
{
    YVersion va;
    (void)va.setVersion( a );
    YVersion vb;
    (void)vb.setVersion( b );
    return compare( va, vb );
}

bool YVersion::formatVersion()
{
    constexpr uint32_t k_max_len = 128U;
    // C++20 之前
    char buffer[ k_max_len ] = { 0 };
    int len                  = 0;
    switch ( _type )
    {
        case YFormatType::MAJ_MIN :
            len = sprintf( buffer, "%d.%d", _major, _minor );
            break;
        case YFormatType::MAJ_MIN_PAT :
            len = sprintf( buffer, "%d.%d.%d", _major, _minor, _patch );
            break;
        case YFormatType::MAJ_MIN_PAT_BUI :
            len = sprintf(
                buffer, "%d.%d.%d.%d", _major, _minor, _patch, _build );
            break;
        case YFormatType::MAX :
            break;
        default :
            break;
    }

    _version = buffer;
    return len > 0;
}

void YVersion::reset()
{
    _major   = 0;
    _minor   = 0;
    _patch   = 0;
    _build   = 0;
    _type    = YFormatType::MAJ_MIN;
    _version = "0.0";
}
}  // namespace yy
