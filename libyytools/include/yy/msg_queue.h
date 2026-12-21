/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   消息队列 IPC 封装：进程间带边界报文通信
 *          （SysV msgget 后端，跨 Linux / Android / QNX / Windows）
 * @file    msg_queue.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-21 10:00
 * **********************************************************************
 * @remarks
 * 设计取舍：
 * - 为什么选 SysV 而非 POSIX mq？Linux POSIX mqueue 内核默认 maxmsg=10、
 *   msgsize=8192（/proc/sys/fs/mqueue/），运行时调优非 root 无权限；SysV
 *   队列按 msqid_ds.msg_qbytes 统一容量（默认 16KB，可 setmsg() 放大到
 *   系统上限），无每条队列的条目上限；且 Android bionic / QNX 都完整
 *   提供 SysV，POSIX mq 在 QNX 上走 libmqueue 可选库、接口命名也不同。
 * - 队列名 → key 的映射：调用方传入任意字符串名，内部用 fnv1a32 稳定
 *   哈希转换为 0x00000001~0x7FFFFFFF 范围的 key（key_t 是 int，最高位
 *   留给系统），替代 ftok（ftok 必须传入已存在的文件、且同 inode 同 proj
 *   冲突会撞 key）。
 * - 报文格式：每条消息 = mtext[0]=长度(uint32) + mtext[4..]=payload，
 *   SysV 只暴露「msgtyp + mtext[]」两字段，mtext 前 4 字节充当长度头
 *   即可做到消息边界；msgtyp 用发送方约定值（默认 1），接收方可按
 *   msgtyp 过滤（本 API 暂不暴露此能力，始终取最早到达的任意类型）。
 * - 阻塞/非阻塞：send 默认阻塞（队列满等空间），trySend 用 IPC_NOWAIT；
 *   recv 默认阻塞（队列为空等数据），tryRecv 用 IPC_NOWAIT。
 * - Windows：无 System V IPC 全家桶（也无 POSIX mq），编译到 Windows 时
 *   本类构造可用但 init() 直接返回 false 并 yyError 说明，不暴露编译
 *   错误、也不崩链接。
 *
 * 与 fifo / share_memory / socket 的定位：
 *   fifo           —— 字节流（无消息边界），需自行切帧
 *   MsgQueue       —— 有边界报文，内核管理队列，独立于进程生命周期
 *   share_memory   —— 零拷贝共享内存段，需额外同步（信号量/锁）
 *   socket(localhost) —— 字节流 + 可靠传输，跨机可用
 *
 * 三平台行为矩阵：
 *   | 操作   | Linux glibc | Android bionic | QNX 7.1        | Windows |
 *   |--------|-------------|----------------|----------------|---------|
 *   | init   | msgget      | msgget         | msgget         | false   |
 *   | send   | msgsnd      | msgsnd         | msgsnd         | false   |
 *   | recv   | msgrcv      | msgrcv         | msgrcv         | false   |
 *   | close  | (自动 RMID) | (自动 RMID)    | (自动 RMID)    | —       |
 ************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>

#include "yy/export.h"
#include "yy/global_macro.h"

namespace yy {

/************************************************************************
 * @brief   跨进程消息队列
 *          构造后调用 init(name, create) 打开；析构自动 close。
 *          不可拷贝、不可移动。
 * @date    2026-12-21
 **********************************************************************/
class YY_API MsgQueue
{
    DELETE_COPY_MOVE( MsgQueue )
    DATA_STRUCT_UNIQUE( MsgQueue )

public:
    MsgQueue();

    ~MsgQueue();

    /************************************************************************
     * @brief   打开或创建一个命名消息队列
     * @param   name 队列名称（任意字符串，同系统两端传入同一名称即可
     *          找到同一队列；内部 fnv1a32 → key_t 映射）
     * @param   maxMsgSize 单条报文最大字节数（不小于 4 字节长度头）；
     *          取两端 init 中较大者生效（SysV 队列不关心单条上限，
     *          本值只用于 recv 缓冲区分配）
     * @param   create true = 创建新队列（已存在时返回 false）；
     *                 false = 打开已存在的队列（不存在时返回 false）；
     *                 默认 true
     * @return  true 打开/创建成功；false 失败（errno 通过日志输出）
     * **********************************************************************
     * @remarks
     * - SysV 队列内核默认容量 msg_qbytes=16384
     * 字节（/proc/sys/kernel/msgmnb），
     *   单队列最多同时在途数据不超过此值；若需更大，用 setCapacity() 调。
     * - Windows 平台 init 直接返回 false，日志说明"Windows 不支持 SysV"。
     ************************************************************************/
    [[nodiscard]] bool init( const char* name,
                             size_t maxMsgSize = 4096,
                             bool create       = true );

    /************************************************************************
     * @brief   显式关闭队列（析构时自动调用）
     * **********************************************************************
     * @remarks
     * - 对 create=true 的拥有者进程，close() 会 msgctl(IPC_RMID) 删除
     *   队列（SysV 队列不引用计数，谁创建谁清理）。多进程序列里建议
     *   由创建方最后退出，其他进程只做 close 不做 RMID——本类统一
     *   按「init(create=true) 的进程才 RMID」语义执行。
     ************************************************************************/
    void close();

    /************************************************************************
     * @brief   发送一条消息（阻塞模式，队列满则等待）
     * @param   data 报文内容（可为 nullptr 当 len==0，占位消息也有效）
     * @param   len 报文长度（不超过 init 的 maxMsgSize）
     * @return  true 成功；false 失败（队列关闭 / len 超限 / 内核错误）
     * **********************************************************************
     * @remarks
     * - 阻塞语义：若队列空间不足，会一直等到有空间（或被信号打断，
     *   此时本实现自动重试 EINTR）。需要带超时的请改用 trySend +
     *   外层自行轮询，本类不内置 timed send。
     ************************************************************************/
    [[nodiscard]] bool send( const void* data, size_t len );

    /************************************************************************
     * @brief   非阻塞发送（队列满立即返回 false，不等待）
     * **********************************************************************
     * @remarks
     * 对应 msgsnd(..., IPC_NOWAIT)。
     ************************************************************************/
    [[nodiscard]] bool trySend( const void* data, size_t len );

    /************************************************************************
     * @brief   接收一条消息（阻塞模式，队列为空则等待）
     * @param   out 输出缓冲区
     * @param   outCap 输出缓冲区容量（不小于 maxMsgSize）
     * @param   got 成功时写入实际收到的报文字节数（不含长度头）
     * @return  true 成功；false 失败（队列关闭 / 缓冲区太小 / 内核错误）
     * **********************************************************************
     * @remarks
     * - 阻塞语义：队列为空时等到有消息到达（或信号打断自动重试 EINTR）。
     * - 不暴露 msgtyp 过滤：始终取最早到达的任意类型消息；需要按
     *   类型分发时在业务层自己做（收到整条后判断再投递）。
     ************************************************************************/
    [[nodiscard]] bool recv( void* out, size_t outCap, size_t* got );

    /************************************************************************
     * @brief   非阻塞接收（队列为空立即返回 false，不等待）
     * **********************************************************************
     * @remarks
     * 对应 msgrcv(..., IPC_NOWAIT)。
     ************************************************************************/
    [[nodiscard]] bool tryRecv( void* out, size_t outCap, size_t* got );

    /************************************************************************
     * @brief   查询队列当前是否处于打开状态
     * @return  init 成功后未 close 返回 true，否则 false
     * **********************************************************************
     ************************************************************************/
    [[nodiscard]] bool isOpen() const;

    /************************************************************************
     * @brief   调整队列内核容量上限（msg_qbytes）
     * @param   bytes 新的容量上限（字节）；0 = 恢复系统默认
     * @return  true 成功；false 失败（EACCES 表示非 root 进程无法增大
     *          到超过 /proc/sys/kernel/msgmnb）
     * **********************************************************************
     * @remarks
     * - 默认 16KB（msgmnb），内核在队列创建时已按此值初始化；若业务
     *   一次需要排队多条 ~10KB 的报文，需显式调大。
     * - 只有队列创建方（IPC_CREAT 调用者）有权限改 msg_qbytes，其余
     *   进程调用会 EACCES——跨进程共享队列时注意谁拥有 init(create=true)。
     ************************************************************************/
    [[nodiscard]] bool setCapacity( size_t bytes );

private:
    // 内部阻塞/非阻塞共用实现（nowait=true 时用 IPC_NOWAIT）
    bool sendImpl( const void* data, size_t len, bool nowait );
    bool recvImpl( void* out, size_t outCap, size_t* got, bool nowait );
};

}  // namespace yy
