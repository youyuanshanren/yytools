/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   高性能内存分配实现（系统分配器直通 + 对齐封装）
 * @file    memory.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 后端切换说明：本文件是对外接口的唯一实现点，未来引入 coost
 * sblock 池或 mimalloc（MIT 许可，支持 Linux/Android/Windows，
 * QNX 可经 POSIX 兼容层适配）作为可选编译后端时，仅需替换本文件
 * 内部实现，yy/YMemory.h 接口不变。
 ************************************************************************/
#include "yy/YMemory.h"

#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <malloc.h>  // _aligned_malloc / _aligned_free / _aligned_realloc
#endif

namespace yy {

namespace {

/// 校验对齐要求：须为 2 的幂且 <= 256
inline bool isValidAlign( size_t align )
{
    return align != 0 && align <= 256 && ( align & ( align - 1 ) ) == 0;
}

}  // namespace

void* YMemory::alloc( size_t n, size_t align )
{
    if ( n == 0 || !isValidAlign( align ) )
    {
        return nullptr;
    }
    if ( align <= 16 )
    {
        // 默认对齐（<=16）退化到系统基础分配器（已保证 max_align_t 对齐）
#ifdef _WIN32
        // Windows 统一走 _aligned_malloc，保证 free() 无需对齐参数即可正确释放
        return _aligned_malloc( n, 16 );
#else
        return std::malloc( n );
#endif
    }
#ifdef _WIN32
    return _aligned_malloc( n, align );
#else
    // Linux/Android/QNX：posix_memalign（align>16 时必为 sizeof(void*) 的
    // 2 的幂倍数，满足其前置条件）
    void* p = nullptr;
    if ( posix_memalign( &p, align, n ) != 0 )
    {
        return nullptr;
    }
    return p;
#endif
}

void YMemory::free( void* p, size_t n )
{
    // n 预留给未来池后端（如 coost sblock 按大小归桶），当前后端不使用
    (void)n;
    if ( p == nullptr )
    {
        return;
    }
#ifdef _WIN32
    _aligned_free( p );
#else
    std::free( p );
#endif
}

void* YMemory::realloc( void* p, size_t old_n, size_t new_n )
{
    if ( new_n == 0 )
    {
        YMemory::free( p, old_n );
        return nullptr;
    }
    if ( p == nullptr )
    {
        return YMemory::YMemory::alloc( new_n );
    }
    // 通用实现：新分配 + 拷贝 + 释放旧块。
    // 不直接调用系统 realloc：posix_memalign/_aligned_malloc 指针上的
    // realloc 行为跨平台不可靠（QNX/Android 等），且无法从指针恢复原对齐。
    // 注意：新块按 16 对齐；原块若为 >16 大对齐，需保持对齐时请改用
    // alloc + memcpy + free 组合。
    void* q = YMemory::alloc( new_n );
    if ( q != nullptr )
    {
        size_t copy = ( old_n < new_n ) ? old_n : new_n;
        memcpy( q, p, copy );
        YMemory::free( p, old_n );
    }
    return q;
}

void* YMemory::zalloc( size_t n, size_t align )
{
    if ( n == 0 || !isValidAlign( align ) )
    {
        return nullptr;
    }
    void* p = nullptr;
#if !defined( _WIN32 )
    if ( align <= 16 )
    {
        // calloc 通常可复用系统零页，大块分配免 memset，性能更优
        return std::calloc( 1, n );
    }
    p = YMemory::alloc( n, align );
#else
    p = YMemory::alloc( n, align );
#endif
    if ( p != nullptr )
    {
        memset( p, 0, n );
    }
    return p;
}

}  // namespace yy
