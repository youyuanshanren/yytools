/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   MD5 / SHA1 / SHA256 哈希摘要算法实现
 * @file    hash.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 算法标准：MD5 = RFC 1321，SHA1 = RFC 3174，SHA256 = FIPS 180-4。
 * 所有 32 位字的装载与输出均采用显式字节组装/拆解，
 * 不依赖主机字节序与内存布局，跨平台（Windows/Linux/Android/QNX）
 * 结果完全一致。
 ************************************************************************/
#include "yy/YHash.h"

#include <cstring>

namespace yy {

namespace {

/// 块变换函数指针：对 64 字节块按各算法标准更新状态字
typedef void ( *TransformFn )( uint32_t* state, const uint8_t* block );

/// 循环左移（s 须在 [1, 31] 区间，本实现各调用点均满足）
inline uint32_t rotl32( uint32_t v, int s )
{
    return ( v << s ) | ( v >> ( 32 - s ) );
}

/// 循环右移（s 须在 [1, 31] 区间，本实现各调用点均满足）
inline uint32_t rotr32( uint32_t v, int s )
{
    return ( v >> s ) | ( v << ( 32 - s ) );
}

/// 原始字节串 -> 小写十六进制字符串
std::string toHex( const std::string& raw )
{
    static const char* kHexDigits = "0123456789abcdef";
    std::string out;
    out.reserve( raw.size() * 2 );
    for ( size_t i = 0; i < raw.size(); ++i )
    {
        uint8_t c = static_cast<uint8_t>( raw[ i ] );
        out.push_back( kHexDigits[ c >> 4 ] );
        out.push_back( kHexDigits[ c & 0x0F ] );
    }
    return out;
}

/************************************************************************
 * @brief   通用吸收：将 data 灌入 64 字节块缓冲并按整块调用变换
 * @param   buffer 64 字节输入缓存（各算法对象持有）
 * @param   count  已累计字节数（会被更新为累计后的值）
 * @param   fn     块变换函数
 * @param   state  中间散列状态
 * @param   data   输入数据
 * @param   len    输入长度
 * **********************************************************************
 * @remarks
 ************************************************************************/
void absorb( uint8_t* buffer,
             uint64_t& count,
             TransformFn fn,
             uint32_t* state,
             const uint8_t* data,
             size_t len )
{
    size_t index = static_cast<size_t>( count & 0x3F );
    count += len;
    if ( index > 0 )
    {
        size_t part = 64 - index;
        if ( len < part )
        {
            memcpy( buffer + index, data, len );
            return;
        }
        memcpy( buffer + index, data, part );
        fn( state, buffer );
        data += part;
        len -= part;
    }
    while ( len >= 64 )
    {
        fn( state, data );
        data += 64;
        len -= 64;
    }
    if ( len > 0 )
    {
        memcpy( buffer, data, len );
    }
}

/************************************************************************
 * @brief   通用收尾：0x80 填充 + 64 位长度字段 + 最终块变换，输出摘要
 * @param   buffer     64 字节输入缓存
 * @param   count      已累计字节数（收尾后清零）
 * @param   fn         块变换函数
 * @param   state      中间散列状态
 * @param   big_endian 长度字段与摘要输出的字节序（MD5 为小端，SHA1/SHA256
 * @param   out        摘要输出缓冲
 * @param   words      状态字个数（4/5/8）
 * **********************************************************************
 * @remarks
 * 为大端）
 ************************************************************************/
void finalize( uint8_t* buffer,
               uint64_t& count,
               TransformFn fn,
               uint32_t* state,
               bool big_endian,
               uint8_t* out,
               size_t words )
{
    uint8_t tail[ 72 ];
    memset( tail, 0, sizeof( tail ) );
    tail[ 0 ]     = 0x80;
    size_t index  = static_cast<size_t>( count & 0x3F );
    size_t padlen = ( index < 56 ) ? ( 56 - index ) : ( 120 - index );
    // 显式字节组装 64 位比特长度，不依赖主机字节序
    uint64_t bits = count * 8;
    for ( int i = 0; i < 8; ++i )
    {
        int shift          = big_endian ? ( 56 - 8 * i ) : ( 8 * i );
        tail[ padlen + i ] = static_cast<uint8_t>( ( bits >> shift ) & 0xFF );
    }
    absorb( buffer, count, fn, state, tail, padlen + 8 );
    // 显式字节拆解输出摘要
    for ( size_t i = 0; i < words; ++i )
    {
        for ( int j = 0; j < 4; ++j )
        {
            int shift = big_endian ? ( 24 - 8 * j ) : ( 8 * j );
            out[ 4 * i + j ] =
                static_cast<uint8_t>( ( state[ i ] >> shift ) & 0xFF );
        }
    }
}

/************************************************************************
 * @brief   MD5（RFC 1321）
 * **********************************************************************
 * @remarks
 ************************************************************************/

/// RFC 1321 T 表：T[i] = floor(abs(sin(i+1)) * 2^32)
const uint32_t kMd5T[ 64 ] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
    0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
    0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
    0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
    0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
    0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
    0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
    0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
    0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};

/// 每轮循环移位位数表
const uint32_t kMd5S[ 4 ][ 4 ] = {
    { 7, 12, 17, 22 },
    { 5, 9,  14, 20 },
    { 4, 11, 16, 23 },
    { 6, 10, 15, 21 },
};

/// MD5 块变换：消息字按小端装载（显式字节组装）
void md5Transform( uint32_t* state, const uint8_t* block )
{
    uint32_t x[ 16 ];
    for ( int i = 0; i < 16; ++i )
    {
        x[ i ] = static_cast<uint32_t>( block[ 4 * i ] )
                 | ( static_cast<uint32_t>( block[ 4 * i + 1 ] ) << 8 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 2 ] ) << 16 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 3 ] ) << 24 );
    }
    uint32_t a = state[ 0 ];
    uint32_t b = state[ 1 ];
    uint32_t c = state[ 2 ];
    uint32_t d = state[ 3 ];
    for ( int i = 0; i < 64; ++i )
    {
        uint32_t f;
        int k;
        switch ( i / 16 )
        {
            case 0 :
                f = ( b & c ) | ( ~b & d );  // F(X,Y,Z)
                k = i;
                break;
            case 1 :
                f = ( b & d ) | ( c & ~d );  // G(X,Y,Z)
                k = ( 5 * i + 1 ) % 16;
                break;
            case 2 :
                f = b ^ c ^ d;  // H(X,Y,Z)
                k = ( 3 * i + 5 ) % 16;
                break;
            default :
                f = c ^ ( b | ~d );  // I(X,Y,Z)
                k = ( 7 * i ) % 16;
                break;
        }
        uint32_t tmp = d;
        d            = c;
        c            = b;
        b            = b
                       + rotl32( a + f + x[ k ] + kMd5T[ i ],
                                 static_cast<int>( kMd5S[ i / 16 ][ i % 4 ] ) );
        a            = tmp;
    }
    state[ 0 ] += a;
    state[ 1 ] += b;
    state[ 2 ] += c;
    state[ 3 ] += d;
}

/************************************************************************
 * @brief   SHA1（RFC 3174）
 * **********************************************************************
 * @remarks
 ************************************************************************/

/// SHA1 块变换：消息字按大端装载（显式字节组装）
void sha1Transform( uint32_t* state, const uint8_t* block )
{
    uint32_t w[ 80 ];
    for ( int i = 0; i < 16; ++i )
    {
        w[ i ] = ( static_cast<uint32_t>( block[ 4 * i ] ) << 24 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 1 ] ) << 16 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 2 ] ) << 8 )
                 | static_cast<uint32_t>( block[ 4 * i + 3 ] );
    }
    for ( int i = 16; i < 80; ++i )
    {
        w[ i ] =
            rotl32( w[ i - 3 ] ^ w[ i - 8 ] ^ w[ i - 14 ] ^ w[ i - 16 ], 1 );
    }
    uint32_t a = state[ 0 ];
    uint32_t b = state[ 1 ];
    uint32_t c = state[ 2 ];
    uint32_t d = state[ 3 ];
    uint32_t e = state[ 4 ];
    for ( int i = 0; i < 80; ++i )
    {
        uint32_t f;
        uint32_t k;
        if ( i < 20 )
        {
            f = ( b & c ) | ( ~b & d );
            k = 0x5A827999;
        }
        else if ( i < 40 )
        {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        }
        else if ( i < 60 )
        {
            f = ( b & c ) | ( b & d ) | ( c & d );
            k = 0x8F1BBCDC;
        }
        else
        {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }
        uint32_t tmp = rotl32( a, 5 ) + f + e + k + w[ i ];
        e            = d;
        d            = c;
        c            = rotl32( b, 30 );
        b            = a;
        a            = tmp;
    }
    state[ 0 ] += a;
    state[ 1 ] += b;
    state[ 2 ] += c;
    state[ 3 ] += d;
    state[ 4 ] += e;
}

/************************************************************************
 * @brief   SHA256（FIPS 180-4）
 * **********************************************************************
 * @remarks
 ************************************************************************/

/// FIPS 180-4 常数表 K
const uint32_t kSha256K[ 64 ] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

/// SHA256 块变换：消息字按大端装载（显式字节组装）
void sha256Transform( uint32_t* state, const uint8_t* block )
{
    uint32_t w[ 64 ];
    for ( int i = 0; i < 16; ++i )
    {
        w[ i ] = ( static_cast<uint32_t>( block[ 4 * i ] ) << 24 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 1 ] ) << 16 )
                 | ( static_cast<uint32_t>( block[ 4 * i + 2 ] ) << 8 )
                 | static_cast<uint32_t>( block[ 4 * i + 3 ] );
    }
    for ( int i = 16; i < 64; ++i )
    {
        uint32_t s0 = rotr32( w[ i - 15 ], 7 ) ^ rotr32( w[ i - 15 ], 18 )
                      ^ ( w[ i - 15 ] >> 3 );
        uint32_t s1 = rotr32( w[ i - 2 ], 17 ) ^ rotr32( w[ i - 2 ], 19 )
                      ^ ( w[ i - 2 ] >> 10 );
        w[ i ]      = w[ i - 16 ] + s0 + w[ i - 7 ] + s1;
    }
    uint32_t a = state[ 0 ];
    uint32_t b = state[ 1 ];
    uint32_t c = state[ 2 ];
    uint32_t d = state[ 3 ];
    uint32_t e = state[ 4 ];
    uint32_t f = state[ 5 ];
    uint32_t g = state[ 6 ];
    uint32_t h = state[ 7 ];
    for ( int i = 0; i < 64; ++i )
    {
        uint32_t s1  = rotr32( e, 6 ) ^ rotr32( e, 11 ) ^ rotr32( e, 25 );
        uint32_t ch  = ( e & f ) ^ ( ~e & g );
        uint32_t t1  = h + s1 + ch + kSha256K[ i ] + w[ i ];
        uint32_t s0  = rotr32( a, 2 ) ^ rotr32( a, 13 ) ^ rotr32( a, 22 );
        uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
        uint32_t t2  = s0 + maj;
        h            = g;
        g            = f;
        f            = e;
        e            = d + t1;
        d            = c;
        c            = b;
        b            = a;
        a            = t1 + t2;
    }
    state[ 0 ] += a;
    state[ 1 ] += b;
    state[ 2 ] += c;
    state[ 3 ] += d;
    state[ 4 ] += e;
    state[ 5 ] += f;
    state[ 6 ] += g;
    state[ 7 ] += h;
}

}  // namespace

/************************************************************************
 * @brief   YMd5
 * **********************************************************************
 * @remarks
 ************************************************************************/

YMd5::YMd5()
{
    reset();
}

void YMd5::resetStream()
{
    _state[ 0 ] = 0x67452301;
    _state[ 1 ] = 0xefcdab89;
    _state[ 2 ] = 0x98badcfe;
    _state[ 3 ] = 0x10325476;
    _count      = 0;
    memset( _buffer, 0, sizeof( _buffer ) );
}

void YMd5::reset()
{
    resetStream();
    _digest.clear();
    _finalized = false;
}

void YMd5::update( const void* data, size_t len )
{
    if ( data == nullptr || len == 0 )
    {
        return;
    }
    // final() 之后再次 update 表示开始新一轮计算
    _finalized = false;
    absorb( _buffer,
            _count,
            md5Transform,
            _state,
            static_cast<const uint8_t*>( data ),
            len );
}

std::string YMd5::final()
{
    if ( !_finalized )
    {
        uint8_t raw[ kDigestSize ];
        finalize( _buffer, _count, md5Transform, _state, false, raw, 4 );
        _digest.assign( reinterpret_cast<const char*>( raw ), kDigestSize );
        resetStream();
        _finalized = true;
    }
    return _digest;
}

std::string YMd5::hex()
{
    return toHex( final() );
}

std::string YMd5::digest( const void* data, size_t len )
{
    YMd5 md5;
    md5.update( data, len );
    return md5.final();
}

std::string YMd5::hex( const void* data, size_t len )
{
    return toHex( digest( data, len ) );
}

/************************************************************************
 * @brief   YSha1
 * **********************************************************************
 * @remarks
 ************************************************************************/

YSha1::YSha1()
{
    reset();
}

void YSha1::resetStream()
{
    _state[ 0 ] = 0x67452301;
    _state[ 1 ] = 0xefcdab89;
    _state[ 2 ] = 0x98badcfe;
    _state[ 3 ] = 0x10325476;
    _state[ 4 ] = 0xc3d2e1f0;
    _count      = 0;
    memset( _buffer, 0, sizeof( _buffer ) );
}

void YSha1::reset()
{
    resetStream();
    _digest.clear();
    _finalized = false;
}

void YSha1::update( const void* data, size_t len )
{
    if ( data == nullptr || len == 0 )
    {
        return;
    }
    _finalized = false;
    absorb( _buffer,
            _count,
            sha1Transform,
            _state,
            static_cast<const uint8_t*>( data ),
            len );
}

std::string YSha1::final()
{
    if ( !_finalized )
    {
        uint8_t raw[ kDigestSize ];
        finalize( _buffer, _count, sha1Transform, _state, true, raw, 5 );
        _digest.assign( reinterpret_cast<const char*>( raw ), kDigestSize );
        resetStream();
        _finalized = true;
    }
    return _digest;
}

std::string YSha1::hex()
{
    return toHex( final() );
}

std::string YSha1::digest( const void* data, size_t len )
{
    YSha1 sha1;
    sha1.update( data, len );
    return sha1.final();
}

std::string YSha1::hex( const void* data, size_t len )
{
    return toHex( digest( data, len ) );
}

/************************************************************************
 * @brief   YSha256
 * **********************************************************************
 * @remarks
 ************************************************************************/

YSha256::YSha256()
{
    reset();
}

void YSha256::resetStream()
{
    _state[ 0 ] = 0x6a09e667;
    _state[ 1 ] = 0xbb67ae85;
    _state[ 2 ] = 0x3c6ef372;
    _state[ 3 ] = 0xa54ff53a;
    _state[ 4 ] = 0x510e527f;
    _state[ 5 ] = 0x9b05688c;
    _state[ 6 ] = 0x1f83d9ab;
    _state[ 7 ] = 0x5be0cd19;
    _count      = 0;
    memset( _buffer, 0, sizeof( _buffer ) );
}

void YSha256::reset()
{
    resetStream();
    _digest.clear();
    _finalized = false;
}

void YSha256::update( const void* data, size_t len )
{
    if ( data == nullptr || len == 0 )
    {
        return;
    }
    _finalized = false;
    absorb( _buffer,
            _count,
            sha256Transform,
            _state,
            static_cast<const uint8_t*>( data ),
            len );
}

std::string YSha256::final()
{
    if ( !_finalized )
    {
        uint8_t raw[ kDigestSize ];
        finalize( _buffer, _count, sha256Transform, _state, true, raw, 8 );
        _digest.assign( reinterpret_cast<const char*>( raw ), kDigestSize );
        resetStream();
        _finalized = true;
    }
    return _digest;
}

std::string YSha256::hex()
{
    return toHex( final() );
}

std::string YSha256::digest( const void* data, size_t len )
{
    YSha256 sha256;
    sha256.update( data, len );
    return sha256.final();
}

std::string YSha256::hex( const void* data, size_t len )
{
    return toHex( digest( data, len ) );
}

}  // namespace yy
