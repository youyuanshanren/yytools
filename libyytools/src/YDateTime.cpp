/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   YDate / YTime / YDateTime 实现（依赖 localtime 的成员函数）
 * @file    YDateTime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-23
 * **********************************************************************
 * @remarks
 * - localtime / gmtime 依赖平台 C 库，非 constexpr，故抽到 .cpp。
 * - 时间解析全部走 timegm / mktime 族，UTC 语义与存储一致。
 ************************************************************************/
#include "yy/YDateTime.h"

#include <cstdint>
#include <cstdio>
#include <ctime>

#ifdef _WIN32
#include <sys/stat.h>  // struct _stat64 / _stat64()
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "yy/YDebugLog.h"

namespace yy {

namespace {

/************************************************************************
 * @brief   把 (年月日) 转为纪元秒（**本地时区**语义，与 getters 一致）
 * @param   year  年
 * @param   month 月（1~12）
 * @param   day   日（1~31）
 * @return  int64_t 纪元秒；失败返回 0
 * **********************************************************************
 * @remarks
 * - 用 mktime（本地时区），保证 YDate(y,m,d) 构造后 year()/month()/
 *   day() 读回一致，任何时区下往返稳定。
 * - 不用 timegm（UTC 语义）：那会与 localtime 的 getters 混用，
 *   在非 UTC 时区下往返错位。
 ************************************************************************/
int64_t epochSecFromYMD( int year, int month, int day )
{
    struct tm tmv = {};
    tmv.tm_year   = year - 1900;
    tmv.tm_mon    = month - 1;
    tmv.tm_mday   = day;
    tmv.tm_hour   = 0;
    tmv.tm_min    = 0;
    tmv.tm_sec    = 0;
    tmv.tm_isdst  = -1;  // 让 mktime 自行判定 DST
#ifdef _WIN32
    return static_cast<int64_t>( mktime( &tmv ) );
#else
    return static_cast<int64_t>( mktime( &tmv ) );
#endif
}

/************************************************************************
 * @brief   把 UTC 纪元秒转为本地时区的 (年月日时分秒)
 * @param   epochSec UTC 纪元秒
 * @param   out 输出 tm（本地时区）
 * **********************************************************************
 * @remarks
 * - 用 localtime_r（Windows 用 localtime_s），线程安全。
 * - 返回 false 表示 epochSec 非法。
 ************************************************************************/
bool localTM( int64_t epochSec, struct tm& out )
{
    if ( epochSec <= 0 )
    {
        return false;
    }
    const std::time_t t = static_cast<std::time_t>( epochSec );
#ifdef _WIN32
    if ( localtime_s( &out, &t ) != 0 )
    {
        return false;
    }
#else
    if ( localtime_r( &t, &out ) == nullptr )
    {
        return false;
    }
#endif
    return true;
}

/************************************************************************
 * @brief   按月钳制日：day 超出当月天数时取当月最后一天
 * @param   year  年
 * @param   month 月（1~12）
 * @param   day   原始日
 * @return  int 钳制后的日
 **********************************************************************/
int clampDay( int year, int month, int day )
{
    static const int days[] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    int maxDay = days[ month - 1 ];
    if ( month == 2
         && ( year % 4 == 0 && ( year % 100 != 0 || year % 400 == 0 ) ) )
    {
        maxDay = 29;
    }
    if ( day < 1 )
    {
        day = 1;
    }
    if ( day > maxDay )
    {
        day = maxDay;
    }
    return day;
}

/************************************************************************
 * @brief   分量钳制：月钳到 1~12，年钳到 1900~7999
 * @param   year  年（引用，就地钳制）
 * @param   month 月（引用，就地钳制）
 **********************************************************************/
void clampYMD( int& year, int& month )
{
    if ( month < 1 )
    {
        month = 1;
    }
    if ( month > 12 )
    {
        month = 12;
    }
    if ( year < 1900 )
    {
        year = 1900;
    }
    if ( year > 7999 )
    {
        year = 7999;
    }
}

/************************************************************************
 * @brief   把格式串里的占位符替换为数字（两位补零）
 * @param   fmt    格式串（只读）
 * @param   value  待格式化的数字
 * @param   width  输出宽度（2 或 4）
 * @return  std::string
 **********************************************************************/
std::string padNum( int value, int width )
{
    char buf[ 8 ] = { 0 };
    std::snprintf( buf, sizeof( buf ), "%0*d", width, value );
    return std::string( buf );
}

}  // namespace

// ---------------------------------------------------------------- YDate

YDate::YDate( int year, int month, int day )
{
    clampYMD( year, month );
    const int d = clampDay( year, month, day );
    _epochSec   = epochSecFromYMD( year, month, d );
}

YDate YDate::fromSecsSinceEpoch( int64_t epochSec )
{
    YDate d;
    if ( epochSec > 0 )
    {
        d._epochSec = epochSec;
    }
    return d;
}

YDate YDate::currentDate()
{
    const std::time_t now = std::time( nullptr );
    struct tm tmv         = {};
#ifdef _WIN32
    localtime_s( &tmv, &now );
#else
    localtime_r( &now, &tmv );
#endif
    return YDate( tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday );
}

int YDate::year() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    return tmv.tm_year + 1900;
}

int YDate::month() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    return tmv.tm_mon + 1;
}

int YDate::day() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    return tmv.tm_mday;
}

int YDate::dayOfWeek() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    // tm_wday：0=周日 … 6=周六；转为 ISO 8601：1=周一 … 7=周日
    return tmv.tm_wday == 0 ? 7 : tmv.tm_wday;
}

int YDate::dayOfYear() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    return tmv.tm_yday + 1;
}

int YDate::daysInMonth() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    return clampDay( tmv.tm_year + 1900, tmv.tm_mon + 1, 31 );
}

int YDate::daysInYear() const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return 0;
    }
    const int y = tmv.tm_year + 1900;
    return ( y % 4 == 0 && ( y % 100 != 0 || y % 400 == 0 ) ) ? 366 : 365;
}

YDate YDate::addDays( int days ) const
{
    YDate d;
    if ( _epochSec > 0 )
    {
        d._epochSec = _epochSec + static_cast<int64_t>( days ) * 86400;
    }
    return d;
}

YDate YDate::addMonths( int months ) const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return YDate();
    }
    // 月份进位：1 月 + 1 个月 → 2 月；12 月 + 1 个月 → 次年 1 月
    int totalMonths = tmv.tm_mon + months;  // 0-based
    int year        = tmv.tm_year + 1900 + totalMonths / 12;
    int month       = totalMonths % 12;
    if ( month < 0 )
    {
        month += 12;
        year -= 1;
    }
    ++month;  // 转回 1-based
    clampYMD( year, month );
    const int day = clampDay( year, month, tmv.tm_mday );
    YDate result( year, month, day );
    return result.isValid() ? result : YDate();
}

YDate YDate::addYears( int years ) const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return YDate();
    }
    int year  = tmv.tm_year + 1900 + years;
    int month = tmv.tm_mon + 1;
    clampYMD( year, month );
    const int day = clampDay( year, month, tmv.tm_mday );
    YDate result( year, month, day );
    return result.isValid() ? result : YDate();
}

int YDate::daysTo( const YDate& other ) const
{
    return static_cast<int>( ( other._epochSec - _epochSec ) / 86400 );
}

std::string YDate::toString( const std::string& format ) const
{
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return std::string();
    }
    std::string out;
    out.reserve( format.size() + 16 );
    for ( size_t i = 0; i < format.size(); ++i )
    {
        const char c = format[ i ];
        if ( c == '%' && i + 1 < format.size() )
        {
            const char code = format[ ++i ];
            switch ( code )
            {
                case 'Y' :
                    out += padNum( tmv.tm_year + 1900, 4 );
                    break;
                case 'm' :
                    out += padNum( tmv.tm_mon + 1, 2 );
                    break;
                case 'd' :
                    out += padNum( tmv.tm_mday, 2 );
                    break;
                case 'j' :
                    out += padNum( tmv.tm_yday + 1, 3 );
                    break;
                case 'w' :
                    out += padNum( tmv.tm_wday == 0 ? 7 : tmv.tm_wday, 1 );
                    break;
                default :
                    out += '%';
                    out += code;
                    break;
            }
        }
        else
        {
            out += c;
        }
    }
    return out;
}

// ---------------------------------------------------------------- YTime

YTime::YTime( int hour, int minute, int second, int msec )
{
    int h = hour;
    int m = minute;
    int s = second;
    if ( h < 0 )
    {
        h = 0;
    }
    if ( h > 23 )
    {
        h = 23;
    }
    if ( m < 0 )
    {
        m = 0;
    }
    if ( m > 59 )
    {
        m = 59;
    }
    if ( s < 0 )
    {
        s = 0;
    }
    if ( s > 59 )
    {
        s = 59;
    }
    int ms = msec;
    if ( ms < 0 )
    {
        ms = 0;
    }
    if ( ms > 999 )
    {
        ms = 999;
    }
    _msec = static_cast<int64_t>( h ) * 3600000
            + static_cast<int64_t>( m ) * 60000
            + static_cast<int64_t>( s ) * 1000 + ms;
}

YTime YTime::fromMSecsSinceStartOfDay( int64_t msec )
{
    YTime t;
    const int64_t day = 86400000;
    int64_t v         = msec % day;
    if ( v < 0 )
    {
        v += day;
    }
    t._msec = v;
    return t;
}

YTime YTime::currentTime()
{
    const std::time_t now = std::time( nullptr );
    struct tm tmv         = {};
#ifdef _WIN32
    localtime_s( &tmv, &now );
#else
    localtime_r( &now, &tmv );
#endif
    return YTime( tmv.tm_hour, tmv.tm_min, tmv.tm_sec, 0 );
}

YTime YTime::addMSecs( int64_t msec ) const
{
    return fromMSecsSinceStartOfDay( _msec + msec );
}

int64_t YTime::msecsTo( const YTime& other ) const
{
    int64_t d         = other._msec - _msec;
    const int64_t day = 86400000;
    if ( d < 0 )
    {
        d += day;  // 回绕取正
    }
    return d;
}

std::string YTime::toString( const std::string& format ) const
{
    std::string out;
    out.reserve( format.size() + 16 );
    for ( size_t i = 0; i < format.size(); ++i )
    {
        const char c = format[ i ];
        if ( c == '%' && i + 1 < format.size() )
        {
            const char code = format[ ++i ];
            switch ( code )
            {
                case 'H' :
                    out += padNum( hour(), 2 );
                    break;
                case 'm' :
                    out += padNum( minute(), 2 );
                    break;
                case 's' :
                    out += padNum( second(), 2 );
                    break;
                case 'z' :
                    out += padNum( msec(), 3 );
                    break;
                default :
                    out += '%';
                    out += code;
                    break;
            }
        }
        else
        {
            out += c;
        }
    }
    return out;
}

// ---------------------------------------------------------------- YDateTime

YDateTime::YDateTime( int year,
                      int month,
                      int day,
                      int hour,
                      int minute,
                      int second,
                      int msec )
    : _epochSec( epochSecFromYMD( year, month, clampDay( year, month, day ) )
                 + static_cast<int64_t>( hour ) * 3600
                 + static_cast<int64_t>( minute ) * 60
                 + static_cast<int64_t>( second ) )
    , _msec( msec < 0 ? 0 : ( msec > 999 ? 999 : msec ) )
{
}

YDateTime::YDateTime( const YDate& date, const YTime& time )
    : _epochSec( date.toSecsSinceEpoch() )
    , _msec( static_cast<int>( time.msecsSinceStartOfDay() % 1000 ) )
{
}

YDateTime YDateTime::fromSecsSinceEpoch( int64_t epochSec, int msec )
{
    YDateTime dt;
    if ( epochSec > 0 )
    {
        dt._epochSec = epochSec;
        dt._msec     = msec < 0 ? 0 : ( msec > 999 ? 999 : msec );
    }
    return dt;
}

YDateTime YDateTime::currentDateTime()
{
    const std::chrono::system_clock::time_point now =
        std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t( now );
    const int64_t ms    = static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch() )
            .count()
        % 1000 );
    struct tm tmv = {};
#ifdef _WIN32
    localtime_s( &tmv, &t );
#else
    localtime_r( &t, &tmv );
#endif
    YDateTime dt( YDate( tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday ),
                  YTime( tmv.tm_hour, tmv.tm_min, tmv.tm_sec, 0 ) );
    dt._msec = static_cast<int>( ms );
    return dt;
}

YDate YDateTime::date() const
{
    return YDate::fromSecsSinceEpoch( _epochSec );
}

YTime YDateTime::time() const
{
    // 时分秒来自纪元秒（本地时区），毫秒来自 _msec
    struct tm tmv = {};
    if ( !localTM( _epochSec, tmv ) )
    {
        return YTime( 0, 0, 0, _msec );
    }
    return YTime( tmv.tm_hour, tmv.tm_min, tmv.tm_sec, _msec );
}

YDateTime& YDateTime::setDate( const YDate& date )
{
    _epochSec = date.toSecsSinceEpoch();
    return *this;
}

YDateTime& YDateTime::setTime( const YTime& time )
{
    _msec = static_cast<int>( time.msecsSinceStartOfDay() % 1000 );
    return *this;
}

YDateTime YDateTime::addMSecs( int64_t msec ) const
{
    YDateTime dt = *this;
    if ( _epochSec > 0 )
    {
        // 地板除法：负数总毫秒也正确进位（-500ms → 秒数 -1、余 500ms）
        const int64_t total = _msec + msec;
        int64_t seconds     = total / 1000;
        int64_t rem         = total % 1000;
        if ( rem < 0 )
        {
            rem += 1000;
            --seconds;
        }
        dt._epochSec += seconds;
        dt._msec = static_cast<int>( rem );
    }
    return dt;
}

YDateTime YDateTime::addDays( int days ) const
{
    YDateTime dt = *this;
    if ( _epochSec > 0 )
    {
        dt._epochSec += static_cast<int64_t>( days ) * 86400;
    }
    return dt;
}

YDateTime YDateTime::addMonths( int months ) const
{
    YDateTime dt = *this;
    dt._epochSec = date().addMonths( months ).toSecsSinceEpoch();
    return dt;
}

YDateTime YDateTime::addYears( int years ) const
{
    YDateTime dt = *this;
    dt._epochSec = date().addYears( years ).toSecsSinceEpoch();
    return dt;
}

int64_t YDateTime::msecsTo( const YDateTime& other ) const
{
    return ( other._epochSec - _epochSec ) * 1000 + ( other._msec - _msec );
}

std::string YDateTime::toString( const std::string& format ) const
{
    std::string out;
    out.reserve( format.size() + 32 );
    for ( size_t i = 0; i < format.size(); ++i )
    {
        const char c = format[ i ];
        if ( c == '%' && i + 1 < format.size() )
        {
            const char code = format[ ++i ];
            switch ( code )
            {
                case 'Y' :
                    out += padNum( year(), 4 );
                    break;
                case 'm' :
                    out += padNum( month(), 2 );
                    break;
                case 'd' :
                    out += padNum( day(), 2 );
                    break;
                case 'H' :
                    out += padNum( hour(), 2 );
                    break;
                case 'M' :
                    out += padNum( minute(), 2 );
                    break;
                case 'S' :
                case 's' :
                    out += padNum( second(), 2 );
                    break;
                case 'z' :
                    out += padNum( msec(), 3 );
                    break;
                default :
                    out += '%';
                    out += code;
                    break;
            }
        }
        else
        {
            out += c;
        }
    }
    return out;
}

/************************************************************************
 * @brief   时间戳相关静态方法实现
 * @file    YDateTime.cpp
 * @date    2023-04-28 17:15
 ************************************************************************/
namespace {

const int32_t MONTH_MAX = 12;
const int32_t DAY_MAX   = 31;
const int32_t HOUR_MAX  = 24;
const int32_t TIME_MAX  = 60;
const int32_t YEAR_BEG  = 2000 - 1900;

}  // namespace

const char* YDateTime::getTimestamp( TimePoint& time, ETimestampType type )
{
    std::time_t now_time_t = std::chrono::system_clock::to_time_t( time );
    std::tm* now_tm        = std::localtime( &now_time_t );

    const size_t buffsize                = 32;
    thread_local char buffer[ buffsize ] = { 0 };
    // %F/%T 是 glibc 扩展，MinGW 的 msvcrt strftime 不支持（返回空串），
    // 改用等价的标准格式 "%Y-%m-%d %H:%M:%S"
    strftime( buffer, buffsize, "%Y-%m-%d %H:%M:%S", now_tm );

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

const char* YDateTime::getCurrentTimestamp( ETimestampType type )
{
    auto now = std::chrono::system_clock::now();
    return YDateTime::getTimestamp( now, type );
}

const char* YDateTime::getCurrentTimestamp( const char* format )
{
    auto now               = std::chrono::system_clock::now();
    std::time_t now_time_t = std::chrono::system_clock::to_time_t( now );
    std::tm* now_tm        = std::localtime( &now_time_t );

    const size_t buffsize                = 64;
    thread_local char buffer[ buffsize ] = { 0 };

    strftime( buffer, buffsize, format, now_tm );
    return buffer;
}

int YDateTime::getCurrentTimeMinuteCount()
{
    std::time_t result = std::time( nullptr );
    struct tm* p       = std::localtime( &result );

    if ( p != nullptr )
    {
        return p->tm_hour * TIME_MAX + p->tm_min;
    }

    return -1;
}

int64_t YDateTime::getMilliSecondsCount()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch() )
        .count();
}

bool YDateTime::setSystemTime( int year,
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
}

int64_t YDateTime::getWriteReadTimeSecondCount( const char* path )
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
