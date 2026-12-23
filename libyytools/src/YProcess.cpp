/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   子进程实现（见 yy/YProcess.h）：POSIX fork/execvp + Windows
 * CreateProcess
 * @file    process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/YProcess.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

#if defined( _WIN32 )
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined( __QNX__ )
// QNX libc 无 pipe2()/O_CLOEXEC 宏（见 qnx7 unistd.h），
// 用 pipe() + fcntl(FD_CLOEXEC) 组合等价实现：
// - 两端 fd 都置 CLOEXEC：exec 成功后内核自动关闭，等价 pipe2(O_CLOEXEC)；
// - failPipe 语义依赖写端 CLOEXEC（见 start() 内注释），此组合完整保留。
namespace {

/// pipe2 等价实现（仅 QNX 分支使用）
int pipeCloexec( int fds[ 2 ] )
{
    if ( ::pipe( fds ) != 0 )
    {
        return -1;
    }
    for ( int i = 0; i < 2; ++i )
    {
        const int fl = ::fcntl( fds[ i ], F_GETFD );
        if ( fl < 0 || ::fcntl( fds[ i ], F_SETFD, fl | FD_CLOEXEC ) < 0 )
        {
            ::close( fds[ 0 ] );
            ::close( fds[ 1 ] );
            return -1;
        }
    }
    return 0;
}

}  // namespace

#define yy_pipe2( fds, flags ) pipeCloexec( fds )
#else
#define yy_pipe2( fds, flags ) ::pipe2( ( fds ), ( flags ) )
#endif
#endif

#if defined( __QNX__ )
// QNX 的 environ 由 unistd.h 声明（_POSIX_C_SOURCE 生效时），但若被
// -D_XOPEN_SOURCE=600 之类的严格特性宏排除，此处显式声明兜底；
// 必须放在文件作用域（块内 extern 声明的符号在 QNX 上不会被导出）。
extern char** environ;
#endif

namespace yy {

namespace {

/************************************************************************
 * @brief   合并"累积选项"与本次 start() 传入的选项
 * @param   pending setEnvironment/clearEnvironment/setWorkingDir 累积项
 * @param   opts 本次调用显式传入的选项（非默认值优先）
 * @return  ProcessOptions 生效选项
 ************************************************************************/
ProcessOptions mergeOptions( const ProcessOptions& pending,
                             const ProcessOptions& opts )
{
    ProcessOptions eff = pending;
    if ( !opts.workingDir.empty() )
    {
        eff.workingDir = opts.workingDir;
    }
    if ( opts.mergeStderr )
    {
        eff.mergeStderr = true;
    }
    if ( opts.clearEnvironment )
    {
        eff.clearEnvironment = true;
    }
    for ( const auto& kv : opts.environment )
    {
        eff.environment[ kv.first ] = kv.second;
    }
    return eff;
}

}  // namespace

#if defined( _WIN32 )

// ---------------- Windows 实现 ----------------

struct YProcess::Impl
{
    HANDLE procHandle { nullptr };
    DWORD pid { 0 };
    int exitCode { -1 };
    bool finished { false };
    bool mergeStderr { false };
    ProcessOptions _pending;  // 累积的启动选项
    std::string outBuf;
    std::string errBuf;
    std::thread readerOut;
    std::thread readerErr;

    void joinReaders()
    {
        if ( readerOut.joinable() )
        {
            readerOut.join();
        }
        if ( readerErr.joinable() )
        {
            readerErr.join();
        }
    }
};

namespace {

void winReaderLoop( HANDLE fd, std::string* out )
{
    char buf[ 4096 ];
    DWORD read = 0;
    while ( ReadFile( fd, buf, sizeof( buf ), &read, nullptr ) && read > 0 )
    {
        out->append( buf, read );
    }
    CloseHandle( fd );
}

std::string winQuoteArg( const std::string& a )
{
    // 若含空格/引号/特殊符则加引号并转义内部双引号
    bool need = a.empty() || a.find_first_of( " \t\"" ) != std::string::npos;
    if ( !need )
    {
        return a;
    }
    std::string out = "\"";
    for ( char c : a )
    {
        if ( c == '"' )
        {
            out += "\\\"";
        }
        else
        {
            out.push_back( c );
        }
    }
    out.push_back( '"' );
    return out;
}

/// ASCII 转大写（Windows 环境变量名不区分大小写，统一大写后去重）
std::string asciiUpper( const std::string& s )
{
    std::string out( s );
    for ( auto& c : out )
    {
        if ( c >= 'a' && c <= 'z' )
        {
            c = static_cast<char>( c - 'a' + 'A' );
        }
    }
    return out;
}

/************************************************************************
 * @brief   构造 CreateProcess 所需的 ANSI 环境块（双 NUL 结尾）
 * @param   opts 生效选项
 * @return  std::vector<char> 环境块；仅含结尾 NUL 表示空环境
 ************************************************************************/
std::vector<char> buildWindowsEnvBlock( const ProcessOptions& opts )
{
    std::map<std::string, std::string> env;
    if ( !opts.clearEnvironment )
    {
        LPCH cur = ::GetEnvironmentStringsA();
        if ( cur != nullptr )
        {
            for ( LPCH p = cur; *p != '\0'; )
            {
                const std::string entry( p );
                p += entry.size() + 1;
                const size_t eq = entry.find( '=' );
                if ( eq == std::string::npos || eq == 0 )
                {
                    continue;  // 跳过 "=C:=..." 之类的隐藏变量
                }
                env[ asciiUpper( entry.substr( 0, eq ) ) ] =
                    entry.substr( eq + 1 );
            }
            ::FreeEnvironmentStringsA( cur );
        }
    }
    for ( const auto& kv : opts.environment )
    {
        env[ asciiUpper( kv.first ) ] = kv.second;
    }

    std::vector<char> block;
    for ( const auto& kv : env )
    {
        block.insert( block.end(), kv.first.begin(), kv.first.end() );
        block.push_back( '=' );
        block.insert( block.end(), kv.second.begin(), kv.second.end() );
        block.push_back( '\0' );
    }
    block.push_back( '\0' );
    return block;
}

}  // namespace

YProcess::YProcess()
    : _p( std::make_unique<Impl>() )
{
}

YProcess::~YProcess() = default;

bool YProcess::start( const std::string& program,
                      const std::vector<std::string>& args,
                      const ProcessOptions& opts )
{
    const ProcessOptions eff = mergeOptions( _p->_pending, opts );
    _p                       = std::make_unique<Impl>();
    _p->mergeStderr          = eff.mergeStderr;

    // 命令行：program + 各参数（带引号）
    std::string cmd = winQuoteArg( program );
    for ( const auto& a : args )
    {
        cmd.push_back( ' ' );
        cmd += winQuoteArg( a );
    }

    SECURITY_ATTRIBUTES sa {};
    sa.nLength              = sizeof( sa );
    sa.bInheritHandle       = TRUE;
    sa.lpSecurityDescriptor = nullptr;

    HANDLE outRd = nullptr, outWr = nullptr;
    HANDLE errRd = nullptr, errWr = nullptr;
    if ( !CreatePipe( &outRd, &outWr, &sa, 0 ) )
    {
        return false;
    }
    SetHandleInformation( outRd, HANDLE_FLAG_INHERIT, 0 );  // 父端不继承
    if ( !eff.mergeStderr )
    {
        if ( !CreatePipe( &errRd, &errWr, &sa, 0 ) )
        {
            CloseHandle( outRd );
            CloseHandle( outWr );
            return false;
        }
        SetHandleInformation( errRd, HANDLE_FLAG_INHERIT, 0 );
    }

    STARTUPINFOA si {};
    si.cb         = sizeof( si );
    si.dwFlags    = STARTF_USESTDHANDLES;
    si.hStdInput  = GetStdHandle( STD_INPUT_HANDLE );
    si.hStdOutput = outWr;
    si.hStdError  = eff.mergeStderr ? outWr : errWr;

    PROCESS_INFORMATION pi {};
    std::vector<char> cmdBuf( cmd.begin(), cmd.end() );
    cmdBuf.push_back( '\0' );

    std::vector<char> envBlock = buildWindowsEnvBlock( eff );
    const bool useEnv = eff.clearEnvironment || !eff.environment.empty();

    BOOL ok = CreateProcessA(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        TRUE,
        0,
        useEnv ? envBlock.data() : nullptr,
        eff.workingDir.empty() ? nullptr : eff.workingDir.c_str(),
        &si,
        &pi );
    CloseHandle( outWr );
    if ( !eff.mergeStderr )
    {
        CloseHandle( errWr );
    }
    if ( !ok )
    {
        CloseHandle( outRd );
        if ( !eff.mergeStderr )
        {
            CloseHandle( errRd );
        }
        _p.reset();
        return false;
    }
    CloseHandle( pi.hThread );
    _p->procHandle = pi.hProcess;
    _p->pid        = pi.dwProcessId;

    _p->readerOut = std::thread( winReaderLoop, outRd, &_p->outBuf );
    if ( !eff.mergeStderr )
    {
        _p->readerErr = std::thread( winReaderLoop, errRd, &_p->errBuf );
    }
    return true;
}

bool YProcess::startDetached( const std::string& program,
                              const std::vector<std::string>& args )
{
    const ProcessOptions eff = _p->_pending;

    std::string cmd = winQuoteArg( program );
    for ( const auto& a : args )
    {
        cmd.push_back( ' ' );
        cmd += winQuoteArg( a );
    }
    std::vector<char> cmdBuf( cmd.begin(), cmd.end() );
    cmdBuf.push_back( '\0' );

    std::vector<char> envBlock = buildWindowsEnvBlock( eff );
    const bool useEnv = eff.clearEnvironment || !eff.environment.empty();

    STARTUPINFOA si {};
    si.cb = sizeof( si );
    PROCESS_INFORMATION pi {};
    // DETACHED_PROCESS：不继承控制台；不创建管道，父进程立即返回
    const DWORD flags = DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;
    const BOOL ok     = CreateProcessA(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        FALSE,
        flags,
        useEnv ? envBlock.data() : nullptr,
        eff.workingDir.empty() ? nullptr : eff.workingDir.c_str(),
        &si,
        &pi );
    if ( !ok )
    {
        return false;
    }
    CloseHandle( pi.hThread );
    CloseHandle( pi.hProcess );
    return true;
}

bool YProcess::waitForFinished( int timeoutMs )
{
    if ( !_p )
    {
        return false;
    }
    if ( _p->finished )
    {
        _p->joinReaders();
        return true;
    }
    DWORD ms = ( timeoutMs < 0 ) ? INFINITE : static_cast<DWORD>( timeoutMs );
    DWORD r  = WaitForSingleObject( _p->procHandle, ms );
    if ( r == WAIT_OBJECT_0 )
    {
        DWORD code = 0;
        GetExitCodeProcess( _p->procHandle, &code );
        _p->exitCode = static_cast<int>( code );
        _p->finished = true;
        _p->joinReaders();
        return true;
    }
    return false;  // WAIT_TIMEOUT 或失败
}

bool YProcess::isRunning() const
{
    if ( !_p || _p->finished )
    {
        return false;
    }
    DWORD r = WaitForSingleObject( _p->procHandle, 0 );
    if ( r == WAIT_OBJECT_0 )
    {
        auto* self = const_cast<YProcess*>( this );
        DWORD code = 0;
        GetExitCodeProcess( _p->procHandle, &code );
        self->_p->exitCode = static_cast<int>( code );
        self->_p->finished = true;
        return false;
    }
    return true;
}

int YProcess::exitCode() const
{
    return _p ? _p->exitCode : -1;
}

bool YProcess::terminate()
{
    return kill();  // Windows 无 SIGTERM 等价，直接终止
}

bool YProcess::kill()
{
    if ( !_p || _p->finished )
    {
        return false;
    }
    BOOL ok = TerminateProcess( _p->procHandle, 1 );
    return ok == TRUE;
}

std::string YProcess::readAllStdout() const
{
    return _p ? _p->outBuf : std::string();
}

std::string YProcess::readAllStderr() const
{
    return ( _p && !_p->mergeStderr ) ? _p->errBuf : std::string();
}

#else

// ---------------- POSIX（Linux/Android/QNX）实现 ----------------

struct YProcess::Impl
{
    pid_t pid { -1 };
    int exitCode { -1 };
    bool finished { false };
    bool mergeStderr { false };
    ProcessOptions _pending;  // 累积的启动选项
    std::string outBuf;
    std::string errBuf;
    std::thread readerOut;
    std::thread readerErr;

    void joinReaders()
    {
        if ( readerOut.joinable() )
        {
            readerOut.join();
        }
        if ( readerErr.joinable() )
        {
            readerErr.join();
        }
    }
};

namespace {

void posixReaderLoop( int fd, std::string* out )
{
    char buf[ 4096 ];
    while ( true )
    {
        ssize_t n = ::read( fd, buf, sizeof( buf ) );
        if ( n > 0 )
        {
            out->append( buf, static_cast<size_t>( n ) );
        }
        else if ( n == 0 )
        {
            break;  // EOF
        }
        else if ( errno == EINTR )
        {
            continue;
        }
        else
        {
            break;
        }
    }
    ::close( fd );
}

/************************************************************************
 * @brief   在 fork 后的子进程中套用环境变量设置（exec 前调用）
 * @param   opts 生效选项
 ************************************************************************/
void applyChildEnvironment( const ProcessOptions& opts )
{
    if ( opts.clearEnvironment )
    {
#if defined( __ANDROID__ ) || defined( __linux__ )
        ::clearenv();
#else
        // QNX 等 libc 不保证提供 clearenv：直接置空环境表
        // （environ 已在文件作用域声明，见上方 __QNX__ 分支）
        environ = nullptr;
#endif
    }
    for ( const auto& kv : opts.environment )
    {
        ::setenv( kv.first.c_str(), kv.second.c_str(), 1 );
    }
}

}  // namespace

YProcess::YProcess()
    : _p( std::make_unique<Impl>() )
{
}

YProcess::~YProcess()
{
    if ( !_p )
    {
        return;
    }
    if ( !_p->finished && _p->pid > 0 )
    {
        // 仍在运行：先非阻塞回收一次，未退出则强杀后阻塞回收，避免僵尸
        int status = 0;
        if ( ::waitpid( _p->pid, &status, WNOHANG ) == 0 )
        {
            // 按进程组强杀，孙进程一并终止，避免 joinReaders 长期阻塞
            if ( ::kill( -_p->pid, SIGKILL ) != 0 )
            {
                ::kill( _p->pid, SIGKILL );
            }
            ::waitpid( _p->pid, &status, 0 );
        }
        if ( WIFEXITED( status ) )
        {
            _p->exitCode = WEXITSTATUS( status );
        }
        _p->finished = true;
    }
    _p->joinReaders();
}

bool YProcess::start( const std::string& program,
                      const std::vector<std::string>& args,
                      const ProcessOptions& opts )
{
    const ProcessOptions eff = mergeOptions( _p->_pending, opts );
    _p                       = std::make_unique<Impl>();
    _p->mergeStderr          = eff.mergeStderr;

    int outPipe[ 2 ]  = { -1, -1 };
    int errPipe[ 2 ]  = { -1, -1 };
    int failPipe[ 2 ] = { -1, -1 };  // 子进程 exec 失败时回传 errno

    if ( yy_pipe2( outPipe, O_CLOEXEC ) != 0 )
    {
        _p.reset();
        return false;
    }
    bool needErr = !eff.mergeStderr;
    if ( needErr && yy_pipe2( errPipe, O_CLOEXEC ) != 0 )
    {
        ::close( outPipe[ 0 ] );
        ::close( outPipe[ 1 ] );
        _p.reset();
        return false;
    }
    if ( yy_pipe2( failPipe, O_CLOEXEC ) != 0 )
    {
        ::close( outPipe[ 0 ] );
        ::close( outPipe[ 1 ] );
        if ( needErr )
        {
            ::close( errPipe[ 0 ] );
            ::close( errPipe[ 1 ] );
        }
        _p.reset();
        return false;
    }

    pid_t pid = ::fork();
    if ( pid < 0 )
    {
        ::close( outPipe[ 0 ] );
        ::close( outPipe[ 1 ] );
        if ( needErr )
        {
            ::close( errPipe[ 0 ] );
            ::close( errPipe[ 1 ] );
        }
        ::close( failPipe[ 0 ] );
        ::close( failPipe[ 1 ] );
        _p.reset();
        return false;
    }

    if ( pid == 0 )
    {
        // ---- 子进程 ----
        // 成为新进程组的组长：kill/terminate 可按进程组终止整棵进程树，
        // 避免孙进程（如 sh -c "sleep 2" 派生的 sleep）继续持有 stdout 管道。
        ::setpgid( 0, 0 );
        ::dup2( outPipe[ 1 ], STDOUT_FILENO );
        ::dup2( needErr ? errPipe[ 1 ] : outPipe[ 1 ], STDERR_FILENO );
        ::close( outPipe[ 0 ] );
        ::close( outPipe[ 1 ] );
        if ( needErr )
        {
            ::close( errPipe[ 0 ] );
            ::close( errPipe[ 1 ] );
        }
        // failPipe 写端必须保留 O_CLOEXEC：exec 成功时内核自动关闭它，父进程
        // read() 立即得到 EOF（0），说明 exec 成功；exec 失败时 exec 并未发生，
        // fd 依然打开，errno 可正常回传。
        // 若在此清除 CLOEXEC，exec 成功后写端会被子进程继承，父进程 read()
        // 将一直阻塞到子进程退出，start() 自身耗尽整个执行时间，
        // 导致 waitForFinished(timeoutMs) 永远看不到"仍在运行"，超时机制失效。
        ::close( failPipe[ 0 ] );

        if ( !eff.workingDir.empty() && ::chdir( eff.workingDir.c_str() ) != 0 )
        {
            int e = errno;
            // 错误回传通道：写失败已无可挽回（父进程将看到 EOF 并按 exec
            // 失败处理）， 但必须显式接收返回值，GCC 对 write 的
            // warn_unused_result 不接受 (void) 强转，仍会报 -Wunused-result。
            const ssize_t wn = ::write( failPipe[ 1 ], &e, sizeof( e ) );
            static_cast<void>( wn );
            ::_exit( 127 );
        }

        // 环境变量必须在 exec 前套用（清空 / 追加）
        applyChildEnvironment( eff );

        std::vector<char*> argv;
        argv.reserve( args.size() + 2 );
        argv.push_back( const_cast<char*>( program.c_str() ) );
        for ( const auto& a : args )
        {
            argv.push_back( const_cast<char*>( a.c_str() ) );
        }
        argv.push_back( nullptr );

        ::execvp( program.c_str(), argv.data() );
        // exec 失败：写回 errno 后退出（write 返回值显式接收，见上方说明）
        int e            = errno;
        const ssize_t wn = ::write( failPipe[ 1 ], &e, sizeof( e ) );
        static_cast<void>( wn );
        ::_exit( 127 );
    }

    // ---- 父进程 ----
    _p->pid = pid;
    // 与子进程侧的 setpgid(0,0) 配对：子进程可能还没执行到那一步，
    // 父进程在此补设一次（子进程已 exec 时返回 EACCES，可忽略）。
    ::setpgid( pid, pid );
    ::close( outPipe[ 1 ] );
    if ( needErr )
    {
        ::close( errPipe[ 1 ] );
    }
    ::close( failPipe[ 1 ] );

    // 阻塞读取 failPipe：exec 成功 → 写端关闭 → EOF(0)；exec 失败 → 收到 errno
    int execErr = 0;
    ssize_t fn  = ::read( failPipe[ 0 ], &execErr, sizeof( execErr ) );
    ::close( failPipe[ 0 ] );
    if ( fn > 0 )
    {
        // 子进程 exec 失败，回收之
        int status = 0;
        ::waitpid( pid, &status, 0 );
        _p.reset();
        return false;
    }

    _p->readerOut = std::thread( posixReaderLoop, outPipe[ 0 ], &_p->outBuf );
    if ( needErr )
    {
        _p->readerErr =
            std::thread( posixReaderLoop, errPipe[ 0 ], &_p->errBuf );
    }
    return true;
}

bool YProcess::startDetached( const std::string& program,
                              const std::vector<std::string>& args )
{
    const ProcessOptions eff = _p->_pending;

    // double-fork：中间进程立即退出，孙进程被 init 收养，不产生僵尸
    const pid_t mid = ::fork();
    if ( mid < 0 )
    {
        return false;
    }
    if ( mid == 0 )
    {
        const pid_t pid = ::fork();
        if ( pid != 0 )
        {
            ::_exit( pid < 0 ? 127 : 0 );
        }
        ::setsid();
        const int fd = ::open( "/dev/null", O_RDWR );
        if ( fd >= 0 )
        {
            ::dup2( fd, STDIN_FILENO );
            ::dup2( fd, STDOUT_FILENO );
            ::dup2( fd, STDERR_FILENO );
            if ( fd > STDERR_FILENO )
            {
                ::close( fd );
            }
        }
        if ( !eff.workingDir.empty() )
        {
            // 失败时保持当前目录，交由 exec 结果体现
            static_cast<void>( ::chdir( eff.workingDir.c_str() ) );
        }
        applyChildEnvironment( eff );

        std::vector<char*> argv;
        argv.reserve( args.size() + 2 );
        argv.push_back( const_cast<char*>( program.c_str() ) );
        for ( const auto& a : args )
        {
            argv.push_back( const_cast<char*>( a.c_str() ) );
        }
        argv.push_back( nullptr );
        ::execvp( program.c_str(), argv.data() );
        ::_exit( 127 );
    }

    int status = 0;
    while ( ::waitpid( mid, &status, 0 ) < 0 && errno == EINTR )
    {
    }
    return WIFEXITED( status ) && WEXITSTATUS( status ) == 0;
}

bool YProcess::waitForFinished( int timeoutMs )
{
    if ( !_p || _p->pid < 0 )
    {
        return false;
    }
    if ( _p->finished )
    {
        _p->joinReaders();
        return true;
    }
    auto start = std::chrono::steady_clock::now();
    while ( true )
    {
        int status = 0;
        pid_t r    = ::waitpid( _p->pid, &status, WNOHANG );
        if ( r == _p->pid )
        {
            _p->exitCode = WIFEXITED( status ) ? WEXITSTATUS( status ) : -1;
            _p->finished = true;
            _p->joinReaders();
            return true;
        }
        if ( r < 0 && errno != EINTR )
        {
            _p->finished = true;
            _p->joinReaders();
            return false;
        }
        if ( timeoutMs >= 0 )
        {
            auto elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start )
                    .count();
            if ( elapsed >= timeoutMs )
            {
                return false;
            }
        }
        std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
    }
}

bool YProcess::isRunning() const
{
    if ( !_p || _p->finished )
    {
        return false;
    }
    int status = 0;
    pid_t r    = ::waitpid( _p->pid, &status, WNOHANG );
    if ( r == _p->pid )
    {
        auto* self         = const_cast<YProcess*>( this );
        self->_p->exitCode = WIFEXITED( status ) ? WEXITSTATUS( status ) : -1;
        self->_p->finished = true;
        return false;
    }
    return true;
}

int YProcess::exitCode() const
{
    return _p ? _p->exitCode : -1;
}

bool YProcess::terminate()
{
    if ( !_p || _p->pid <= 0 )
    {
        return false;
    }
    // 按进程组终止：孙进程同样收到信号，避免管道被继续持有
    if ( ::kill( -_p->pid, SIGTERM ) == 0 )
    {
        return true;
    }
    return ::kill( _p->pid, SIGTERM ) == 0;
}

bool YProcess::kill()
{
    if ( !_p || _p->pid <= 0 )
    {
        return false;
    }
    // 按进程组强杀：只杀直接子进程时，孙进程仍持有 stdout/stderr 管道，
    // joinReaders() 会一直阻塞到孙进程自然退出，超时无法及时返回。
    if ( ::kill( -_p->pid, SIGKILL ) == 0 )
    {
        return true;
    }
    return ::kill( _p->pid, SIGKILL ) == 0;
}

std::string YProcess::readAllStdout() const
{
    return _p ? _p->outBuf : std::string();
}

std::string YProcess::readAllStderr() const
{
    return ( _p && !_p->mergeStderr ) ? _p->errBuf : std::string();
}

#endif  // _WIN32

// ---------------- 平台无关：启动选项与静态便捷方法 ----------------

void YProcess::setEnvironment( const std::map<std::string, std::string>& env )
{
    // 覆盖式设置：清空旧表后写入新表；clearEnvironment 标记保持不变，
    // 因此 "clearEnvironment() 后 setEnvironment()" 表示"只带这几项"
    _p->_pending.environment = env;
}

void YProcess::clearEnvironment()
{
    _p->_pending.environment.clear();
    _p->_pending.clearEnvironment = true;
}

void YProcess::setWorkingDir( const std::string& dir )
{
    _p->_pending.workingDir = dir;
}

bool YProcess::run( const std::string& program,
                    const std::vector<std::string>& args,
                    std::string* out,
                    std::string* err,
                    int* exitCode,
                    int timeoutMs,
                    const std::string& workingDir )
{
    ProcessOptions opts;
    opts.workingDir = workingDir;

    YProcess p;
    if ( !p.start( program, args, opts ) )
    {
        if ( out )
        {
            out->clear();
        }
        if ( err )
        {
            err->clear();
        }
        if ( exitCode )
        {
            *exitCode = -1;
        }
        return false;
    }
    if ( !p.waitForFinished( timeoutMs ) )
    {
        // 超时：强杀并回收，保留已捕获的部分输出
        p.kill();
        p.waitForFinished( -1 );
        if ( out )
        {
            *out = p.readAllStdout();
        }
        if ( err )
        {
            *err = p.readAllStderr();
        }
        if ( exitCode )
        {
            *exitCode = -1;
        }
        return false;
    }
    if ( out )
    {
        *out = p.readAllStdout();
    }
    if ( err )
    {
        *err = p.readAllStderr();
    }
    if ( exitCode )
    {
        *exitCode = p.exitCode();
    }
    return true;
}

}  // namespace yy
