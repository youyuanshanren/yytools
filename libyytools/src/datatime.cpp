/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    datatime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:15
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include "yy/datatime.h"

#include <cstdint>

#ifdef _WIN32
#include <sys/stat.h>  // struct _stat64 / _stat64()
#include <windows.h>
#else
#include <ctime>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "yy/debug_log.h"

namespace yy {
const int32_t MONTH_MAX = 12;
const int32_t DAY_MAX   = 31;
const int32_t HOUR_MAX  = 24;
const int32_t TIME_MAX  = 60;
const int32_t YEAR_BEG  = 2000 - 1900;

using TimePoint = std::chrono::time_point<std::chrono::system_clock>;

const char* getTimestamp( TimePoint& time, ETimestampType type )
{
    std::time_t now_time_t = std::chrono::system_clock::to_time_t( time );
    std::tm* now_tm        = std::localtime( &now_time_t );

    const size_t buffsize                = 32;
    thread_local char buffer[ buffsize ] = { 0 };
    strftime( buffer, buffsize, "%F %T", now_tm );

    const size_t buffsize2                 = 64;
    thread_local char buffer2[ buffsize2 ] = { 0 };

    switch ( type )
    {
        case E_DayTime :
            return buffer;

        case E_DayTimeMs :
        {
            const uint32_t coefficient = 1000;
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          time.time_since_epoch() )
                      % coefficient;

            snprintf( buffer2,
                      buffsize2,
                      "%s:%03lld",
                      buffer,
                      static_cast<long long>( ms.count() ) );
        }
            return buffer2;

        case E_DayTimeUs :
        {
            const uint32_t coefficient = 1000000;
            auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                          time.time_since_epoch() )
                      % coefficient;

            snprintf( buffer2,
                      buffsize2,
                      "%s:%06lld",
                      buffer,
                      static_cast<long long>( us.count() ) );
        }
            return buffer2;

        default :
            return buffer;
    }
}

const char* getCurrentTimestamp( ETimestampType type )
{
    auto now = std::chrono::system_clock::now();
    return getTimestamp( now, type );
}

const char* getCurrentTimestamp( const char* format )
{
    auto now               = std::chrono::system_clock::now();
    std::time_t now_time_t = std::chrono::system_clock::to_time_t( now );
    std::tm* now_tm        = std::localtime( &now_time_t );

    const size_t buffsize                = 64;
    thread_local char buffer[ buffsize ] = { 0 };

    strftime( buffer, buffsize, format, now_tm );
    return buffer;
}

int getCurrentTimeMinuteCount()
{
    std::time_t result = std::time( nullptr );
    struct tm* p       = std::localtime( &result );

    if ( p != nullptr )
    {
        return p->tm_hour * TIME_MAX + p->tm_min;
    }

    return -1;
}

int64_t getMilliSecondsCount()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch() )
        .count();
}

bool setSystemTime( int year,
                    int month,
                    int day,
                    int hour,
                    int minute,
                    int second )
{
    if ( ( month < 0 ) || ( month > MONTH_MAX ) || ( day < 0 )
         || ( day > DAY_MAX ) || ( hour < 0 ) || ( hour > HOUR_MAX )
         || ( minute < 0 ) || ( minute > TIME_MAX ) || ( second < 0 )
         || ( second > TIME_MAX ) )
    {
        yyError( "time parameter error!" );
        return false;
    }

    yyInfo( "set system time!" );

#ifdef _WIN32
    SYSTEMTIME st;
    st.wYear         = static_cast<WORD>( year );
    st.wMonth        = static_cast<WORD>( month );
    st.wDay          = static_cast<WORD>( day );
    st.wHour         = static_cast<WORD>( hour );
    st.wMinute       = static_cast<WORD>( minute );
    st.wSecond       = static_cast<WORD>( second );
    st.wMilliseconds = 0;

    if ( !SetLocalTime( &st ) )
    {
        yyError( "set system time error!" );
        return false;
    }
#else
    tm newDateTime {};

    newDateTime.tm_year  = year + YEAR_BEG;
    newDateTime.tm_mon   = month - 1;
    newDateTime.tm_mday  = day;
    newDateTime.tm_hour  = hour;
    newDateTime.tm_min   = minute;
    newDateTime.tm_sec   = second;
    newDateTime.tm_isdst = 0;

    timespec stime {};

    stime.tv_sec  = mktime( &newDateTime );
    stime.tv_nsec = 0;
    if ( clock_settime( CLOCK_REALTIME, &stime ) == -1 )
    {
        yyError( "set system time error!" );
        return false;
    }
#endif  // _WIN32

    yyInfo( "set system time ok !" );
    return true;

    // 另一种方式
    //  struct timeval tv;
    //  tv.tv_sec = sec;
    //  tv.tv_usec = (suseconds_t)0;
    //  return settimeofday( &tv, NULL );
}

int64_t getWriteReadTimeSecondCount( const char* path )
{
#ifdef _WIN32
    struct _stat64 filetime {};
    auto ret = _stat64( path, &filetime );
    if ( ret != -1 )
    {
        return filetime.st_mtime;
    }
#else
    struct stat filetime {};
    auto ret = stat( path, &filetime );
    if ( ret != -1 )
    {
        return filetime.st_mtime;
    }
#endif

    return 0;
}

}  // namespace yy
