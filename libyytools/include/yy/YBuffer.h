/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   内存 IO 设备：对 YByteArray 的读写视图
 *          open / read / write / seek / atEnd + RAII 守卫。
 * @file    YBuffer.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - 纯头文件实现；读写都作用于内部 YByteArray（COW，写时复制）。
 * - 与 yy::DataStream（yypack_data_stream.h）的分工：DataStream 是
 *   「带字节序 + 版本」的流式序列化；YBuffer 是「内存块 IO 视图」，
 *   面向裸字节读写。
 * - 用法：
 *   yy::YByteArray arr = "hello";
 *   yy::YBuffer buf( arr );
 *   buf.open( yy::YBuffer::ReadOnly );
 *   char c; buf.read( &c, 1 );
 ************************************************************************/
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

#include "yy/YByteArray.h"
#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   内存 IO 设备
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - 不可拷贝（内部持有 YByteArray），可移动。
 * - open() 前读写调用全部失败；open() 后可用。
 ************************************************************************/
class YBuffer
{
    DELETE_COPY( YBuffer )

public:
    /************************************************************************
     * @brief   打开模式
     **********************************************************************/
    enum OpenMode
    {
        NotOpen   = 0,                    ///< 未打开
        ReadOnly  = 1,                    ///< 只读
        WriteOnly = 2,                    ///< 只写（清空后重写）
        ReadWrite = ReadOnly | WriteOnly  ///< 读写
    };

    /************************************************************************
     * @brief   构造（未打开）
     * @param   array 绑定的字节数组（默认空）
     **********************************************************************/
    explicit YBuffer( YByteArray array = YByteArray() )
        : _data( std::move( array ) )
        , _mode( NotOpen )
        , _pos( 0 )
    {
    }

    /************************************************************************
     * @brief   移动构造
     * @param   other 被移动对象
     **********************************************************************/
    YBuffer( YBuffer&& other ) noexcept = default;

    /************************************************************************
     * @brief   移动赋值
     * @param   other 被移动对象
     * @return  YBuffer&
     **********************************************************************/
    YBuffer& operator=( YBuffer&& other ) noexcept = default;

    /************************************************************************
     * @brief   析构
     **********************************************************************/
    ~YBuffer() = default;

    /************************************************************************
     * @brief   打开
     * @param   mode 打开模式
     * @return  true 成功
     * @remarks 只能打开一次；要重新打开先 close()
     **********************************************************************/
    bool open( OpenMode mode )
    {
        if ( _mode != NotOpen )
        {
            return false;
        }
        _mode = mode;
        if ( ( mode & WriteOnly ) != 0 && ( mode & ReadOnly ) == 0 )
        {
            // WriteOnly：定位到末尾追加语义由调用方 seek 控制，
            // 这里保持写指针在 0（WriteOnly 语义：截断重写）
            _pos = 0;
        }
        return true;
    }

    /************************************************************************
     * @brief   关闭
     * @remarks 幂等
     **********************************************************************/
    void close() { _mode = NotOpen; }

    /************************************************************************
     * @brief   是否已打开
     * @return  bool
     **********************************************************************/
    bool isOpen() const { return _mode != NotOpen; }

    /************************************************************************
     * @brief   当前读写位置
     * @return  int64_t；未打开返回 -1
     **********************************************************************/
    int64_t pos() const { return isOpen() ? _pos : -1; }

    /************************************************************************
     * @brief   内容总大小
     * @return  int64_t
     **********************************************************************/
    int64_t size() const { return static_cast<int64_t>( _data.size() ); }

    /************************************************************************
     * @brief   移动读写位置
     * @param   offset 相对 whence 的偏移
     * @param   whence 0=从头部 1=从当前 2=从末尾
     * @return  true 成功；false 未打开或参数非法
     **********************************************************************/
    bool seek( int64_t offset, int whence = 0 )
    {
        if ( !isOpen() )
        {
            return false;
        }
        int64_t base = 0;
        if ( whence == 0 )
        {
            base = 0;
        }
        else if ( whence == 1 )
        {
            base = _pos;
        }
        else if ( whence == 2 )
        {
            base = size();
        }
        else
        {
            return false;
        }
        int64_t p = base + offset;
        if ( p < 0 )
        {
            return false;
        }
        _pos = p;
        return true;
    }

    /************************************************************************
     * @brief   是否到达末尾
     * @return  bool；未打开返回 true
     **********************************************************************/
    bool atEnd() const { return !isOpen() || _pos >= size(); }

    /************************************************************************
     * @brief   读取数据
     * @param   data    接收缓冲区
     * @param   maxSize 最多读取字节数
     * @return  size_t 实际读取字节数（0 表示 EOF 或失败）
     * @remarks 只读模式可用
     **********************************************************************/
    size_t read( void* data, size_t maxSize )
    {
        if ( !isOpen() || ( _mode & ReadOnly ) == 0 || data == nullptr
             || maxSize == 0 )
        {
            return 0;
        }
        const size_t avail =
            static_cast<size_t>( _pos >= size() ? 0 : size() - _pos );
        const size_t n = avail < maxSize ? avail : maxSize;
        if ( n > 0 )
        {
            std::memcpy( data, _data.constData() + _pos, n );
            _pos += static_cast<int64_t>( n );
        }
        return n;
    }

    /************************************************************************
     * @brief   读取剩余全部内容
     * @return  YByteArray 从当前位置到末尾的内容
     **********************************************************************/
    YByteArray readAll()
    {
        if ( !isOpen() || ( _mode & ReadOnly ) == 0 || _pos >= size() )
        {
            return YByteArray();
        }
        const int64_t start  = _pos;
        const YByteArray out = _data.mid( static_cast<size_t>( start ) );
        _pos                 = size();
        return out;
    }

    /************************************************************************
     * @brief   读取一行（以 '\n' 分隔，去掉行尾 '\n' 与 '\r'）
     * @return  YByteArray 一行内容；EOF 且无内容返回空数组
     * @remarks 只读模式可用
     **********************************************************************/
    YByteArray readLine()
    {
        if ( !isOpen() || ( _mode & ReadOnly ) == 0 )
        {
            return YByteArray();
        }
        const char* base   = _data.constData();
        const size_t total = _data.size();
        const size_t start = static_cast<size_t>( _pos );
        if ( start > total )
        {
            return YByteArray();
        }
        size_t i = start;
        for ( ; i < total; ++i )
        {
            if ( base[ i ] == '\n' )
            {
                break;
            }
        }
        // 切片含行尾 '\n'，随后统一 chop，避免误删内容字节
        const size_t end = i < total ? i + 1 : total;
        YByteArray out( base + start, end - start );
        if ( i < total )
        {
            out.chop();  // 去 '\n'
            if ( !out.isEmpty() && out.at( out.size() - 1 ) == '\r' )
            {
                out.chop();  // 去 '\r'
            }
        }
        _pos = static_cast<int64_t>( end );
        return out;
    }

    /************************************************************************
     * @brief   写入数据
     * @param   data 数据指针
     * @param   size 字节数
     * @return  bool 全部写入成功
     * @remarks 写模式下自动扩容；读模式返回 false
     **********************************************************************/
    bool write( const void* data, size_t n )
    {
        if ( !isOpen() || ( _mode & WriteOnly ) == 0 || data == nullptr )
        {
            return false;
        }
        if ( n == 0 )
        {
            return true;
        }
        // 定位在末尾追加（写模式默认语义）
        if ( _pos > static_cast<int64_t>( _data.size() ) )
        {
            _pos = size();
        }
        const size_t start = static_cast<size_t>( _pos );
        if ( start + n > _data.size() )
        {
            _data.resize( start + n );
        }
        std::memcpy( _data.data() + start, data, n );
        _pos = static_cast<int64_t>( start + n );
        return true;
    }

    /************************************************************************
     * @brief   写入 C 字符串（不含结尾 '\0'）
     * @param   str 字符串
     * @return  bool
     **********************************************************************/
    bool write( const char* str )
    {
        if ( str == nullptr )
        {
            return false;
        }
        return write( str, std::strlen( str ) );
    }

    /************************************************************************
     * @brief   写入一行（自动追加 '\n'）
     * @param   str 字符串（不含换行符）
     * @return  bool
     **********************************************************************/
    bool writeLine( const char* str )
    {
        if ( !write( str ) )
        {
            return false;
        }
        return write( "\n", 1 );
    }

    /************************************************************************
     * @brief   获取内部字节数组（读写视图）
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& buffer() { return _data; }

    /************************************************************************
     * @brief   获取内部字节数组（const 视图）
     * @return  const YByteArray&
     **********************************************************************/
    const YByteArray& buffer() const { return _data; }

    /************************************************************************
     * @brief   当前打开模式
     * @return  OpenMode
     **********************************************************************/
    OpenMode openMode() const { return _mode; }

private:
    YByteArray _data;  // 内部字节数组
    OpenMode _mode;    // 打开模式
    int64_t _pos;      // 读写位置
};

}  // namespace yy
