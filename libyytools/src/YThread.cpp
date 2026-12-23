/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YThread 实现：std::thread + 跨平台属性设置
 * @file    YThread.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - 属性（优先级/名称/亲和）在 runWrapper 线程入口处应用，保证属性
 *   生效时线程已存在；start 之后再调 setPriority 等接口也会立即
 *   作用于 native_handle。
 * - Windows 的 SetThreadDescription 需要 Win10 1607+，旧系统静默
 *   失败（返回 false）。
 ************************************************************************/
#include "yy/YThread.h"

#include "yy/platform_compat.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#ifndef __QNX__
#include <sys/syscall.h>
#endif
#include <unistd.h>
#if defined( __QNX__ ) || defined( __QNXNTO__ )
#include <sys/neutrino.h>
#include <sys/procmgr.h>
#endif
#endif

namespace yy {

namespace {

/************************************************************************
 * @brief   YThreadPriority → Linux/Android nice 值（越小优先级越高）
 * @param   p 优先级
 * @return  int nice 值
 **********************************************************************/
int priorityToNice( YThreadPriority p )
{
    switch ( p )
    {
        case YThreadPriority::Idle :
            return 19;
        case YThreadPriority::Lowest :
            return 15;
        case YThreadPriority::Low :
            return 10;
        case YThreadPriority::Normal :
            return 0;
        case YThreadPriority::High :
            return -10;
        case YThreadPriority::Highest :
            return -15;
        case YThreadPriority::TimeCritical :
            return -20;
    }
    return 0;
}

#ifdef _WIN32
/************************************************************************
 * @brief   SetThreadDescription 函数指针类型
 * @param   Thread 线程句柄
 * @param   ThreadDescription 线程名（UTF-16）
 * @return  HRESULT
 **********************************************************************/
using SetThreadDescriptionFn = HRESULT( WINAPI* )( HANDLE, PCWSTR );

/************************************************************************
 * @brief   设置线程描述（调试器可见线程名）
 * @param   h 线程句柄
 * @param   name 线程名（UTF-8 传入，内部转 UTF-16）
 * @return  true 设置成功；false 平台不支持（旧系统）或转换失败
 * @remarks Win10 1607+ 才导出该 API；MinGW 头文件未收录声明，故经
 *          GetProcAddress 运行时加载，两端（MSVC/MinGW）统一走此路径。
 *          旧系统 GetProcAddress 失败 → 静默返回 false。
 **********************************************************************/
bool setThreadDesc( HANDLE h, const std::string& name )
{
    static SetThreadDescriptionFn fn = nullptr;
    static bool tried                = false;
    if ( !tried )
    {
        tried       = true;
        HMODULE k32 = GetModuleHandleW( L"kernel32.dll" );
        if ( k32 != nullptr )
        {
            fn = reinterpret_cast<SetThreadDescriptionFn>(
                GetProcAddress( k32, "SetThreadDescription" ) );
        }
    }
    if ( fn == nullptr )
    {
        return false;
    }
    // SetThreadDescription 收 PCWSTR（UTF-16），调用方传的是 UTF-8 std::string
    const int wlen = MultiByteToWideChar(
        CP_UTF8, 0, name.c_str(), static_cast<int>( name.size() ), nullptr, 0 );
    if ( wlen <= 0 )
    {
        return false;
    }
    std::wstring wname( static_cast<size_t>( wlen ), L'\0' );
    MultiByteToWideChar( CP_UTF8,
                         0,
                         name.c_str(),
                         static_cast<int>( name.size() ),
                         wname.data(),
                         wlen );
    return fn( h, wname.c_str() ) == S_OK;
}

/************************************************************************
 * @brief   YThreadPriority → Windows 优先级常量
 * @param   p 优先级
 * @return  int THREAD_PRIORITY_*
 **********************************************************************/
int priorityToWin32( YThreadPriority p )
{
    switch ( p )
    {
        case YThreadPriority::Idle :
            return THREAD_PRIORITY_IDLE;
        case YThreadPriority::Lowest :
            return THREAD_PRIORITY_LOWEST;
        case YThreadPriority::Low :
            return THREAD_PRIORITY_BELOW_NORMAL;
        case YThreadPriority::Normal :
            return THREAD_PRIORITY_NORMAL;
        case YThreadPriority::High :
            return THREAD_PRIORITY_ABOVE_NORMAL;
        case YThreadPriority::Highest :
            return THREAD_PRIORITY_HIGHEST;
        case YThreadPriority::TimeCritical :
            return THREAD_PRIORITY_TIME_CRITICAL;
    }
    return THREAD_PRIORITY_NORMAL;
}
#endif

/************************************************************************
 * @brief   YThreadPriority → QNX 优先级值（0~255，越小越高）
 * @param   p 优先级
 * @return  int QNX 优先级
 **********************************************************************/
int priorityToQnx( YThreadPriority p )
{
    switch ( p )
    {
        case YThreadPriority::Idle :
            return 255;
        case YThreadPriority::Lowest :
            return 200;
        case YThreadPriority::Low :
            return 150;
        case YThreadPriority::Normal :
            return 100;
        case YThreadPriority::High :
            return 64;
        case YThreadPriority::Highest :
            return 32;
        case YThreadPriority::TimeCritical :
            return 1;
    }
    return 100;
}

}  // namespace

/************************************************************************
 * @brief   YThread 实现数据（PImpl 隐藏结构）
 * @date    2026-12-23
 * **********************************************************************
 * @remarks 入口函数 / 运行标志 / 属性等全部下沉至此，头文件只见
 *          unique_ptr<_pdata>。
 ************************************************************************/
struct YThreadData
{
    DELETE_COPY_MOVE( YThreadData )

    YThreadData() = default;

    std::function<void()> _fn;              // 函数式启动的入口
    std::atomic<bool> _running { false };   // 线程运行中
    std::atomic<bool> _finished { false };  // 已结束（终态）
    std::atomic<int64_t> _threadId { 0 };   // 本线程对象的内核线程 ID
    YThreadPriority _priority { YThreadPriority::Normal };  // 待应用优先级
    std::string _name;                                      // 待应用线程名
    uint64_t _affinity { 0 };                               // 待应用 CPU 亲和
    bool _affinitySet { false };                            // 是否设置过亲和
    std::unique_ptr<std::thread> _thread;                   // std::thread 句柄
    bool _detached { false };                               // 是否已分离
};

YThread::YThread()
    : DATA_NEW_UNIQUE( YThread )
{
}

YThread::~YThread()
{
    // 与 std::thread 一致：析构时若仍 joinable 则等待结束，避免 terminate
    if ( _pdata->_thread != nullptr && _pdata->_thread->joinable() )
    {
        try
        {
            _pdata->_thread->join();
        }
        catch ( ... )
        {
        }
    }
}

YThread::YThread( YThread&& other ) noexcept
    : _pdata( std::move( other._pdata ) )
{
    other._pdata = std::make_unique<YThreadData>();
}

YThread& YThread::operator=( YThread&& other ) noexcept
{
    if ( this != &other )
    {
        if ( _pdata->_thread != nullptr && _pdata->_thread->joinable() )
        {
            try
            {
                _pdata->_thread->join();
            }
            catch ( ... )
            {
            }
        }
        _pdata       = std::move( other._pdata );
        other._pdata = std::make_unique<YThreadData>();
    }
    return *this;
}

bool YThread::start( std::function<void()> fn )
{
    if ( _pdata->_running.load() || _pdata->_finished.load() )
    {
        return false;
    }
    _pdata->_fn = std::move( fn );
    try
    {
        _pdata->_thread =
            std::make_unique<std::thread>( [ this ] { runWrapper(); } );
    }
    catch ( ... )
    {
        _pdata->_fn = nullptr;
        return false;
    }
    _pdata->_running.store( true );
    _pdata->_finished.store( false );
    return true;
}

bool YThread::start()
{
    if ( _pdata->_running.load() || _pdata->_finished.load() )
    {
        return false;
    }
    try
    {
        _pdata->_thread =
            std::make_unique<std::thread>( [ this ] { runWrapper(); } );
    }
    catch ( ... )
    {
        return false;
    }
    _pdata->_running.store( true );
    _pdata->_finished.store( false );
    return true;
}

void YThread::execute()
{
    // 子类化路径：默认空实现，子类重写
}

void YThread::runWrapper()
{
    // 线程入口：记录统一 ID → 应用属性 → 执行入口 → 收尾
    _pdata->_threadId.store( currentThreadId() );

#ifdef _WIN32
    if ( _pdata->_name.size() > 0 )
    {
        // SetThreadDescription：Win10 1607+，旧系统静默失败
        setThreadDesc( GetCurrentThread(), _pdata->_name );
    }
#else
    if ( _pdata->_name.size() > 0 )
    {
        pthread_setname_np( pthread_self(), _pdata->_name.c_str() );
    }
#endif

#ifdef _WIN32
    SetThreadPriority( GetCurrentThread(),
                       priorityToWin32( _pdata->_priority ) );
#else
#ifndef __QNX__
    setpriority( PRIO_PROCESS,
                 static_cast<int>( syscall( SYS_gettid ) ),
                 priorityToNice( _pdata->_priority ) );
#else
    // QNX 无 ThreadCtl 设优先级命令；优先级仅存储，线程创建时
    // 由内核调度器按 nice 值分配，此处不额外操作
#endif
#endif

    if ( _pdata->_affinitySet )
    {
#ifdef _WIN32
        SetThreadAffinityMask(
            GetCurrentThread(),
            static_cast<DWORD_PTR>( _pdata->_affinity & 0xFFFFFFFFULL ) );
#elif defined( __QNX__ ) || defined( __QNXNTO__ )
        // QNX ThreadCtl(_NTO_TCTL_RUNMASK) 用 uint64_t 位图掩码设 CPU 亲和
        uint64_t runmask = _pdata->_affinity;
        ThreadCtl( _NTO_TCTL_RUNMASK, &runmask );
#else
        cpu_set_t cpuset;
        CPU_ZERO( &cpuset );
        for ( int i = 0; i < 64; ++i )
        {
            if ( ( _pdata->_affinity >> i ) & 1 )
            {
                CPU_SET( i, &cpuset );
            }
        }
#if defined( __ANDROID__ )
        // bionic 不导出 pthread_setaffinity_np，用 sched_setaffinity +
        // syscall(SYS_gettid) 取当前线程内核 TID
        sched_setaffinity( static_cast<int>( syscall( SYS_gettid ) ),
                           sizeof( cpuset ),
                           &cpuset );
#else
        pthread_setaffinity_np( pthread_self(), sizeof( cpuset ), &cpuset );
#endif
#endif
    }

    // 执行入口：函数式优先，其次子类 execute()
    if ( _pdata->_fn )
    {
        _pdata->_fn();
    }
    else
    {
        execute();
    }

    _pdata->_running.store( false );
    _pdata->_finished.store( true );
}

void YThread::wait()
{
    if ( _pdata->_thread == nullptr || !_pdata->_thread->joinable() )
    {
        return;
    }
    try
    {
        _pdata->_thread->join();
    }
    catch ( ... )
    {
    }
}

void YThread::detach()
{
    if ( _pdata->_thread == nullptr || !_pdata->_thread->joinable() )
    {
        return;
    }
    _pdata->_thread->detach();
    _pdata->_detached = true;
}

void YThread::setPriority( YThreadPriority priority )
{
    _pdata->_priority = priority;
    // 已启动则立即作用于 native_handle
    if ( _pdata->_thread != nullptr && _pdata->_thread->joinable() )
    {
#ifdef _WIN32
        SetThreadPriority( _pdata->_thread->native_handle(),
                           priorityToWin32( priority ) );
#else
#ifndef __QNX__
        setpriority( PRIO_PROCESS,
                     static_cast<int>( _pdata->_threadId.load() ),
                     priorityToNice( priority ) );
#else
        // QNX 无 ThreadCtl 设优先级命令；优先级仅存储
#endif
#endif
    }
}

bool YThread::setName( const std::string& name )
{
    _pdata->_name = name;
    if ( _pdata->_thread != nullptr && _pdata->_thread->joinable() )
    {
#ifdef _WIN32
        return setThreadDesc( _pdata->_thread->native_handle(), _pdata->_name );
#else
        return pthread_setname_np( _pdata->_thread->native_handle(),
                                   _pdata->_name.c_str() )
               == 0;
#endif
    }
    return true;
}

bool YThread::setAffinity( uint64_t cpuMask )
{
    if ( cpuMask == 0 )
    {
        return false;
    }
    _pdata->_affinity    = cpuMask;
    _pdata->_affinitySet = true;
    if ( _pdata->_thread != nullptr && _pdata->_thread->joinable() )
    {
#ifdef _WIN32
        return SetThreadAffinityMask(
                   _pdata->_thread->native_handle(),
                   static_cast<DWORD_PTR>( cpuMask & 0xFFFFFFFFULL ) )
               != 0;
#elif defined( __QNX__ ) || defined( __QNXNTO__ )
        // QNX ThreadCtl(_NTO_SET_CPU) 仅作用于调用线程，无法从外部
        // 设置其他线程的 CPU 亲和；掩码已存储，worker 入口 runWrapper
        // 中会应用。返回 false 表示「无法立即生效」。
        return false;
#elif defined( __ANDROID__ )
        // bionic 不导出 pthread_setaffinity_np，外部线程无法立即设置亲和；
        // 掩码已存储，worker 入口 runWrapper 中会应用。返回 false 表示
        // 「无法立即生效」（与 QNX 分支同语义）
        return false;
#else
        cpu_set_t cpuset;
        CPU_ZERO( &cpuset );
        for ( int i = 0; i < 64; ++i )
        {
            if ( ( cpuMask >> i ) & 1 )
            {
                CPU_SET( i, &cpuset );
            }
        }
        return pthread_setaffinity_np(
                   _pdata->_thread->native_handle(), sizeof( cpuset ), &cpuset )
               == 0;
#endif
    }
    return true;
}

bool YThread::isRunning() const
{
    return _pdata->_running.load();
}

bool YThread::isFinished() const
{
    return _pdata->_finished.load();
}

int64_t YThread::threadId() const
{
    return _pdata->_threadId.load();
}

int64_t YThread::currentThreadId()
{
    return compat::currentThreadId();
}

}  // namespace yy
