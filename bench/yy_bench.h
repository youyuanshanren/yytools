/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   极简微基准设施：多次采样取中位数 / min / max / 波动范围，
 *          附 DoNotOptimize 防编译器优化屏障。不引入 Google Benchmark
 *          等外部框架（与"Catch2 已内置、框架不自研"的取舍一致）。
 * @file    yy_bench.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * - 用法：
 *   @code
 *   #include "bench/yy_bench.h"
 *   YY_BENCH("string.find", 1000000, { text.find(needle); })
 *   int main(int argc, char** argv) { return yy::bench::main(argc, argv); }
 *   @endcode
 *   或注册后手动调用 yy::bench::run(name, iterations, fn)。
 * - run() 将 iterations 次迭代分成 kSampleCount 个采样批，每批独立计时，
 *   输出每操作耗时的中位数 / 均值 / min / max / p50 / p95 / p99 / 波动范围
 *   与吞吐量（ops/s = 1e9 / median）；
 * - DoNotOptimize 把结果值压入 asm 内存屏障，防止循环体被整体优化掉；
 * - 基准结果只用于同一机器、相邻提交间的相对比较，
 *   不得作为跨机器 / 跨编译器的绝对结论（README 已写明）；
 * - --list 只列出基准名不执行；--filter= substr 只执行名字含 substr 的基准。
 ************************************************************************/
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#if defined( _MSC_VER )
#include <intrin.h>
#endif

#include "yy/export.h"

namespace yy {
namespace bench {

/************************************************************************
 * @brief   防优化屏障：阻止编译器将 v 视为死代码剔除
 * @param   v 待"使用"的值
 * **********************************************************************
 * @remarks
 * GCC / Clang 用空 asm 约束；MSVC 用 volatile 写屏障
 ************************************************************************/
template <class T>
inline void DoNotOptimize( T&& v )
{
#if defined( _MSC_VER )
    static_cast<void>( v );
    (void) _ReadWriteBarrier();
#else
    asm volatile( "" : : "r,m"( v ) : "memory" );
#endif
}

/************************************************************************
 * @brief   内存屏障：阻止编译器跨屏障重排 / 缓存内存状态
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline void ClobberMemory()
{
#if defined( _MSC_VER )
    (void) _ReadWriteBarrier();
#else
    asm volatile( "" : : : "memory" );
#endif
}

/************************************************************************
 * @brief   单个基准的采样结果（单位：ns/op）
 * @date    2026-12-21
 ************************************************************************/
struct SampleResult
{
    double median    = 0;  ///< 中位数（代表值）
    double mean      = 0;  ///< 算术均值（与中位数对比反映分布偏斜）
    double min       = 0;  ///< 最快采样
    double max       = 0;  ///< 最慢采样
    double p50       = 0;  ///< 第 50 百分位
    double p95       = 0;  ///< 第 95 百分位（尾部抖动参考）
    double p99       = 0;  ///< 第 99 百分位（长尾参考）
    double spread    = 0;  ///< 波动范围：(max - min) / median
    double opsPerSec = 0;  ///< 吞吐量：1e9 / median（ops/s）
    int64_t iters    = 0;  ///< 总迭代次数
};

/************************************************************************
 * @brief   线性插值分位数（要求 samples 已升序排序）
 * @param   samples 已排序的采样值序列
 * @param   q 分位（0.0 ~ 1.0，如 0.95 表示 p95）
 * @return  分位值；空输入返回 0
 * **********************************************************************
 * @remarks
 * 采用常见线性插值：idx = q * (n - 1)，取相邻样本按小数部分加权。
 ************************************************************************/
inline double percentile( const std::vector<double>& samples, double q )
{
    if ( samples.empty() )
    {
        return 0;
    }
    const double idx  = q * static_cast<double>( samples.size() - 1 );
    const std::size_t lo = static_cast<std::size_t>( idx );
    const std::size_t hi = ( lo + 1 < samples.size() ) ? ( lo + 1 ) : lo;
    const double frac   = idx - static_cast<double>( lo );
    return samples[ lo ] + ( samples[ hi ] - samples[ lo ] ) * frac;
}

/************************************************************************
 * @brief   基准注册表条目（--list 与 main 分发用）
 * @date    2026-12-21
 ************************************************************************/
struct BenchEntry
{
    std::string name;
    int64_t iterations;
    void ( *fn )();
};

/************************************************************************
 * @brief   全局基准注册表（进程内唯一）
 * @return  注册表引用
 * **********************************************************************
 * @remarks
 * 函数内静态，规避静态初始化次序问题（YY_BENCH 可在任何 TU 使用）
 ************************************************************************/
inline std::vector<BenchEntry>& registry()
{
    static std::vector<BenchEntry>* r = new std::vector<BenchEntry>();
    return *r;
}

/************************************************************************
 * @brief   注册一个基准
 * @param   name 基准名（--list / --filter 匹配用）
 * @param   iterations 总迭代次数（分成 7 个采样批执行）
 * @param   fn 每次迭代执行的函数（无参）
 * **********************************************************************
 * @remarks
 ************************************************************************/
inline void add( const char* name, int64_t iterations, void ( *fn )() )
{
    registry().push_back( BenchEntry{ name, iterations, fn } );
}

/************************************************************************
 * @brief   执行一个已注册的基准并打印结果
 * @param   name 基准名
 * @param   iterations 总迭代次数
 * @param   fn 单次迭代函数
 * @return  采样结果
 * **********************************************************************
 * @remarks
 * 采样策略：kSampleCount 个采样批，每批 iterations/kSampleCount 次迭代，
 * 独立计时换算 ns/op 后统计。丢弃首批（预热：页缓存 / 分支预测）。
 ************************************************************************/
inline SampleResult run( const char* name, int64_t iterations, void ( *fn )() )
{
    constexpr int kSampleCount = 7;
    const int64_t per_sample =
        ( iterations + kSampleCount - 1 ) / kSampleCount;

    std::vector<double> samples;
    samples.reserve( kSampleCount );

    for ( int s = 0; s < kSampleCount; ++s )
    {
        const auto t0 = std::chrono::steady_clock::now();
        for ( int64_t i = 0; i < per_sample; ++i )
        {
            fn();
        }
        ClobberMemory();
        const auto t1 = std::chrono::steady_clock::now();
        const double ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>( t1 - t0 )
                .count()
            / static_cast<double>( per_sample );
        // 首批作预热不参与统计
        if ( s > 0 )
        {
            samples.push_back( ns );
        }
    }

    std::sort( samples.begin(), samples.end() );
    SampleResult r;
    r.iters = per_sample * static_cast<int64_t>( samples.size() );
    r.min   = samples.empty() ? 0 : samples.front();
    r.max   = samples.empty() ? 0 : samples.back();
    r.median =
        samples.empty() ? 0 : samples[ samples.size() / 2 ];
    if ( !samples.empty() )
    {
        double sum = 0;
        for ( double s : samples )
        {
            sum += s;
        }
        r.mean = sum / static_cast<double>( samples.size() );
    }
    r.spread =
        ( r.median > 0 ) ? ( ( r.max - r.min ) / r.median ) : 0;
    r.p50       = percentile( samples, 0.50 );
    r.p95       = percentile( samples, 0.95 );
    r.p99       = percentile( samples, 0.99 );
    r.opsPerSec = ( r.median > 0 ) ? ( 1e9 / r.median ) : 0;

    std::printf( "%-32s  median=%10.1f ns/op  mean=%10.1f  ops/s=%12.0f  "
                 "(iters=%lld)\n",
                 name,
                 r.median,
                 r.mean,
                 r.opsPerSec,
                 static_cast<long long>( r.iters ) );
    std::printf( "%-32s    min=%10.1f  max=%10.1f  spread=%5.1f%%  "
                 "p50=%10.1f  p95=%10.1f  p99=%10.1f\n",
                 "",
                 r.min,
                 r.max,
                 r.spread * 100.0,
                 r.p50,
                 r.p95,
                 r.p99 );
    std::fflush( stdout );
    return r;
}

/************************************************************************
 * @brief   注册宏：基准函数体为块表达式
 * @param   name 基准名
 * @param   iters 总迭代次数
 * @param   ... 循环体（{ ... } 内可含多条语句）
 * **********************************************************************
 * @remarks
 * 展开为一个静态注册对象 + 适配函数，构造期写入注册表
 ************************************************************************/
#define YY_BENCH_CAT2( a, b ) a##b
#define YY_BENCH_CAT( a, b ) YY_BENCH_CAT2( a, b )
#define YY_BENCH_UNIQ( base ) YY_BENCH_CAT( base, __LINE__ )

#define YY_BENCH( name, iters, ... )                                          \
    static void YY_BENCH_UNIQ( yy_bench_adapter_ )( )                         \
    {                                                                         \
        __VA_ARGS__;                                                          \
    }                                                                         \
    static bool YY_BENCH_UNIQ( yy_bench_reg_ )( )                             \
    {                                                                         \
        ::yy::bench::add( name, iters, &YY_BENCH_UNIQ( yy_bench_adapter_ ) ); \
        return true;                                                          \
    }                                                                         \
    static const bool YY_BENCH_UNIQ( yy_bench_registered_ ) =                 \
        YY_BENCH_UNIQ( yy_bench_reg_ )( )

/************************************************************************
 * @brief   基准主入口：支持 --list 与 --filter= substr
 * @param   argc / argv 命令行参数
 * @return  进程退出码（0 成功）
 * **********************************************************************
 * @remarks
 * - --list            只列出全部基准名，不执行
 * - --filter= substr  只执行名字含 substr 的基准
 * - 无参数            执行全部基准
 ************************************************************************/
inline int main( int argc, char** argv )
{
    bool do_list   = false;
    const char* filter = nullptr;
    for ( int i = 1; i < argc; ++i )
    {
        if ( std::strcmp( argv[ i ], "--list" ) == 0 )
        {
            do_list = true;
        }
        else if ( std::strncmp( argv[ i ], "--filter=", 9 ) == 0 )
        {
            filter = argv[ i ] + 9;
        }
    }

    if ( do_list )
    {
        for ( const auto& e : registry() )
        {
            std::printf( "%s\n", e.name.c_str() );
        }
        return 0;
    }

    for ( const auto& e : registry() )
    {
        if ( filter != nullptr
             && e.name.find( filter ) == std::string::npos )
        {
            continue;
        }
        run( e.name.c_str(), e.iterations, e.fn );
    }
    return 0;
}

}  // namespace bench
}  // namespace yy
