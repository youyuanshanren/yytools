/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::MsgQueue — 跨平台消息队列（多后端 + 运行时自动回退）
 * @file    msg_queue.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21 10:00
 * **********************************************************************
 * @remarks
 * 平台后端矩阵（编译时选择 + 运行时回退）：
 *
 *   Linux glibc        — 编译 POSIX mqueue + SysV 两套
 *                        运行时优先 POSIX mq，失败则 SysV 回退
 *                        （POSIX mq 默认 msg_max=10 太严，但跨机兼容性更好）
 *   Android NDK bionic  — 仅 SysV（无 mqueue.h）
 *                        运行时内核 CONFIG_SYSVIPC 禁用 → ENOSYS
 *                        优雅返回 init=false + 清晰日志
 *   QNX 7.1            — 仅 POSIX mqueue（SysV 在 __NYI 守卫下不可编译）
 *   Windows            — stub（无 SysV / 无 POSIX mqueue）
 *
 * 两套后端的命名归一：
 *   POSIX mqueue 名字 → 必须 "/" 开头，中间无 "/"
 *   SysV 名字 → fnv1a32 哈希转 key_t
 *   调用方传入的字符串名自动在两套后端里做各自转换，
 *   同一个逻辑名称在同一机器的两套后端中是两个独立队列，
 *   不会"跨后端连通"（这是运行时回退的前提）。
 ************************************************************************/

#include "yy/YMsgQueue.h"

#include <cerrno>
#include <cstring>

#include "yy/YDebugLog.h"

#if !defined( _WIN32 )
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>
#endif

// =========================================================================
// 平台分支 —— 决定编译哪些后端
// =========================================================================
#if defined( _WIN32 )
#define YYMQ_BACKEND_NONE 1
#elif defined( __ANDROID__ )
#define YYMQ_BACKEND_SYSV 1
#elif defined( __QNX__ )
#define YYMQ_BACKEND_POSIX 1
#else
// Linux glibc：两套都编，运行时回退
#define YYMQ_BACKEND_POSIX 1
#define YYMQ_BACKEND_SYSV  1
#endif

#if defined( YYMQ_BACKEND_POSIX )
#include <mqueue.h>
#endif

#if defined( YYMQ_BACKEND_SYSV )
#include <sys/ipc.h>
#include <sys/msg.h>
#endif

namespace yy {

// =========================================================================
// 统一后端枚举（多后端时记录实际选中的后端）
// =========================================================================
enum class MqBackend : uint8_t
{
    None,
    Posix,
    SysV,
};

// =========================================================================
// 内部数据结构（DATA_STRUCT_UNIQUE 模式，隐藏实现）
// =========================================================================
struct MsgQueueData
{
    DELETE_COPY_MOVE( MsgQueueData )
    MsgQueueData() = default;

    MqBackend backend = MqBackend::None;
    size_t maxSize    = 4096;
    bool owner        = false;

    // POSIX mqueue
#if defined( YYMQ_BACKEND_POSIX )
    mqd_t mqd = (mqd_t)-1;
    std::string path;  // 归一化 "/xxx" 形式
#else
    int mqd = -1;  // 占位，保持 offset 不变
    std::string path;
#endif

    // SysV
    int msqid = -1;
#if !defined( _WIN32 )
    key_t key = 0;
#endif
    std::string name;
};

// =========================================================================
// 后端工具函数
// =========================================================================

#if defined( YYMQ_BACKEND_SYSV )
namespace {
key_t nameToKeySysV( const char* name )
{
    constexpr uint32_t kOffset = 0x811c9dc5u;
    constexpr uint32_t kPrime  = 0x01000193u;
    uint32_t hash              = kOffset;
    for ( const char* p = name; *p; ++p )
    {
        hash ^= static_cast<uint8_t>( *p );
        hash *= kPrime;
    }
    key_t k = static_cast<key_t>( hash & 0x7FFFFFFFu );
    return k == 0 ? 1 : k;
}
}  // namespace
#endif

#if defined( YYMQ_BACKEND_POSIX )
namespace {
std::string normalizePosixName( const char* raw )
{
    std::string n = "/";
    for ( const char* p = raw; *p; ++p )
    {
        if ( *p != '/' )
        {
            n += *p;
        }
    }
    return n;
}
}  // namespace
#endif

// =========================================================================
// 构造 / 析构
// =========================================================================
MsgQueue::MsgQueue()
    : DATA_NEW_UNIQUE( MsgQueue )
{
}

MsgQueue::~MsgQueue()
{
    close();
}

// =========================================================================
// init —— 按平台策略选择后端
// =========================================================================
bool MsgQueue::init( const char* name, size_t maxMsgSize, bool create )
{
    if ( ( name == nullptr ) || ( name[ 0 ] == '\0' ) || ( maxMsgSize == 0 )
         || ( _pdata->backend != MqBackend::None ) )
    {
        yyError( "MsgQueue::init: invalid params or already opened" );
        return false;
    }
    _pdata->maxSize = maxMsgSize;

#if defined( YYMQ_BACKEND_NONE )
    yyError( "MsgQueue::init: 无可用后端（Windows）" );
    return false;
#endif

#if defined( YYMQ_BACKEND_POSIX )
    // ---- POSIX mqueue 优先 ----
    _pdata->path = normalizePosixName( name );
    int oflag    = create ? ( O_CREAT | O_EXCL | O_RDWR ) : O_RDWR;

    // 读内核上限（Linux 下 /proc/sys/fs/mqueue/msg_max / msgsize_max），
    // 没有 sysfs 时内核自行 clamp；先按请求值提交，EINVAL 再降级。
    struct mq_attr attr {};
    attr.mq_maxmsg  = 1024;
    attr.mq_msgsize = static_cast<long>( maxMsgSize );

    mqd_t q = (mqd_t)-1;
    if ( create )
    {
        q = ::mq_open( _pdata->path.c_str(), oflag, 0600, &attr );
    }
    else
    {
        q = ::mq_open( _pdata->path.c_str(), oflag );
    }

    if ( q != (mqd_t)-1 )
    {
        _pdata->mqd     = q;
        _pdata->backend = MqBackend::Posix;
        _pdata->owner   = create;

        struct mq_attr got {};
        if ( ::mq_getattr( q, &got ) == 0 )
        {
            yyInfo( "MsgQueue::init(POSIX): mqd=%ld path=%s maxmsg=%ld "
                    "msgsize=%ld create=%d",
                    (long)q,
                    _pdata->path.c_str(),
                    got.mq_maxmsg,
                    got.mq_msgsize,
                    create ? 1 : 0 );
        }
        else
        {
            yyInfo( "MsgQueue::init(POSIX): mqd=%ld path=%s create=%d",
                    (long)q,
                    _pdata->path.c_str(),
                    create ? 1 : 0 );
        }
        return true;
    }

    // POSIX mq 失败 —— 若是 EINVAL / ENOENT 等可恢复错误，记录后尝试 SysV 回退
    if ( ( errno == EINVAL || errno == ENOSYS )
             && !create  // create=false 时 POSIX 失败（ENOENT）合理，直接走
                         // SysV
         || ( errno == EINVAL && create && _pdata->maxSize > 0 ) )
    {
        // 可能是内核 msg_max / msgsize_max 限制导致 EINVAL，
        // 或者队列不存在（create=false）。走 SysV 回退之前先尝试
        // POSIX mq 不带 attr 打开（内核默认值）
        struct mq_attr attr2 {};  // 空 attr → 让内核自行使用默认
        mqd_t q2 = ::mq_open( _pdata->path.c_str(),
                              create ? ( O_CREAT | O_EXCL | O_RDWR ) : O_RDWR,
                              0600,
                              create ? &attr2 : nullptr );
        if ( q2 != (mqd_t)-1 )
        {
            _pdata->mqd     = q2;
            _pdata->backend = MqBackend::Posix;
            _pdata->owner   = create;
            // 用 attr2 回读到的实际 msgsize 作为后续 recv 缓冲
            struct mq_attr got2 {};
            if ( ::mq_getattr( q2, &got2 ) == 0 && got2.mq_msgsize > 0 )
            {
                _pdata->maxSize = static_cast<size_t>( got2.mq_msgsize );
                yyInfo( "MsgQueue::init(POSIX fallback): mqd=%ld path=%s "
                        "msgsize=%ld create=%d",
                        (long)q2,
                        _pdata->path.c_str(),
                        got2.mq_msgsize,
                        create ? 1 : 0 );
            }
            else
            {
                yyInfo(
                    "MsgQueue::init(POSIX fallback): mqd=%ld path=%s create=%d",
                    (long)q2,
                    _pdata->path.c_str(),
                    create ? 1 : 0 );
            }
            return true;
        }
    }

    // POSIX mq 彻底失败，若还有 SysV 可用则继续回退
    // 没有 SysV 的平台（QNX）直接返回
#if !defined( YYMQ_BACKEND_SYSV )
    yyError( "MsgQueue::init: POSIX mq_open(%s, create=%d) failed: %s",
             _pdata->path.c_str(),
             create ? 1 : 0,
             std::strerror( errno ) );
    return false;
#endif
#endif  // YYMQ_BACKEND_POSIX

#if defined( YYMQ_BACKEND_SYSV )
    // ---- SysV msgget 回退 ----
    _pdata->key  = nameToKeySysV( name );
    _pdata->name = name;
    int flags    = create ? ( 0600 | IPC_CREAT | IPC_EXCL ) : 0600;
    int qid      = ::msgget( _pdata->key, flags );
    if ( qid < 0 )
    {
        if ( errno == ENOSYS )
        {
            yyError(
                "MsgQueue::init: SysV IPC kernel feature disabled (ENOSYS) — "
                "内核未启用 CONFIG_SYSVIPC（Android 14+ / 某些裁剪内核）；"
                "改用 zenoh / Unix socket / 共享内存等其他 IPC 方式" );
        }
        else
        {
            yyError( "MsgQueue::init: msgget(%s, create=%d) failed: %s",
                     name,
                     create ? 1 : 0,
                     std::strerror( errno ) );
        }
        return false;
    }
    _pdata->msqid   = qid;
    _pdata->backend = MqBackend::SysV;
    _pdata->owner   = create;
    yyInfo( "MsgQueue::init(SysV): qid=%d key=0x%08lx name=%s create=%d",
            qid,
            (unsigned long)_pdata->key,
            name,
            create ? 1 : 0 );
    return true;
#endif  // YYMQ_BACKEND_SYSV
}

// =========================================================================
// close —— 按后端执行清理
// =========================================================================
void MsgQueue::close()
{
    switch ( _pdata->backend )
    {
#if defined( YYMQ_BACKEND_POSIX )
        case MqBackend::Posix :
            if ( _pdata->mqd != (mqd_t)-1 )
            {
                if ( ::mq_close( _pdata->mqd ) < 0 )
                {
                    yyWarning( "MsgQueue::close(POSIX): mq_close failed: %s",
                               std::strerror( errno ) );
                }
                if ( _pdata->owner )
                {
                    if ( ::mq_unlink( _pdata->path.c_str() ) < 0
                         && errno != ENOENT )
                    {
                        yyWarning(
                            "MsgQueue::close(POSIX): mq_unlink(%s) failed: %s",
                            _pdata->path.c_str(),
                            std::strerror( errno ) );
                    }
                }
            }
            break;
#endif

#if defined( YYMQ_BACKEND_SYSV )
        case MqBackend::SysV :
            if ( _pdata->msqid >= 0 && _pdata->owner )
            {
                if ( ::msgctl( _pdata->msqid, IPC_RMID, nullptr ) < 0
                     && errno != EINVAL && errno != EACCES )
                {
                    yyWarning( "MsgQueue::close(SysV): IPC_RMID failed: %s",
                               std::strerror( errno ) );
                }
            }
            break;
#endif

        default :
            break;
    }

    _pdata->backend = MqBackend::None;
#if defined( YYMQ_BACKEND_POSIX )
    _pdata->mqd = (mqd_t)-1;
#else
    _pdata->mqd = -1;
#endif
    _pdata->msqid = -1;
    _pdata->owner = false;
}

// =========================================================================
// isOpen
// =========================================================================
bool MsgQueue::isOpen() const
{
    return _pdata->backend != MqBackend::None;
}

// =========================================================================
// sendImpl —— 分发到各后端实现
// =========================================================================
bool MsgQueue::sendImpl( const void* data, size_t len, bool nowait )
{
    if ( !isOpen() )
    {
        yyError( "MsgQueue::send: not opened" );
        return false;
    }
    if ( len > _pdata->maxSize )
    {
        yyError(
            "MsgQueue::send: len=%zu exceeds max=%zu", len, _pdata->maxSize );
        return false;
    }
    if ( ( data == nullptr ) && ( len > 0 ) )
    {
        yyError( "MsgQueue::send: data=null with len>0" );
        return false;
    }

    switch ( _pdata->backend )
    {
#if defined( YYMQ_BACKEND_POSIX )
        case MqBackend::Posix :
        {
            const struct timespec zeroTs = { 0, 0 };
            int rc                       = 0;
            while ( true )
            {
                rc = nowait
                         ? ::mq_timedsend(
                               _pdata->mqd, (const char*)data, len, 0, &zeroTs )
                         : ::mq_send( _pdata->mqd, (const char*)data, len, 0 );
                if ( rc == 0 )
                {
                    break;
                }
                if ( errno == EINTR )
                {
                    if ( nowait )
                    {
                        break;
                    }
                    continue;
                }
                if ( errno == EAGAIN )
                {
                    break;
                }
                yyError( "MsgQueue::send(POSIX): mq_send failed: %s",
                         std::strerror( errno ) );
                break;
            }
            return rc == 0;
        }
#endif

#if defined( YYMQ_BACKEND_SYSV )
        case MqBackend::SysV :
        {
            const size_t total = sizeof( uint32_t ) + len;

            struct
            {
                long type;
                uint8_t payload[ ( 1 << 17 ) + 8 ];
            } buf;

            if ( total > sizeof( buf.payload ) )
            {
                yyError( "MsgQueue::send(SysV): payload too large" );
                return false;
            }
            buf.type = 1L;
            std::memcpy( buf.payload, &len, sizeof( uint32_t ) );
            if ( len > 0 )
            {
                std::memcpy( buf.payload + sizeof( uint32_t ), data, len );
            }

            const int flags = nowait ? IPC_NOWAIT : 0;
            int rc          = 0;
            while ( true )
            {
                rc = ::msgsnd( _pdata->msqid, &buf.type, total, flags );
                if ( rc == 0 )
                {
                    break;
                }
                if ( errno == EINTR )
                {
                    if ( nowait )
                    {
                        break;
                    }
                    continue;
                }
                if ( errno == EAGAIN )
                {
                    break;
                }
                yyError( "MsgQueue::send(SysV): msgsnd failed: %s",
                         std::strerror( errno ) );
                break;
            }
            return rc == 0;
        }
#endif

        default :
            return false;
    }
}

// =========================================================================
// recvImpl —— 分发到各后端实现
// =========================================================================
bool MsgQueue::recvImpl( void* out, size_t outCap, size_t* got, bool nowait )
{
    if ( !isOpen() )
    {
        yyError( "MsgQueue::recv: not opened" );
        return false;
    }
    if ( ( out == nullptr ) || ( got == nullptr ) )
    {
        yyError( "MsgQueue::recv: null arg" );
        return false;
    }

    switch ( _pdata->backend )
    {
#if defined( YYMQ_BACKEND_POSIX )
        case MqBackend::Posix :
        {
            // POSIX mq_receive 要求缓冲区 >= 队列 msgsize
            const size_t needCap = _pdata->maxSize;
            std::vector<char> tmpBuf;
            void* recvBuf  = out;
            size_t recvCap = outCap;
            if ( outCap < needCap )
            {
                tmpBuf.resize( needCap );
                recvBuf = tmpBuf.data();
                recvCap = needCap;
            }
            const struct timespec zeroTs = { 0, 0 };
            ssize_t rc                   = 0;
            while ( true )
            {
                rc = nowait
                         ? ::mq_timedreceive( _pdata->mqd,
                                              (char*)recvBuf,
                                              recvCap,
                                              nullptr,
                                              &zeroTs )
                         : ::mq_receive(
                               _pdata->mqd, (char*)recvBuf, recvCap, nullptr );
                if ( rc >= 0 )
                {
                    break;
                }
                if ( errno == EINTR )
                {
                    if ( nowait )
                    {
                        break;
                    }
                    continue;
                }
                if ( errno == EAGAIN )
                {
                    break;
                }
                if ( errno == EBADF || errno == EINVAL )
                {
                    break;
                }
                yyError( "MsgQueue::recv(POSIX): mq_receive failed: %s",
                         std::strerror( errno ) );
                break;
            }
            if ( rc < 0 )
            {
                *got = 0;
                return false;
            }
            const size_t msgLen = static_cast<size_t>( rc );
            if ( recvBuf != out )
            {
                if ( msgLen > outCap )
                {
                    yyError( "MsgQueue::recv: outCap too small (%zu > %zu)",
                             msgLen,
                             outCap );
                    *got = 0;
                    return false;
                }
                if ( msgLen > 0 )
                {
                    std::memcpy( out, tmpBuf.data(), msgLen );
                }
            }
            *got = msgLen;
            return true;
        }
#endif

#if defined( YYMQ_BACKEND_SYSV )
        case MqBackend::SysV :
        {
            const size_t cap        = _pdata->maxSize;
            constexpr size_t kStack = 128 * 1024;

            struct
            {
                long type;
                uint8_t data[ kStack + 8 ];
            } stackBuf;

            const bool onStack =
                cap + sizeof( uint32_t ) <= sizeof( stackBuf.data );
            void* dynBuf  = nullptr;
            void* payload = nullptr;
            if ( onStack )
            {
                payload = &stackBuf;
            }
            else
            {
                dynBuf = std::malloc( cap + sizeof( uint32_t ) + 8 );
                if ( !dynBuf )
                {
                    *got = 0;
                    return false;
                }
                payload = dynBuf;
            }

            struct
            {
                long type;
                uint8_t data[ 1 ];
            }* sbuf = reinterpret_cast<decltype( sbuf )>( (uint8_t*)payload
                                                          + sizeof( long ) );

            const int flags = nowait ? IPC_NOWAIT : 0;
            int rc          = 0;
            while ( true )
            {
                rc = ::msgrcv( _pdata->msqid,
                               &sbuf->type,
                               static_cast<size_t>( cap ),
                               0,
                               flags );
                if ( rc >= 0 )
                {
                    break;
                }
                if ( errno == EINTR )
                {
                    if ( nowait )
                    {
                        break;
                    }
                    continue;
                }
                if ( errno == ENOMSG || errno == EIDRM )
                {
                    break;
                }
                yyError( "MsgQueue::recv(SysV): msgrcv failed: %s",
                         std::strerror( errno ) );
                break;
            }
            if ( dynBuf )
            {
                std::free( dynBuf );
            }
            if ( rc < 0 )
            {
                *got = 0;
                return false;
            }
            if ( rc < static_cast<int>( sizeof( uint32_t ) ) )
            {
                yyError( "MsgQueue::recv(SysV): too short (%d)", rc );
                *got = 0;
                return false;
            }
            uint32_t msgLen = 0;
            std::memcpy( &msgLen, sbuf->data, sizeof( uint32_t ) );
            if ( msgLen > static_cast<uint32_t>( rc - sizeof( uint32_t ) ) )
            {
                yyError( "MsgQueue::recv(SysV): corrupted length" );
                *got = 0;
                return false;
            }
            if ( msgLen > outCap )
            {
                yyError(
                    "MsgQueue::recv(SysV): outCap too small (need=%u cap=%zu)",
                    msgLen,
                    outCap );
                *got = 0;
                return false;
            }
            if ( msgLen > 0 )
            {
                std::memcpy( out, sbuf->data + sizeof( uint32_t ), msgLen );
            }
            *got = msgLen;
            return true;
        }
#endif

        default :
            *got = 0;
            return false;
    }
}

// =========================================================================
// 公开 send / recv
// =========================================================================
bool MsgQueue::send( const void* d, size_t l )
{
    return sendImpl( d, l, false );
}

bool MsgQueue::trySend( const void* d, size_t l )
{
    return sendImpl( d, l, true );
}

bool MsgQueue::recv( void* o, size_t c, size_t* g )
{
    return recvImpl( o, c, g, false );
}

bool MsgQueue::tryRecv( void* o, size_t c, size_t* g )
{
    return recvImpl( o, c, g, true );
}

// =========================================================================
// setCapacity —— 仅 SysV 支持
// =========================================================================
bool MsgQueue::setCapacity( size_t bytes )
{
#if defined( YYMQ_BACKEND_SYSV )
    if ( _pdata->backend != MqBackend::SysV )
    {
        yyWarning(
            "MsgQueue::setCapacity: 仅 SysV 后端支持（POSIX mqueue"
            " 不支持运行时调整容量，请在 init 时设大一点的 maxMsgSize）" );
        return false;
    }
    struct msqid_ds ds {};
    if ( ::msgctl( _pdata->msqid, IPC_STAT, &ds ) < 0 )
    {
        yyError( "MsgQueue::setCapacity: IPC_STAT failed: %s",
                 std::strerror( errno ) );
        return false;
    }
    if ( bytes == 0 )
    {
        bytes = 16384;
    }
    ds.msg_qbytes = bytes;
    if ( ::msgctl( _pdata->msqid, IPC_SET, &ds ) < 0 )
    {
        yyError( "MsgQueue::setCapacity: IPC_SET(%zu) failed: %s",
                 bytes,
                 std::strerror( errno ) );
        return false;
    }
    yyInfo( "MsgQueue::setCapacity: SysV qid=%d capacity=%zu",
            _pdata->msqid,
            bytes );
    return true;
#else
    yyWarning( "MsgQueue::setCapacity: 本平台仅 POSIX mqueue / stub，"
               "POSIX mqueue 不支持运行时调整容量" );
    return false;
#endif
}

}  // namespace yy
