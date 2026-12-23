/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   高性能内存分配
 *          系统分配器直通 + 对齐封装，配套 STL 分配器与容器便捷别名。
 * @file    memory.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 后端可替换设计：
 * - 当前实现为系统分配器直通：Linux/Android/QNX 上 align<=16 走
 *   malloc/free，align>16 走 posix_memalign；Windows 统一走
 *   _aligned_malloc/_aligned_free（保证 free 无需对齐参数即可正确释放）。
 * - 接口层面已预留后端切换钩子：
 *   1) free/alloc 均带长度参数（free 的 n 预留给池后端按大小归桶，如
 *      sblock 池）；
 *   2) alloc 带对齐参数，mimalloc（MIT 许可，官方支持
 *      Linux/Android(API 21+)/Windows，QNX 可经其 POSIX 兼容层适配）
 *      可作为可选编译后端无缝引入，仅需替换 memory.cpp 内部实现，
 *      头文件接口不变；
 *   3) stl_allocator 不持有状态，天然兼容任意满足同约束的后端。
 *
 * 线程安全：系统分配器本身线程安全，本模块无共享可变状态。
 *
 * 重要约定：free(p, n) 的 n 必须与 alloc 时传入的长度一致
 * （当前后端仅做校验性占位，未来池后端依赖它做正确回收）；
 * realloc 结果按 16 对齐，原块若为 >16 大对齐且需保持对齐，
 * 请改用 alloc + memcpy + free 组合。
 ************************************************************************/
#pragma once

#include <cstddef>
#include <deque>
#include <list>
#include <map>
#include <new>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   分配 n 字节、按 align 对齐的内存
 * @param   n 字节数（为 0 时返回 nullptr）
 * @param   align 对齐要求：须为 2 的幂且 <=256，默认 16
 * @return  void* 成功返回内存指针；align 非法或分配失败返回 nullptr
 * **********************************************************************
 * @remarks
 * align 为默认值（16）及以下时退化到 malloc/free（系统分配器已保证
 * max_align_t 对齐，Windows 上退化为 _aligned_malloc(n, 16)）
 ************************************************************************/
class YMemory
{
public:
    static YY_API void* alloc( size_t n, size_t align = 16 );

    /************************************************************************
     * @brief   释放 alloc/zalloc/realloc 返回的内存
     * @param   p 内存指针（nullptr 安全，直接忽略）
     * @param   n 必须与 alloc/zalloc 时传入的字节数一致
     * **********************************************************************
     * @remarks
     * n 为池后端预留参数（按大小归桶），当前系统分配器后端不使用；
     * 严禁将 malloc/::new 等其它来源的指针传入本函数
     ************************************************************************/
    static YY_API void free( void* p, size_t n );

    /************************************************************************
     * @brief   重新分配内存并保留 min(old_n, new_n) 字节的旧数据
     * @param   p 原内存指针（nullptr 等价于 alloc(new_n)）
     * @param   old_n 原字节数（必须与当初分配时一致）
     * @param   new_n 新字节数（为 0 时释放原块并返回 nullptr）
     * @return  void* 新内存指针（16 对齐）；失败返回 nullptr 且原块仍有效
     * **********************************************************************
     * @remarks
     * 采用"新分配 + 拷贝 + 释放旧块"的通用实现：posix_memalign/
     * _aligned_malloc 指针上直接调用系统 realloc 的行为跨平台不可靠
     * （QNX/Android 等），且无法从指针恢复原对齐
     ************************************************************************/
    static YY_API void* realloc( void* p, size_t old_n, size_t new_n );

    /************************************************************************
     * @brief   分配 n 字节并清零（等价 alloc + memset 0）
     * @param   n 字节数（为 0 时返回 nullptr）
     * @param   align 对齐要求：须为 2 的幂且 <=256，默认 16
     * @return  void* 成功返回内存指针（内容全 0）；非法参数或失败返回 nullptr
     * **********************************************************************
     * @remarks
     * POSIX 上 align<=16 时走 calloc，大块可复用系统零页，免 memset
     ************************************************************************/
    static YY_API void* zalloc( size_t n, size_t align = 16 );
};

/************************************************************************
 * @brief   基于 YMemory::alloc/free 的 C++17 STL 分配器（满足最小分配器要求）
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * - allocate 调 YMemory::alloc(n * sizeof(T), max(alignof(T), 16))；
 * - deallocate 调 YMemory::free，分配失败抛 std::bad_alloc；
 * - 无状态分配器：is_always_equal = true，支持 rebind 与跨类型
 *   拷贝/转换构造；
 * - 后端可替换：stl_allocator 不绑定具体实现，配合 memory.cpp 内部
 *   实现替换（sblock 池 / mimalloc）即可整体切换
 ************************************************************************/
template <class T>
class stl_allocator
{
public:
    using value_type                             = T;
    using size_type                              = std::size_t;
    using difference_type                        = std::ptrdiff_t;
    using propagate_on_container_move_assignment = std::true_type;
    using is_always_equal                        = std::true_type;

    template <class U>
    struct rebind
    {
        using other = stl_allocator<U>;
    };

    /************************************************************************
     * @brief   默认构造无状态的 stl_allocator
     * **********************************************************************
     * @remarks
     ************************************************************************/
    stl_allocator() noexcept = default;

    /************************************************************************
     * @brief   从其它元素类型的 stl_allocator 转换构造（无状态，忽略实参）
     * @tparam U 其它元素类型
     * **********************************************************************
     * @remarks
     ************************************************************************/
    template <class U>
    stl_allocator( const stl_allocator<U>& ) noexcept
    {
    }

    /************************************************************************
     * @brief   分配 n 个 T 元素的连续内存
     * @param   n 元素个数（0 时返回 nullptr）
     * @return  T* 内存指针，失败抛 std::bad_alloc
     * **********************************************************************
     * @remarks
     ************************************************************************/
    T* allocate( size_type n )
    {
        if ( n == 0 )
        {
            return nullptr;
        }
        // 对齐取 alignof(T) 与默认 16 的较大值（上限 256，与 YMemory::alloc
        // 约定一致）
        size_type align = alignof( T ) > 16 ? alignof( T ) : 16;
        if ( align > 256 )
        {
            align = 256;
        }
        void* p =
            YMemory::alloc( static_cast<size_t>( n ) * sizeof( T ), align );
        if ( p == nullptr )
        {
            throw std::bad_alloc();
        }
        return static_cast<T*>( p );
    }

    /************************************************************************
     * @brief   释放 allocate 返回的内存
     * @param   p 内存指针
     * @param   n 元素个数（须与 allocate 时一致）
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void deallocate( T* p, size_type n ) noexcept
    {
        if ( p == nullptr )
        {
            return;
        }
        YMemory::free( p, static_cast<size_t>( n ) * sizeof( T ) );
    }
};

/// 不同元素类型的 stl_allocator 互相兼容
template <class T, class U>
inline bool operator==( const stl_allocator<T>&,
                        const stl_allocator<U>& ) noexcept
{
    return true;
}

template <class T, class U>
inline bool operator!=( const stl_allocator<T>&,
                        const stl_allocator<U>& ) noexcept
{
    return false;
}

/// 便捷容器别名（使用 yy::stl_allocator 分配内存）
template <class T>
using yy_vector = std::vector<T, stl_allocator<T>>;

template <class T>
using yy_list = std::list<T, stl_allocator<T>>;

template <class T>
using yy_deque = std::deque<T, stl_allocator<T>>;

template <class K, class V, class Compare = std::less<K>>
using yy_map = std::map<K, V, Compare, stl_allocator<std::pair<const K, V>>>;

template <class K,
          class V,
          class Hash     = std::hash<K>,
          class KeyEqual = std::equal_to<K>>
using yy_unordered_map = std::
    unordered_map<K, V, Hash, KeyEqual, stl_allocator<std::pair<const K, V>>>;

template <class T, class Compare = std::less<T>>
using yy_set = std::set<T, Compare, stl_allocator<T>>;

template <class T, class Hash = std::hash<T>, class KeyEqual = std::equal_to<T>>
using yy_unordered_set =
    std::unordered_set<T, Hash, KeyEqual, stl_allocator<T>>;

}  // namespace yy
