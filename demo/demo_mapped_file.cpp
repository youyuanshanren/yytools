/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::MappedFile 内存映射文件使用演示
 * @file    demo_mapped_file.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <cstdio>
#include <cstring>
#include <string>

#include "yy/fs.h"
#include "yy/mapped_file.h"

int main()
{
    yy::fs::TempDir tmp( "", "yytools_mmap_" );
    if ( !tmp.ok() )
    {
        std::printf( "临时目录创建失败\n" );
        return 1;
    }
    const std::string path = tmp.path() + "/data.bin";

    std::printf( "==== 写映射 ====\n" );
    const size_t size = 64 * 1024;
    {
        yy::MappedFile mf;
        if ( !mf.open( path, size, true ) )
        {
            std::printf( "写映射打开失败\n" );
            return 1;
        }
        std::printf( "映射地址 : %p\n", mf.data() );
        std::printf( "映射长度 : %zu 字节\n", mf.size() );

        char* p = static_cast<char*>( mf.data() );
        for ( size_t i = 0; i < size; ++i )
        {
            p[ i ] = static_cast<char>( i % 251 );
        }
        // 末尾写个可读标记，便于校验
        static const char kEndMark[] = "YYTOOLS-END";
        std::memcpy( p + size - 12, kEndMark, sizeof( kEndMark ) );

        if ( !mf.flush() )
        {
            std::printf( "刷回失败\n" );
            return 1;
        }
        std::printf( "刷回成功\n" );
    }

    std::printf( "\n==== 只读映射读回 ====\n" );
    {
        yy::MappedFile mf;
        if ( !mf.open( path ) )
        {
            std::printf( "只读映射打开失败\n" );
            return 1;
        }
        std::printf( "映射长度 : %zu 字节\n", mf.size() );
        const char* p = static_cast<const char*>( mf.data() );

        bool same = true;
        for ( size_t i = 0; i < size - 12; ++i )
        {
            if ( p[ i ] != static_cast<char>( i % 251 ) )
            {
                same = false;
                break;
            }
        }
        std::printf( "内容逐字节比对 : %s\n", same ? "一致" : "不一致" );
        std::printf( "末尾标记       : %s\n", p + size - 12 );
        if ( !same )
        {
            return 1;
        }
    }

    std::printf( "\n==== 移动语义 ====\n" );
    {
        yy::MappedFile a;
        if ( !a.open( path ) )
        {
            std::printf( "只读映射打开失败\n" );
            return 1;
        }
        yy::MappedFile b( std::move( a ) );
        std::printf( "移动构造后 : b 有效=%d, a 有效=%d, b 大小=%zu\n",
                     b ? 1 : 0, a ? 1 : 0, b.size() );

        yy::MappedFile c;
        c = std::move( b );
        std::printf( "移动赋值后 : c 有效=%d, b 有效=%d, c 大小=%zu\n",
                     c ? 1 : 0, b ? 1 : 0, c.size() );
        c.close();
        std::printf( "close 后   : c 有效=%d\n", c ? 1 : 0 );
    }

    std::printf( "\n文件大小（磁盘上）: %lld 字节\n",
                 static_cast<long long>( yy::fs::fsize( path ) ) );

    return 0;
}
