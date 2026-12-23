/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   轻量随机数封装（mt19937_64），thread_local 实例保证线程安全
 * @file    random.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 纯头文件实现，无需编译进库。
 * - yy::YRandom            ：独立实例，可自行
 * seed，用于需要隔离随机序列的场景；
 * - yy::threadRandom()   ：线程级共享实例（每线程一个，免锁，线程安全）；
 * - yy::randU32() 等     ：全局便捷函数，直接使用线程级共享实例。
 * 注意：std::mt19937_64 非加密安全，勿用于密钥/令牌等安全场景。
 ************************************************************************/
#pragma once

#include <chrono>
#include <cstdint>
#include <cstring>
#include <random>
#include <utility>

#if defined( _WIN32 )
// 系统 CSPRNG：BCryptGenRandom（Win7+）。不用 CRT 的 rand_s，
// 因为它要求在使用方 TU 包含 <stdlib.h> 之前定义 _CRT_RAND_S，
// 本头文件无法保证包含顺序。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// MinGW 的 bcrypt.h / dbghelp.h 依赖 windows.h 先行定义的 LONG/ULONG
// 等基础类型，必须先包含 windows.h（MSVC 的 SDK 头自带依赖链无此要求）。
#include <windows.h>
#include <bcrypt.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace yy {

/************************************************************************
 * @brief   随机数发生器（基于 std::mt19937_64）
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YRandom
{
public:
    /************************************************************************
     * @brief   构造时自动以随机熵播种
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YRandom() { seed(); }

    /************************************************************************
     * @brief   重新播种
     * @param   s 播种值；0 表示自动取随机熵（random_device + 高精度时钟混合）
     * **********************************************************************
     * @remarks
     * 指定相同 s 可获得可复现的随机序列，便于测试与仿真回放。
     ************************************************************************/
    void seed( uint64_t s = 0 )
    {
        if ( s == 0 )
        {
            std::random_device rd;
            s = ( static_cast<uint64_t>( rd() ) << 32 )
                ^ static_cast<uint64_t>( rd() )
                ^ static_cast<uint64_t>( std::chrono::steady_clock::now()
                                             .time_since_epoch()
                                             .count() );
        }
        _engine.seed( s );
    }

    /************************************************************************
     * @brief   生成 32 位无符号随机数
     * @return  返回 uint32_t 类型的值
     * **********************************************************************
     * @remarks
     * 取 64 位输出的高 32 位（mt19937_64 高位质量更好）。
     ************************************************************************/
    uint32_t nextU32() { return static_cast<uint32_t>( _engine() >> 32 ); }

    /************************************************************************
     * @brief   生成 64 位无符号随机数
     * @return  返回 uint64_t 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    uint64_t nextU64() { return _engine(); }

    /************************************************************************
     * @brief   生成区间内均匀分布的随机数
     * @param   min_v
     * @param   max_v
     * @return  两个入参均为整型时返回 int64_t，区间 [min, max] 含两端；
     *          任一入参为浮点时返回 double，区间 [min, max) 上开下闭
     * @date    2026-11-26
     * **********************************************************************
     * @remarks
     * min_v > max_v 时自动交换。采用单模板实现以消除 int 实参在
     * 整型/浮点重载之间的二义性（如 uniform(3, 3)）。
     ************************************************************************/
    template <typename A, typename B>

    /************************************************************************
     * @brief   生成指定区间内均匀分布的随机数
     * @tparam A 下界类型
     * @tparam B 上界类型
     * @param   min_v 区间下界
     * @param   max_v 区间上界
     * @return  入参均为整型时返回 [min,max] 内 int64_t，任一为浮点时返回
     * [min,max) 内 double
     * **********************************************************************
     * @remarks
     * min_v 大于 max_v 时自动交换
     * 单模板实现以消除整型实参在整型/浮点重载间的二义性
     ************************************************************************/
    auto uniform( A min_v, B max_v )
        -> std::conditional_t<std::is_floating_point<A>::value
                                  || std::is_floating_point<B>::value,
                              double,
                              int64_t>
    {
        static_assert(
            std::is_arithmetic<A>::value && std::is_arithmetic<B>::value,
            "uniform() requires arithmetic arguments" );
        using return_t =
            std::conditional_t<std::is_floating_point<A>::value
                                   || std::is_floating_point<B>::value,
                               double,
                               int64_t>;
        return_t lo = static_cast<return_t>( min_v );
        return_t hi = static_cast<return_t>( max_v );
        if ( lo > hi )
        {
            std::swap( lo, hi );
        }
        if constexpr ( std::is_floating_point<return_t>::value )
        {
            std::uniform_real_distribution<double> dist( lo, hi );
            return dist( _engine );
        }
        else
        {
            if ( lo == hi )
            {
                return lo;
            }
            std::uniform_int_distribution<int64_t> dist( lo, hi );
            return dist( _engine );
        }
    }

    /************************************************************************
     * @brief   生成布尔随机值（true / false 等概率）
     * @return  返回 bool 类型的值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool boolean()
    {
        std::uniform_int_distribution<int> dist( 0, 1 );
        return dist( _engine ) != 0;
    }

private:
    std::mt19937_64 _engine;
};

/************************************************************************
 * @brief   获取线程级共享随机实例（每线程一个，免锁，线程安全）
 * @return  返回 YRandom& 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline YRandom& threadRandom()
{
    static thread_local YRandom rng;
    return rng;
}

/************************************************************************
 * @brief   全局便捷函数：32 位无符号随机数
 * @return  返回 uint32_t 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline uint32_t randU32()
{
    return threadRandom().nextU32();
}

/************************************************************************
 * @brief   全局便捷函数：64 位无符号随机数
 * @return  返回 uint64_t 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline uint64_t randU64()
{
    return threadRandom().nextU64();
}

/************************************************************************
 * @brief   全局便捷函数：区间 [min, max] 内均匀分布的整数（含两端）
 * @param   min_v
 * @param   max_v
 * @return  返回 int64_t 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline int64_t randRange( int64_t min_v, int64_t max_v )
{
    return threadRandom().uniform( min_v, max_v );
}

/************************************************************************
 * @brief   全局便捷函数：区间 [min, max) 内均匀分布的浮点数
 * @param   min_v
 * @param   max_v
 * @return  返回 double 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline double randDouble( double min_v, double max_v )
{
    return threadRandom().uniform( min_v, max_v );
}

/************************************************************************
 * @brief   全局便捷函数：布尔随机值
 * @return  返回 bool 类型的值
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline bool randBool()
{
    return threadRandom().boolean();
}

/************************************************************************
 * @brief   生成加密安全的随机字节（适用于密钥、令牌、nonce 等安全场景）
 * @param   buf 输出缓冲区（len 为 0 时直接返回 true）
 * @param   len 需要的字节数
 * @return  true 表示成功填满 buf；false 表示系统熵源不可用
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - Windows：使用 rand_s（CRT 封装 RtlGenRandom），无额外链接依赖。
 * - POSIX（Linux/Android/QNX）：读取 /dev/urandom，每线程缓存一个 fd 避免
 *   反复 open；Android bionic 与 QNX 均提供该设备节点。
 * - 与上方基于 mt19937_64 的随机数不同，本函数输出不可预测，代价是显著更慢，
 *   不要用于普通模拟/洗牌场景。
 ************************************************************************/
inline bool secureRandomBytes( void* buf, size_t len )
{
    if ( len == 0 )
    {
        return true;
    }
    if ( buf == nullptr )
    {
        return false;
    }

#if defined( _WIN32 )
    if ( ::BCryptGenRandom( nullptr,
                            static_cast<PUCHAR>( buf ),
                            static_cast<ULONG>( len ),
                            BCRYPT_USE_SYSTEM_PREFERRED_RNG )
         != 0 )
    {
        return false;
    }
    return true;
#else
    static thread_local int fd = -1;
    if ( fd < 0 )
    {
        fd = ::open( "/dev/urandom", O_RDONLY | O_CLOEXEC );
        if ( fd < 0 )
        {
            return false;
        }
    }
    unsigned char* p = static_cast<unsigned char*>( buf );
    size_t off       = 0;
    while ( off < len )
    {
        ssize_t n = ::read( fd, p + off, len - off );
        if ( n < 0 )
        {
            if ( errno == EINTR )
            {
                continue;
            }
            return false;
        }
        if ( n == 0 )
        {
            return false;
        }
        off += static_cast<size_t>( n );
    }
    return true;
#endif
}

}  // namespace yy
