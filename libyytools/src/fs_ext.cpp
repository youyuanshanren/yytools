/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   文件系统扩展模块实现（POSIX/Windows 原生 API，不用 std::filesystem）
 * @file    fs_ext.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks QNX libc++8 无 std::filesystem，本实现完全基于 opendir/readdir/
 *          stat/lstat/chmod/access 与 FindFirstFile/_chmod/_access 等原生接口
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/fs_ext.h"

#include "yy/debug_log.h"

// 平台差异隔离：Windows 用 Win32/CRT，Android/QNX/Linux 走 POSIX 分支。
// 注意：Android 也定义 __linux__，因此不能用 __linux__ 覆盖 Android。
#if defined( _WIN32 )
#include <io.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <windows.h>
#elif defined( __ANDROID__ )
// Android(bionic)：lstat/realpath/chmod/access 均为标准 POSIX 语义
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#elif defined( __QNX__ ) || defined( __QNXNTO__ )
// QNX：libc++8 下同样是 POSIX 语义
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#else
// Linux / 其它 POSIX
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace yy {
namespace fs {

namespace {

/************************************************************************
 * @brief   字符类解析结果
 * **********************************************************************
 * @remarks
 ************************************************************************/
struct CharClass
{
    bool valid { false };   // 是否解析出了合法字符类
    bool negate { false };  // 是否取反（'!' 或 '^' 开头）
    char set[ 256 ] { 0 };  // 允许出现的字符
};

/************************************************************************
 * @brief   解析形如 "[a-z0-9]" / "[!abc]" 的字符类
 * @param   pat 模式串
 * @param   pos '[' 所在位置
 * @param   out 解析结果
 * @return  size_t 字符类结束位置（']' 之后）；解析失败返回 0
 * **********************************************************************
 * @remarks
 ************************************************************************/
size_t parseCharClass( const std::string& pat, size_t pos, CharClass& out )
{
    const size_t n = pat.size();
    size_t       i = pos + 1;
    if ( i >= n )
    {
        return 0;
    }
    if ( pat[ i ] == '!' || pat[ i ] == '^' )
    {
        out.negate = true;
        ++i;
    }
    bool first = true;
    while ( i < n && ( pat[ i ] != ']' || first ) )
    {
        first = false;
        char lo = pat[ i ];
        if ( lo == '\\' && i + 1 < n )
        {
            lo = pat[ i + 1 ];
            i += 2;
        }
        else
        {
            ++i;
        }
        if ( i + 1 < n && pat[ i ] == '-' && pat[ i + 1 ] != ']' )
        {
            char hi = pat[ i + 1 ];
            i += 2;
            if ( static_cast<unsigned char>( hi ) >= static_cast<unsigned char>( lo ) )
            {
                for ( int c = static_cast<unsigned char>( lo );
                      c <= static_cast<unsigned char>( hi );
                      ++c )
                {
                    out.set[ c ] = 1;
                }
            }
            else
            {
                out.set[ static_cast<unsigned char>( lo ) ] = 1;
                out.set[ static_cast<unsigned char>( hi ) ] = 1;
            }
        }
        else
        {
            out.set[ static_cast<unsigned char>( lo ) ] = 1;
        }
    }
    if ( i >= n || pat[ i ] != ']' )
    {
        return 0;
    }
    out.valid = true;
    return i + 1;
}

/************************************************************************
 * @brief   单个路径段内的 fnmatch 风格匹配（递归回溯）
 * @param   s  待匹配串
 * @param   si s 的当前下标
 * @param   p  模式串
 * @param   pi p 的当前下标
 * @return  bool 匹配成功返回 true
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool matchSegment( const std::string& s,
                   size_t si,
                   const std::string& p,
                   size_t pi )
{
    while ( true )
    {
        if ( pi >= p.size() )
        {
            return si >= s.size();
        }
        const char c = p[ pi ];
        if ( c == '*' )
        {
            size_t np = pi;
            while ( np < p.size() && p[ np ] == '*' )
            {
                ++np;
            }
            if ( np >= p.size() )
            {
                return true;
            }
            for ( size_t k = si; k <= s.size(); ++k )
            {
                if ( matchSegment( s, k, p, np ) )
                {
                    return true;
                }
            }
            return false;
        }
        if ( c == '?' )
        {
            if ( si >= s.size() )
            {
                return false;
            }
            ++si;
            ++pi;
            continue;
        }
        if ( c == '[' )
        {
            CharClass cc;
            const size_t next = parseCharClass( p, pi, cc );
            if ( cc.valid )
            {
                if ( si >= s.size() )
                {
                    return false;
                }
                const unsigned char ch = static_cast<unsigned char>( s[ si ] );
                const bool in = cc.set[ ch ] != 0;
                if ( in == cc.negate )
                {
                    return false;
                }
                ++si;
                pi = next;
                continue;
            }
            // 非法字符类：按普通字符 '[' 处理
            if ( si >= s.size() || s[ si ] != '[' )
            {
                return false;
            }
            ++si;
            ++pi;
            continue;
        }
        if ( c == '\\' && pi + 1 < p.size() )
        {
            if ( si >= s.size() || s[ si ] != p[ pi + 1 ] )
            {
                return false;
            }
            ++si;
            pi += 2;
            continue;
        }
        if ( si >= s.size() || s[ si ] != c )
        {
            return false;
        }
        ++si;
        ++pi;
    }
}

/************************************************************************
 * @brief   按路径段匹配（支持 '**' 跨目录）
 * @param   ps 模式段列表
 * @param   pi 模式段当前下标
 * @param   ns 实际路径段列表
 * @param   ni 实际路径段当前下标
 * @return  bool 匹配成功返回 true
 * **********************************************************************
 * @remarks
 * - '**' 可跨零层或多层目录；被 '**' 跨过的隐藏目录（'.' 开头）不参与匹配，
 *   与 shell 通配行为一致。
 ************************************************************************/
bool matchPathSegments( const std::vector<std::string>& ps,
                        size_t pi,
                        const std::vector<std::string>& ns,
                        size_t ni )
{
    if ( pi >= ps.size() )
    {
        return ni >= ns.size();
    }
    if ( ps[ pi ] == "**" )
    {
        // '**' 跨零层或多层目录；隐藏目录不参与匹配（与 shell 一致）
        for ( size_t k = ni; k <= ns.size(); ++k )
        {
            bool hidden = false;
            for ( size_t j = ni; j < k; ++j )
            {
                if ( !ns[ j ].empty() && ns[ j ][ 0 ] == '.' )
                {
                    hidden = true;
                    break;
                }
            }
            if ( hidden )
            {
                break;
            }
            if ( matchPathSegments( ps, pi + 1, ns, k ) )
            {
                return true;
            }
        }
        return false;
    }
    if ( ni >= ns.size() )
    {
        return false;
    }
    const std::string& name = ns[ ni ];
    const std::string& pat  = ps[ pi ];
    // shell 语义：隐藏文件必须由显式以 '.' 开头的模式匹配
    if ( !name.empty() && name[ 0 ] == '.' && ( pat.empty() || pat[ 0 ] != '.' ) )
    {
        return false;
    }
    if ( !matchSegment( name, 0, pat, 0 ) )
    {
        return false;
    }
    return matchPathSegments( ps, pi + 1, ns, ni + 1 );
}

/************************************************************************
 * @brief   按 '/' 切分路径为段列表（忽略空段）
 * @param   path 路径
 * @param   out  段列表输出
 * **********************************************************************
 * @remarks
 ************************************************************************/
void splitSegments( const std::string& path, std::vector<std::string>& out )
{
    size_t i = 0;
    while ( i < path.size() )
    {
        while ( i < path.size() && path[ i ] == '/' )
        {
            ++i;
        }
        size_t j = i;
        while ( j < path.size() && path[ j ] != '/' )
        {
            ++j;
        }
        if ( j > i )
        {
            out.push_back( path.substr( i, j - i ) );
        }
        i = j;
    }
}

#if defined( _WIN32 )

/************************************************************************
 * @brief   判断路径是否为符号链接/重解析点
 * @param   path 路径
 * @return  bool 是符号链接返回 true
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool isSymlink( const std::string& path )
{
    const DWORD attr = ::GetFileAttributesA( path.c_str() );
    if ( attr == INVALID_FILE_ATTRIBUTES )
    {
        return false;
    }
    return ( attr & FILE_ATTRIBUTE_REPARSE_POINT ) != 0;
}

#else

/************************************************************************
 * @brief   判断路径是否为符号链接
 * @param   path 路径
 * @return  bool 是符号链接返回 true
 * **********************************************************************
 * @remarks
 ************************************************************************/
bool isSymlink( const std::string& path )
{
    struct stat st {};
    if ( ::lstat( path.c_str(), &st ) != 0 )
    {
        return false;
    }
    return S_ISLNK( st.st_mode ) != 0;
}

#endif  // _WIN32

#if defined( _WIN32 )

/************************************************************************
 * @brief   获取路径的真实（解析符号链接后）路径
 * @param   path 路径
 * @return  std::string 真实路径；失败返回空串
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::string realPathOf( const std::string& path )
{
    HANDLE h = ::CreateFileA( path.c_str(),
                              0,
                              FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr,
                              OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS,
                              nullptr );
    if ( h == INVALID_HANDLE_VALUE )
    {
        return std::string();
    }
    char        buf[ 4096 ] = { 0 };
    // flags=0：仅取句柄的最终路径（已解析符号链接），
    // 不用 FILE_NAME_NORMALIZED 以免要求 _WIN32_WINNT >= 0x0600
    const DWORD len =
        ::GetFinalPathNameByHandleA( h, buf, sizeof( buf ), 0 );
    ::CloseHandle( h );
    if ( len == 0 || len >= sizeof( buf ) )
    {
        return std::string();
    }
    std::string res( buf, len );
    // 去掉 "\\?\" 前缀，统一为 '/' 分隔
    const std::string prefix = "\\\\?\\";
    if ( res.compare( 0, prefix.size(), prefix ) == 0 )
    {
        res = res.substr( prefix.size() );
    }
    for ( char& c : res )
    {
        if ( c == '\\' )
        {
            c = '/';
        }
    }
    return res;
}

#else

/************************************************************************
 * @brief   获取路径的真实（解析符号链接后）路径
 * @param   path 路径
 * @return  std::string 真实路径；失败返回空串
 * **********************************************************************
 * @remarks
 ************************************************************************/
std::string realPathOf( const std::string& path )
{
    char        buf[ 4096 ] = { 0 };
    const char* p = ::realpath( path.c_str(), buf );
    if ( p == nullptr )
    {
        return std::string();
    }
    return std::string( p );
}

#endif  // _WIN32

/************************************************************************
 * @brief   递归收集目录下的普通文件相对路径
 * @param   root  根目录
 * @param   rel   当前相对路径前缀
 * @param   out   相对路径输出列表
 * **********************************************************************
 * @remarks 不跟随符号链接目录，避免成环。
 ************************************************************************/
void collectFiles( const std::string& root,
                   const std::string& rel,
                   std::vector<std::string>& out )
{
    std::vector<dir::DirEntry> entries;
    {
        dir d;
        if ( !d.open( root ) )
        {
            return;
        }
        for ( auto it = d.begin(); it != d.end(); ++it )
        {
            entries.push_back( *it );
        }
    }
    for ( const auto& e : entries )
    {
        const std::string full = pathJoin( root, e.name );
        const std::string r    = rel.empty() ? e.name : rel + "/" + e.name;
        if ( e.isDir )
        {
            collectFiles( full, r, out );
        }
        else if ( isFile( full ) )
        {
            out.push_back( r );
        }
    }
}

}  // namespace

/************************************************************************
 * @brief   递归遍历目录实现
 * @param   dirPath 当前目录
 * @param   depth   当前目录的直接子项深度
 * @param   fn      回调
 * @param   opts    选项
 * @param   count   已遍历条目计数（含被 include* 过滤掉的条目）
 * **********************************************************************
 * @remarks
 ************************************************************************/
static void walkDirImpl( const std::string& dirPath,
                         int depth,
                         const WalkFn& fn,
                         const WalkOptions& opts,
                         int& count,
                         std::set<std::string>& visited )
{
    // 跟随符号链接时按真实路径去重，避免链接成环导致无限递归
    if ( opts.followSymlinks )
    {
        const std::string real = realPathOf( dirPath );
        if ( !real.empty() )
        {
            if ( !visited.insert( real ).second )
            {
                return;
            }
        }
    }
    std::vector<dir::DirEntry> entries;
    {
        dir d;
        if ( !d.open( dirPath ) )
        {
            return;
        }
        for ( auto it = d.begin(); it != d.end(); ++it )
        {
            entries.push_back( *it );
        }
    }
    for ( const auto& e : entries )
    {
        if ( opts.skipHidden && !e.name.empty() && e.name[ 0 ] == '.' )
        {
            continue;
        }
        const std::string full = pathJoin( dirPath, e.name );
        bool              isDirEntry = e.isDir;
        if ( !isDirEntry && opts.followSymlinks && isSymlink( full ) )
        {
            // 跟随符号链接：按链接目标判断是否为目录
            isDirEntry = isDir( full );
        }
        ++count;
        if ( isDirEntry )
        {
            if ( opts.includeDirs )
            {
                fn( full, e.name, true, depth );
            }
            if ( opts.maxDepth < 0 || depth + 1 <= opts.maxDepth )
            {
                walkDirImpl( full, depth + 1, fn, opts, count, visited );
            }
        }
        else
        {
            if ( opts.includeFiles )
            {
                fn( full, e.name, false, depth );
            }
        }
    }
}

int walkDir( const std::string& root,
             const WalkFn& fn,
             const WalkOptions& opts )
{
    if ( root.empty() || !fn )
    {
        return 0;
    }
    if ( !isDir( root ) )
    {
        yyError( "walkDir: root is not a directory: %s", root.c_str() );
        return 0;
    }
    int                 count   = 0;
    std::set<std::string> visited;
    walkDirImpl( root, 0, fn, opts, count, visited );
    return count;
}

bool matchPattern( const std::string& name, const std::string& pattern )
{
    // 纯 fnmatch 风格：'*' 可跨 '/'，'**' 与 '*' 等价
    return matchSegment( name, 0, pattern, 0 );
}

std::vector<std::string> glob( const std::string& pattern )
{
    std::vector<std::string> out;
    if ( pattern.empty() )
    {
        return out;
    }

#if defined( _WIN32 )
    // Windows 上 '\' 视为路径分隔符
    std::string pat = pattern;
    for ( char& c : pat )
    {
        if ( c == '\\' )
        {
            c = '/';
        }
    }
#else
    const std::string& pat = pattern;
#endif

    // 找第一个通配符位置
    const size_t wc = pat.find_first_of( "*?[" );
    if ( wc == std::string::npos )
    {
        // 无通配符：按字面路径处理
        if ( isFile( pat ) )
        {
            out.push_back( pat );
        }
        return out;
    }

    // 目录前缀：通配符之前最后一个 '/' 之前的部分
    std::string prefix = pat.substr( 0, wc );
    const size_t slash = prefix.rfind( '/' );
    std::string root;
    std::string tail;
    if ( slash == std::string::npos )
    {
        root = ".";
        tail = pat;
    }
    else
    {
        root   = pat.substr( 0, slash );
        tail   = pat.substr( slash + 1 );
        if ( root.empty() )
        {
            root = "/";
        }
    }
    if ( root.empty() )
    {
        root = ".";
    }

    std::vector<std::string> ps;
    splitSegments( tail, ps );
    if ( ps.empty() )
    {
        return out;
    }

    std::vector<std::string> rels;
    collectFiles( root, "", rels );

    for ( const auto& r : rels )
    {
        std::vector<std::string> ns;
        splitSegments( r, ns );
        if ( !matchPathSegments( ps, 0, ns, 0 ) )
        {
            continue;
        }
        if ( root == "." )
        {
            out.push_back( r );
        }
        else
        {
            out.push_back( root + "/" + r );
        }
    }
    std::sort( out.begin(), out.end() );
    return out;
}

/************************************************************************
 * @brief   递归复制目录树实现
 * @param   src       源目录
 * @param   dst       目标目录
 * @param   overwrite 是否覆盖
 * @return  bool 复制成功返回 true
 * **********************************************************************
 * @remarks
 ************************************************************************/
static bool copyTreeImpl( const std::string& src,
                    const std::string& dst,
                    bool overwrite )
{
    if ( !makeDirs( dst ) )
    {
        yyError( "copyTree: cannot create target dir: %s", dst.c_str() );
        return false;
    }
    std::vector<dir::DirEntry> entries;
    {
        dir d;
        if ( !d.open( src ) )
        {
            yyError( "copyTree: cannot open source dir: %s", src.c_str() );
            return false;
        }
        for ( auto it = d.begin(); it != d.end(); ++it )
        {
            entries.push_back( *it );
        }
    }
    for ( const auto& e : entries )
    {
        const std::string s = pathJoin( src, e.name );
        const std::string t = pathJoin( dst, e.name );
        if ( isSymlink( s ) )
        {
            // 不跟随符号链接：跳过并记录日志
            yyInfo( "copyTree: skip symlink: %s", s.c_str() );
            continue;
        }
        if ( e.isDir )
        {
            if ( !copyTreeImpl( s, t, overwrite ) )
            {
                return false;
            }
            continue;
        }
        if ( !overwrite && exists( t ) )
        {
            continue;
        }
        if ( !copyFile( s, t ) )
        {
            yyError( "copyTree: copy file failed: %s -> %s",
                     s.c_str(),
                     t.c_str() );
            return false;
        }
    }
    return true;
}

bool copyTree( const std::string& src, const std::string& dst, bool overwrite )
{
    if ( src.empty() || dst.empty() )
    {
        return false;
    }
    if ( !isDir( src ) )
    {
        yyError( "copyTree: source is not a directory: %s", src.c_str() );
        return false;
    }
    return copyTreeImpl( src, dst, overwrite );
}

bool chmod( const std::string& path, unsigned int mode )
{
    if ( path.empty() )
    {
        return false;
    }
#if defined( _WIN32 )
    // Windows 只有只读/可写两种状态：含写位则可写，否则只读
    const int flags = ( mode & 0200u ) != 0 ? ( _S_IREAD | _S_IWRITE )
                                            : _S_IREAD;
    if ( ::_chmod( path.c_str(), flags ) != 0 )
    {
        yyError( "chmod: failed: %s", path.c_str() );
        return false;
    }
    return true;
#else
    if ( ::chmod( path.c_str(), static_cast<mode_t>( mode & 0777u ) ) != 0 )
    {
        yyError( "chmod: failed: %s", path.c_str() );
        return false;
    }
    return true;
#endif
}

bool access( const std::string& path, AccessMode mode )
{
    if ( path.empty() )
    {
        return false;
    }
#if defined( _WIN32 )
    int flag = 0;
    switch ( mode )
    {
        case AccessMode::Read :
            flag = 4;
            break;
        case AccessMode::Write :
            flag = 2;
            break;
        case AccessMode::Execute :
            yyError( "access: Execute mode is not supported on Windows: %s",
                     path.c_str() );
            return false;
        default :
            return false;
    }
    return ::_access( path.c_str(), flag ) == 0;
#else
    int flag = F_OK;
    switch ( mode )
    {
        case AccessMode::Read :
            flag = R_OK;
            break;
        case AccessMode::Write :
            flag = W_OK;
            break;
        case AccessMode::Execute :
            flag = X_OK;
            break;
        default :
            return false;
    }
    return ::access( path.c_str(), flag ) == 0;
#endif
}

}  // namespace fs
}  // namespace yy
