/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   循环冗余校验（CRC）与 Adler-32 校验和
 *          纯头文件实现，无第三方依赖。提供一次性计算与流式（传入上一次
 *          的运行值）两种用法，覆盖工业/网络协议最常用的几种 CRC 变体。
 * @file    checksum.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - CRC32：zlib/PNG/Ethernet 标准参数（poly=0xEDB88320 反射，init=0xFFFFFFFF，
 *   xorout=0xFFFFFFFF），校验串 "123456789" => 0xCBF43926。
 * - CRC16-CCITT-FALSE：poly=0x1021，init=0xFFFF，不反射，xorout=0x0000，
 *   校验串 "123456789" => 0x29B1。
 * - CRC16-Modbus：poly=0xA001（0x8005
 * 反射），init=0xFFFF，反射，xorout=0x0000， 校验串 "123456789" => 0x4B37。
 * - Adler32：zlib 同款，校验串 "123456789" => 0x091E01DE，空串 => 0x00000001。
 * - 流式用法：把上一次返回值作为最后一个参数传入即可，首次传 0（CRC32/Adler32）
 *   或 0xFFFF（CRC16）；CRC32/Adler32 的运行值已含 init/xor 语义，直接串接。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>

namespace yy {

namespace detail {

/// CRC32 反射多项式查找表（惰性构造，C++11 起静态局部初始化线程安全）
inline const uint32_t* crc32Table()
{
    static uint32_t table[ 256 ];
    static bool ready = []()
    {
        for ( uint32_t i = 0; i < 256; ++i )
        {
            uint32_t c = i;
            for ( int k = 0; k < 8; ++k )
            {
                c = ( c & 1 ) ? ( 0xEDB88320u ^ ( c >> 1 ) ) : ( c >> 1 );
            }
            table[ i ] = c;
        }
        return true;
    }();
    (void)ready;
    return table;
}

/// CRC16 高位在前（不反射）查找表：poly=0x1021
inline const uint16_t* crc16CcittTable()
{
    static uint16_t table[ 256 ];
    static bool ready = []()
    {
        for ( uint32_t i = 0; i < 256; ++i )
        {
            uint16_t c = static_cast<uint16_t>( i << 8 );
            for ( int k = 0; k < 8; ++k )
            {
                c = ( c & 0x8000 )
                        ? static_cast<uint16_t>( ( c << 1 ) ^ 0x1021 )
                        : static_cast<uint16_t>( c << 1 );
            }
            table[ i ] = c;
        }
        return true;
    }();
    (void)ready;
    return table;
}

/// CRC16 低位在前（反射）查找表：poly=0xA001（Modbus）
inline const uint16_t* crc16ModbusTable()
{
    static uint16_t table[ 256 ];
    static bool ready = []()
    {
        for ( uint32_t i = 0; i < 256; ++i )
        {
            uint16_t c = static_cast<uint16_t>( i );
            for ( int k = 0; k < 8; ++k )
            {
                c = ( c & 1 ) ? static_cast<uint16_t>( ( c >> 1 ) ^ 0xA001 )
                              : static_cast<uint16_t>( c >> 1 );
            }
            table[ i ] = c;
        }
        return true;
    }();
    (void)ready;
    return table;
}

}  // namespace detail

/************************************************************************
 * @class   YChecksum
 * @brief   循环冗余校验（CRC）与 Adler-32 校验和
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * 一次性：YChecksum::crc32(data, len)；流式：crc = YChecksum::crc32(data, len,
 * crc)
 ************************************************************************/
class YChecksum
{
public:
    /************************************************************************
     * @brief   CRC32 校验（zlib/PNG/Ethernet 标准）
     * @param   data 数据指针（nullptr 或 len 为 0 时只返回当前 crc）
     * @param   len 数据字节长度
     * @param   crc 上一次的运行值（首次传 0）
     * @return  uint32_t CRC32 校验值（已含最终 xor）
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * 一次性：YChecksum::crc32(data, len)；流式：crc = YChecksum::crc32(data,
     * len, crc)
     ************************************************************************/
    static inline uint32_t crc32( const void* data,
                                  size_t len,
                                  uint32_t crc = 0 )
    {
        const uint32_t* table = detail::crc32Table();
        uint32_t c            = crc ^ 0xFFFFFFFFu;
        const uint8_t* p      = static_cast<const uint8_t*>( data );
        for ( size_t i = 0; i < len; ++i )
        {
            c = table[ ( c ^ p[ i ] ) & 0xFF ] ^ ( c >> 8 );
        }
        return c ^ 0xFFFFFFFFu;
    }

    /************************************************************************
     * @brief   CRC16-CCITT-FALSE 校验（poly=0x1021，init=0xFFFF，不反射）
     * @param   data 数据指针
     * @param   len 数据字节长度
     * @param   crc 上一次的运行值（首次传 0xFFFF）
     * @return  uint16_t CRC16 校验值
     * @date    2026-12-09
     ************************************************************************/
    static inline uint16_t crc16Ccitt( const void* data,
                                       size_t len,
                                       uint16_t crc = 0xFFFF )
    {
        const uint16_t* table = detail::crc16CcittTable();
        const uint8_t* p      = static_cast<const uint8_t*>( data );
        uint16_t c            = crc;
        for ( size_t i = 0; i < len; ++i )
        {
            c = static_cast<uint16_t>( table[ ( ( c >> 8 ) ^ p[ i ] ) & 0xFF ]
                                       ^ ( c << 8 ) );
        }
        return c;
    }

    /************************************************************************
     * @brief   CRC16-Modbus 校验（poly=0xA001 反射，init=0xFFFF）
     * @param   data 数据指针
     * @param   len 数据字节长度
     * @param   crc 上一次的运行值（首次传 0xFFFF）
     * @return  uint16_t CRC16 校验值
     * @date    2026-12-09
     ************************************************************************/
    static inline uint16_t crc16Modbus( const void* data,
                                        size_t len,
                                        uint16_t crc = 0xFFFF )
    {
        const uint16_t* table = detail::crc16ModbusTable();
        const uint8_t* p      = static_cast<const uint8_t*>( data );
        uint16_t c            = crc;
        for ( size_t i = 0; i < len; ++i )
        {
            c = static_cast<uint16_t>( table[ ( c ^ p[ i ] ) & 0xFF ]
                                       ^ ( c >> 8 ) );
        }
        return c;
    }

    /************************************************************************
     * @brief   Adler-32 校验和（zlib 同款）
     * @param   data 数据指针
     * @param   len 数据字节长度
     * @param   adler 上一次的运行值（首次传 1）
     * @return  uint32_t Adler-32 校验值
     * @date    2026-12-09
     * **********************************************************************
     * @remarks
     * 空串返回 0x00000001
     ************************************************************************/
    static inline uint32_t adler32( const void* data,
                                    size_t len,
                                    uint32_t adler = 1 )
    {
        const uint32_t kMod    = 65521u;  // 最大小于 65536 的素数
        const uint32_t kMaxLen = 5552u;   // 保证累加不溢出 uint32 的最大块长
        const uint8_t* p       = static_cast<const uint8_t*>( data );
        uint32_t s1            = adler & 0xFFFFu;
        uint32_t s2            = ( adler >> 16 ) & 0xFFFFu;
        size_t off             = 0;
        while ( off < len )
        {
            size_t block = ( len - off > kMaxLen ) ? kMaxLen : ( len - off );
            for ( size_t i = 0; i < block; ++i )
            {
                s1 += p[ off + i ];
                s2 += s1;
            }
            s1 %= kMod;
            s2 %= kMod;
            off += block;
        }
        return ( s2 << 16 ) | s1;
    }
};

}  // namespace yy
