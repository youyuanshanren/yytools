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

#include "yy/YSaveFile.h"

#include "yy/YDebugLog.h"
#include "yy/YFs.h"
#include "yy/YOs.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <cstdio>
#include <cstring>

namespace yy {

/************************************************************************
 * @brief   YSaveFile 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 目标路径 / 临时路径 / FILE* / 失败标志下沉至此，头文件只见
 *          unique_ptr<_pdata>。析构在这里触发 cancel 语义。
 ************************************************************************/
struct YSaveFileData
{
    DELETE_COPY_MOVE( YSaveFileData )

    YSaveFileData() = default;

    ~YSaveFileData()
    {
        if ( _f != nullptr )
        {
            std::fclose( _f );
            _f = nullptr;
        }
        if ( !_temp.empty() )
        {
            yy::removeFile( _temp );
        }
    }

    std::string _target;
    std::string _temp;
    FILE* _f { nullptr };
    bool _failed { false };
};

YSaveFile::YSaveFile()
    : DATA_NEW_UNIQUE( YSaveFile )
{
}

YSaveFile::~YSaveFile() = default;

bool YSaveFile::open( const std::string& targetPath )
{
    cancel();
    if ( targetPath.empty() )
    {
        return false;
    }
    _pdata->_target = targetPath;
    _pdata->_temp   = _pdata->_target + ".tmp." + std::to_string( YOs::pid() );
    _pdata->_f      = std::fopen( _pdata->_temp.c_str(), "wb" );
    if ( _pdata->_f == nullptr )
    {
        _pdata->_temp.clear();
        _pdata->_target.clear();
        return false;
    }
    return true;
}

bool YSaveFile::write( const void* data, size_t len )
{
    if ( _pdata->_f == nullptr || ( data == nullptr && len > 0 ) )
    {
        return false;
    }
    if ( len == 0 )
    {
        return true;
    }
    if ( std::fwrite( data, 1, len, _pdata->_f ) != len )
    {
        _pdata->_failed = true;
        return false;
    }
    return true;
}

bool YSaveFile::write( const std::string& s )
{
    return write( s.data(), s.size() );
}

bool YSaveFile::commit()
{
    if ( _pdata->_f == nullptr )
    {
        return false;
    }
    if ( _pdata->_failed )
    {
        // 事务已损坏：拒绝提交，保持目标文件原样
        cancel();
        return false;
    }

    bool ok = true;
    if ( std::fflush( _pdata->_f ) != 0 )
    {
        ok = false;
    }
    if ( ok )
    {
#ifdef _WIN32
        ok = ::_commit( ::_fileno( _pdata->_f ) ) == 0;  // 刷到磁盘
#else
        ok = ::fsync( ::fileno( _pdata->_f ) ) == 0;
#endif
    }
    std::fclose( _pdata->_f );
    _pdata->_f = nullptr;

    if ( !ok )
    {
        yy::removeFile( _pdata->_temp );
        _pdata->_temp.clear();
        _pdata->_target.clear();
        return false;
    }

    // 原子替换目标文件
#ifdef _WIN32
    ok = ::MoveFileExA( _pdata->_temp.c_str(),
                        _pdata->_target.c_str(),
                        MOVEFILE_REPLACE_EXISTING )
         != 0;
#else
    ok = ::rename( _pdata->_temp.c_str(), _pdata->_target.c_str() ) == 0;
#endif
    if ( !ok )
    {
        yyError( "save file rename %s -> %s failed",
                 _pdata->_temp.c_str(),
                 _pdata->_target.c_str() );
        yy::removeFile( _pdata->_temp );
    }
    _pdata->_temp.clear();
    _pdata->_target.clear();
    return ok;
}

void YSaveFile::cancel()
{
    if ( _pdata->_f != nullptr )
    {
        std::fclose( _pdata->_f );
        _pdata->_f = nullptr;
    }
    if ( !_pdata->_temp.empty() )
    {
        yy::removeFile( _pdata->_temp );
        _pdata->_temp.clear();
    }
    _pdata->_target.clear();
    _pdata->_failed = false;
}

bool YSaveFile::isOpen() const
{
    return _pdata->_f != nullptr;
}

YSaveFile::operator bool() const
{
    return isOpen();
}

const std::string& YSaveFile::targetPath() const
{
    return _pdata->_target;
}

const std::string& YSaveFile::tempPath() const
{
    return _pdata->_temp;
}

}  // namespace yy
