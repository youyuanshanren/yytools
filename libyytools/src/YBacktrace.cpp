/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   调用栈采集实现（见 yy/YBacktrace.h）
 * @file    backtrace.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - POSIX（Linux/Android/QNX）：使用 _Unwind_Backtrace 逐帧回溯（比 glibc
 *   execinfo 的 backtrace() 更通用，bionic/QNX 均支持），再用 dladdr 取符号
 *   名、abi::__cxa_demangle 还原 C++ 可读名。
 * - Windows：CaptureStackBackTrace 取地址，dbghelp 的 SymFromAddr 解析符号。
 *   首次调用时 SymInitialize，之后复用进程句柄。
 ************************************************************************/
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "yy/YBacktrace.h"

#include <cstdio>
#include <cstring>

#if defined( _WIN32 )
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// MinGW 的 dbghelp.h 依赖 windows.h 先行定义 LONG/PCSTR 等基础类型，
// 必须先包含 windows.h（MSVC 的 SDK 头自带依赖链无此要求）。
#include <windows.h>
#include <dbghelp.h>
#pragma comment( lib, "dbghelp.lib" )
#else
#include <cstdlib>
#include <cxxabi.h>
#include <dlfcn.h>
#include <unwind.h>
#endif

namespace yy {

#if !defined( _WIN32 )

namespace {

/// _Unwind_Backtrace 回调上下文：把每帧 PC 收集到固定缓冲区
struct BacktraceCtx
{
    void** pcs;  ///< 输出缓冲区
    int max;     ///< 缓冲区容量
    int count;   ///< 已收集帧数
};

_Unwind_Reason_Code unwindCallback( struct _Unwind_Context* ctx, void* arg )
{
    BacktraceCtx* c = static_cast<BacktraceCtx*>( arg );
    if ( c->count >= c->max )
    {
        return _URC_END_OF_STACK;
    }
    void* pc = reinterpret_cast<void*>( _Unwind_GetIP( ctx ) );
    if ( pc != nullptr )
    {
        c->pcs[ c->count++ ] = pc;
    }
    return _URC_NO_REASON;
}

}  // namespace

std::string YBacktrace::backtraceString( int skip, int maxDepth )
{
    if ( maxDepth <= 0 )
    {
        return {};
    }
    constexpr int kMax = 128;
    void* pcs[ kMax ];
    int n = ( maxDepth > kMax ) ? kMax : maxDepth;
    BacktraceCtx ctx { pcs, n, 0 };
    _Unwind_Backtrace( unwindCallback, &ctx );

    std::string out;
    char line[ 1024 ];
    for ( int i = skip; i < ctx.count; ++i )
    {
        Dl_info info;
        std::memset( &info, 0, sizeof( info ) );
        if ( dladdr( pcs[ i ], &info ) != 0 && info.dli_sname != nullptr )
        {
            int status      = 0;
            char* demangled = abi::__cxa_demangle(
                info.dli_sname, nullptr, nullptr, &status );
            const char* name   = ( status == 0 && demangled != nullptr )
                                     ? demangled
                                     : info.dli_sname;
            const char* module = ( info.dli_fname != nullptr ) ? info.dli_fname
                                                               : "?";
            void* sym_addr     = ( info.dli_saddr != nullptr ) ? info.dli_saddr
                                                               : pcs[ i ];
            long long offset =
                static_cast<long long>( reinterpret_cast<char*>( pcs[ i ] )
                                        - reinterpret_cast<char*>( sym_addr ) );
            std::snprintf( line,
                           sizeof( line ),
                           "#%02d %p  %s + %lld  (%s)\n",
                           i - skip,
                           pcs[ i ],
                           name,
                           offset,
                           module );
            std::free( demangled );
        }
        else
        {
            std::snprintf(
                line, sizeof( line ), "#%02d %p\n", i - skip, pcs[ i ] );
        }
        out += line;
    }
    return out;
}

#else  // Windows

// MinGW 的 dbghelp.h 不声明 Sym* 系列函数；检测到后退化为仅输出
// 地址（不做符号解析），保证编译通过。MSVC 正常走 DbgHelp 路径。
#if defined( __MINGW32__ ) || defined( __MINGW64__ )
#define YY_BACKTRACE_NO_DBGHELP 1
#endif

std::string YBacktrace::backtraceString( int skip, int maxDepth )
{
    if ( maxDepth <= 0 )
    {
        return {};
    }
    constexpr int kMax = 128;
    int n              = ( maxDepth > kMax ) ? kMax : maxDepth;
    void* pcs[ kMax ];
    USHORT frames =
        CaptureStackBackTrace( 0, static_cast<USHORT>( n ), pcs, nullptr );

#ifdef YY_BACKTRACE_NO_DBGHELP
    // MinGW：仅输出地址，无符号解析
    std::string out;
    char line[ 64 ];
    for ( USHORT i = static_cast<USHORT>( skip ); i < frames; ++i )
    {
        std::snprintf( line, sizeof( line ), "#%02d %p\n", i - skip, pcs[ i ] );
        out += line;
    }
    return out;
#else
    // 初始化符号解析（进程级一次即可）
    static bool symReady = []()
    {
        SymSetOptions( SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES
                       | SYMOPT_UNDNAME );
        return SymInitialize( GetCurrentProcess(), nullptr, TRUE ) == TRUE;
    }();
    (void)symReady;

    std::string out;
    char line[ 1024 ];
    for ( USHORT i = static_cast<USHORT>( skip ); i < frames; ++i )
    {
        DWORD64 addr = reinterpret_cast<DWORD64>( pcs[ i ] );
        char buf[ sizeof( SYMBOL_INFO ) + 256 ] = { 0 };
        SYMBOL_INFO* sym  = reinterpret_cast<SYMBOL_INFO*>( buf );
        sym->SizeOfStruct = sizeof( SYMBOL_INFO );
        sym->MaxNameLen   = 255;
        DWORD64 disp      = 0;
        if ( SymFromAddr( GetCurrentProcess(), addr, &disp, sym ) == TRUE )
        {
            std::snprintf( line,
                           sizeof( line ),
                           "#%02d %p  %s + %llu\n",
                           i - skip,
                           pcs[ i ],
                           sym->Name,
                           static_cast<unsigned long long>( disp ) );
        }
        else
        {
            std::snprintf(
                line, sizeof( line ), "#%02d %p\n", i - skip, pcs[ i ] );
        }
        out += line;
    }
    return out;
#endif
}

#endif

void YBacktrace::printBacktrace( FILE* out, int skip, int maxDepth )
{
    if ( out == nullptr )
    {
        out = stderr;
    }
    std::string trace = YBacktrace::backtraceString( skip, maxDepth );
    if ( trace.empty() )
    {
        std::fprintf( out, "(backtrace unavailable)\n" );
        return;
    }
    std::fputs( trace.c_str(), out );
    std::fflush( out );
}

}  // namespace yy
