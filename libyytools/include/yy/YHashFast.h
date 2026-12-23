/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   非加密哈希：xxHash32 / xxHash64 / MurmurHash3
 *          纯头文件实现，无第三方依赖。
 * @file    hash_fast.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 语义上属"非加密"哈希：仅用于哈希表、分片、一致性哈希、幂等键等，
 *   **不可**用于完整性校验或密码学场景（那是 hash.h 的 MD5/SHA 职责）。
 * - 全部按 little-endian 读取输入，大端平台上结果与官方实现一致。
 * - xxHash32 / xxHash64 提供流式接口（YXxHash32 / YXxHash64）与一次性函数，
 *   两者结果恒等；MurmurHash3 只提供一次性函数（其设计不面向流式）。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace yy {

namespace hash_fast_detail {

/// 32 位循环左移
inline uint32_t rotl32( uint32_t v, int r ) noexcept
{
    return ( v << r ) | ( v >> ( 32 - r ) );
}

/// 64 位循环左移
inline uint64_t rotl64( uint64_t v, int r ) noexcept
{
    return ( v << r ) | ( v >> ( 64 - r ) );
}

/// little-endian 读取 32 位
inline uint32_t load32le( const uint8_t* p ) noexcept
{
    return static_cast<uint32_t>( p[ 0 ] )
           | ( static_cast<uint32_t>( p[ 1 ] ) << 8 )
           | ( static_cast<uint32_t>( p[ 2 ] ) << 16 )
           | ( static_cast<uint32_t>( p[ 3 ] ) << 24 );
}

/// little-endian 读取 64 位
inline uint64_t load64le( const uint8_t* p ) noexcept
{
    return static_cast<uint64_t>( load32le( p ) )
           | ( static_cast<uint64_t>( load32le( p + 4 ) ) << 32 );
}

}  // namespace hash_fast_detail

// xxHash32 常量（取自官方 xxHash 规范）
static const uint32_t kXxPrime32_1 = 2654435761u;
static const uint32_t kXxPrime32_2 = 2246822519u;
static const uint32_t kXxPrime32_3 = 3266489917u;
static const uint32_t kXxPrime32_4 = 668265263u;
static const uint32_t kXxPrime32_5 = 374761393u;

// xxHash64 常量（取自官方 xxHash 规范）
static const uint64_t kXxPrime64_1 = 11400714785074694791ULL;
static const uint64_t kXxPrime64_2 = 14029467366897019727ULL;
static const uint64_t kXxPrime64_3 = 1609587929392839161ULL;
static const uint64_t kXxPrime64_4 = 9650029242287828579ULL;
static const uint64_t kXxPrime64_5 = 2870177450012600261ULL;

/************************************************************************
 * @brief   xxHash32 流式哈希器
 * @date    2026-12-09
 ************************************************************************/
class YXxHash32
{
public:
    /********************************************************************
     * @brief   构造并设置种子
     * @param   seed 种子，默认 0
     ********************************************************************/
    explicit YXxHash32( uint32_t seed = 0 ) noexcept { reset( seed ); }

    /********************************************************************
     * @brief   重置状态
     * @param   seed 新种子
     ********************************************************************/
    void reset( uint32_t seed = 0 ) noexcept
    {
        _seed    = seed;
        _v1      = seed + kXxPrime32_1 + kXxPrime32_2;
        _v2      = seed + kXxPrime32_2;
        _v3      = seed;
        _v4      = seed - kXxPrime32_1;
        _total   = 0;
        _memsize = 0;
    }

    /********************************************************************
     * @brief   灌入数据（可多次调用，结果与一次性哈希一致）
     * @param   data 数据指针（nullptr 或 len 为 0 时忽略）
     * @param   len 数据长度
     ********************************************************************/
    void update( const void* data, size_t len ) noexcept
    {
        const uint8_t* p = static_cast<const uint8_t*>( data );
        if ( p == nullptr || len == 0 )
        {
            return;
        }
        _total += len;

        if ( _memsize + len < 16 )
        {
            std::memcpy( _mem + _memsize, p, len );
            _memsize += len;
            return;
        }

        size_t i = 0;
        if ( _memsize > 0 )
        {
            const size_t fill = 16 - _memsize;
            std::memcpy( _mem + _memsize, p, fill );
            _v1      = round( _v1, hash_fast_detail::load32le( _mem ) );
            _v2      = round( _v2, hash_fast_detail::load32le( _mem + 4 ) );
            _v3      = round( _v3, hash_fast_detail::load32le( _mem + 8 ) );
            _v4      = round( _v4, hash_fast_detail::load32le( _mem + 12 ) );
            i        = fill;
            _memsize = 0;
        }
        for ( ; i + 16 <= len; i += 16 )
        {
            _v1 = round( _v1, hash_fast_detail::load32le( p + i ) );
            _v2 = round( _v2, hash_fast_detail::load32le( p + i + 4 ) );
            _v3 = round( _v3, hash_fast_detail::load32le( p + i + 8 ) );
            _v4 = round( _v4, hash_fast_detail::load32le( p + i + 12 ) );
        }
        if ( i < len )
        {
            std::memcpy( _mem, p + i, len - i );
            _memsize = len - i;
        }
    }

    /********************************************************************
     * @brief   取摘要（不改变内部状态，可重复调用）
     * @return  uint32_t 32 位哈希值
     ********************************************************************/
    uint32_t digest() const noexcept
    {
        uint32_t h;
        if ( _total >= 16 )
        {
            h = hash_fast_detail::rotl32( _v1, 1 )
                + hash_fast_detail::rotl32( _v2, 7 )
                + hash_fast_detail::rotl32( _v3, 12 )
                + hash_fast_detail::rotl32( _v4, 18 );
        }
        else
        {
            h = _seed + kXxPrime32_5;
        }
        h += static_cast<uint32_t>( _total );

        size_t i = 0;
        while ( i + 4 <= _memsize )
        {
            h += hash_fast_detail::load32le( _mem + i ) * kXxPrime32_3;
            h = hash_fast_detail::rotl32( h, 17 ) * kXxPrime32_4;
            i += 4;
        }
        while ( i < _memsize )
        {
            h += static_cast<uint32_t>( _mem[ i ] ) * kXxPrime32_5;
            h = hash_fast_detail::rotl32( h, 11 ) * kXxPrime32_1;
            ++i;
        }

        h ^= h >> 15;
        h *= kXxPrime32_2;
        h ^= h >> 13;
        h *= kXxPrime32_3;
        h ^= h >> 16;
        return h;
    }

private:
    static uint32_t round( uint32_t acc, uint32_t lane ) noexcept
    {
        acc += lane * kXxPrime32_2;
        acc = hash_fast_detail::rotl32( acc, 13 );
        acc *= kXxPrime32_1;
        return acc;
    }

    uint32_t _seed { 0 };
    uint32_t _v1 { 0 };
    uint32_t _v2 { 0 };
    uint32_t _v3 { 0 };
    uint32_t _v4 { 0 };
    uint64_t _total { 0 };
    uint8_t _mem[ 16 ] {};
    size_t _memsize { 0 };
};

/************************************************************************
 * @brief   xxHash64 流式哈希器
 * @date    2026-12-09
 ************************************************************************/
class YXxHash64
{
public:
    /********************************************************************
     * @brief   构造并设置种子
     * @param   seed 种子，默认 0
     ********************************************************************/
    explicit YXxHash64( uint64_t seed = 0 ) noexcept { reset( seed ); }

    /********************************************************************
     * @brief   重置状态
     * @param   seed 新种子
     ********************************************************************/
    void reset( uint64_t seed = 0 ) noexcept
    {
        _seed    = seed;
        _v1      = seed + kXxPrime64_1 + kXxPrime64_2;
        _v2      = seed + kXxPrime64_2;
        _v3      = seed;
        _v4      = seed - kXxPrime64_1;
        _total   = 0;
        _memsize = 0;
    }

    /********************************************************************
     * @brief   灌入数据（可多次调用，结果与一次性哈希一致）
     * @param   data 数据指针（nullptr 或 len 为 0 时忽略）
     * @param   len 数据长度
     ********************************************************************/
    void update( const void* data, size_t len ) noexcept
    {
        const uint8_t* p = static_cast<const uint8_t*>( data );
        if ( p == nullptr || len == 0 )
        {
            return;
        }
        _total += len;

        if ( _memsize + len < 32 )
        {
            std::memcpy( _mem + _memsize, p, len );
            _memsize += len;
            return;
        }

        size_t i = 0;
        if ( _memsize > 0 )
        {
            const size_t fill = 32 - _memsize;
            std::memcpy( _mem + _memsize, p, fill );
            _v1      = round( _v1, hash_fast_detail::load64le( _mem ) );
            _v2      = round( _v2, hash_fast_detail::load64le( _mem + 8 ) );
            _v3      = round( _v3, hash_fast_detail::load64le( _mem + 16 ) );
            _v4      = round( _v4, hash_fast_detail::load64le( _mem + 24 ) );
            i        = fill;
            _memsize = 0;
        }
        for ( ; i + 32 <= len; i += 32 )
        {
            _v1 = round( _v1, hash_fast_detail::load64le( p + i ) );
            _v2 = round( _v2, hash_fast_detail::load64le( p + i + 8 ) );
            _v3 = round( _v3, hash_fast_detail::load64le( p + i + 16 ) );
            _v4 = round( _v4, hash_fast_detail::load64le( p + i + 24 ) );
        }
        if ( i < len )
        {
            std::memcpy( _mem, p + i, len - i );
            _memsize = len - i;
        }
    }

    /********************************************************************
     * @brief   取摘要（不改变内部状态，可重复调用）
     * @return  uint64_t 64 位哈希值
     ********************************************************************/
    uint64_t digest() const noexcept
    {
        uint64_t h;
        if ( _total >= 32 )
        {
            h = hash_fast_detail::rotl64( _v1, 1 )
                + hash_fast_detail::rotl64( _v2, 7 )
                + hash_fast_detail::rotl64( _v3, 12 )
                + hash_fast_detail::rotl64( _v4, 18 );
            h = mergeRound( h, _v1 );
            h = mergeRound( h, _v2 );
            h = mergeRound( h, _v3 );
            h = mergeRound( h, _v4 );
        }
        else
        {
            h = _seed + kXxPrime64_5;
        }
        h += static_cast<uint64_t>( _total );

        size_t i = 0;
        while ( i + 8 <= _memsize )
        {
            const uint64_t k1 =
                round( 0, hash_fast_detail::load64le( _mem + i ) );
            h ^= k1;
            h = hash_fast_detail::rotl64( h, 27 ) * kXxPrime64_1 + kXxPrime64_4;
            i += 8;
        }
        if ( i + 4 <= _memsize )
        {
            h ^= static_cast<uint64_t>( hash_fast_detail::load32le( _mem + i ) )
                 * kXxPrime64_1;
            h = hash_fast_detail::rotl64( h, 23 ) * kXxPrime64_2 + kXxPrime64_3;
            i += 4;
        }
        while ( i < _memsize )
        {
            h ^= static_cast<uint64_t>( _mem[ i ] ) * kXxPrime64_5;
            h = hash_fast_detail::rotl64( h, 11 ) * kXxPrime64_1;
            ++i;
        }

        h ^= h >> 33;
        h *= kXxPrime64_2;
        h ^= h >> 29;
        h *= kXxPrime64_3;
        h ^= h >> 32;
        return h;
    }

private:
    static uint64_t round( uint64_t acc, uint64_t lane ) noexcept
    {
        acc += lane * kXxPrime64_2;
        acc = hash_fast_detail::rotl64( acc, 31 );
        acc *= kXxPrime64_1;
        return acc;
    }

    static uint64_t mergeRound( uint64_t h, uint64_t v ) noexcept
    {
        h ^= round( 0, v );
        h = h * kXxPrime64_1 + kXxPrime64_4;
        return h;
    }

    uint64_t _seed { 0 };
    uint64_t _v1 { 0 };
    uint64_t _v2 { 0 };
    uint64_t _v3 { 0 };
    uint64_t _v4 { 0 };
    uint64_t _total { 0 };
    uint8_t _mem[ 32 ] {};
    size_t _memsize { 0 };
};

/************************************************************************
 * @brief   xxHash32 一次性接口
 * @param   data 数据指针（nullptr 且 len 为 0 时按空串处理）
 * @param   len 数据长度
 * @param   seed 种子，默认 0
 * @return  uint32_t 32 位哈希值
 * **********************************************************************
 * @remarks
 * 空串 seed=0 的官方期望值为 0x02CC5D05。
 ************************************************************************/
inline uint32_t xxHash32( const void* data, size_t len, uint32_t seed = 0 )
{
    YXxHash32 h( seed );
    h.update( data, len );
    return h.digest();
}

/************************************************************************
 * @brief   xxHash64 一次性接口
 * @param   data 数据指针（nullptr 且 len 为 0 时按空串处理）
 * @param   len 数据长度
 * @param   seed 种子，默认 0
 * @return  uint64_t 64 位哈希值
 * **********************************************************************
 * @remarks
 * 空串 seed=0 的官方期望值为 0xEF46DB3751D8E999。
 ************************************************************************/
inline uint64_t xxHash64( const void* data, size_t len, uint64_t seed = 0 )
{
    YXxHash64 h( seed );
    h.update( data, len );
    return h.digest();
}

/************************************************************************
 * @brief   MurmurHash3 x86 32 位版本
 * @param   data 数据指针
 * @param   len 数据长度
 * @param   seed 种子
 * @return  uint32_t 32 位哈希值
 * **********************************************************************
 * @remarks
 * 与 SMHasher 参考实现（MurmurHash3_x86_32）逐位一致；
 * 空串 seed=0 的输出为 0。
 ************************************************************************/
inline uint32_t murmurHash3_x86_32( const void* data,
                                    size_t len,
                                    uint32_t seed = 0 ) noexcept
{
    using namespace hash_fast_detail;
    const uint8_t* p  = static_cast<const uint8_t*>( data );
    const uint32_t c1 = 0xcc9e2d51u;
    const uint32_t c2 = 0x1b873593u;
    uint32_t h1       = seed;

    const size_t nblocks = len / 4;
    for ( size_t i = 0; i < nblocks; ++i )
    {
        uint32_t k1 = load32le( p + i * 4 );
        k1 *= c1;
        k1 = rotl32( k1, 15 );
        k1 *= c2;
        h1 ^= k1;
        h1 = rotl32( h1, 13 );
        h1 = h1 * 5 + 0xe6546b64u;
    }

    const uint8_t* tail = p + nblocks * 4;
    uint32_t k1         = 0;
    switch ( len & 3 )
    {
        case 3 :
            k1 ^= static_cast<uint32_t>( tail[ 2 ] ) << 16;
            [[fallthrough]];
        case 2 :
            k1 ^= static_cast<uint32_t>( tail[ 1 ] ) << 8;
            [[fallthrough]];
        case 1 :
            k1 ^= static_cast<uint32_t>( tail[ 0 ] );
            k1 *= c1;
            k1 = rotl32( k1, 15 );
            k1 *= c2;
            h1 ^= k1;
            break;
        default :
            break;
    }

    h1 ^= static_cast<uint32_t>( len );
    h1 ^= h1 >> 16;
    h1 *= 0x85ebca6bu;
    h1 ^= h1 >> 13;
    h1 *= 0xc2b2ae35u;
    h1 ^= h1 >> 16;
    return h1;
}

/************************************************************************
 * @brief   MurmurHash3 x64 128 位版本
 * @param   data 数据指针
 * @param   len 数据长度
 * @param   seed 种子
 * @param   h1 输出：低 64 位
 * @param   h2 输出：高 64 位
 * **********************************************************************
 * @remarks
 * 与 SMHasher 参考实现（MurmurHash3_x64_128）逐位一致；
 * 128 位结果按 (h1, h2) 两个 uint64 返回，便于调用方自行拼接。
 ************************************************************************/
inline void murmurHash3_x64_128( const void* data,
                                 size_t len,
                                 uint32_t seed,
                                 uint64_t& h1,
                                 uint64_t& h2 ) noexcept
{
    using namespace hash_fast_detail;
    const uint8_t* p  = static_cast<const uint8_t*>( data );
    const uint64_t c1 = 0x87c37b91114253d5ULL;
    const uint64_t c2 = 0x4cf5ad432745937fULL;
    h1                = seed;
    h2                = seed;

    const size_t nblocks = len / 16;
    for ( size_t i = 0; i < nblocks; ++i )
    {
        uint64_t k1 = load64le( p + i * 16 );
        uint64_t k2 = load64le( p + i * 16 + 8 );

        k1 *= c1;
        k1 = rotl64( k1, 31 );
        k1 *= c2;
        h1 ^= k1;
        h1 = rotl64( h1, 27 );
        h1 += h2;
        h1 = h1 * 5 + 0x52dce729ULL;

        k2 *= c2;
        k2 = rotl64( k2, 33 );
        k2 *= c1;
        h2 ^= k2;
        h2 = rotl64( h2, 31 );
        h2 += h1;
        h2 = h2 * 5 + 0x38495ab5ULL;
    }

    const uint8_t* tail = p + nblocks * 16;
    uint64_t k1         = 0;
    uint64_t k2         = 0;
    switch ( len & 15 )
    {
        case 15 :
            k2 ^= static_cast<uint64_t>( tail[ 14 ] ) << 48;
            [[fallthrough]];
        case 14 :
            k2 ^= static_cast<uint64_t>( tail[ 13 ] ) << 40;
            [[fallthrough]];
        case 13 :
            k2 ^= static_cast<uint64_t>( tail[ 12 ] ) << 32;
            [[fallthrough]];
        case 12 :
            k2 ^= static_cast<uint64_t>( tail[ 11 ] ) << 24;
            [[fallthrough]];
        case 11 :
            k2 ^= static_cast<uint64_t>( tail[ 10 ] ) << 16;
            [[fallthrough]];
        case 10 :
            k2 ^= static_cast<uint64_t>( tail[ 9 ] ) << 8;
            [[fallthrough]];
        case 9 :
            k2 ^= static_cast<uint64_t>( tail[ 8 ] );
            k2 *= c2;
            k2 = rotl64( k2, 33 );
            k2 *= c1;
            h2 ^= k2;
            [[fallthrough]];
        case 8 :
            k1 ^= static_cast<uint64_t>( tail[ 7 ] ) << 56;
            [[fallthrough]];
        case 7 :
            k1 ^= static_cast<uint64_t>( tail[ 6 ] ) << 48;
            [[fallthrough]];
        case 6 :
            k1 ^= static_cast<uint64_t>( tail[ 5 ] ) << 40;
            [[fallthrough]];
        case 5 :
            k1 ^= static_cast<uint64_t>( tail[ 4 ] ) << 32;
            [[fallthrough]];
        case 4 :
            k1 ^= static_cast<uint64_t>( tail[ 3 ] ) << 24;
            [[fallthrough]];
        case 3 :
            k1 ^= static_cast<uint64_t>( tail[ 2 ] ) << 16;
            [[fallthrough]];
        case 2 :
            k1 ^= static_cast<uint64_t>( tail[ 1 ] ) << 8;
            [[fallthrough]];
        case 1 :
            k1 ^= static_cast<uint64_t>( tail[ 0 ] );
            k1 *= c1;
            k1 = rotl64( k1, 31 );
            k1 *= c2;
            h1 ^= k1;
            break;
        default :
            break;
    }

    h1 ^= static_cast<uint64_t>( len );
    h2 ^= static_cast<uint64_t>( len );

    h1 += h2;
    h2 += h1;

    h1 ^= h1 >> 33;
    h1 *= 0xff51afd7ed558ccdULL;
    h1 ^= h1 >> 33;
    h1 *= 0xc4ceb9fe1a85ec53ULL;
    h1 ^= h1 >> 33;

    h2 ^= h2 >> 33;
    h2 *= 0xff51afd7ed558ccdULL;
    h2 ^= h2 >> 33;
    h2 *= 0xc4ceb9fe1a85ec53ULL;
    h2 ^= h2 >> 33;

    h1 += h2;
    h2 += h1;
}

}  // namespace yy
