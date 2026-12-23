/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   UUID v4 生成与格式校验（纯头文件，不依赖 libuuid）
 * @file    uuid.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * - uuidGenerate()：生成 RFC 4122 v4 格式 UUID 字符串（8-4-4-4-12 小写 hex），
 *   随机源来自 yy::threadRandom()（mt19937_64，已按线程播种，线程安全）；
 *   v4 置位规则：第 7 字节高 4 位 = 0100（版本 4），第 9 字节最高 2 位 =
 * 10（variant）。
 * - isUuid()：仅校验 8-4-4-4-12 的 hex 分段格式，接受大小写混排。
 * 注意：随机源非加密安全，安全要求高的场景请使用系统 CSPRNG。
 ************************************************************************/
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

#include "yy/YRandom.h"

namespace yy {

/************************************************************************
 * @brief   生成 UUID v4 字符串
 * @return  std::string 形如 "f47ac10b-58cc-4372-a567-0e02b2c3d479"（小写）
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YUuid
{
public:
    static inline std::string uuidGenerate()
    {
        uint8_t bytes[ 16 ];
        const uint64_t r1 = randU64();
        const uint64_t r2 = randU64();
        std::memcpy( bytes, &r1, sizeof( r1 ) );
        std::memcpy( bytes + 8, &r2, sizeof( r2 ) );

        // 置位 version = 4、variant = 10xx（RFC 4122）
        bytes[ 6 ] = static_cast<uint8_t>( ( bytes[ 6 ] & 0x0F ) | 0x40 );
        bytes[ 8 ] = static_cast<uint8_t>( ( bytes[ 8 ] & 0x3F ) | 0x80 );

        static const char* hex_digits = "0123456789abcdef";
        std::string out;
        out.reserve( 36 );
        for ( int i = 0; i < 16; ++i )
        {
            if ( i == 4 || i == 6 || i == 8 || i == 10 )
            {
                out.push_back( '-' );
            }
            out.push_back( hex_digits[ bytes[ i ] >> 4 ] );
            out.push_back( hex_digits[ bytes[ i ] & 0x0F ] );
        }
        return out;
    }

    /************************************************************************
     * @brief   校验字符串是否为 UUID 格式（8-4-4-4-12 分段 hex）
     * @param   str
     * @return  true 表示格式合法（大小写均可）；false 表示格式不合法
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static inline bool isUuid( std::string_view str )
    {
        if ( str.size() != 36 )
        {
            return false;
        }
        for ( size_t i = 0; i < str.size(); ++i )
        {
            const char c = str[ i ];
            if ( i == 8 || i == 13 || i == 18 || i == 23 )
            {
                if ( c != '-' )
                {
                    return false;
                }
            }
            else if ( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' )
                         || ( c >= 'A' && c <= 'F' ) ) )
            {
                return false;
            }
        }
        return true;
    }
};

}  // namespace yy
