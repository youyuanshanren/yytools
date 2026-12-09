/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统扩展（yy::fs::walkDir / matchPattern / glob /
 *          copyTree / chmod / access）使用演示
 * @file    demo_fs_ext.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - 自包含演示，不联网；全部临时数据建在 yy::fs::TempDir 中，退出时自动清理
 * ************************************************************************/
#include <cstdio>
#include <string>
#include <vector>

#include "yy/debug_log.h"
#include "yy/fs.h"
#include "yy/fs_ext.h"

namespace {

/************************************************************************
 * @brief   写一个文本文件（自动创建父目录）
 * @param   path    文件路径
 * @param   content 文件内容
 * @return  bool 写入成功返回 true
 ************************************************************************/
bool writeText( const std::string& path, const std::string& content )
{
    yy::fs::file f;
    if ( !f.open( path, 'w' ) )
    {
        return false;
    }
    const size_t n = f.write( content );
    f.close();
    return n == content.size();
}

/************************************************************************
 * @brief   读出文本文件内容
 * @param   path 文件路径
 * @return  std::string 文件内容
 ************************************************************************/
std::string readText( const std::string& path )
{
    yy::fs::file f;
    if ( !f.open( path, 'r' ) )
    {
        return std::string();
    }
    const std::string s = f.readAll();
    f.close();
    return s;
}

/************************************************************************
 * @brief   打印一个布尔结果
 * @param   label 结果标签
 * @param   value 结果值
 ************************************************************************/
void show( const char* label, bool value )
{
    std::printf( "  %-42s : %s\n", label, value ? "true" : "false" );
}

}  // namespace

int main()
{
    // 日志同步输出，保证与 printf 的输出顺序一致（不依赖 library_guard）
    yy::MessageLoggerCtrl::setSyncType();

    std::printf( "=== File System Extension Demo ===\n" );

    // 全部演示数据放在临时目录中，析构时自动递归删除
    yy::fs::TempDir work( ".", "yy_demo_fs_ext_" );
    if ( !work.ok() )
    {
        std::printf( "create temp dir failed\n" );
        return 1;
    }
    const std::string root = work.path();
    std::printf( "temp dir: %s\n", root.c_str() );

    // 构造测试目录树：
    //   root/a.txt        root/b.log        root/.hidden
    //   root/sub/c.txt    root/sub/d.dat
    //   root/sub/deep/e.txt
    const std::string sub     = yy::fs::pathJoin( root, "sub" );
    const std::string deep    = yy::fs::pathJoin( sub, "deep" );
    const std::string fileTxt = yy::fs::pathJoin( root, "a.txt" );
    const std::string fileLog = yy::fs::pathJoin( root, "b.log" );
    const std::string fileHid = yy::fs::pathJoin( root, ".hidden" );
    const std::string fileC   = yy::fs::pathJoin( sub, "c.txt" );
    const std::string fileD   = yy::fs::pathJoin( sub, "d.dat" );
    const std::string fileE   = yy::fs::pathJoin( deep, "e.txt" );

    yy::fs::makeDirs( deep );
    writeText( fileTxt, "content-A" );
    writeText( fileLog, "content-B" );
    writeText( fileHid, "hidden" );
    writeText( fileC, "content-C" );
    writeText( fileD, "content-D" );
    writeText( fileE, "content-E" );

    // ----------------------------------------------------------------
    // 1) walkDir：递归遍历
    // ----------------------------------------------------------------
    std::printf( "\n[Test 1] walkDir - full traversal\n" );
    {
        int files = 0;
        int dirs  = 0;
        const int total = yy::fs::walkDir(
            root,
            [&]( const std::string& /*path*/,
                 const std::string& name,
                 bool isDir,
                 int depth ) {
                std::printf( "  depth=%d %-8s %s\n",
                             depth,
                             isDir ? "[dir]" : "[file]",
                             name.c_str() );
                if ( isDir )
                {
                    ++dirs;
                }
                else
                {
                    ++files;
                }
            } );
        std::printf( "  walked=%d, dirs=%d, files=%d\n", total, dirs, files );
        show( "walked == 8 (2 dirs + 6 files)", total == 8 );
        show( "files == 6", files == 6 );
        show( "dirs == 2", dirs == 2 );
    }

    std::printf( "\n[Test 2] walkDir - maxDepth / include flags / skipHidden\n" );
    {
        // 返回值 = 遍历到的条目总数；cb = 实际回调出去的条目数
        int cb    = 0;
        int total = yy::fs::walkDir(
            root,
            [&]( const std::string&, const std::string&, bool, int ) { ++cb; },
            yy::fs::WalkOptions{ false, true, true, 0, false } );
        std::printf( "  maxDepth=0 total=%d cb=%d\n", total, cb );
        show( "maxDepth=0 -> only direct children (4)", total == 4 && cb == 4 );

        cb    = 0;
        total = yy::fs::walkDir(
            root,
            [&]( const std::string&, const std::string&, bool, int ) { ++cb; },
            yy::fs::WalkOptions{ false, false, true, -1, false } );
        std::printf( "  includeDirs=false total=%d cb=%d\n", total, cb );
        show( "includeDirs=false -> cb files only (6)", total == 8 && cb == 6 );

        cb    = 0;
        total = yy::fs::walkDir(
            root,
            [&]( const std::string&, const std::string&, bool, int ) { ++cb; },
            yy::fs::WalkOptions{ false, true, true, -1, true } );
        std::printf( "  skipHidden=true total=%d cb=%d\n", total, cb );
        show( "skipHidden=true -> hidden excluded (7)", total == 7 && cb == 7 );
    }

    // ----------------------------------------------------------------
    // 3) matchPattern：fnmatch 风格匹配
    // ----------------------------------------------------------------
    std::printf( "\n[Test 3] matchPattern\n" );
    {
        show( "\"a.txt\"  vs \"*.txt\"", yy::fs::matchPattern( "a.txt", "*.txt" ) );
        show( "\"a.txt\"  vs \"?.txt\"", yy::fs::matchPattern( "a.txt", "?.txt" ) );
        show( "\"a.txt\"  vs \"[ab].txt\"", yy::fs::matchPattern( "a.txt", "[ab].txt" ) );
        show( "\"a.txt\"  vs \"[!ab].txt\"", yy::fs::matchPattern( "a.txt", "[!ab].txt" ) );
        show( "\"a.txt\"  vs \"*.log\"", yy::fs::matchPattern( "a.txt", "*.log" ) );
        show( "\"abc\"    vs \"a?c\"", yy::fs::matchPattern( "abc", "a?c" ) );
    }

    // ----------------------------------------------------------------
    // 4) glob：通配符查找
    // ----------------------------------------------------------------
    std::printf( "\n[Test 4] glob\n" );
    {
        const std::vector<std::string> g1 = yy::fs::glob( root + "/*.txt" );
        std::printf( "  pattern %s/*.txt -> %zu\n", root.c_str(), g1.size() );
        for ( const auto& p : g1 )
        {
            std::printf( "    %s\n", p.c_str() );
        }
        show( "root/*.txt -> 1 entry (a.txt)", g1.size() == 1 );

        const std::vector<std::string> g2 = yy::fs::glob( root + "/**/*.txt" );
        std::printf( "  pattern %s/**/*.txt -> %zu\n", root.c_str(), g2.size() );
        for ( const auto& p : g2 )
        {
            std::printf( "    %s\n", p.c_str() );
        }
        // a.txt + sub/c.txt + sub/deep/e.txt
        show( "root/**/*.txt -> 3 entries", g2.size() == 3 );

        const std::vector<std::string> g3 = yy::fs::glob( root + "/sub/*" );
        std::printf( "  pattern %s/sub/* -> %zu\n", root.c_str(), g3.size() );
        for ( const auto& p : g3 )
        {
            std::printf( "    %s\n", p.c_str() );
        }
        // '*' 不跨目录：sub/c.txt, sub/d.dat（不含 sub/deep/e.txt）
        show( "root/sub/* -> 2 entries ('*' not cross '/')", g3.size() == 2 );
    }

    // ----------------------------------------------------------------
    // 5) copyTree：递归复制目录树
    // ----------------------------------------------------------------
    std::printf( "\n[Test 5] copyTree\n" );
    {
        const std::string dst = yy::fs::pathJoin( root, "copy_dst" );
        show( "copyTree(sub -> copy_dst)", yy::fs::copyTree( sub, dst ) );

        const std::string dstC = yy::fs::pathJoin( dst, "c.txt" );
        const std::string dstD = yy::fs::pathJoin( dst, "d.dat" );
        const std::string dstE = yy::fs::pathJoin( dst, "deep", "e.txt" );
        std::printf( "  copied files: %zu\n",
                     yy::fs::glob( dst + "/**/*" ).size() );
        show( "dst/c.txt content == src content",
              readText( dstC ) == readText( fileC ) );
        show( "dst/d.dat content == src content",
              readText( dstD ) == readText( fileD ) );
        show( "dst/deep/e.txt content == src content",
              readText( dstE ) == readText( fileE ) );
        std::printf( "  dst/c.txt content: '%s'\n", readText( dstC ).c_str() );

        // overwrite=false：已存在文件不覆盖
        writeText( dstC, "OVERWRITTEN" );
        yy::fs::copyTree( sub, dst, false );
        show( "overwrite=false keeps old content",
              readText( dstC ) == "OVERWRITTEN" );
        // overwrite=true：覆盖
        yy::fs::copyTree( sub, dst, true );
        show( "overwrite=true restores content",
              readText( dstC ) == readText( fileC ) );
    }

    // ----------------------------------------------------------------
    // 6) chmod / access：权限设置与检测
    // ----------------------------------------------------------------
    std::printf( "\n[Test 6] chmod / access\n" );
    {
        show( "access(a.txt, Read) before chmod",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Read ) );
        show( "access(a.txt, Write) before chmod",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Write ) );
        show( "access(a.txt, Execute) before chmod",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Execute ) );

        show( "chmod(a.txt, 0644)", yy::fs::chmod( fileTxt, 0644 ) );
        show( "access(a.txt, Read) after chmod 0644",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Read ) );
        show( "access(a.txt, Execute) after chmod 0644",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Execute ) );

        show( "chmod(a.txt, 0755)", yy::fs::chmod( fileTxt, 0755 ) );
        show( "access(a.txt, Execute) after chmod 0755",
              yy::fs::access( fileTxt, yy::fs::AccessMode::Execute ) );

        show( "access(missing file, Read)",
              yy::fs::access( yy::fs::pathJoin( root, "nope.txt" ),
                              yy::fs::AccessMode::Read ) );
        show( "chmod(missing file) fails",
              !yy::fs::chmod( yy::fs::pathJoin( root, "nope.txt" ), 0644 ) );
    }

    std::printf( "\n=== File System Extension demo completed! ===\n" );
    return 0;
}
