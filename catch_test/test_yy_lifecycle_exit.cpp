/************************************************************************
 * @brief   静态资源释放、进程退出与异常信号生命周期集成测试
 ************************************************************************/

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "catch.hpp"
#include "yy/YDebugLog.h"

using namespace yy;

#ifndef YY_EXIT_SCENARIO_HELPER
#error "YY_EXIT_SCENARIO_HELPER must be defined by CMake"
#endif

namespace {

std::string quoteArg( const std::string& value )
{
    std::string result = "\"";
    for ( const char c : value )
    {
        if ( c == '\"' )
        {
            result += "\\\"";
        }
        else
        {
            result += c;
        }
    }
    result += '\"';
    return result;
}

int runHelper( const std::string& scenario,
               const std::string& dir,
               bool disableLeakCheck = false )
{
#ifdef _WIN32
    const std::string outputFile = dir + "/helper_output.txt";
#else
    const std::string outputFile = dir + "/helper_output.txt";
#endif

    const char* oldAsan = std::getenv( "ASAN_OPTIONS" );
    const std::string savedAsan = oldAsan != nullptr ? oldAsan : "";
    const bool hadAsan = oldAsan != nullptr;
    if ( disableLeakCheck )
    {
#ifdef _WIN32
        _putenv_s( "ASAN_OPTIONS", "detect_leaks=0" );
#else
        setenv( "ASAN_OPTIONS", "detect_leaks=0", 1 );
#endif
    }

    const std::string command =
        quoteArg( YY_EXIT_SCENARIO_HELPER ) + " " + quoteArg( scenario )
        + " " + quoteArg( dir ) + " > " + quoteArg( outputFile ) + " 2>&1";
    const int rawStatus = std::system( command.c_str() );

    if ( hadAsan )
    {
#ifdef _WIN32
        _putenv_s( "ASAN_OPTIONS", savedAsan.c_str() );
#else
        setenv( "ASAN_OPTIONS", savedAsan.c_str(), 1 );
#endif
    }
#ifdef _WIN32
    else
    {
        _putenv_s( "ASAN_OPTIONS", "" );
    }
#else
    else
    {
        unsetenv( "ASAN_OPTIONS" );
    }
#endif

    if ( rawStatus == -1 )
    {
        return -1;
    }
#ifdef _WIN32
    return rawStatus;
#else
    if ( WIFEXITED( rawStatus ) )
    {
        return WEXITSTATUS( rawStatus );
    }
    if ( WIFSIGNALED( rawStatus ) )
    {
        return 128 + WTERMSIG( rawStatus );
    }
    return rawStatus;
#endif
}

std::string readTextFile( const std::string& path )
{
    std::ifstream in( path, std::ios::binary );
    return std::string( ( std::istreambuf_iterator<char>( in ) ),
                        std::istreambuf_iterator<char>() );
}

std::string makeTempDirPath()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
#ifdef _WIN32
    return std::string( "C:/Windows/Temp/yytools_lifecycle_" )
           + std::to_string( stamp );
#else
    return std::string( "/tmp/yytools_lifecycle_" ) + std::to_string( stamp );
#endif
}

struct TempDir
{
    std::string path = makeTempDirPath();

    TempDir()
    {
#ifdef _WIN32
        _mkdir( path.c_str() );
#else
        ::mkdir( path.c_str(), 0700 );
#endif
    }

    ~TempDir()
    {
        const char* names[] = {
            "exit_tasks.txt", "user_log.txt", "callback_ran.txt",
            "user_destructor_ran.txt", "helper_output.txt",
        };
        for ( const char* name : names )
        {
            std::remove( ( path + "/" + name ).c_str() );
        }
#ifdef _WIN32
        _rmdir( path.c_str() );
#else
        ::rmdir( path.c_str() );
#endif
    }

    std::string file( const std::string& name ) const
    {
        return path + "/" + name;
    }
};

bool fileExists( const std::string& path )
{
    std::ifstream in( path, std::ios::binary );
    return in.good();
}

}  // namespace

TEST_CASE( "normal exit runs external callbacks before releasing internal services" )
{
    TempDir dir;
    const int rc = runHelper( "normal_atexit", dir.path );
    INFO( readTextFile( dir.file( "helper_output.txt" ) ) );
    REQUIRE( rc == 0 );
    CHECK( readTextFile( dir.file( "exit_tasks.txt" ) ) == "123" );
}

TEST_CASE( "LibraryGuard shutdown drains asynchronous user logs and joins" )
{
    TempDir dir;
    const int rc = runHelper( "guard_drain", dir.path );
    INFO( readTextFile( dir.file( "helper_output.txt" ) ) );
    REQUIRE( rc == 0 );
    const std::string content =
        readTextFile( dir.file( "user_log.txt" ) );
    CHECK( content.find( "queued user record 49" ) != std::string::npos );
}

TEST_CASE( "SignalHandler mode is idempotent and Normal mode recovers cleanly" )
{
    TempDir dir;
    const int rc = runHelper( "signal_then_normal", dir.path );
    INFO( readTextFile( dir.file( "helper_output.txt" ) ) );
    CHECK( rc == 0 );
}

TEST_CASE( "custom signal handler explicitly cleans only internal runtime state" )
{
    TempDir dir;
    const int rc = runHelper( "signal_custom", dir.path, true );
    INFO( readTextFile( dir.file( "helper_output.txt" ) ) );
    REQUIRE( rc == 77 );
    CHECK_FALSE( fileExists( dir.file( "callback_ran.txt" ) ) );
    CHECK_FALSE( fileExists( dir.file( "user_destructor_ran.txt" ) ) );
}

TEST_CASE( "built-in CrashExit signal handler never runs user ExitTask callbacks" )
{
    TempDir dir;
    const int rc = runHelper( "signal_builtin", dir.path, true );
    INFO( readTextFile( dir.file( "helper_output.txt" ) ) );
    REQUIRE( rc == 128 + SIGABRT );
    CHECK_FALSE( fileExists( dir.file( "callback_ran.txt" ) ) );
    CHECK_FALSE( fileExists( dir.file( "user_destructor_ran.txt" ) ) );
}

TEST_CASE( "pattern replacement is reclaimed safely under concurrent logging" )
{
    YMessageLoggerCtrl::setLevel( Level_All );
    YMessageLoggerCtrl::setOutType( static_cast<OutType>( 0 ) );
    std::vector<std::thread> writers;
    for ( int i = 0; i < 4; ++i )
    {
        writers.emplace_back(
            []()
            {
                for ( int j = 0; j < 500; ++j )
                {
                    yyInfo( "pattern stress %d", j );
                }
            } );
    }
    for ( int i = 0; i < 200; ++i )
    {
        CHECK( YMessageLoggerCtrl::setPattern( i % 2 == 0 ? "%v" : "[%l] %v" ) );
    }
    for ( auto& t : writers )
    {
        t.join();
    }
    YMessageLoggerCtrl::flush();
    YMessageLoggerCtrl::setPattern( "" );
    YMessageLoggerCtrl::setOutType( Out_Console );
    YMessageLoggerCtrl::setLevel( Level_Error );
}
