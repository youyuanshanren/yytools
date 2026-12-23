/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YLibrary 实现：dlopen / LoadLibrary 跨平台封装
 * @file    YLibrary.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - POSIX 走 dlopen/dlsym/dlclose，Windows 走 LoadLibrary/GetProcAddress/
 *   FreeLibrary。
 * - 错误串对齐 dlerror() / GetLastError 格式化。
 ************************************************************************/
#include "yy/YLibrary.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <cstdio>

namespace yy {

/************************************************************************
 * @brief   YLibrary 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 句柄 / 文件名 / 错误串下沉至此，头文件只见 unique_ptr<_pdata>。
 *          _handle 零初始化在此保证（= default 不会零初始化裸指针成员）。
 ************************************************************************/
struct YLibraryData
{
    DELETE_COPY_MOVE( YLibraryData )

    YLibraryData()
        : _handle( nullptr )
    {
    }

    ~YLibraryData() { unload(); }

    void unload()
    {
        if ( _handle == nullptr )
        {
            return;
        }
#ifdef _WIN32
        FreeLibrary( static_cast<HMODULE>( _handle ) );
#else
        dlclose( _handle );
#endif
        _handle = nullptr;
    }

    void* _handle;  ///< dlopen / HMODULE；Windows 下是模块句柄
    std::string _fileName;
    std::string _error;
};

YLibrary::YLibrary()
    : DATA_NEW_UNIQUE( YLibrary )
{
}

YLibrary::~YLibrary() = default;

YLibrary::YLibrary( YLibrary&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YLibraryData>();
}

YLibrary& YLibrary::operator=( YLibrary&& other ) noexcept
{
    if ( this != &other )
    {
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YLibraryData>();
    }
    return *this;
}

bool YLibrary::isLoaded() const
{
    return _pdata->_handle != nullptr;
}

const std::string& YLibrary::errorString() const
{
    return _pdata->_error;
}

const std::string& YLibrary::fileName() const
{
    return _pdata->_fileName;
}

bool YLibrary::load( const std::string& fileName, int loadMode )
{
    unload();
    _pdata->_fileName.clear();
    _pdata->_error.clear();

#ifdef _WIN32
    // Windows：LoadLibraryA（LoadLibraryW 需要宽字符转换，这里统一走 ANSI）
    const HMODULE h = LoadLibraryA( fileName.c_str() );
    if ( h == nullptr )
    {
        char buf[ 256 ] = { 0 };
        std::snprintf( buf,
                       sizeof( buf ),
                       "LoadLibrary failed, error=%lu",
                       GetLastError() );
        _pdata->_error = buf;
        return false;
    }
    _pdata->_handle   = h;
    _pdata->_fileName = fileName;
    (void)loadMode;
    return true;
#else
    // POSIX：RTLD_NOW（loadMode=0）立即解析全部符号；RTLD_LAZY 延迟解析
    const int flags = ( loadMode == 1 ) ? RTLD_LAZY : RTLD_NOW;
    void* h         = dlopen( fileName.c_str(), flags | RTLD_LOCAL );
    if ( h == nullptr )
    {
        // dlerror() 只能调一次：第二次调用会清空错误串返回 nullptr，
        // 直接赋给 std::string 会 SIGSEGV
        const char* err = dlerror();
        _pdata->_error  = err != nullptr ? err : "dlopen failed";
        return false;
    }
    _pdata->_handle   = h;
    _pdata->_fileName = fileName;
    return true;
#endif
}

void YLibrary::unload()
{
    _pdata->unload();
}

void* YLibrary::resolve( const char* symbol ) const
{
    if ( _pdata->_handle == nullptr || symbol == nullptr )
    {
        return nullptr;
    }
#ifdef _WIN32
    return reinterpret_cast<void*>(
        GetProcAddress( static_cast<HMODULE>( _pdata->_handle ), symbol ) );
#else
    return dlsym( _pdata->_handle, symbol );
#endif
}

}  // namespace yy
