/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   原子事务写入实现（fflush+fsync+close+原子 rename）
 * @file    save_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks POSIX: rename() 原子覆盖；Windows: MoveFileEx +
 *          MOVEFILE_REPLACE_EXISTING
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/save_file.h"

#include "yy/debug_log.h"
#include "yy/fs.h"
#include "yy/os.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <cstdio>
#include <cstring>

namespace yy {

SaveFile::~SaveFile()
{
    cancel();
}

bool SaveFile::open( const std::string& targetPath )
{
    cancel();
    if ( targetPath.empty() )
    {
        return false;
    }
    _target = targetPath;
    _temp   = _target + ".tmp." + std::to_string( os::pid() );
    _f      = std::fopen( _temp.c_str(), "wb" );
    if ( _f == nullptr )
    {
        _temp.clear();
        _target.clear();
        return false;
    }
    return true;
}

bool SaveFile::write( const void* data, size_t len )
{
    if ( _f == nullptr || ( data == nullptr && len > 0 ) )
    {
        return false;
    }
    if ( len == 0 )
    {
        return true;
    }
    if ( std::fwrite( data, 1, len, _f ) != len )
    {
        _failed = true;
        return false;
    }
    return true;
}

bool SaveFile::write( const std::string& s )
{
    return write( s.data(), s.size() );
}

bool SaveFile::commit()
{
    if ( _f == nullptr )
    {
        return false;
    }
    if ( _failed )
    {
        // 事务已损坏：拒绝提交，保持目标文件原样
        cancel();
        return false;
    }

    bool ok = true;
    if ( std::fflush( _f ) != 0 )
    {
        ok = false;
    }
    if ( ok )
    {
#ifdef _WIN32
        ok = ::_commit( ::_fileno( _f ) ) == 0;  // 刷到磁盘
#else
        ok = ::fsync( ::fileno( _f ) ) == 0;
#endif
    }
    std::fclose( _f );
    _f = nullptr;

    if ( !ok )
    {
        fs::removeFile( _temp );
        _temp.clear();
        _target.clear();
        return false;
    }

    // 原子替换目标文件
#ifdef _WIN32
    ok = ::MoveFileExA(
             _temp.c_str(), _target.c_str(), MOVEFILE_REPLACE_EXISTING )
         != 0;
#else
    ok = ::rename( _temp.c_str(), _target.c_str() ) == 0;
#endif
    if ( !ok )
    {
        yyError( "save file rename %s -> %s failed",
                 _temp.c_str(),
                 _target.c_str() );
        fs::removeFile( _temp );
    }
    _temp.clear();
    _target.clear();
    return ok;
}

void SaveFile::cancel()
{
    if ( _f != nullptr )
    {
        std::fclose( _f );
        _f = nullptr;
    }
    if ( !_temp.empty() )
    {
        fs::removeFile( _temp );
        _temp.clear();
    }
    _target.clear();
    _failed = false;
}

}  // namespace yy
