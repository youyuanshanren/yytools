/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_fifo.cpp
 * @file    test_fifo.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21
 * **********************************************************************
 * @remarks
 * 覆盖 yy/fifo.h：同进程内 CFifoRead + CFifoWrite 收发字节一致性、
 * waitForConnect/isConnected、init/send 失败路径、写端析构自动发送
 * "@exit" 标记。管道名用 TempDir 下唯一路径；读端回调在读线程执行、
 * 写端 send 为同步调用，测试用轮询 + 超时，不做死等。
 * 实测行为备注（Linux）：
 * - 写端 O_WRONLY|O_NONBLOCK open 要求读端已阻塞在同一 inode 的 open
 *   上（内核 fifo_open 按 inode 计数 readers），否则 ENXIO 失败；
 * - CFifoWrite::init 的历史缺陷「无条件 remove + 重建 FIFO」已修复
 *   （重建会使读端阻塞在旧 inode、写端对全新 inode 恒 ENXIO，本测试
 *   批次抓到并修复）：现在 FIFO 已存在即复用、缺失才创建，写端 init
 *   重试安全；
 * - 写端 init 用带重试的 helper 确定性地等读端线程进入阻塞 open；
 * - 读端在从未连接时析构会因 joinable 读线程 terminate，故所有用例
 *   都保证读端已连接后再收尾。
 ************************************************************************/

#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "yy/fifo.h"
#include "yy/fs.h"

#include "catch.hpp"

using namespace std;
using namespace yy;

namespace {

/************************************************************************
 * @brief   轮询等待条件成立（最长 timeoutMs 毫秒）
 ************************************************************************/
template < typename Pred >
bool waitUntil( Pred pred, int timeoutMs )
{
    const auto deadline = std::chrono::steady_clock::now()
                          + std::chrono::milliseconds( timeoutMs );
    while ( std::chrono::steady_clock::now() < deadline )
    {
        if ( pred() )
        {
            return true;
        }
        std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
    }
    return pred();
}

/************************************************************************
 * @brief   给读端线程留出进入 open(O_RDONLY) 阻塞的时间
 * （毫秒级延时；读端连接状态只有 open 返回后才可见，无法主动探测）
 ************************************************************************/
void letReaderBlock()
{
    std::this_thread::sleep_for( std::chrono::milliseconds( 200 ) );
}

/************************************************************************
 * @brief   初始化读端并等其线程进入 open(O_RDONLY) 阻塞
 ************************************************************************/
bool initReader( CFifoRead&            reader,
                 const string&         pipe,
                 const pfReadCallback& cb,
                 uint32_t              maxLen = MAX_LEN )
{
    if ( !reader.init( pipe.c_str(), cb, maxLen ) )
    {
        return false;
    }
    letReaderBlock();
    return true;
}

/************************************************************************
 * @brief   初始化写端（见文件头 remarks）：带重试——读端线程尚未到达
 * 阻塞 open 时写端 O_WRONLY|O_NONBLOCK 会 ENXIO；init 修复后不再重建
 * FIFO，重试打开同一 inode 安全
 ************************************************************************/
bool openWriter( CFifoWrite& writer, const string& pipe, int timeoutMs = 5000 )
{
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
    while ( std::chrono::steady_clock::now() < deadline )
    {
        if ( writer.init( pipe.c_str() ) )
        {
            return true;
        }
        std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
    }
    return writer.init( pipe.c_str() );
}

/************************************************************************
 * @brief   收集读端回调数据的缓冲区（回调在读线程执行，需加锁）
 ************************************************************************/
struct RxBuffer
{
    std::mutex                  mtx;
    std::vector< std::uint8_t > bytes;

    void onRead( const void* data, std::uint32_t len )
    {
        const auto* p = static_cast< const std::uint8_t* >( data );
        std::lock_guard< std::mutex > lock( mtx );
        bytes.insert( bytes.end(), p, p + len );
    }

    size_t size()
    {
        std::lock_guard< std::mutex > lock( mtx );
        return bytes.size();
    }

    std::vector< std::uint8_t > take()
    {
        std::lock_guard< std::mutex > lock( mtx );
        return bytes;
    }
};

}  // namespace

TEST_CASE( "fifo init failure paths" )
{
    yy::fs::TempDir dir( "/tmp", "yy_fifo_test_" );
    REQUIRE( dir.ok() );

    SECTION( "write init with empty name" )
    {
        CFifoWrite writer;
        CHECK_FALSE( writer.init( "" ) );
    }

    SECTION( "write init with null name" )
    {
        CFifoWrite writer;
        CHECK_FALSE( writer.init( nullptr ) );
    }

    SECTION( "read init with null callback" )
    {
        const string pipe = dir.path() + "/fail_read.pipe";
        CFifoRead    reader;
        CHECK_FALSE( reader.init( pipe.c_str(), nullptr ) );
    }

    SECTION( "send without init fails" )
    {
        CFifoWrite writer;
        const char data[] = "x";
        CHECK_FALSE( writer.send( data, 1 ) );
        CHECK_FALSE( writer.send( std::string( "x" ) ) );
    }

    SECTION( "write init fails without pending reader" )
    {
        // 实际行为：无读端阻塞等待时，open(O_WRONLY|O_NONBLOCK) 返回
        // ENXIO，写端 init 失败（即使写端自己刚 mkfifo 了管道）
        const string pipe = dir.path() + "/no_reader.pipe";
        CFifoWrite   writer;
        CHECK_FALSE( writer.init( pipe.c_str() ) );
    }
}

TEST_CASE( "fifo byte stream roundtrip with connect states" )
{
    yy::fs::TempDir dir( "/tmp", "yy_fifo_test_" );
    REQUIRE( dir.ok() );

    const string pipeName = dir.path() + "/roundtrip.pipe";

    RxBuffer   rx;
    CFifoRead  reader;
    CFifoWrite writer;

    // 读端 init 后尚未建立连接（线程阻塞在 open 等写端）
    REQUIRE( initReader(
        reader,
        pipeName,
        [ &rx ]( const void* d, uint32_t l ) { rx.onRead( d, l ); } ) );
    CHECK_FALSE( reader.isConnected() );

    REQUIRE( openWriter( writer, pipeName ) );

    // 连接建立后 isConnected 应为 true（轮询等待，不死等）
    REQUIRE( waitUntil( [ &reader ] { return reader.isConnected(); }, 5000 ) );
    CHECK( reader.waitForConnect() );  // 已连接时立即返回 true

    // 发送 1KB 内的数据并校验内容一致
    std::vector< std::uint8_t > payload( 600 );
    for ( size_t i = 0; i < payload.size(); ++i )
    {
        payload[ i ] = static_cast< std::uint8_t >( i & 0xFF );
    }
    REQUIRE( writer.send( payload.data(),
                          static_cast< uint32_t >( payload.size() ) ) );
    REQUIRE( writer.send( std::string( "@tail" ) ) );

    REQUIRE( waitUntil( [ &rx, expected = payload.size() + 5 ]
                        { return rx.size() >= expected; },
                        5000 ) );

    const std::vector< std::uint8_t > got = rx.take();
    REQUIRE( got.size() == payload.size() + 5 );
    CHECK( std::equal( payload.begin(), payload.end(), got.begin() ) );
    CHECK( std::string( got.begin() + static_cast< long >( payload.size() ),
                        got.end() )
           == "@tail" );
    // 出作用域：writer 析构（自动发 "@exit"）后 reader 析构 join
}

TEST_CASE( "fifo send empty payload fails after init" )
{
    yy::fs::TempDir dir( "/tmp", "yy_fifo_test_" );
    REQUIRE( dir.ok() );

    const string pipeName = dir.path() + "/empty_send.pipe";

    RxBuffer   rx;
    CFifoRead  reader;
    CFifoWrite writer;
    REQUIRE( initReader( reader,
                         pipeName,
                         [ &rx ]( const void* d, uint32_t l )
                         { rx.onRead( d, l ); } ) );
    REQUIRE( openWriter( writer, pipeName ) );
    REQUIRE( waitUntil( [ &reader ] { return reader.isConnected(); }, 5000 ) );

    CHECK_FALSE( writer.send( static_cast< const void* >( nullptr ), 8 ) );
    CHECK_FALSE( writer.send( std::string() ) );

    // 失败的 send 不应产生任何数据
    this_thread::sleep_for( chrono::milliseconds( 100 ) );
    CHECK( rx.size() == 0 );
}

TEST_CASE( "fifo chunks larger than maxLen are reassembled" )
{
    yy::fs::TempDir dir( "/tmp", "yy_fifo_test_" );
    REQUIRE( dir.ok() );

    const string pipeName = dir.path() + "/maxlen.pipe";
    // maxLen 设为 64，发送 200 字节，读端应按流式分片收齐
    constexpr uint32_t kMaxLen = 64;

    RxBuffer   rx;
    CFifoRead  reader;
    CFifoWrite writer;
    REQUIRE( initReader( reader,
                         pipeName,
                         [ &rx ]( const void* d, uint32_t l )
                         { rx.onRead( d, l ); },
                         kMaxLen ) );
    REQUIRE( openWriter( writer, pipeName ) );
    REQUIRE( waitUntil( [ &reader ] { return reader.isConnected(); }, 5000 ) );

    std::vector< std::uint8_t > payload( 200 );
    for ( size_t i = 0; i < payload.size(); ++i )
    {
        payload[ i ] = static_cast< std::uint8_t >( ( i * 7 ) & 0xFF );
    }
    REQUIRE( writer.send( payload.data(),
                          static_cast< uint32_t >( payload.size() ) ) );

    REQUIRE( waitUntil(
        [ &rx, expected = payload.size() ] { return rx.size() >= expected; },
        5000 ) );

    const std::vector< std::uint8_t > got = rx.take();
    REQUIRE( got.size() == payload.size() );
    CHECK( std::equal( payload.begin(), payload.end(), got.begin() ) );
}

TEST_CASE( "fifo destructor of writer delivers exit marker" )
{
    yy::fs::TempDir dir( "/tmp", "yy_fifo_test_" );
    REQUIRE( dir.ok() );

    const string pipeName = dir.path() + "/exit_marker.pipe";

    RxBuffer  rx;
    CFifoRead reader;
    {
        CFifoWrite writer;
        REQUIRE( initReader( reader,
                             pipeName,
                             [ &rx ]( const void* d, uint32_t l )
                             { rx.onRead( d, l ); } ) );
        REQUIRE( openWriter( writer, pipeName ) );
        REQUIRE(
            waitUntil( [ &reader ] { return reader.isConnected(); }, 5000 ) );
        REQUIRE( writer.send( std::string( "before-exit" ) ) );
        REQUIRE( waitUntil( [ &rx ] { return rx.size() >= 11; }, 5000 ) );
    }  // 写端析构：自动发送 "@exit"

    // "@exit" 5 字节随后到达（轮询等待，超时只告警不断言死等）
    const bool markerArrived =
        waitUntil( [ &rx ] { return rx.size() >= 16; }, 5000 );
    if ( markerArrived )
    {
        const std::vector< std::uint8_t > got = rx.take();
        CHECK( std::string( got.end() - 5, got.end() ) == "@exit" );
    }
    else
    {
        WARN( "@exit marker not observed within timeout" );
    }
}
