/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yypack BUFFER / STREAM 族演示（yypack_buffer.h / yypack_stream.h）
 * @file    demo_yypack_binary.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. BUFFER 族：指定内存区写入 / 读取往返（yy::buffer::write / read）；
 *   2. BUFFER 族：容量不足时的失败处理（用极小缓冲区故意写失败）；
 *   3. BUFFER 族：面向对象写法（yy::BufferWriter / yy::BufferReader）；
 *   4. STREAM 族：流式连续写入多个对象，saveToFile 落盘，
 *      loadFromFile 载入后 readHeader + 读回；
 *   5. BUFFER / STREAM 两族的 C( 编码函数, 解码函数, 成员 )：
 *      用 varint 紧凑编码一个 uint32_t 成员；
 *   6. 同一类型同时声明两个二进制族：两族元数据独立、成员顺序可以不同，
 *      各自往返都正确。
 *
 * 说明：BUFFER 与 STREAM 两族的字段元数据互相独立，但底层都走
 * yy::DataStream。yy::DataStream 通过「族上下文」（BinaryFamily 枚举）
 * 区分当前按哪一族编解码：yy::BufferWriter / yy::BufferReader 固定为
 * BUFFER 族，yy::DataStream 的 << / >> 默认按 STREAM 族。因此同一类型
 * 可以同时声明两族，两族的成员顺序可以不同。
 ************************************************************************/
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"

// 演示用的临时文件名（写在当前工作目录下，程序结束时删除）
static const char* const kTmpFile = "demo_yypack_binary_tmp.bin";

/************************************************************************
 * @brief   varint 紧凑编码（两族共用的 C 组编解码函数）
 * @param   stream    底层数据流
 * @param   value     成员值
 * @param   fieldName 字段名
 * @return  bool 成功返回 true
 ************************************************************************/
static bool encodeVarint( yy::DataStream& stream,
                           const uint32_t&  value,
                           const char*      fieldName )
{
    (void)fieldName;
    uint32_t v = value;
    do
    {
        uint8_t byte = static_cast<uint8_t>( v & 0x7FU );
        v >>= 7;
        if ( v != 0 )
        {
            byte = static_cast<uint8_t>( byte | 0x80U );
        }
        if ( !stream.writeUInt8( byte ) )
        {
            return false;
        }
    } while ( v != 0 );
    return true;
}

/************************************************************************
 * @brief   varint 紧凑解码（两族共用的 C 组编解码函数）
 * @param   stream    底层数据流
 * @param   value     成员值（输出）
 * @param   fieldName 字段名
 * @return  bool 成功返回 true
 ************************************************************************/
static bool decodeVarint( yy::DataStream& stream,
                           uint32_t&       value,
                           const char*     fieldName )
{
    (void)fieldName;
    uint32_t result = 0;
    int      shift  = 0;
    uint8_t  byte   = 0;
    do
    {
        if ( !stream.readUInt8( byte ) )
        {
            return false;
        }
        result |= static_cast<uint32_t>( byte & 0x7FU ) << shift;
        shift += 7;
        if ( shift > 35 )
        {
            return false;  // 非法长度
        }
    } while ( ( byte & 0x80U ) != 0 );
    value = result;
    return true;
}

// BUFFER 族结构体：id 用 varint 紧凑编码
struct BufferFrame
{
    uint32_t         id;
    std::string      name;
    std::vector<int> samples;
};
YY_PACK_BUFFER_MEMBER( BufferFrame,
                     C( encodeVarint, decodeVarint, id ),
                     O(name),
                     O(samples) );

// STREAM 族结构体：同样演示成员级自定义编解码
struct StreamFrame
{
    uint32_t    id;
    std::string name;
    int         value;
};
YY_PACK_STREAM_MEMBER( StreamFrame,
                     C( encodeVarint, decodeVarint, id ),
                     O(name),
                     O(value) );

// 同一类型同时声明两个二进制族：两族元数据独立，成员顺序可以不同
struct DualFrame
{
    int         id;
    std::string name;
};
YY_PACK_BUFFER( DualFrame, id, name );    // BUFFER 族顺序
YY_PACK_STREAM( DualFrame, name, id );    // STREAM 族顺序

static bool check( bool cond, const char* what )
{
    if ( !cond )
    {
        std::cout << "[FAIL] " << what << std::endl;
    }
    return cond;
}

int main()
{
    std::cout << "=== yypack BUFFER / STREAM Demo ===" << std::endl;
    bool ok = true;

    BufferFrame frame { 300, "cam0", { 1, 2, 3 } };

    // 1. BUFFER 族：内存区写入 / 读取往返
    uint8_t mem[ 64 ];
    size_t  used = 0;
    bool    writeOk = yy::buffer::write( frame, mem, sizeof( mem ), &used );
    std::cout << "[buffer write] ok=" << writeOk << " used=" << used << std::endl;

    BufferFrame back {};
    size_t      consumed = 0;
    bool readOk = yy::buffer::read( back, mem, used, &consumed );
    std::cout << "[buffer read] ok=" << readOk << " consumed=" << consumed
              << " id=" << back.id << " name=" << back.name
              << " samples=" << back.samples.size() << std::endl;

    ok = check( writeOk && readOk, "buffer roundtrip succeeded" )
         && check( back.id == frame.id && back.name == frame.name
                       && back.samples == frame.samples,
                   "buffer roundtrip values match" )
         && check( consumed == used, "buffer consumed bytes equal written bytes" )
         && ok;

    // 2. BUFFER 族：容量不足时写失败（用极小缓冲区故意触发）
    uint8_t tiny[ 4 ];
    size_t  tinyUsed = 0;
    bool    tinyOk   = yy::buffer::write( frame, tiny, sizeof( tiny ), &tinyUsed );
    std::cout << "[buffer tiny] ok=" << tinyOk
              << "（容量 " << sizeof( tiny ) << " 字节不足，返回 false 表示写入失败）"
              << std::endl;
    ok = check( !tinyOk, "buffer write fails when capacity is insufficient" )
         && ok;

    // 3. BUFFER 族：面向对象写法（可拿到错误描述）
    uint8_t mem2[ 64 ];
    yy::BufferWriter writer( mem2, sizeof( mem2 ) );
    writer << frame;
    std::cout << "[BufferWriter] ok=" << writer.ok()
              << " written=" << writer.written() << std::endl;

    BufferFrame back2 {};
    yy::BufferReader reader( mem2, writer.written() );
    reader >> back2;
    std::cout << "[BufferReader] ok=" << reader.ok()
              << " consumed=" << reader.consumed()
              << " id=" << back2.id << " name=" << back2.name << std::endl;
    ok = check( writer.ok() && reader.ok() && back2.id == frame.id
                    && back2.name == frame.name,
                "BufferWriter / BufferReader roundtrip" )
         && ok;

    // 4. STREAM 族：连续写入多个对象并落盘
    StreamFrame f1 { 1, "first", 100 };
    StreamFrame f2 { 70000, "second", 200 };

    yy::DataStream ds;
    ds.setByteOrder( yy::ByteOrder::BigEndian );
    ds.setVersion( 1 );
    bool headerOk = ds.writeHeader();
    ds << f1 << f2;
    bool saved = ds.saveToFile( kTmpFile );
    std::cout << "[stream write] header=" << headerOk << " saved=" << saved
              << " size=" << ds.size() << std::endl;

    // 5. STREAM 族：载入文件后读回
    yy::DataStream in;
    bool          loaded = in.loadFromFile( kTmpFile );
    bool          readHeaderOk = loaded ? in.readHeader() : false;
    StreamFrame   g1 {};
    StreamFrame   g2 {};
    in >> g1 >> g2;
    std::cout << "[stream read] loaded=" << loaded << " header=" << readHeaderOk
              << " g1=" << g1.name << "/" << g1.id << "/" << g1.value
              << " g2=" << g2.name << "/" << g2.id << "/" << g2.value
              << std::endl;

    ok = check( headerOk && saved && loaded && readHeaderOk,
                "stream write / save / load succeeded" )
         && check( g1.id == f1.id && g1.name == f1.name && g1.value == f1.value
                      && g2.id == f2.id && g2.name == f2.name && g2.value == f2.value,
                   "stream roundtrip values match" )
         && ok;

    // 6. 同一类型同时声明两个二进制族：两族元数据独立、成员顺序不同，
    //    各自的字节布局不同，但都能正确往返
    DualFrame dual { 7, "dual" };

    uint8_t dualMem[ 64 ] = { 0 };
    size_t  dualUsed = 0;
    yy::buffer::write( dual, dualMem, sizeof( dualMem ), &dualUsed );

    yy::DataStream dualDs;
    dualDs.write( dual );

    DualFrame dualBack {};
    yy::buffer::read( dualBack, dualMem, dualUsed, nullptr );
    yy::DataStream dualIn( dualDs.dataPtr(), dualDs.size() );
    DualFrame dualBackStream {};
    dualIn.read( dualBackStream );

    std::cout << "[dual] buffer id=" << dualBack.id << " name=" << dualBack.name
              << " | stream id=" << dualBackStream.id
              << " name=" << dualBackStream.name << std::endl;

    ok = check( dualBack.id == dual.id && dualBack.name == dual.name
                    && dualBackStream.id == dual.id
                    && dualBackStream.name == dual.name,
                "dual family roundtrip values match" )
         && check( dualUsed == dualDs.size()
                      && std::memcmp( dualMem, dualDs.dataPtr(), dualUsed ) != 0,
                   "dual family byte layouts differ" )
         && ok;

    // 7. 清理临时文件
    std::remove( kTmpFile );

    std::cout << "=== yypack BUFFER / STREAM Demo " << ( ok ? "PASS" : "FAIL" )
              << " ===" << std::endl;
    return ok ? 0 : 1;
}
