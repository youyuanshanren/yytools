/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   分块录制文件实现：写入自动分块，读取回放透明跨块，支持
 *          顺序编号策略与索引管理策略，双文件句柄预取切换
 * @file    YChunkedFile.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.2.0
 * @date    2026-12-31
 * **********************************************************************
 * @remarks
 * - Sequential：块文件 `chunk_%08llu.bin` 从 0 连续编号，无索引文件；
 *   读取时仅保存每块起始偏移（8 字节/块），块名按需推导。
 * - Indexed：块文件名为十进制不透明随机串（无扩展名），顺序由块目录内
 *   的二进制索引文件 `index.yyi` 管理；索引记录固定 24 字节：
 *   offset(u64) + size(u64) + key(u64)，小端序编码；读取时索引文件保持
 *   打开、按需读取/二分查找，内存占用 O(1)，适合超大录制数据流式回放。
 * - 读取切块采用双文件句柄：当前块读取期间预先打开下一块，切换时直接
 *   使用预取句柄并再预取后续块。
 ************************************************************************/
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "yy/YChunkedFile.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "yy/YFs.h"

namespace yy {

namespace {

constexpr const char* kChunkPrefix   = "chunk_";
constexpr const char* kChunkSuffix   = ".bin";
constexpr const char* kIndexFileName = "index.yyi";
constexpr uint32_t kIndexVersion     = 1;
constexpr uint32_t kIndexRecordSize  = 24;
constexpr size_t kIndexHeaderSize    = 16;
constexpr uint8_t kIndexMagic[ 8 ] = { 'Y', 'Y', 'C', 'H', 'I', 'D', 'X', '1' };

struct IndexRecord
{
    uint64_t offset { 0 };
    uint64_t size { 0 };
    uint64_t key { 0 };
};

struct ScannedChunk
{
    uint64_t id { 0 };
    int64_t size { 0 };
};

std::string chunkDirOf( const std::string& path )
{
    return path + ".chunks";
}

std::string indexPathOf( const std::string& chunkDir )
{
    return pathJoin( chunkDir, kIndexFileName );
}

std::string sequentialChunkPath( const std::string& chunkDir, uint64_t id )
{
    char name[ 48 ];
    std::snprintf( name,
                   sizeof( name ),
                   "chunk_%08llu.bin",
                   static_cast<unsigned long long>( id ) );
    return pathJoin( chunkDir, name );
}

std::string indexedChunkPath( const std::string& chunkDir, uint64_t key )
{
    return pathJoin( chunkDir, std::to_string( key ) );
}

bool parseSequentialChunkName( const std::string& name, uint64_t& idOut )
{
    const size_t prefixLen = std::strlen( kChunkPrefix );
    const size_t suffixLen = std::strlen( kChunkSuffix );
    if ( name.size() <= prefixLen + suffixLen )
    {
        return false;
    }
    if ( name.compare( 0, prefixLen, kChunkPrefix ) != 0
         || name.compare( name.size() - suffixLen, suffixLen, kChunkSuffix )
                != 0 )
    {
        return false;
    }
    const std::string mid =
        name.substr( prefixLen, name.size() - prefixLen - suffixLen );
    if ( mid.empty() )
    {
        return false;
    }
    uint64_t value = 0;
    for ( char c : mid )
    {
        if ( c < '0' || c > '9' )
        {
            return false;
        }
        const uint64_t digit = static_cast<uint64_t>( c - '0' );
        if ( value > ( UINT64_MAX - digit ) / 10 )
        {
            return false;
        }
        value = value * 10 + digit;
    }
    idOut = value;
    return true;
}

void putU32LE( uint8_t* p, uint32_t v )
{
    p[ 0 ] = static_cast<uint8_t>( v & 0xFF );
    p[ 1 ] = static_cast<uint8_t>( ( v >> 8 ) & 0xFF );
    p[ 2 ] = static_cast<uint8_t>( ( v >> 16 ) & 0xFF );
    p[ 3 ] = static_cast<uint8_t>( ( v >> 24 ) & 0xFF );
}

uint32_t getU32LE( const uint8_t* p )
{
    return static_cast<uint32_t>( p[ 0 ] )
           | ( static_cast<uint32_t>( p[ 1 ] ) << 8 )
           | ( static_cast<uint32_t>( p[ 2 ] ) << 16 )
           | ( static_cast<uint32_t>( p[ 3 ] ) << 24 );
}

void putU64LE( uint8_t* p, uint64_t v )
{
    for ( int i = 0; i < 8; ++i )
    {
        p[ i ] = static_cast<uint8_t>( ( v >> ( 8 * i ) ) & 0xFF );
    }
}

uint64_t getU64LE( const uint8_t* p )
{
    uint64_t v = 0;
    for ( int i = 0; i < 8; ++i )
    {
        v |= static_cast<uint64_t>( p[ i ] ) << ( 8 * i );
    }
    return v;
}

bool seekFile64( FILE* fp, int64_t offset )
{
    if ( fp == nullptr )
    {
        return false;
    }
#ifdef _WIN32
    return _fseeki64( fp, offset, SEEK_SET ) == 0;
#else
    return ::fseeko( fp, static_cast<off_t>( offset ), SEEK_SET ) == 0;
#endif
}

bool writeIndexHeader( FILE* fp )
{
    uint8_t buf[ kIndexHeaderSize ];
    std::memcpy( buf, kIndexMagic, 8 );
    putU32LE( buf + 8, kIndexVersion );
    putU32LE( buf + 12, kIndexRecordSize );
    return seekFile64( fp, 0 )
           && std::fwrite( buf, 1, sizeof( buf ), fp ) == sizeof( buf );
}

bool readIndexHeader( FILE* fp, std::string& error )
{
    uint8_t buf[ kIndexHeaderSize ];
    if ( !seekFile64( fp, 0 )
         || std::fread( buf, 1, sizeof( buf ), fp ) != sizeof( buf ) )
    {
        error = "read index header failed";
        return false;
    }
    if ( std::memcmp( buf, kIndexMagic, 8 ) != 0 )
    {
        error = "index file magic mismatch";
        return false;
    }
    const uint32_t version = getU32LE( buf + 8 );
    const uint32_t recSize = getU32LE( buf + 12 );
    if ( version != kIndexVersion || recSize != kIndexRecordSize )
    {
        error = "unsupported index version or record size";
        return false;
    }
    return true;
}

bool seekIndexRecord( FILE* fp, uint64_t index )
{
    const uint64_t pos64 = static_cast<uint64_t>( kIndexHeaderSize )
                           + index * static_cast<uint64_t>( kIndexRecordSize );
    if ( pos64 > static_cast<uint64_t>( INT64_MAX ) )
    {
        return false;
    }
    return seekFile64( fp, static_cast<int64_t>( pos64 ) );
}

bool writeIndexRecord( FILE* fp, uint64_t index, const IndexRecord& rec )
{
    if ( fp == nullptr || !seekIndexRecord( fp, index ) )
    {
        return false;
    }
    uint8_t buf[ kIndexRecordSize ];
    putU64LE( buf, rec.offset );
    putU64LE( buf + 8, rec.size );
    putU64LE( buf + 16, rec.key );
    return std::fwrite( buf, 1, sizeof( buf ), fp ) == sizeof( buf );
}

bool readIndexRecord( FILE* fp, uint64_t index, IndexRecord& rec )
{
    if ( fp == nullptr || !seekIndexRecord( fp, index ) )
    {
        return false;
    }
    uint8_t buf[ kIndexRecordSize ];
    if ( std::fread( buf, 1, sizeof( buf ), fp ) != sizeof( buf ) )
    {
        return false;
    }
    rec.offset = getU64LE( buf );
    rec.size   = getU64LE( buf + 8 );
    rec.key    = getU64LE( buf + 16 );
    return true;
}

uint64_t generateOpaqueKey()
{
    static std::atomic<uint64_t> seq { 0 };
    const uint64_t nowNs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch() )
            .count() );
    uint64_t z = nowNs
                 ^ ( seq.fetch_add( 1, std::memory_order_relaxed )
                     * 0x9E3779B97F4A7C15ULL );
    z += 0x9E3779B97F4A7C15ULL;
    z = ( z ^ ( z >> 30 ) ) * 0xBF58476D1CE4E5B9ULL;
    z = ( z ^ ( z >> 27 ) ) * 0x94D049BB133111EBULL;
    z = z ^ ( z >> 31 );
    return z == 0 ? 1ULL : z;
}

bool dirHasAnyEntries( const std::string& dir )
{
    YDir ydir;
    if ( !ydir.open( dir ) )
    {
        return false;
    }
    for ( const auto& entry : ydir )
    {
        (void)entry;
        return true;
    }
    return false;
}

/// 扫描顺序编号分块目录并校验 0..N-1 连续；offsets 大小为 count+1
bool scanSequentialDir( const std::string& dir,
                        std::vector<int64_t>& offsets,
                        uint64_t& count,
                        int64_t& lastId,
                        int64_t& lastSize,
                        bool allowEmpty,
                        std::string& error )
{
    offsets.clear();
    count    = 0;
    lastId   = -1;
    lastSize = 0;

    if ( !isDir( dir ) )
    {
        error = "chunk directory does not exist: " + dir;
        return false;
    }
    YDir ydir;
    if ( !ydir.open( dir ) )
    {
        error = "open chunk directory failed: " + dir;
        return false;
    }

    std::vector<ScannedChunk> list;
    for ( const auto& entry : ydir )
    {
        if ( entry.isDir )
        {
            continue;
        }
        uint64_t id = 0;
        if ( !parseSequentialChunkName( entry.name, id ) )
        {
            continue;
        }
        const std::string full = pathJoin( dir, entry.name );
        const int64_t fsz      = fsize( full );
        if ( fsz < 0 )
        {
            error = "stat chunk file failed: " + full;
            return false;
        }
        ScannedChunk sc;
        sc.id   = id;
        sc.size = fsz;
        list.push_back( sc );
    }
    std::sort( list.begin(),
               list.end(),
               []( const ScannedChunk& a, const ScannedChunk& b )
               { return a.id < b.id; } );

    if ( list.empty() )
    {
        if ( allowEmpty )
        {
            offsets.push_back( 0 );
            return true;
        }
        error = "no chunk files in directory: " + dir;
        return false;
    }

    offsets.resize( list.size() + 1 );
    offsets[ 0 ] = 0;
    for ( size_t i = 0; i < list.size(); ++i )
    {
        if ( list[ i ].id != static_cast<uint64_t>( i ) )
        {
            error = "chunk sequence is not contiguous at id "
                    + std::to_string( list[ i ].id ) + ": " + dir;
            return false;
        }
        offsets[ i + 1 ] = offsets[ i ] + list[ i ].size;
    }
    count    = static_cast<uint64_t>( list.size() );
    lastId   = static_cast<int64_t>( list.back().id );
    lastSize = list.back().size;
    return true;
}

}  // namespace

struct YChunkedFileData
{
    DELETE_COPY_MOVE( YChunkedFileData )

    YChunkedFileData() = default;

    ~YChunkedFileData() { finalizeAndClose(); }

    void setError( const std::string& msg ) { error = msg; }

    void closeFp()
    {
        if ( fp != nullptr )
        {
            if ( writable )
            {
                std::fflush( fp );
            }
            std::fclose( fp );
            fp = nullptr;
        }
    }

    void closeNextFp()
    {
        if ( nextFp != nullptr )
        {
            std::fclose( nextFp );
            nextFp = nullptr;
        }
        nextChunkIndex = -1;
    }

    void closeIndexFp()
    {
        if ( indexFp != nullptr )
        {
            if ( writable )
            {
                std::fflush( indexFp );
            }
            std::fclose( indexFp );
            indexFp = nullptr;
        }
    }

    void closeAllFiles()
    {
        closeFp();
        closeNextFp();
        closeIndexFp();
        readChunkIndex = -1;
    }

    void finalizeAndClose()
    {
        if ( opened && writable )
        {
            if ( fp != nullptr )
            {
                std::fflush( fp );
                if ( strategy == ChunkNameStrategy::Indexed
                     && currentChunkSize > 0 )
                {
                    ensureCurrentIndexRecord();
                }
            }
            if ( indexFp != nullptr )
            {
                std::fflush( indexFp );
            }
        }
        closeAllFiles();
        opened              = false;
        writable            = false;
        readable            = false;
        logicalSize         = 0;
        curPos              = 0;
        currentChunkSize    = 0;
        currentChunkIndexed = false;
        readChunkIndex      = -1;
        readChunkOffset     = 0;
        readChunkSize       = 0;
        nextChunkIndex      = -1;
        nextChunkOffset     = 0;
        nextChunkSize       = 0;
        offsets.clear();
        chunksCount = 0;
        indexCount  = 0;
        strategy    = ChunkNameStrategy::Sequential;
    }

    void resetForOpen()
    {
        if ( opened )
        {
            finalizeAndClose();
        }
        fp                  = nullptr;
        nextFp              = nullptr;
        indexFp             = nullptr;
        opened              = false;
        writable            = false;
        readable            = false;
        logicalSize         = 0;
        curPos              = 0;
        currentChunkId      = 0;
        currentChunkKey     = 0;
        currentChunkSize    = 0;
        currentChunkIndexed = false;
        chunksCount         = 0;
        indexCount          = 0;
        readChunkIndex      = -1;
        readChunkOffset     = 0;
        readChunkSize       = 0;
        nextChunkIndex      = -1;
        nextChunkOffset     = 0;
        nextChunkSize       = 0;
        error.clear();
        offsets.clear();
    }

    bool open( const std::string& pathIn,
               ChunkFileMode modeIn,
               uint64_t maxChunkSizeIn,
               ChunkNameStrategy strategyIn );

    bool openSequentialWrite( bool truncate );
    bool openSequentialRead();
    bool openIndexedWrite( bool append );
    bool openIndexedRead();

    bool createIndexedChunk();

    bool ensureCurrentIndexRecord();

    bool rotateChunk();

    bool writeData( const void* data, size_t size );

    bool flushFile();

    bool chunkMetaForRead( uint64_t index,
                           std::string& chunkPath,
                           int64_t& offset,
                           int64_t& size );

    bool findChunkIndexForOffset( int64_t offset, uint64_t& indexOut );

    bool prefetchNextChunk();

    bool openReadChunk( uint64_t index, int64_t within );

    bool promoteNextChunk();

    bool seekRead( int64_t offset );

    uint64_t visibleChunkCount() const;

    std::string path;
    std::string chunkDir;
    std::string indexPath;
    std::string error;
    ChunkFileMode mode { ChunkFileMode::ReadOnly };
    ChunkNameStrategy strategy { ChunkNameStrategy::Sequential };
    uint64_t maxChunkSize { YChunkedFile::kDefaultChunkSize };
    FILE* fp { nullptr };
    FILE* nextFp { nullptr };
    FILE* indexFp { nullptr };
    bool opened { false };
    bool writable { false };
    bool readable { false };
    int64_t logicalSize { 0 };
    int64_t curPos { 0 };

    // 写状态（Sequential / Indexed 共用部分）
    uint64_t currentChunkId { 0 };
    uint64_t currentChunkKey { 0 };
    uint64_t currentChunkSize { 0 };
    uint64_t chunksCount { 0 };
    uint64_t indexCount { 0 };
    bool currentChunkIndexed { false };

    // 读状态
    std::vector<int64_t> offsets;  // Sequential：offsets[i] 为第 i 块起止
    int readChunkIndex { -1 };
    int64_t readChunkOffset { 0 };
    int64_t readChunkSize { 0 };
    int nextChunkIndex { -1 };
    int64_t nextChunkOffset { 0 };
    int64_t nextChunkSize { 0 };
};

bool YChunkedFileData::open( const std::string& pathIn,
                             ChunkFileMode modeIn,
                             uint64_t maxChunkSizeIn,
                             ChunkNameStrategy strategyIn )
{
    resetForOpen();
    path         = pathIn;
    chunkDir     = chunkDirOf( pathIn );
    indexPath    = indexPathOf( chunkDir );
    mode         = modeIn;
    strategy     = strategyIn;
    maxChunkSize = ( maxChunkSizeIn == 0 ) ? YChunkedFile::kDefaultChunkSize
                                           : maxChunkSizeIn;

    if ( path.empty() )
    {
        setError( "logical file path is empty" );
        return false;
    }

    if ( modeIn == ChunkFileMode::ReadOnly )
    {
        return strategy == ChunkNameStrategy::Indexed ? openIndexedRead()
                                                      : openSequentialRead();
    }
    if ( strategy == ChunkNameStrategy::Indexed )
    {
        return openIndexedWrite( modeIn == ChunkFileMode::Append );
    }
    return openSequentialWrite( modeIn == ChunkFileMode::Write );
}

bool YChunkedFileData::openSequentialWrite( bool truncate )
{
    if ( truncate )
    {
        if ( exists( chunkDir ) && !removeTree( chunkDir ) )
        {
            setError( "remove existing chunk directory failed: " + chunkDir );
            return false;
        }
        if ( !makeDirs( chunkDir ) )
        {
            setError( "create chunk directory failed: " + chunkDir );
            return false;
        }
        const std::string first = sequentialChunkPath( chunkDir, 0 );
        FILE* f                 = std::fopen( first.c_str(), "wb" );
        if ( f == nullptr )
        {
            setError( "create chunk file failed: " + first + ": "
                      + std::strerror( errno ) );
            return false;
        }
        fp               = f;
        opened           = true;
        writable         = true;
        logicalSize      = 0;
        curPos           = 0;
        currentChunkId   = 0;
        currentChunkSize = 0;
        chunksCount      = 1;
        return true;
    }

    // Append：无目录/无块时等同新建
    if ( !exists( chunkDir ) )
    {
        return openSequentialWrite( true );
    }
    if ( !isDir( chunkDir ) )
    {
        setError( "chunk path exists but is not a directory: " + chunkDir );
        return false;
    }
    std::vector<int64_t> offs;
    uint64_t count   = 0;
    int64_t lastId   = -1;
    int64_t lastSize = 0;
    std::string err;
    if ( !scanSequentialDir(
             chunkDir, offs, count, lastId, lastSize, true, err ) )
    {
        setError( err );
        return false;
    }
    if ( count == 0 )
    {
        const std::string first = sequentialChunkPath( chunkDir, 0 );
        FILE* f                 = std::fopen( first.c_str(), "wb" );
        if ( f == nullptr )
        {
            setError( "create chunk file failed: " + first + ": "
                      + std::strerror( errno ) );
            return false;
        }
        fp               = f;
        opened           = true;
        writable         = true;
        logicalSize      = 0;
        curPos           = 0;
        currentChunkId   = 0;
        currentChunkSize = 0;
        chunksCount      = 1;
        return true;
    }
    const std::string lastPath =
        sequentialChunkPath( chunkDir, static_cast<uint64_t>( lastId ) );
    FILE* f = std::fopen( lastPath.c_str(), "ab" );
    if ( f == nullptr )
    {
        setError( "open last chunk for append failed: " + lastPath + ": "
                  + std::strerror( errno ) );
        return false;
    }
    fp               = f;
    opened           = true;
    writable         = true;
    logicalSize      = offs.back();
    curPos           = logicalSize;
    currentChunkId   = static_cast<uint64_t>( lastId );
    currentChunkSize = static_cast<uint64_t>( lastSize );
    chunksCount      = count;
    return true;
}

bool YChunkedFileData::openSequentialRead()
{
    std::vector<int64_t> offs;
    uint64_t count   = 0;
    int64_t lastId   = -1;
    int64_t lastSize = 0;
    std::string err;
    if ( !scanSequentialDir(
             chunkDir, offs, count, lastId, lastSize, false, err ) )
    {
        setError( err );
        return false;
    }
    offsets        = std::move( offs );
    chunksCount    = count;
    logicalSize    = offsets.back();
    opened         = true;
    readable       = true;
    curPos         = 0;
    readChunkIndex = -1;
    return true;
}

bool YChunkedFileData::openIndexedWrite( bool append )
{
    if ( !append )
    {
        if ( exists( chunkDir ) && !removeTree( chunkDir ) )
        {
            setError( "remove existing chunk directory failed: " + chunkDir );
            return false;
        }
        if ( !makeDirs( chunkDir ) )
        {
            setError( "create chunk directory failed: " + chunkDir );
            return false;
        }
        indexFp = std::fopen( indexPath.c_str(), "w+b" );
        if ( indexFp == nullptr || !writeIndexHeader( indexFp ) )
        {
            const std::string why = indexFp == nullptr ? std::strerror( errno )
                                                       : "write header";
            setError( "create index file failed: " + indexPath + ": " + why );
            closeIndexFp();
            return false;
        }
        std::fflush( indexFp );
        opened              = true;
        writable            = true;
        logicalSize         = 0;
        curPos              = 0;
        indexCount          = 0;
        currentChunkSize    = 0;
        currentChunkIndexed = false;
        return true;
    }

    if ( !exists( chunkDir ) )
    {
        return openIndexedWrite( false );
    }
    if ( !isDir( chunkDir ) )
    {
        setError( "chunk path exists but is not a directory: " + chunkDir );
        return false;
    }
    if ( !yy::exists( indexPath ) )
    {
        if ( dirHasAnyEntries( chunkDir ) )
        {
            setError( "index file missing for existing chunk directory: "
                      + indexPath );
            return false;
        }
        return openIndexedWrite( false );
    }
    indexFp = std::fopen( indexPath.c_str(), "r+b" );
    if ( indexFp == nullptr )
    {
        setError( "open index file for append failed: " + indexPath + ": "
                  + std::strerror( errno ) );
        return false;
    }
    std::string err;
    if ( !readIndexHeader( indexFp, err ) )
    {
        setError( err + ": " + indexPath );
        closeIndexFp();
        return false;
    }
    const int64_t fileSize = fsize( indexPath );
    if ( fileSize < static_cast<int64_t>( kIndexHeaderSize ) )
    {
        setError( "index file is too small: " + indexPath );
        closeIndexFp();
        return false;
    }
    const uint64_t payload = static_cast<uint64_t>( fileSize )
                             - static_cast<uint64_t>( kIndexHeaderSize );
    const uint64_t count   = payload / kIndexRecordSize;
    uint64_t expected      = 0;
    for ( uint64_t i = 0; i < count; ++i )
    {
        IndexRecord rec;
        if ( !readIndexRecord( indexFp, i, rec ) )
        {
            setError( "read index record failed: " + indexPath );
            closeIndexFp();
            return false;
        }
        if ( rec.key == 0 || rec.size == 0 || rec.offset != expected )
        {
            setError( "invalid index record at " + std::to_string( i ) + ": "
                      + indexPath );
            closeIndexFp();
            return false;
        }
        expected += rec.size;
    }
    indexCount          = count;
    logicalSize         = static_cast<int64_t>( expected );
    curPos              = logicalSize;
    opened              = true;
    writable            = true;
    currentChunkSize    = 0;
    currentChunkKey     = 0;
    currentChunkIndexed = false;
    return true;
}

bool YChunkedFileData::openIndexedRead()
{
    if ( !isDir( chunkDir ) )
    {
        setError( "chunk directory does not exist: " + chunkDir );
        return false;
    }
    indexFp = std::fopen( indexPath.c_str(), "rb" );
    if ( indexFp == nullptr )
    {
        setError( "open index file failed: " + indexPath + ": "
                  + std::strerror( errno ) );
        return false;
    }
    std::string err;
    if ( !readIndexHeader( indexFp, err ) )
    {
        setError( err + ": " + indexPath );
        closeIndexFp();
        return false;
    }
    const int64_t fileSize = fsize( indexPath );
    if ( fileSize < static_cast<int64_t>( kIndexHeaderSize ) )
    {
        setError( "index file is too small: " + indexPath );
        closeIndexFp();
        return false;
    }
    const uint64_t payload = static_cast<uint64_t>( fileSize )
                             - static_cast<uint64_t>( kIndexHeaderSize );
    const uint64_t count   = payload / kIndexRecordSize;
    uint64_t expected      = 0;
    for ( uint64_t i = 0; i < count; ++i )
    {
        IndexRecord rec;
        if ( !readIndexRecord( indexFp, i, rec ) )
        {
            setError( "read index record failed: " + indexPath );
            closeIndexFp();
            return false;
        }
        if ( rec.key == 0 || rec.size == 0 || rec.offset != expected )
        {
            setError( "invalid index record at " + std::to_string( i ) + ": "
                      + indexPath );
            closeIndexFp();
            return false;
        }
        expected += rec.size;
    }
    indexCount     = count;
    chunksCount    = count;
    logicalSize    = static_cast<int64_t>( expected );
    curPos         = 0;
    opened         = true;
    readable       = true;
    readChunkIndex = -1;
    return true;
}

bool YChunkedFileData::createIndexedChunk()
{
    if ( !opened || !writable )
    {
        setError( "create chunk called on non-writable file" );
        return false;
    }
    uint64_t key = 0;
    std::string name;
    FILE* f = nullptr;
    for ( int attempt = 0; attempt < 16; ++attempt )
    {
        key = generateOpaqueKey();
        if ( key == currentChunkKey )
        {
            continue;
        }
        name = indexedChunkPath( chunkDir, key );
        if ( yy::exists( name ) )
        {
            continue;
        }
        f = std::fopen( name.c_str(), "wb" );
        if ( f == nullptr )
        {
            setError( "create chunk file failed: " + name + ": "
                      + std::strerror( errno ) );
            return false;
        }
        break;
    }
    if ( f == nullptr )
    {
        setError( "generate unique chunk name failed in: " + chunkDir );
        return false;
    }
    fp                  = f;
    currentChunkKey     = key;
    currentChunkSize    = 0;
    currentChunkIndexed = false;
    return true;
}

bool YChunkedFileData::ensureCurrentIndexRecord()
{
    if ( strategy != ChunkNameStrategy::Indexed )
    {
        return true;
    }
    if ( fp == nullptr || currentChunkSize == 0 )
    {
        return true;
    }
    if ( indexFp == nullptr )
    {
        setError( "index file is not open" );
        return false;
    }
    IndexRecord rec;
    rec.offset = static_cast<uint64_t>(
        logicalSize - static_cast<int64_t>( currentChunkSize ) );
    rec.size                = currentChunkSize;
    rec.key                 = currentChunkKey;
    const uint64_t writeIdx = currentChunkIndexed ? ( indexCount - 1 )
                                                  : indexCount;
    if ( !writeIndexRecord( indexFp, writeIdx, rec ) )
    {
        setError( "write index record failed: " + indexPath );
        return false;
    }
    if ( !currentChunkIndexed )
    {
        currentChunkIndexed = true;
        ++indexCount;
    }
    return true;
}

bool YChunkedFileData::rotateChunk()
{
    if ( strategy == ChunkNameStrategy::Sequential )
    {
        if ( currentChunkId == UINT64_MAX )
        {
            setError( "chunk id overflow" );
            return false;
        }
        const uint64_t newId   = currentChunkId + 1;
        const std::string name = sequentialChunkPath( chunkDir, newId );
        FILE* nf               = std::fopen( name.c_str(), "wb" );
        if ( nf == nullptr )
        {
            setError( "create chunk file failed: " + name + ": "
                      + std::strerror( errno ) );
            return false;
        }
        if ( fp != nullptr )
        {
            std::fflush( fp );
            std::fclose( fp );
        }
        fp               = nf;
        currentChunkId   = newId;
        currentChunkSize = 0;
        ++chunksCount;
        return true;
    }

    if ( fp != nullptr )
    {
        std::fflush( fp );
        if ( !ensureCurrentIndexRecord() )
        {
            return false;
        }
        std::fclose( fp );
        fp = nullptr;
    }
    return createIndexedChunk();
}

bool YChunkedFileData::writeData( const void* data, size_t size )
{
    if ( !opened || !writable )
    {
        setError( "write called on non-writable chunk file" );
        return false;
    }
    if ( size == 0 )
    {
        return true;
    }
    if ( data == nullptr )
    {
        setError( "write data is null" );
        return false;
    }
    if ( fp == nullptr )
    {
        if ( strategy == ChunkNameStrategy::Indexed )
        {
            if ( !createIndexedChunk() )
            {
                return false;
            }
        }
        else
        {
            setError( "chunk file is not open" );
            return false;
        }
    }

    const uint8_t* ptr = static_cast<const uint8_t*>( data );
    size_t remain      = size;
    while ( remain > 0 )
    {
        if ( currentChunkSize >= maxChunkSize )
        {
            if ( !rotateChunk() )
            {
                return false;
            }
        }
        const uint64_t space = maxChunkSize - currentChunkSize;
        size_t want          = remain;
        if ( static_cast<uint64_t>( want ) > space )
        {
            want = static_cast<size_t>( space );
        }
        if ( want == 0 )
        {
            if ( !rotateChunk() )
            {
                return false;
            }
            continue;
        }
        const size_t written = std::fwrite( ptr, 1, want, fp );
        ptr += written;
        remain -= written;
        currentChunkSize += written;
        logicalSize += static_cast<int64_t>( written );
        curPos += static_cast<int64_t>( written );
        if ( written != want )
        {
            setError( "short write to chunk file" );
            return false;
        }
    }
    return true;
}

bool YChunkedFileData::flushFile()
{
    if ( !opened )
    {
        setError( "flush called on closed chunk file" );
        return false;
    }
    if ( !writable )
    {
        return true;  // 只读无需 flush
    }
    if ( fp != nullptr && std::fflush( fp ) != 0 )
    {
        setError( std::string( "flush chunk file failed: " )
                  + std::strerror( errno ) );
        return false;
    }
    if ( strategy == ChunkNameStrategy::Indexed && fp != nullptr )
    {
        if ( !ensureCurrentIndexRecord() )
        {
            return false;
        }
        if ( indexFp != nullptr && std::fflush( indexFp ) != 0 )
        {
            setError( std::string( "flush index file failed: " )
                      + std::strerror( errno ) );
            return false;
        }
    }
    return true;
}

bool YChunkedFileData::chunkMetaForRead( uint64_t index,
                                         std::string& chunkPath,
                                         int64_t& offset,
                                         int64_t& size )
{
    if ( index >= chunksCount )
    {
        setError( "chunk index out of range" );
        return false;
    }
    if ( strategy == ChunkNameStrategy::Sequential )
    {
        chunkPath = sequentialChunkPath( chunkDir, index );
        offset    = offsets[ static_cast<size_t>( index ) ];
        size      = offsets[ static_cast<size_t>( index ) + 1 ] - offset;
        return true;
    }
    IndexRecord rec;
    if ( !readIndexRecord( indexFp, index, rec ) )
    {
        setError( "read index record failed: " + indexPath );
        return false;
    }
    offset    = static_cast<int64_t>( rec.offset );
    size      = static_cast<int64_t>( rec.size );
    chunkPath = indexedChunkPath( chunkDir, rec.key );
    return true;
}

bool YChunkedFileData::findChunkIndexForOffset( int64_t offset,
                                                uint64_t& indexOut )
{
    if ( offset < 0 || offset >= logicalSize )
    {
        return false;
    }
    if ( strategy == ChunkNameStrategy::Sequential )
    {
        const auto it =
            std::upper_bound( offsets.begin() + 1, offsets.end(), offset );
        if ( it == offsets.end() )
        {
            return false;
        }
        indexOut = static_cast<uint64_t>( it - offsets.begin() - 1 );
        return true;
    }

    uint64_t lo = 0;
    uint64_t hi = chunksCount;
    while ( lo < hi )
    {
        const uint64_t mid = lo + ( hi - lo ) / 2;
        IndexRecord rec;
        if ( !readIndexRecord( indexFp, mid, rec ) )
        {
            setError( "read index record failed: " + indexPath );
            return false;
        }
        if ( offset < static_cast<int64_t>( rec.offset ) )
        {
            hi = mid;
        }
        else if ( offset >= static_cast<int64_t>( rec.offset + rec.size ) )
        {
            lo = mid + 1;
        }
        else
        {
            indexOut = mid;
            return true;
        }
    }
    return false;
}

bool YChunkedFileData::prefetchNextChunk()
{
    closeNextFp();
    if ( readChunkIndex < 0 )
    {
        return true;
    }
    const uint64_t nextIdx = static_cast<uint64_t>( readChunkIndex ) + 1;
    if ( nextIdx >= chunksCount )
    {
        return true;
    }
    std::string chunkPath;
    int64_t offset = 0;
    int64_t size   = 0;
    if ( !chunkMetaForRead( nextIdx, chunkPath, offset, size ) )
    {
        return false;
    }
    FILE* f = std::fopen( chunkPath.c_str(), "rb" );
    if ( f == nullptr )
    {
        return false;
    }
    if ( strategy == ChunkNameStrategy::Indexed )
    {
        const int64_t actual = fsize( chunkPath );
        if ( actual != size )
        {
            std::fclose( f );
            return false;
        }
    }
    nextFp          = f;
    nextChunkIndex  = static_cast<int>( nextIdx );
    nextChunkOffset = offset;
    nextChunkSize   = size;
    return true;
}

bool YChunkedFileData::openReadChunk( uint64_t index, int64_t within )
{
    closeFp();
    closeNextFp();
    readChunkIndex = -1;

    std::string chunkPath;
    int64_t offset = 0;
    int64_t size   = 0;
    if ( !chunkMetaForRead( index, chunkPath, offset, size ) )
    {
        return false;
    }
    if ( within < 0 || within >= size )
    {
        setError( "read offset out of chunk range" );
        return false;
    }
    FILE* f = std::fopen( chunkPath.c_str(), "rb" );
    if ( f == nullptr )
    {
        setError( "open chunk file for read failed: " + chunkPath + ": "
                  + std::strerror( errno ) );
        return false;
    }
    if ( strategy == ChunkNameStrategy::Indexed )
    {
        const int64_t actual = fsize( chunkPath );
        if ( actual != size )
        {
            std::fclose( f );
            setError( "chunk file size mismatch: " + chunkPath );
            return false;
        }
    }
    if ( within > 0 && !seekFile64( f, within ) )
    {
        std::fclose( f );
        setError( "seek inside chunk failed: " + chunkPath );
        return false;
    }
    fp              = f;
    readChunkIndex  = static_cast<int>( index );
    readChunkOffset = offset;
    readChunkSize   = size;
    // 预打开下一块（双句柄策略）；预取失败不阻断当前块读取，
    // 到下一块边界时会再尝试并报告真实错误
    prefetchNextChunk();
    return true;
}

bool YChunkedFileData::promoteNextChunk()
{
    if ( readChunkIndex < 0 )
    {
        return false;
    }
    const uint64_t nextIdx = static_cast<uint64_t>( readChunkIndex ) + 1;
    if ( nextIdx >= chunksCount )
    {
        closeFp();
        closeNextFp();
        readChunkIndex = -1;
        return false;
    }
    if ( nextFp != nullptr && nextChunkIndex == static_cast<int>( nextIdx ) )
    {
        closeFp();
        fp              = nextFp;
        nextFp          = nullptr;
        readChunkIndex  = nextChunkIndex;
        readChunkOffset = nextChunkOffset;
        readChunkSize   = nextChunkSize;
        nextChunkIndex  = -1;
        prefetchNextChunk();
        return true;
    }
    return openReadChunk( nextIdx, 0 );
}

bool YChunkedFileData::seekRead( int64_t offset )
{
    if ( offset < 0 || offset > logicalSize )
    {
        setError( "seek offset out of range: " + std::to_string( offset ) );
        return false;
    }
    if ( offset == logicalSize )
    {
        closeFp();
        closeNextFp();
        readChunkIndex = -1;
        curPos         = offset;
        return true;
    }
    uint64_t idx = 0;
    if ( !findChunkIndexForOffset( offset, idx ) )
    {
        setError( "no chunk contains offset: " + std::to_string( offset ) );
        return false;
    }
    std::string chunkPath;
    int64_t chunkOffset = 0;
    int64_t chunkSize   = 0;
    if ( !chunkMetaForRead( idx, chunkPath, chunkOffset, chunkSize ) )
    {
        return false;
    }
    if ( !openReadChunk( idx, offset - chunkOffset ) )
    {
        return false;
    }
    curPos = offset;
    return true;
}

uint64_t YChunkedFileData::visibleChunkCount() const
{
    if ( !opened )
    {
        return 0;
    }
    if ( readable )
    {
        return chunksCount;
    }
    if ( strategy == ChunkNameStrategy::Indexed )
    {
        return indexCount
               + ( ( fp != nullptr && !currentChunkIndexed ) ? 1ULL : 0ULL );
    }
    return chunksCount;
}

YChunkedFile::YChunkedFile()
    : DATA_NEW_UNIQUE( YChunkedFile )
{
}

YChunkedFile::YChunkedFile( const std::string& path,
                            ChunkFileMode mode,
                            uint64_t maxChunkSize,
                            ChunkNameStrategy strategy )
    : DATA_NEW_UNIQUE( YChunkedFile )
{
    open( path, mode, maxChunkSize, strategy );
}

YChunkedFile::~YChunkedFile() = default;

YChunkedFile::YChunkedFile( YChunkedFile&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YChunkedFileData>();
}

YChunkedFile& YChunkedFile::operator=( YChunkedFile&& other ) noexcept
{
    if ( this != &other )
    {
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YChunkedFileData>();
    }
    return *this;
}

bool YChunkedFile::open( const std::string& path,
                         ChunkFileMode mode,
                         uint64_t maxChunkSize,
                         ChunkNameStrategy strategy )
{
    return _pdata->open( path, mode, maxChunkSize, strategy );
}

void YChunkedFile::close()
{
    _pdata->finalizeAndClose();
}

bool YChunkedFile::isOpen() const
{
    return _pdata->opened;
}

int64_t YChunkedFile::size() const
{
    return _pdata->opened ? _pdata->logicalSize : -1;
}

int64_t YChunkedFile::pos() const
{
    return _pdata->opened ? _pdata->curPos : -1;
}

bool YChunkedFile::seek( int64_t offset )
{
    YChunkedFileData* d = _pdata.get();
    if ( !d->opened )
    {
        d->setError( "seek called on closed chunk file" );
        return false;
    }
    if ( d->mode != ChunkFileMode::ReadOnly || !d->readable )
    {
        d->setError( "seek is only supported in ReadOnly mode" );
        return false;
    }
    return d->seekRead( offset );
}

size_t YChunkedFile::read( void* data, size_t maxSize )
{
    YChunkedFileData* d = _pdata.get();
    if ( !d->opened || !d->readable )
    {
        d->setError( "read called on non-readable chunk file" );
        return 0;
    }
    if ( data == nullptr || maxSize == 0 )
    {
        return 0;
    }
    if ( d->curPos >= d->logicalSize )
    {
        return 0;
    }

    uint8_t* out = static_cast<uint8_t*>( data );
    size_t total = 0;
    while ( total < maxSize && d->curPos < d->logicalSize )
    {
        if ( d->readChunkIndex < 0 || d->fp == nullptr )
        {
            uint64_t idx = 0;
            if ( !d->findChunkIndexForOffset( d->curPos, idx ) )
            {
                if ( d->curPos < d->logicalSize )
                {
                    d->setError( "no chunk contains position: "
                                 + std::to_string( d->curPos ) );
                }
                break;
            }
            std::string chunkPath;
            int64_t off = 0;
            int64_t sz  = 0;
            if ( !d->chunkMetaForRead( idx, chunkPath, off, sz ) )
            {
                break;
            }
            if ( !d->openReadChunk( idx, d->curPos - off ) )
            {
                break;
            }
        }

        const int64_t avail = d->readChunkOffset + d->readChunkSize - d->curPos;
        if ( avail <= 0 )
        {
            if ( !d->promoteNextChunk() )
            {
                if ( d->curPos < d->logicalSize && d->error.empty() )
                {
                    d->setError( "failed to open next chunk" );
                }
                break;
            }
            continue;
        }
        size_t want = maxSize - total;
        if ( static_cast<int64_t>( want ) > avail )
        {
            want = static_cast<size_t>( avail );
        }
        const size_t n = std::fread( out + total, 1, want, d->fp );
        if ( n == 0 )
        {
            d->setError( "unexpected end of chunk file" );
            break;
        }
        total += n;
        d->curPos += static_cast<int64_t>( n );
        if ( d->curPos >= d->readChunkOffset + d->readChunkSize )
        {
            if ( d->curPos >= d->logicalSize )
            {
                d->closeFp();
                d->closeNextFp();
                d->readChunkIndex = -1;
            }
            else if ( !d->promoteNextChunk() )
            {
                if ( d->curPos < d->logicalSize && d->error.empty() )
                {
                    d->setError( "failed to open next chunk" );
                }
                break;
            }
        }
    }
    return total;
}

size_t YChunkedFile::readAt( int64_t offset, void* data, size_t maxSize )
{
    YChunkedFileData* d = _pdata.get();
    if ( !d->opened || !d->readable )
    {
        d->setError( "readAt called on non-readable chunk file" );
        return 0;
    }
    if ( offset < 0 || offset >= d->logicalSize )
    {
        return 0;
    }
    const int64_t savedPos = d->curPos;
    if ( !d->seekRead( offset ) )
    {
        return 0;
    }
    const size_t n = read( data, maxSize );
    // 恢复调用前位置
    d->seekRead( savedPos );
    return n;
}

std::string YChunkedFile::readAll()
{
    YChunkedFileData* d = _pdata.get();
    if ( !d->opened || !d->readable )
    {
        d->setError( "readAll called on non-readable chunk file" );
        return std::string();
    }
    std::string out;
    if ( d->curPos < d->logicalSize )
    {
        out.reserve( static_cast<size_t>( d->logicalSize - d->curPos ) );
    }
    char buf[ 64 * 1024 ];
    for ( ;; )
    {
        const size_t n = read( buf, sizeof( buf ) );
        if ( n == 0 )
        {
            break;
        }
        out.append( buf, n );
        if ( n < sizeof( buf ) )
        {
            break;
        }
    }
    return out;
}

bool YChunkedFile::write( const void* data, size_t size )
{
    return _pdata->writeData( data, size );
}

bool YChunkedFile::write( const std::string& text )
{
    return _pdata->writeData( text.data(), text.size() );
}

bool YChunkedFile::flush()
{
    return _pdata->flushFile();
}

bool YChunkedFile::atEnd() const
{
    return !_pdata->opened || _pdata->curPos >= _pdata->logicalSize;
}

const std::string& YChunkedFile::fileName() const
{
    return _pdata->path;
}

const std::string& YChunkedFile::chunkDir() const
{
    return _pdata->chunkDir;
}

uint64_t YChunkedFile::chunkCount() const
{
    return _pdata->visibleChunkCount();
}

ChunkNameStrategy YChunkedFile::strategy() const
{
    return _pdata->strategy;
}

uint64_t YChunkedFile::maxChunkSize() const
{
    return _pdata->opened ? _pdata->maxChunkSize : 0;
}

const std::string& YChunkedFile::errorString() const
{
    return _pdata->error;
}

bool YChunkedFile::exists( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    const std::string dir = chunkDirOf( path );
    if ( !isDir( dir ) )
    {
        return false;
    }
    if ( yy::exists( indexPathOf( dir ) ) )
    {
        return true;
    }
    // 检查是否存在顺序编号块
    YDir ydir;
    if ( !ydir.open( dir ) )
    {
        return false;
    }
    for ( const auto& entry : ydir )
    {
        if ( entry.isDir )
        {
            continue;
        }
        uint64_t id = 0;
        if ( parseSequentialChunkName( entry.name, id ) )
        {
            return true;
        }
    }
    return false;
}

bool YChunkedFile::remove( const std::string& path )
{
    if ( path.empty() )
    {
        return false;
    }
    const std::string dir = chunkDirOf( path );
    if ( !yy::exists( dir ) )
    {
        return true;
    }
    return yy::removeTree( dir );
}

}  // namespace yy
