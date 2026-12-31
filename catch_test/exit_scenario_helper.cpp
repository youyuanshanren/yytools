/************************************************************************
 * @brief   生命周期与退出顺序子进程测试 helper（不链接 Catch2）
 * **********************************************************************/

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>

#include "crash_exit.h"
#include "yy/YDebugLog.h"
#include "yy/YLibraryGuard.h"
#include "yy/YTaskThreadPool.h"
#include "yy/YTimer.h"

namespace {

void appendMarker( const std::string& path, const char* text )
{
    std::ofstream out( path, std::ios::app | std::ios::binary );
    if ( out )
    {
        out << text;
    }
}

struct UserTrackedObject
{
    std::string destructorMarker;

    explicit UserTrackedObject( std::string path )
        : destructorMarker( std::move( path ) )
    {
    }

    ~UserTrackedObject()
    {
        appendMarker( destructorMarker, "D" );
    }
};

UserTrackedObject* g_userObject = nullptr;

[[noreturn]] void immediateExit( int code )
{
#ifdef _WIN32
    ::_exit( code );
#else
    ::_Exit( code );
#endif
}

void waitForPoolTask()
{
    auto& pool = yy::YTaskThreadPool::getDefaultQueue();
    std::atomic<bool> done { false };
    if ( !pool.pushBack( [ &done ]() { done.store( true ); } ) )
    {
        immediateExit( 41 );
    }
    for ( int i = 0; i < 200 && !done.load(); ++i )
    {
        std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
    }
    if ( !done.load() )
    {
        immediateExit( 42 );
    }
}

#ifdef _WIN32
constexpr int kCustomSignal = SIGABRT;
#else
constexpr int kCustomSignal = SIGUSR1;
#endif

void customSignalHandler( int sig )
{
    (void)sig;
    yy::releaseInternalResources( yy::InternalReleaseMode::SignalHandler );
    immediateExit( 77 );
}

int runScenario( const std::string& name, const std::string& dir )
{
    if ( name == "normal_atexit" )
    {
        static int tokens[ 3 ];
        const std::string taskFile = dir + "/exit_tasks.txt";
        for ( int i = 0; i < 3; ++i )
        {
            yy::CrashExit::getCrashExit().regeditSigalWork(
                &tokens[ i ],
                [ taskFile, i ]( int )
                { appendMarker( taskFile, std::to_string( i + 1 ).c_str() ); } );
        }

        // 不创建 LibraryGuard：完全依赖统一 onProcessExit 自动收尾。
        waitForPoolTask();
        yy::YQueueTimer::laterWorkOnce( []() {}, 5000 );
        yy::YMessageLoggerCtrl::setOutType( yy::Out_Console );
        for ( int i = 0; i < 20; ++i )
        {
            yyError( "lifecycle exit log %d", i );
        }
        return 0;
    }

    if ( name == "guard_drain" )
    {
        const std::string userLogFile = dir + "/user_log.txt";
        {
            yy::LibraryGuard guard;
            yy::YMessageLoggerCtrl::setLevel( yy::Level_Info );
            yy::YMessageLoggerCtrl::setUserMessageHandler(
                [ userLogFile ]( yy::OutputDataPtr data )
                { appendMarker( userLogFile, data->user_str.c_str() ); } );
            yy::YMessageLoggerCtrl::setOutType( yy::Out_User );
            yy::YQueueTimer::laterWorkOnce( []() {}, 10000 );
            for ( int i = 0; i < 50; ++i )
            {
                yyInfo( "queued user record %d\n", i );
            }
        }  // Guard 析构必须在返回前把异步队列排空并 join。
        return 0;
    }

    if ( name == "signal_then_normal" )
    {
        int destructCount = 0;
        struct Probe
        {
            int* count;
            ~Probe() { ++( *count ); }
        } probe { &destructCount };

        yy::releaseInternalResources( yy::InternalReleaseMode::SignalHandler );
        yy::releaseInternalResources( yy::InternalReleaseMode::SignalHandler );
        if ( destructCount != 0 )
        {
            return 51;
        }
        yy::releaseInternalResources( yy::InternalReleaseMode::Normal );
        yy::releaseInternalResources( yy::InternalReleaseMode::Normal );
        if ( destructCount != 0 )
        {
            return 52;
        }

        // 完整 Normal 清理后可由新的 LibraryGuard 重新启动内部服务。
        {
            yy::LibraryGuard guard;
            waitForPoolTask();
        }
        return 0;
    }

    if ( name == "signal_custom" )
    {
        const std::string callbackMarker = dir + "/callback_ran.txt";
        const std::string destructorMarker = dir + "/user_destructor_ran.txt";
        static int token;
        yy::CrashExit::getCrashExit().regeditSigalWork(
            &token, [ callbackMarker ]( int ) { appendMarker( callbackMarker, "C" ); } );

        g_userObject = new UserTrackedObject( destructorMarker );
        (void)g_userObject;
        waitForPoolTask();
        yy::YMessageLoggerCtrl::setOutType( yy::Out_Console );
        yyError( "custom signal setup complete" );
        yy::YMessageLoggerCtrl::flush();

        // 在内建 handler 注册完成后再覆盖成应用自己的 handler，验证程序员显式调用路径。
        std::signal( kCustomSignal, customSignalHandler );
        std::raise( kCustomSignal );
        return 99;
    }

    if ( name == "signal_builtin" )
    {
        const std::string callbackMarker = dir + "/callback_ran.txt";
        const std::string destructorMarker = dir + "/user_destructor_ran.txt";
        static int token;
        yy::CrashExit::getCrashExit().regeditSigalWork(
            &token, [ callbackMarker ]( int ) { appendMarker( callbackMarker, "C" ); } );
        g_userObject = new UserTrackedObject( destructorMarker );
        (void)g_userObject;

        waitForPoolTask();
        yy::YMessageLoggerCtrl::setOutType( yy::Out_Console );
        yyError( "builtin signal setup complete" );
        yy::YMessageLoggerCtrl::flush();

        std::raise( SIGABRT );
        return 99;
    }

    return 64;
}

}  // namespace

int main( int argc, char** argv )
{
    if ( argc < 3 )
    {
        return 64;
    }
    return runScenario( argv[ 1 ], argv[ 2 ] );
}
