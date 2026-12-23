/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   AES 分组加密算法实现（依据 FIPS-197）
 *          S 盒与 Rcon 由 GF(2^8) 数学推导程序化生成，不硬编码常量表，
 *          从根本上杜绝表格抄写错误；正确性由 FIPS-197 官方测试向量保证。
 * @file    aes.cpp
 * @author  yongliang.wang (yououanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - state 采用 FIPS-197 的列优先映射：state[4*c + r] 对应第 c 列第 r 行；
 * - 所有字节序处理均为大端，与主机字节序无关，跨平台结果一致；
 * - 密钥与 IV 不写入任何日志。
 ************************************************************************/
#include "yy/YAes.h"

#include <cstring>
#include <random>

#include "yy/YRandom.h"

namespace yy {

namespace {

//--------------------------------------------------------------
// GF(2^8) 运算（模 0x11B 不可约多项式）
//--------------------------------------------------------------

/// GF(2^8) 乘法
uint8_t gfMul( uint8_t a, uint8_t b )
{
    uint8_t p = 0;
    for ( int i = 0; i < 8; ++i )
    {
        if ( ( b & 1u ) != 0 )
        {
            p = static_cast<uint8_t>( p ^ a );
        }
        const uint8_t high = static_cast<uint8_t>( a & 0x80u );
        a                  = static_cast<uint8_t>( a << 1 );
        if ( high != 0 )
        {
            a = static_cast<uint8_t>( a ^ 0x1Bu );
        }
        b = static_cast<uint8_t>( b >> 1 );
    }
    return p;
}

/// GF(2^8) 求逆：a^254 = a^(2+4+8+16+32+64+128)，0 的逆定义为 0
uint8_t gfInv( uint8_t a )
{
    if ( a == 0 )
    {
        return 0;
    }
    uint8_t result = 1;
    uint8_t base   = a;
    for ( int i = 0; i < 7; ++i )
    {
        base   = gfMul( base, base );
        result = gfMul( result, base );
    }
    return result;
}

/// 8 位循环左移
uint8_t rotl8( uint8_t x, int n )
{
    return static_cast<uint8_t>( ( x << n ) | ( x >> ( 8 - n ) ) );
}

/// xtime：乘以 x（即 0x02）
uint8_t xtime( uint8_t x )
{
    return static_cast<uint8_t>( ( x << 1 ) ^ ( ( x & 0x80u ) ? 0x1Bu : 0u ) );
}

//--------------------------------------------------------------
// 查表（S 盒 / 逆 S 盒 / Rcon），惰性构造后不再变化
//--------------------------------------------------------------

struct AesTables
{
    uint8_t sbox[ 256 ];
    uint8_t invSbox[ 256 ];
    uint8_t rcon[ 11 ];

    AesTables()
    {
        // S 盒：先求 GF(2^8) 逆元，再做仿射变换
        //   s = b ^ rotl(b,1) ^ rotl(b,2) ^ rotl(b,3) ^ rotl(b,4) ^ 0x63
        for ( int i = 0; i < 256; ++i )
        {
            const uint8_t b = gfInv( static_cast<uint8_t>( i ) );
            const uint8_t s =
                static_cast<uint8_t>( b ^ rotl8( b, 1 ) ^ rotl8( b, 2 )
                                      ^ rotl8( b, 3 ) ^ rotl8( b, 4 ) ^ 0x63u );
            sbox[ i ] = s;
        }
        // 逆 S 盒：由 S 盒直接反查
        for ( int i = 0; i < 256; ++i )
        {
            invSbox[ sbox[ i ] ] = static_cast<uint8_t>( i );
        }
        // Rcon：Rcon[i] = x^(i-1)
        rcon[ 0 ] = 0;
        rcon[ 1 ] = 0x01;
        for ( int i = 2; i <= 10; ++i )
        {
            rcon[ i ] = xtime( rcon[ i - 1 ] );
        }
    }
};

const AesTables& tables()
{
    static const AesTables t;
    return t;
}

//--------------------------------------------------------------
// 轮密钥与分组运算
//--------------------------------------------------------------

/// 扩展后的密钥：最多 AES-256 的 4*(14+1) = 60 个字
struct AesKey
{
    uint32_t w[ 60 ];
    int nr;  // 轮数：10 / 12 / 14
};

/// 32 位字的 4 个字节各做一次 S 盒替换
uint32_t subWord( uint32_t w )
{
    const AesTables& t = tables();
    return ( static_cast<uint32_t>( t.sbox[ ( w >> 24 ) & 0xFFu ] ) << 24 )
           | ( static_cast<uint32_t>( t.sbox[ ( w >> 16 ) & 0xFFu ] ) << 16 )
           | ( static_cast<uint32_t>( t.sbox[ ( w >> 8 ) & 0xFFu ] ) << 8 )
           | static_cast<uint32_t>( t.sbox[ w & 0xFFu ] );
}

/// 密钥扩展：密钥长度须为 16 / 24 / 32 字节
bool keyExpansion( const uint8_t* key, size_t keyLen, AesKey& out )
{
    if ( key == nullptr )
    {
        return false;
    }
    if ( keyLen != 16 && keyLen != 24 && keyLen != 32 )
    {
        return false;
    }

    const int nk    = static_cast<int>( keyLen / 4 );
    out.nr          = nk + 6;
    const int total = 4 * ( out.nr + 1 );

    for ( int i = 0; i < nk; ++i )
    {
        out.w[ i ] = ( static_cast<uint32_t>( key[ 4 * i ] ) << 24 )
                     | ( static_cast<uint32_t>( key[ 4 * i + 1 ] ) << 16 )
                     | ( static_cast<uint32_t>( key[ 4 * i + 2 ] ) << 8 )
                     | static_cast<uint32_t>( key[ 4 * i + 3 ] );
    }

    uint8_t rc = 0x01;
    for ( int i = nk; i < total; ++i )
    {
        uint32_t temp = out.w[ i - 1 ];
        if ( ( i % nk ) == 0 )
        {
            // RotWord + SubWord + Rcon
            temp = static_cast<uint32_t>( ( temp << 8 ) | ( temp >> 24 ) );
            temp = subWord( temp ) ^ ( static_cast<uint32_t>( rc ) << 24 );
            rc   = xtime( rc );
        }
        else if ( nk > 6 && ( i % nk ) == 4 )
        {
            temp = subWord( temp );
        }
        out.w[ i ] = out.w[ i - nk ] ^ temp;
    }
    return true;
}

/// 异或轮密钥（offset 为字下标）
void addRoundKey( uint8_t s[ 16 ], const uint32_t* w, int offset )
{
    for ( int c = 0; c < 4; ++c )
    {
        const uint32_t k = w[ offset + c ];
        s[ 4 * c + 0 ]   = static_cast<uint8_t>( s[ 4 * c + 0 ] ^ ( k >> 24 ) );
        s[ 4 * c + 1 ]   = static_cast<uint8_t>( s[ 4 * c + 1 ] ^ ( k >> 16 ) );
        s[ 4 * c + 2 ]   = static_cast<uint8_t>( s[ 4 * c + 2 ] ^ ( k >> 8 ) );
        s[ 4 * c + 3 ]   = static_cast<uint8_t>( s[ 4 * c + 3 ] ^ k );
    }
}

/// SubBytes
void subBytes( uint8_t s[ 16 ], const uint8_t* box )
{
    for ( int i = 0; i < 16; ++i )
    {
        s[ i ] = box[ s[ i ] ];
    }
}

/// ShiftRows：第 r 行循环左移 r 字节
void shiftRows( uint8_t s[ 16 ] )
{
    uint8_t t[ 16 ];
    memcpy( t, s, 16 );
    for ( int r = 1; r < 4; ++r )
    {
        for ( int c = 0; c < 4; ++c )
        {
            s[ 4 * c + r ] = t[ 4 * ( ( c + r ) % 4 ) + r ];
        }
    }
}

/// InvShiftRows：第 r 行循环右移 r 字节
void invShiftRows( uint8_t s[ 16 ] )
{
    uint8_t t[ 16 ];
    memcpy( t, s, 16 );
    for ( int r = 1; r < 4; ++r )
    {
        for ( int c = 0; c < 4; ++c )
        {
            s[ 4 * c + r ] = t[ 4 * ( ( c - r + 4 ) % 4 ) + r ];
        }
    }
}

/// MixColumns
void mixColumns( uint8_t s[ 16 ] )
{
    for ( int c = 0; c < 4; ++c )
    {
        uint8_t* p       = s + 4 * c;
        const uint8_t a0 = p[ 0 ];
        const uint8_t a1 = p[ 1 ];
        const uint8_t a2 = p[ 2 ];
        const uint8_t a3 = p[ 3 ];
        p[ 0 ]           = static_cast<uint8_t>(
            xtime( a0 ) ^ static_cast<uint8_t>( xtime( a1 ) ^ a1 ) ^ a2 ^ a3 );
        p[ 1 ] = static_cast<uint8_t>(
            a0 ^ xtime( a1 ) ^ static_cast<uint8_t>( xtime( a2 ) ^ a2 ) ^ a3 );
        p[ 2 ] = static_cast<uint8_t>(
            a0 ^ a1 ^ xtime( a2 ) ^ static_cast<uint8_t>( xtime( a3 ) ^ a3 ) );
        p[ 3 ] = static_cast<uint8_t>( static_cast<uint8_t>( xtime( a0 ) ^ a0 )
                                       ^ a1 ^ a2 ^ xtime( a3 ) );
    }
}

/// InvMixColumns
void invMixColumns( uint8_t s[ 16 ] )
{
    for ( int c = 0; c < 4; ++c )
    {
        uint8_t* p       = s + 4 * c;
        const uint8_t a0 = p[ 0 ];
        const uint8_t a1 = p[ 1 ];
        const uint8_t a2 = p[ 2 ];
        const uint8_t a3 = p[ 3 ];
        p[ 0 ] = static_cast<uint8_t>( gfMul( a0, 14 ) ^ gfMul( a1, 11 )
                                       ^ gfMul( a2, 13 ) ^ gfMul( a3, 9 ) );
        p[ 1 ] = static_cast<uint8_t>( gfMul( a0, 9 ) ^ gfMul( a1, 14 )
                                       ^ gfMul( a2, 11 ) ^ gfMul( a3, 13 ) );
        p[ 2 ] = static_cast<uint8_t>( gfMul( a0, 13 ) ^ gfMul( a1, 9 )
                                       ^ gfMul( a2, 14 ) ^ gfMul( a3, 11 ) );
        p[ 3 ] = static_cast<uint8_t>( gfMul( a0, 11 ) ^ gfMul( a1, 13 )
                                       ^ gfMul( a2, 9 ) ^ gfMul( a3, 14 ) );
    }
}

/// 128 位大端计数器递增
void incrementCounter( uint8_t ctr[ 16 ] )
{
    for ( int i = 15; i >= 0; --i )
    {
        if ( ++ctr[ i ] != 0 )
        {
            break;
        }
    }
}

/// 单块加密（轮密钥已展开）
void encryptBlock( const AesKey& ks, const uint8_t in[ 16 ], uint8_t out[ 16 ] )
{
    const AesTables& t = tables();
    uint8_t s[ 16 ];
    memcpy( s, in, 16 );

    addRoundKey( s, ks.w, 0 );
    for ( int round = 1; round < ks.nr; ++round )
    {
        subBytes( s, t.sbox );
        shiftRows( s );
        mixColumns( s );
        addRoundKey( s, ks.w, round * 4 );
    }
    subBytes( s, t.sbox );
    shiftRows( s );
    addRoundKey( s, ks.w, ks.nr * 4 );

    memcpy( out, s, 16 );
}

/// 单块解密（轮密钥已展开）
void decryptBlock( const AesKey& ks, const uint8_t in[ 16 ], uint8_t out[ 16 ] )
{
    const AesTables& t = tables();
    uint8_t s[ 16 ];
    memcpy( s, in, 16 );

    addRoundKey( s, ks.w, ks.nr * 4 );
    for ( int round = ks.nr - 1; round >= 1; --round )
    {
        invShiftRows( s );
        subBytes( s, t.invSbox );
        addRoundKey( s, ks.w, round * 4 );
        invMixColumns( s );
    }
    invShiftRows( s );
    subBytes( s, t.invSbox );
    addRoundKey( s, ks.w, 0 );

    memcpy( out, s, 16 );
}

}  // namespace

bool YAes::aesEncryptBlock( const uint8_t* key,
                            size_t keyLen,
                            const uint8_t in[ 16 ],
                            uint8_t out[ 16 ] )
{
    if ( key == nullptr || in == nullptr || out == nullptr )
    {
        return false;
    }
    AesKey ks;
    if ( !keyExpansion( key, keyLen, ks ) )
    {
        return false;
    }
    encryptBlock( ks, in, out );
    return true;
}

bool YAes::aesDecryptBlock( const uint8_t* key,
                            size_t keyLen,
                            const uint8_t in[ 16 ],
                            uint8_t out[ 16 ] )
{
    if ( key == nullptr || in == nullptr || out == nullptr )
    {
        return false;
    }
    AesKey ks;
    if ( !keyExpansion( key, keyLen, ks ) )
    {
        return false;
    }
    decryptBlock( ks, in, out );
    return true;
}

bool YAes::aesCtrCrypt( const uint8_t* key,
                        size_t keyLen,
                        const uint8_t iv[ 16 ],
                        const uint8_t* in,
                        size_t inLen,
                        uint8_t* out )
{
    if ( key == nullptr || iv == nullptr )
    {
        return false;
    }
    if ( inLen > 0 && ( in == nullptr || out == nullptr ) )
    {
        return false;
    }
    AesKey ks;
    if ( !keyExpansion( key, keyLen, ks ) )
    {
        return false;
    }

    uint8_t counter[ 16 ];
    memcpy( counter, iv, 16 );

    size_t off = 0;
    while ( off < inLen )
    {
        uint8_t stream[ 16 ];
        encryptBlock( ks, counter, stream );
        const size_t n = ( 16 < inLen - off ) ? 16 : ( inLen - off );
        for ( size_t i = 0; i < n; ++i )
        {
            out[ off + i ] =
                static_cast<uint8_t>( in[ off + i ] ^ stream[ i ] );
        }
        off += n;
        incrementCounter( counter );
    }
    return true;
}

bool YAes::aesCfbEncrypt( const uint8_t* key,
                          size_t keyLen,
                          const uint8_t iv[ 16 ],
                          const uint8_t* in,
                          size_t inLen,
                          uint8_t* out )
{
    if ( key == nullptr || iv == nullptr )
    {
        return false;
    }
    if ( inLen > 0 && ( in == nullptr || out == nullptr ) )
    {
        return false;
    }
    AesKey ks;
    if ( !keyExpansion( key, keyLen, ks ) )
    {
        return false;
    }

    // 反馈寄存器：初始为 IV，之后装入密文块（整块反馈）
    uint8_t feedback[ 16 ];
    memcpy( feedback, iv, 16 );

    size_t off = 0;
    while ( off < inLen )
    {
        uint8_t stream[ 16 ];
        encryptBlock( ks, feedback, stream );
        const size_t n = ( 16 < inLen - off ) ? 16 : ( inLen - off );
        for ( size_t i = 0; i < n; ++i )
        {
            const uint8_t c =
                static_cast<uint8_t>( in[ off + i ] ^ stream[ i ] );
            out[ off + i ] = c;
            feedback[ i ]  = c;
        }
        off += n;
    }
    return true;
}

bool YAes::aesCfbDecrypt( const uint8_t* key,
                          size_t keyLen,
                          const uint8_t iv[ 16 ],
                          const uint8_t* in,
                          size_t inLen,
                          uint8_t* out )
{
    if ( key == nullptr || iv == nullptr )
    {
        return false;
    }
    if ( inLen > 0 && ( in == nullptr || out == nullptr ) )
    {
        return false;
    }
    AesKey ks;
    if ( !keyExpansion( key, keyLen, ks ) )
    {
        return false;
    }

    // 解密侧反馈寄存器同样装入**密文块**（不是解密出的明文）
    uint8_t feedback[ 16 ];
    memcpy( feedback, iv, 16 );

    size_t off = 0;
    while ( off < inLen )
    {
        uint8_t stream[ 16 ];
        encryptBlock( ks, feedback, stream );
        const size_t n = ( 16 < inLen - off ) ? 16 : ( inLen - off );
        for ( size_t i = 0; i < n; ++i )
        {
            out[ off + i ] =
                static_cast<uint8_t>( in[ off + i ] ^ stream[ i ] );
            feedback[ i ] = in[ off + i ];
        }
        off += n;
    }
    return true;
}

void YAes::aesRandomIv( uint8_t iv[ 16 ] )
{
    if ( iv == nullptr )
    {
        return;
    }
    if ( secureRandomBytes( iv, 16 ) )
    {
        return;
    }
    // 系统熵源不可用时退化为 std::random_device（弱一些但不静默失败）
    std::random_device rd;
    for ( int i = 0; i < 16; ++i )
    {
        iv[ i ] = static_cast<uint8_t>( rd() & 0xFFu );
    }
}

}  // namespace yy
