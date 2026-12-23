/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   整文件流式加解密实现
 * @file    file_cipher.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-11-26
 * **********************************************************************
 * @remarks
 * 跨平台文件读写统一使用 fopen/fread/fwrite/fseeko（Windows 下为
 * 二进制模式 "rb"/"wb"，长文件定位用 _fseeki64/_ftelli64）。
 ************************************************************************/
#include "yy/YFileCipher.h"

#include <cstdio>
#include <cstring>
#include <vector>

#include "yy/YAes.h"
#include "yy/YHash.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/types.h>
#endif

namespace yy {

namespace {

/// 旧版流式加密器：基于密钥的流式 XOR
/// keystream 由 YSha256(key || 段序号) 迭代生成：
///   k0 = SHA256(key || u64le(seq))，k(i+1) = SHA256(k(i))
/// 仅用于解密历史文件（magic "YYFC1"），加密路径不再使用。
class LegacyXorStreamCipher : public YStreamCipher
{
public:
    explicit LegacyXorStreamCipher( const std::string& key )
        : _key( key )
    {
    }

    void transform( uint8_t* buf, size_t len, uint64_t seq ) override
    {
        // 种子：key || 段序号（u64 小端显式字节组装）
        std::string seed = _key;
        uint8_t seqbuf[ 8 ];
        for ( int i = 0; i < 8; ++i )
        {
            seqbuf[ i ] = static_cast<uint8_t>( ( seq >> ( 8 * i ) ) & 0xFF );
        }
        seed.append( reinterpret_cast<const char*>( seqbuf ),
                     sizeof( seqbuf ) );
        std::string ks = YSha256::digest( seed.data(), seed.size() );
        size_t off     = 0;
        while ( off < len )
        {
            size_t n = ( ks.size() < len - off ) ? ks.size() : ( len - off );
            for ( size_t i = 0; i < n; ++i )
            {
                buf[ off + i ] ^= static_cast<uint8_t>( ks[ i ] );
            }
            off += n;
            if ( off < len )
            {
                // 迭代生成后续 keystream 块
                ks = YSha256::digest( ks.data(), ks.size() );
            }
        }
    }

private:
    std::string _key;
};

/// 128 位大端计数器递增（CTR 模式的 counter 推进）
void incrementCounter( uint8_t ctr[ 16 ] )
{
    for ( int i = 15; i >= 0; --i )
    {
        if ( ++ctr[ i ] != 0 )
        {
            break;
        }
    }
}

/// 内建流式加密器：AES-256-CTR（自研 AES，见 aes.h）
/// - 密钥派生：SHA256(key) 的前 32 字节作为 AES-256 密钥；
/// - 每段的 CTR 计数器起点由 SHA256(IV || u64le(seq)) 派生：段间 keystream
///   相互独立（不会出现不同段复用同一 keystream），段内按标准 CTR 连续递增；
/// - IV 每次加密随机生成并写入文件头，故相同密钥加密相同明文得到不同密文。
class AesCtrStreamCipher : public YStreamCipher
{
public:
    AesCtrStreamCipher( const std::string& key, const uint8_t iv[ 16 ] )
    {
        const std::string digest = YSha256::digest( key.data(), key.size() );
        // SHA256 输出 32 字节，正好作为 AES-256 密钥
        memcpy( _aesKey, digest.data(), sizeof( _aesKey ) );
        memcpy( _iv, iv, sizeof( _iv ) );
    }

    void transform( uint8_t* buf, size_t len, uint64_t seq ) override
    {
        if ( len == 0 )
        {
            return;
        }

        uint8_t counter[ 16 ];
        deriveCounter( counter, seq );

        size_t off = 0;
        while ( off < len )
        {
            uint8_t ks[ 16 ];
            if ( !YAes::aesEncryptBlock(
                     _aesKey, sizeof( _aesKey ), counter, ks ) )
            {
                // 密钥长度固定 32 字节，理论上不会失败；失败则放弃变换
                return;
            }
            const size_t n = ( 16 < len - off ) ? 16 : ( len - off );
            for ( size_t i = 0; i < n; ++i )
            {
                buf[ off + i ] ^= ks[ i ];
            }
            off += n;
            incrementCounter( counter );
        }
    }

private:
    /// 派生该段的 CTR 计数器起点
    void deriveCounter( uint8_t out[ 16 ], uint64_t seq ) const
    {
        uint8_t seqbuf[ 8 ];
        for ( int i = 0; i < 8; ++i )
        {
            seqbuf[ i ] = static_cast<uint8_t>( ( seq >> ( 8 * i ) ) & 0xFF );
        }
        std::string seed;
        seed.append( reinterpret_cast<const char*>( _iv ), sizeof( _iv ) );
        seed.append( reinterpret_cast<const char*>( seqbuf ),
                     sizeof( seqbuf ) );
        const std::string digest = YSha256::digest( seed.data(), seed.size() );
        memcpy( out, digest.data(), 16 );
    }

    uint8_t _aesKey[ 32 ];
    uint8_t _iv[ 16 ];
};

/// u32 小端写入（显式字节拆解，不依赖主机字节序）
void putU32le( uint8_t* p, uint32_t v )
{
    for ( int i = 0; i < 4; ++i )
    {
        p[ i ] = static_cast<uint8_t>( ( v >> ( 8 * i ) ) & 0xFF );
    }
}

/// u64 小端写入
void putU64le( uint8_t* p, uint64_t v )
{
    for ( int i = 0; i < 8; ++i )
    {
        p[ i ] = static_cast<uint8_t>( ( v >> ( 8 * i ) ) & 0xFF );
    }
}

/// u32 小端读取
uint32_t getU32le( const uint8_t* p )
{
    uint32_t v = 0;
    for ( int i = 0; i < 4; ++i )
    {
        v |= static_cast<uint32_t>( p[ i ] ) << ( 8 * i );
    }
    return v;
}

/// u64 小端读取
uint64_t getU64le( const uint8_t* p )
{
    uint64_t v = 0;
    for ( int i = 0; i < 8; ++i )
    {
        v |= static_cast<uint64_t>( p[ i ] ) << ( 8 * i );
    }
    return v;
}

/// 跨平台文件定位（Windows 用 64 位接口，POSIX 用 fseeko）
#ifdef _WIN32
typedef long long yy_file_off_t;

int fileSeek( FILE* fp, yy_file_off_t off, int whence )
{
    return _fseeki64( fp, off, whence );
}

yy_file_off_t fileTell( FILE* fp )
{
    return _ftelli64( fp );
}
#else
typedef off_t yy_file_off_t;

int fileSeek( FILE* fp, yy_file_off_t off, int whence )
{
    return fseeko( fp, off, whence );
}

yy_file_off_t fileTell( FILE* fp )
{
    return ftello( fp );
}
#endif

/// 获取文件大小（定位到 SEEK_END 后 ftell），失败返回 -1
yy_file_off_t fileSize( FILE* fp )
{
    if ( fileSeek( fp, 0, SEEK_END ) != 0 )
    {
        return -1;
    }
    yy_file_off_t end = fileTell( fp );
    if ( end < 0 || fileSeek( fp, 0, SEEK_SET ) != 0 )
    {
        return -1;
    }
    return end;
}

/// 分段加密主循环（不含文件开关与头回填）
bool encryptSegments( FILE* in,
                      FILE* out,
                      uint64_t plain_len,
                      const FileCipherOptions& options,
                      YStreamCipher* cipher,
                      YSha256& sha,
                      std::string* err )
{
    std::vector<uint8_t> buf( options.segment_size );
    uint64_t seq  = 0;
    uint64_t done = 0;
    while ( done < plain_len )
    {
        uint64_t remain = plain_len - done;
        size_t chunk    = options.segment_size;
        if ( chunk > remain )
        {
            chunk = static_cast<size_t>( remain );
        }
        if ( std::fread( buf.data(), 1, chunk, in ) != chunk )
        {
            if ( err )
            {
                *err = "YFileCipher: 读取输入文件失败";
            }
            return false;
        }
        sha.update( buf.data(), chunk );
        cipher->transform( buf.data(), chunk, seq++ );
        if ( std::fwrite( buf.data(), 1, chunk, out ) != chunk )
        {
            if ( err )
            {
                *err = "YFileCipher: 写出密文失败";
            }
            return false;
        }
        done += chunk;
        if ( options.progress
             && !options.progress( static_cast<size_t>( done ),
                                   static_cast<size_t>( plain_len ) ) )
        {
            if ( err )
            {
                *err = "YFileCipher: 加密被进度回调中止";
            }
            return false;
        }
    }
    return true;
}

/// 分段解密主循环（不含文件开关与头解析、SHA 校验）
bool decryptSegments( FILE* in,
                      FILE* out,
                      uint64_t plain_len,
                      uint32_t segment_size,
                      const FileCipherOptions& options,
                      YStreamCipher* cipher,
                      YSha256& sha,
                      std::string* err )
{
    std::vector<uint8_t> buf( segment_size );
    uint64_t seq  = 0;
    uint64_t done = 0;
    while ( done < plain_len )
    {
        uint64_t remain = plain_len - done;
        size_t chunk    = segment_size;
        if ( chunk > remain )
        {
            chunk = static_cast<size_t>( remain );
        }
        if ( std::fread( buf.data(), 1, chunk, in ) != chunk )
        {
            if ( err )
            {
                *err = "YFileCipher: 读取密文失败";
            }
            return false;
        }
        cipher->transform( buf.data(), chunk, seq++ );
        sha.update( buf.data(), chunk );
        if ( std::fwrite( buf.data(), 1, chunk, out ) != chunk )
        {
            if ( err )
            {
                *err = "YFileCipher: 写出明文失败";
            }
            return false;
        }
        done += chunk;
        if ( options.progress
             && !options.progress( static_cast<size_t>( done ),
                                   static_cast<size_t>( plain_len ) ) )
        {
            if ( err )
            {
                *err = "YFileCipher: 解密被进度回调中止";
            }
            return false;
        }
    }
    return true;
}

}  // namespace

bool YFileCipher::encrypt( const std::string& in_path,
                           const std::string& out_path,
                           const FileCipherOptions& options,
                           std::string* err )
{
    auto fail = [ err ]( const std::string& msg )
    {
        if ( err != nullptr )
        {
            *err = msg;
        }
        return false;
    };

    if ( options.segment_size == 0 || options.segment_size > kMaxSegmentSize )
    {
        return fail(
            "YFileCipher: segment_size 非法（须满足 0 < size <= 64MB）" );
    }

    FILE* in = std::fopen( in_path.c_str(), "rb" );
    if ( in == nullptr )
    {
        return fail( "YFileCipher: 打开输入文件失败: " + in_path );
    }

    yy_file_off_t fsize = fileSize( in );
    if ( fsize < 0 )
    {
        std::fclose( in );
        return fail( "YFileCipher: 获取输入文件大小失败: " + in_path );
    }

    FILE* out = std::fopen( out_path.c_str(), "wb" );
    if ( out == nullptr )
    {
        std::fclose( in );
        return fail( "YFileCipher: 打开输出文件失败: " + out_path );
    }

    // 每次加密生成随机 IV：相同密钥加密相同明文将得到不同密文
    uint8_t iv[ kIvSize ];
    YAes::aesRandomIv( iv );

    AesCtrStreamCipher builtin( options.key, iv );
    YStreamCipher* cipher = ( options.cipher != nullptr ) ? options.cipher
                                                          : &builtin;

    // 写文件头（SHA256 字段先占位，最后回填）
    uint8_t header[ kHeaderSize ];
    memset( header, 0, sizeof( header ) );
    memcpy( header, kMagic, 6 );
    putU32le( header + 6, static_cast<uint32_t>( options.segment_size ) );
    putU64le( header + 10, static_cast<uint64_t>( fsize ) );
    memcpy( header + 50, iv, kIvSize );

    YSha256 sha;
    bool ok = ( std::fwrite( header, 1, kHeaderSize, out ) == kHeaderSize )
              && encryptSegments( in,
                                  out,
                                  static_cast<uint64_t>( fsize ),
                                  options,
                                  cipher,
                                  sha,
                                  err );
    if ( ok )
    {
        // 回填原始内容 SHA256（单次顺序写完成后 seek 回头部 18 字节处）
        std::string digest = sha.final();
        ok = ( fileSeek( out, 18, SEEK_SET ) == 0 )
             && ( std::fwrite( digest.data(), 1, digest.size(), out )
                  == digest.size() )
             && ( std::fflush( out ) == 0 );
        if ( !ok && err != nullptr && err->empty() )
        {
            *err = "YFileCipher: 回填 SHA256 校验字段失败";
        }
    }

    std::fclose( in );
    std::fclose( out );
    if ( !ok )
    {
        // 失败清理：删除半成品输出文件
        std::remove( out_path.c_str() );
    }
    return ok;
}

bool YFileCipher::decrypt( const std::string& in_path,
                           const std::string& out_path,
                           const FileCipherOptions& options,
                           std::string* err )
{
    auto fail = [ err ]( const std::string& msg )
    {
        if ( err != nullptr )
        {
            *err = msg;
        }
        return false;
    };

    FILE* in = std::fopen( in_path.c_str(), "rb" );
    if ( in == nullptr )
    {
        return fail( "YFileCipher: 打开输入文件失败: " + in_path );
    }

    // 先读 magic 判定格式：新格式 "YYFC2"（66 字节头，含 IV），
    // 旧格式 "YYFC1"（50 字节头，密钥流 XOR）仅解密兼容
    uint8_t header[ kHeaderSize ];
    memset( header, 0, sizeof( header ) );
    if ( std::fread( header, 1, 6, in ) != 6 )
    {
        std::fclose( in );
        return fail( "YFileCipher: 文件格式错误（头不完整）: " + in_path );
    }

    size_t headerSize = 0;
    bool legacy       = false;
    if ( memcmp( header, kMagic, 6 ) == 0 )
    {
        headerSize = kHeaderSize;
    }
    else if ( memcmp( header, kLegacyMagic, 6 ) == 0 )
    {
        headerSize = kLegacyHeaderSize;
        legacy     = true;
    }
    else
    {
        std::fclose( in );
        return fail( "YFileCipher: 文件格式错误（magic 不匹配）: " + in_path );
    }

    if ( std::fread( header + 6, 1, headerSize - 6, in ) != headerSize - 6 )
    {
        std::fclose( in );
        return fail( "YFileCipher: 文件格式错误（头不完整）: " + in_path );
    }

    const uint32_t segment_size = getU32le( header + 6 );
    const uint64_t orig_len     = getU64le( header + 10 );
    uint8_t expect_sha[ 32 ];
    memcpy( expect_sha, header + 18, 32 );

    if ( segment_size == 0 || segment_size > kMaxSegmentSize )
    {
        std::fclose( in );
        return fail( "YFileCipher: 头部分段大小非法" );
    }

    yy_file_off_t fsize = fileSize( in );
    if ( fsize < 0 )
    {
        std::fclose( in );
        return fail( "YFileCipher: 获取输入文件大小失败: " + in_path );
    }
    // 流式加密密文与明文等长，长度不符视为格式错误
    if ( static_cast<uint64_t>( fsize ) - headerSize != orig_len )
    {
        std::fclose( in );
        return fail( "YFileCipher: 文件长度与头部记录不符（文件可能被截断）" );
    }
    // fileSize() 内部定位会重置读写位置，此处需重新定位到密文体起始处
    fileSeek( in, static_cast<yy_file_off_t>( headerSize ), SEEK_SET );

    FILE* out = std::fopen( out_path.c_str(), "wb" );
    if ( out == nullptr )
    {
        std::fclose( in );
        return fail( "YFileCipher: 打开输出文件失败: " + out_path );
    }

    // 新格式用 AES-256-CTR，旧格式回退到历史 XOR 实现；
    // 调用方注入自定义 cipher 时以其为准（加密/解密需注入同一实现）
    LegacyXorStreamCipher legacyCipher( options.key );
    AesCtrStreamCipher aesCipher( options.key, header + 50 );
    YStreamCipher* cipher = options.cipher;
    if ( cipher == nullptr )
    {
        cipher = legacy ? static_cast<YStreamCipher*>( &legacyCipher )
                        : static_cast<YStreamCipher*>( &aesCipher );
    }

    YSha256 sha;
    bool ok = decryptSegments(
        in, out, orig_len, segment_size, options, cipher, sha, err );
    if ( ok )
    {
        // 完成后校验 SHA256：不一致即数据损坏或密钥错误
        std::string digest = sha.final();
        if ( digest.size() != 32
             || memcmp( digest.data(), expect_sha, 32 ) != 0 )
        {
            ok = false;
            if ( err != nullptr )
            {
                *err = "YFileCipher: SHA256 校验失败，数据已损坏或密钥错误";
            }
        }
    }

    std::fclose( in );
    std::fclose( out );
    if ( !ok )
    {
        std::remove( out_path.c_str() );
    }
    return ok;
}

}  // namespace yy
