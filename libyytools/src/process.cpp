/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   子进程实现（见 yy/process.h）：POSIX fork/execvp + Windows CreateProcess
 * @file    process.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/process.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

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
#endif

namespace yy {

#if defined( _WIN32 )

// ---------------- Windows 实现 ----------------

struct Process::Impl
{
    HANDLE procHandle { nullptr };
    DWORD pid { 0 };
    int exitCode { -1 };
    bool finished { false };
    bool mergeStderr { false };
    std::string outBuf;
    std::string errBuf;
    std::thread readerOut;
    std::thread readerErr;

    void joinReaders()
    {
        if ( readerOut.joinable() ) readerOut.join();
        if ( readerErr.joinable() ) readerErr.join();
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
    if ( !need ) return a;
    std::string out = "\"";
    for ( char c : a )
    {
        if ( c == '"' ) out += "\\\"";
        else
            out.push_back( c );
    }
    out.push_back( '"' );
    return out;
}

}  // namespace

Process::Process()  = default;
Process::~Process() = default;

bool Process::start( const std::string& program,
                     const std::vector<std::string>& args,
                     const ProcessOptions& opts )
{
    _p                = std::make_unique<Impl>();
    _p->mergeStderr   = opts.mergeStderr;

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
    if ( !opts.mergeStderr )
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
    si.hStdError  = opts.mergeStderr ? outWr : errWr;

    PROCESS_INFORMATION pi {};
    std::vector<char> cmdBuf( cmd.begin(), cmd.end() );
    cmdBuf.push_back( '\0' );

    BOOL ok = CreateProcessA( nullptr, cmdBuf.data(), nullptr, nullptr, TRUE, 0,
                              nullptr,
                              opts.workingDir.empty() ? nullptr
                                                       : opts.workingDir.c_str(),
                              &si, &pi );
    CloseHandle( outWr );
    if ( !opts.mergeStderr ) CloseHandle( errWr );
    if ( !ok )
    {
        CloseHandle( outRd );
        if ( !opts.mergeStderr ) CloseHandle( errRd );
        _p.reset();
        return false;
    }
    CloseHandle( pi.hThread );
    _p->procHandle = pi.hProcess;
    _p->pid        = pi.dwProcessId;

    _p->readerOut = std::thread( winReaderLoop, outRd, &_p->outBuf );
    if ( !opts.mergeStderr )
    {
        _p->readerErr = std::thread( winReaderLoop, errRd, &_p->errBuf );
    }
    return true;
}

bool Process::waitForFinished( int timeoutMs )
{
    if ( !_p ) return false;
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

bool Process::isRunning() const
{
    if ( !_p || _p->finished ) return false;
    DWORD r = WaitForSingleObject( _p->procHandle, 0 );
    if ( r == WAIT_OBJECT_0 )
    {
        auto* self = const_cast<Process*>( this );
        DWORD code = 0;
        GetExitCodeProcess( _p->procHandle, &code );
        self->_p->exitCode = static_cast<int>( code );
        self->_p->finished = true;
        return false;
    }
    return true;
}

int Process::exitCode() const
{
    return _p ? _p->exitCode : -1;
}

bool Process::terminate()
{
    return kill();  // Windows 无 SIGTERM 等价，直接终止
}

bool Process::kill()
{
    if ( !_p || _p->finished ) return false;
    BOOL ok = TerminateProcess( _p->procHandle, 1 );
    return ok == TRUE;
}

std::string Process::readAllStdout() const
{
    return _p ? _p->outBuf : std::string();
}

std::string Process::readAllStderr() const
{
    return ( _p && !_p->mergeStderr ) ? _p->errBuf : std::string();
}

#else

// ---------------- POSIX（Linux/Android/QNX）实现 ----------------

struct Process::Impl
{
    pid_t pid { -1 };
    int exitCode { -1 };
    bool finished { false };
    bool mergeStderr { false };
    std::string outBuf;
    std::string errBuf;
    std::thread readerOut;
    std::thread readerErr;

    void joinReaders()
    {
        if ( readerOut.joinable() ) readerOut.join();
        if ( readerErr.joinable() ) readerErr.join();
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

}  // namespace

Process::Process()  = default;
Process::~Process()
{
    if ( !_p ) return;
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

bool Process::start( const std::string& program,
                     const std::vector<std::string>& args,
                     const ProcessOptions& opts )
{
    _p              = std::make_unique<Impl>();
    _p->mergeStderr = opts.mergeStderr;

    int outPipe[ 2 ] = { -1, -1 };
    int errPipe[ 2 ] = { -1, -1 };
    int failPipe[ 2 ] = { -1, -1 };  // 子进程 exec 失败时回传 errno

    if ( ::pipe2( outPipe, O_CLOEXEC ) != 0 )
    {
        _p.reset();
        return false;
    }
    bool needErr = !opts.mergeStderr;
    if ( needErr && ::pipe2( errPipe, O_CLOEXEC ) != 0 )
    {
        ::close( outPipe[ 0 ] );
        ::close( outPipe[ 1 ] );
        _p.reset();
        return false;
    }
    if ( ::pipe2( failPipe, O_CLOEXEC ) != 0 )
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

        if ( !opts.workingDir.empty() && ::chdir( opts.workingDir.c_str() ) != 0 )
        {
            int e = errno;
            // 错误回传通道：写失败已无可挽回（父进程将看到 EOF 并按 exec 失败处理），
            // 但必须显式接收返回值，GCC 对 write 的 warn_unused_result 不接受
            // (void) 强转，仍会报 -Wunused-result。
            const ssize_t wn = ::write( failPipe[ 1 ], &e, sizeof( e ) );
            static_cast<void>( wn );
            ::_exit( 127 );
        }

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
        int e = errno;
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
    if ( needErr ) ::close( errPipe[ 1 ] );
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
        _p->readerErr = std::thread( posixReaderLoop, errPipe[ 0 ], &_p->errBuf );
    }
    return true;
}

bool Process::waitForFinished( int timeoutMs )
{
    if ( !_p || _p->pid < 0 ) return false;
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
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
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

bool Process::isRunning() const
{
    if ( !_p || _p->finished ) return false;
    int status = 0;
    pid_t r    = ::waitpid( _p->pid, &status, WNOHANG );
    if ( r == _p->pid )
    {
        auto* self        = const_cast<Process*>( this );
        self->_p->exitCode = WIFEXITED( status ) ? WEXITSTATUS( status ) : -1;
        self->_p->finished = true;
        return false;
    }
    return true;
}

int Process::exitCode() const
{
    return _p ? _p->exitCode : -1;
}

bool Process::terminate()
{
    if ( !_p || _p->pid <= 0 ) return false;
    // 按进程组终止：孙进程同样收到信号，避免管道被继续持有
    if ( ::kill( -_p->pid, SIGTERM ) == 0 ) return true;
    return ::kill( _p->pid, SIGTERM ) == 0;
}

bool Process::kill()
{
    if ( !_p || _p->pid <= 0 ) return false;
    // 按进程组强杀：只杀直接子进程时，孙进程仍持有 stdout/stderr 管道，
    // joinReaders() 会一直阻塞到孙进程自然退出，超时无法及时返回。
    if ( ::kill( -_p->pid, SIGKILL ) == 0 ) return true;
    return ::kill( _p->pid, SIGKILL ) == 0;
}

std::string Process::readAllStdout() const
{
    return _p ? _p->outBuf : std::string();
}

std::string Process::readAllStderr() const
{
    return ( _p && !_p->mergeStderr ) ? _p->errBuf : std::string();
}

#endif  // _WIN32

// ---------------- 平台无关：静态便捷方法 ----------------

bool Process::run( const std::string& program,
                   const std::vector<std::string>& args,
                   std::string* out,
                   std::string* err,
                   int* exitCode,
                   int timeoutMs,
                   const std::string& workingDir )
{
    ProcessOptions opts;
    opts.workingDir = workingDir;

    Process p;
    if ( !p.start( program, args, opts ) )
    {
        if ( out ) out->clear();
        if ( err ) err->clear();
        if ( exitCode ) *exitCode = -1;
        return false;
    }
    if ( !p.waitForFinished( timeoutMs ) )
    {
        // 超时：强杀并回收，保留已捕获的部分输出
        p.kill();
        p.waitForFinished( -1 );
        if ( out ) *out = p.readAllStdout();
        if ( err ) *err = p.readAllStderr();
        if ( exitCode ) *exitCode = -1;
        return false;
    }
    if ( out ) *out = p.readAllStdout();
    if ( err ) *err = p.readAllStderr();
    if ( exitCode ) *exitCode = p.exitCode();
    return true;
}

}  // namespace yy
