/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   字节数组类：COW 隐式共享
 *          隐式共享 + 写时复制，拷贝廉价。
 * @file    YByteArray.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - COW 基座：YSharedDataPointer<Buffer>，拷贝 = 共享缓冲，写时复制。
 * - data() 非const版本会 detach；constData() 不复制。
 * - 所有索引越界行为：at/operator[] 非const 越界抛 std::out_of_range，
 *   const 版本越界返回 '\0'（返回空字符，不抛异常）。
 * - 二进制语义：不做任何编码转换。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "yy/YSharedDataPointer.h"

namespace yy {

/************************************************************************
 * @brief   字节数组（隐式共享）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * 用法：
 *   yy::YByteArray a = "hello";
 *   yy::YByteArray b = a;        // 共享，廉价
 *   b.append( " world" );        // 写时复制，a 不变
 ************************************************************************/
class YByteArray
{
public:
    /************************************************************************
     * @brief   内部缓冲（COW 数据体）
     * @date    2026-12-23
     * @remarks 仅供 YByteArray 内部使用；用户不要直接构造
     ************************************************************************/
    struct Buffer
    {
        std::vector<char> bytes;

        Buffer() = default;

        explicit Buffer( std::vector<char> b )
            : bytes( std::move( b ) )
        {
        }
    };

    /************************************************************************
     * @brief   构造空字节数组
     * @remarks 内部缓冲恒非空（空 vector），保证 constData/data 等
     *          接口无需判空
     **********************************************************************/
    YByteArray()
        : _data( std::make_shared<Buffer>() )
    {
    }

    /************************************************************************
     * @brief   从 C 字符串构造（不含结尾 '\0'）
     * @param   str C 字符串
     **********************************************************************/
    YByteArray( const char* str )
    {
        if ( str != nullptr )
        {
            _data = std::make_shared<Buffer>(
                std::vector<char>( str, str + std::strlen( str ) ) );
        }
    }

    /************************************************************************
     * @brief   从 std::string 构造
     * @param   str 字符串
     **********************************************************************/
    YByteArray( const std::string& str )
        : _data( std::make_shared<Buffer>(
              std::vector<char>( str.begin(), str.end() ) ) )
    {
    }

    /************************************************************************
     * @brief   从 (指针, 长度) 构造
     * @param   data 数据指针
     * @param   size 字节数
     **********************************************************************/
    YByteArray( const char* data, size_t size )
        : _data( std::make_shared<Buffer>(
              std::vector<char>( data, data + size ) ) )
    {
    }

    /************************************************************************
     * @brief   拷贝构造：共享缓冲（COW）
     * @param   other 另一个字节数组
     **********************************************************************/
    YByteArray( const YByteArray& other ) = default;

    /************************************************************************
     * @brief   移动构造：转移缓冲所有权
     * @param   other 被移动对象
     **********************************************************************/
    YByteArray( YByteArray&& other ) noexcept = default;

    /************************************************************************
     * @brief   拷贝赋值：共享缓冲（COW）
     * @param   other 另一个字节数组
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& operator=( const YByteArray& other ) = default;

    /************************************************************************
     * @brief   移动赋值：转移缓冲所有权
     * @param   other 被移动对象
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& operator=( YByteArray&& other ) noexcept = default;

    /************************************************************************
     * @brief   字节数
     * @return  size_t
     **********************************************************************/
    size_t size() const { return _data->bytes.size(); }

    /************************************************************************
     * @brief   是否为空
     * @return  bool
     **********************************************************************/
    bool isEmpty() const { return _data->bytes.empty(); }

    /************************************************************************
     * @brief   清空（保留共享语义：共享时触发复制）
     **********************************************************************/
    void clear()
    {
        detach();
        _data->bytes.clear();
    }

    /************************************************************************
     * @brief   修改大小（增长部分填 0，缩小截断）
     * @param   size 新大小
     **********************************************************************/
    void resize( size_t size )
    {
        detach();
        _data->bytes.resize( size, 0 );
    }

    /************************************************************************
     * @brief   用单字节填充整个数组（先 resize）
     * @param   ch       填充字节
     * @param   size     新大小（默认保持当前大小）
     **********************************************************************/
    void fill( char ch, size_t size = size_t( -1 ) )
    {
        resize( size == size_t( -1 ) ? this->size() : size );
        detach();
        std::memset( _data->bytes.data(), ch, _data->bytes.size() );
    }

    /************************************************************************
     * @brief   追加 C 字符串（不含结尾 '\0'）
     * @param   str 字符串
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& append( const char* str )
    {
        if ( str == nullptr )
        {
            return *this;
        }
        return append( str, std::strlen( str ) );
    }

    /************************************************************************
     * @brief   追加 (指针, 长度)
     * @param   data 数据
     * @param   size 长度
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& append( const char* data, size_t size )
    {
        if ( size == 0 )
        {
            return *this;
        }
        detach();
        _data->bytes.insert( _data->bytes.end(), data, data + size );
        return *this;
    }

    /************************************************************************
     * @brief   追加另一个字节数组
     * @param   other 字节数组
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& append( const YByteArray& other )
    {
        return append( other.constData(), other.size() );
    }

    /************************************************************************
     * @brief   追加单字节
     * @param   ch 字节
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& append( char ch ) { return append( &ch, 1 ); }

    /************************************************************************
     * @brief   前置追加（在数组头部插入）
     * @param   str C 字符串
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& prepend( const char* str )
    {
        const size_t len = str != nullptr ? std::strlen( str ) : 0;
        if ( len == 0 )
        {
            return *this;
        }
        detach();
        _data->bytes.insert( _data->bytes.begin(), str, str + len );
        return *this;
    }

    /************************************************************************
     * @brief   读取第 i 字节（const 版，越界返回 '\0'）
     * @param   i 索引
     * @return  char
     **********************************************************************/
    char at( size_t i ) const
    {
        return i < _data->bytes.size() ? _data->bytes[ i ] : '\0';
    }

    /************************************************************************
     * @brief   索引访问（const 版，越界返回 '\0'）
     * @param   i 索引
     * @return  char
     **********************************************************************/
    char operator[]( size_t i ) const { return at( i ); }

    /************************************************************************
     * @brief   索引访问（非 const 版，写时复制后返回引用）
     * @param   i 索引
     * @return  char&
     **********************************************************************
     * @remarks 越界抛 std::out_of_range
     ************************************************************************/
    char& operator[]( size_t i )
    {
        detach();
        if ( i >= _data->bytes.size() )
        {
            throw std::out_of_range( "YByteArray index out of range" );
        }
        return _data->bytes[ i ];
    }

    /************************************************************************
     * @brief   只读数据指针（不以 '\0' 结尾，用 size() 取长度）
     * @return  const char*
     **********************************************************************/
    const char* constData() const
    {
        return _data->bytes.empty() ? "" : _data->bytes.data();
    }

    /************************************************************************
     * @brief   可写数据指针（写时复制）
     * @return  char*
     * @remarks 需要长期持有请先拷贝；返回值在下次修改后失效
     **********************************************************************/
    char* data()
    {
        detach();
        if ( _data->bytes.empty() )
        {
            static char empty = '\0';
            return &empty;
        }
        return _data->bytes.data();
    }

    /************************************************************************
     * @brief   查找子串首次出现位置
     * @param   str 子串
     * @param   from 起始位置
     * @return  size_t 位置；未找到返回 size_t(-1)
     **********************************************************************/
    size_t indexOf( const char* str, size_t from = 0 ) const
    {
        if ( str == nullptr || str[ 0 ] == '\0' )
        {
            return from <= size() ? from : size_t( -1 );
        }
        const size_t len = std::strlen( str );
        if ( from + len > size() )
        {
            return size_t( -1 );
        }
        for ( size_t i = from; i + len <= size(); ++i )
        {
            if ( std::memcmp( _data->bytes.data() + i, str, len ) == 0 )
            {
                return i;
            }
        }
        return size_t( -1 );
    }

    /************************************************************************
     * @brief   查找单字节首次出现位置
     * @param   ch 字节
     * @param   from 起始位置
     * @return  size_t 位置；未找到返回 size_t(-1)
     **********************************************************************/
    size_t indexOf( char ch, size_t from = 0 ) const
    {
        if ( from >= size() )
        {
            return size_t( -1 );
        }
        const char* p = static_cast<const char*>(
            std::memchr( _data->bytes.data() + from, ch, size() - from ) );
        return p != nullptr ? static_cast<size_t>( p - _data->bytes.data() )
                            : size_t( -1 );
    }

    /************************************************************************
     * @brief   是否包含子串
     * @param   str 子串
     * @return  bool
     **********************************************************************/
    bool contains( const char* str ) const
    {
        return indexOf( str ) != size_t( -1 );
    }

    /************************************************************************
     * @brief   是否包含单字节
     * @param   ch 字节
     * @return  bool
     **********************************************************************/
    bool contains( char ch ) const { return indexOf( ch ) != size_t( -1 ); }

    /************************************************************************
     * @brief   是否以指定前缀开头
     * @param   str 前缀
     * @return  bool
     **********************************************************************/
    bool startsWith( const char* str ) const
    {
        if ( str == nullptr )
        {
            return true;
        }
        const size_t len = std::strlen( str );
        return size() >= len && std::memcmp( constData(), str, len ) == 0;
    }

    /************************************************************************
     * @brief   是否以指定后缀结尾
     * @param   str 后缀
     * @return  bool
     **********************************************************************/
    bool endsWith( const char* str ) const
    {
        if ( str == nullptr )
        {
            return true;
        }
        const size_t len = std::strlen( str );
        return size() >= len
               && std::memcmp( constData() + size() - len, str, len ) == 0;
    }

    /************************************************************************
     * @brief   取前 n 个字节
     * @param   n 个数
     * @return  YByteArray
     **********************************************************************/
    YByteArray left( size_t n ) const
    {
        if ( n >= size() )
        {
            return *this;
        }
        return YByteArray( constData(), n );
    }

    /************************************************************************
     * @brief   取后 n 个字节
     * @param   n 个数
     * @return  YByteArray
     **********************************************************************/
    YByteArray right( size_t n ) const
    {
        if ( n >= size() )
        {
            return *this;
        }
        return YByteArray( constData() + size() - n, n );
    }

    /************************************************************************
     * @brief   取区间 [index, index+len)
     * @param   index 起始
     * @param   len   长度（默认到末尾）
     * @return  YByteArray
     **********************************************************************/
    YByteArray mid( size_t index, size_t len = size_t( -1 ) ) const
    {
        if ( index >= size() )
        {
            return YByteArray();
        }
        const size_t n = ( len == size_t( -1 ) || index + len > size() )
                             ? size() - index
                             : len;
        return YByteArray( constData() + index, n );
    }

    /************************************************************************
     * @brief   删除区间内字节
     * @param   index 起始
     * @param   len   长度（默认到末尾）
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& remove( size_t index, size_t len = size_t( -1 ) )
    {
        if ( index >= size() )
        {
            return *this;
        }
        const size_t n = ( len == size_t( -1 ) || index + len > size() )
                             ? size() - index
                             : len;
        detach();
        _data->bytes.erase( _data->bytes.begin() + index,
                            _data->bytes.begin() + index + n );
        return *this;
    }

    /************************************************************************
     * @brief   在 index 处插入字节数组
     * @param   index 位置
     * @param   other 字节数组
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& insert( size_t index, const YByteArray& other )
    {
        return insert( index, other.constData(), other.size() );
    }

    /************************************************************************
     * @brief   在 index 处插入 (指针, 长度)
     * @param   index 位置
     * @param   data 数据
     * @param   size 长度
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& insert( size_t index, const char* data, size_t size )
    {
        if ( index > _data->bytes.size() || size == 0 )
        {
            return *this;
        }
        detach();
        _data->bytes.insert( _data->bytes.begin() + index, data, data + size );
        return *this;
    }

    /************************************************************************
     * @brief   替换区间内字节为指定内容
     * @param   index 起始
     * @param   len   长度
     * @param   str   替换内容
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& replace( size_t index, size_t len, const char* str )
    {
        remove( index, len );
        return insert( index, str, str != nullptr ? std::strlen( str ) : 0 );
    }

    /************************************************************************
     * @brief   截断：删除尾部 n 个字节
     * @param   n 个数
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& truncate( size_t n )
    {
        if ( n >= size() )
        {
            return *this;
        }
        return remove( n, size() - n );
    }

    /************************************************************************
     * @brief   删除最后一个字节
     * @return  YByteArray&
     **********************************************************************/
    YByteArray& chop()
    {
        if ( !isEmpty() )
        {
            remove( size() - 1, 1 );
        }
        return *this;
    }

    /************************************************************************
     * @brief   内容比较（字节级，大小写敏感）
     * @param   other 另一个字节数组
     * @param   caseSensitive 大小写敏感（字节数组恒为 true，保留参数
     *          供字符串类复用）
     * @return  int 0=相等 <0=靠前 >0=靠后
     **********************************************************************/
    int compare( const YByteArray& other, bool caseSensitive = true ) const
    {
        (void)caseSensitive;
        const size_t n = size() < other.size() ? size() : other.size();
        const int c = n > 0 ? std::memcmp( constData(), other.constData(), n )
                            : 0;
        if ( c != 0 )
        {
            return c;
        }
        if ( size() == other.size() )
        {
            return 0;
        }
        return size() < other.size() ? -1 : 1;
    }

    /************************************************************************
     * @brief   转 std::string
     * @return  std::string
     **********************************************************************/
    std::string toStdString() const
    {
        return std::string( constData(), constData() + size() );
    }

    /************************************************************************
     * @brief   从 std::string 构造（静态便捷）
     * @param   str 字符串
     * @return  YByteArray
     **********************************************************************/
    static YByteArray fromStdString( const std::string& str )
    {
        return YByteArray( str );
    }

    /************************************************************************
     * @brief   相等比较
     **********************************************************************/
    bool operator==( const YByteArray& other ) const
    {
        return compare( other ) == 0;
    }

    /************************************************************************
     * @brief   不等比较
     **********************************************************************/
    bool operator!=( const YByteArray& other ) const
    {
        return !( *this == other );
    }

    /************************************************************************
     * @brief   写时复制：确保本对象独占缓冲
     **********************************************************************/
    void detach()
    {
        if ( _data.useCount() > 1 )
        {
            _data = std::make_shared<Buffer>( _data->bytes );
        }
    }

private:
    YSharedDataPointer<Buffer> _data;
};

}  // namespace yy
