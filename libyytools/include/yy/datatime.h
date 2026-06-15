/************************************************************************
 * @copyright Copyright (c) 2023 
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file    datatime.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-28 17:18
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once
#include <chrono>
#include <cstdint>

#include "yy/export.h"

namespace yy {

enum ETimestampType
{
    E_DayTime,    // 2023-05-04 12:12:21
    E_DayTimeMs,  // 2023-05-04 12:12:21:234
    E_DayTimeUs,  // 2023-05-04 12:12:21:234345
};

using TimePoint = std::chrono::time_point<std::chrono::system_clock>;

/************************************************************************
 * @brief   Get the Time Stamp object
 * @param   time system clock time point
 * @param   type =E_DayTime    output:2023-05-04 12:12:21
 * @param   type =E_DayTimeMs  output:2023-05-04 12:12:21:234
 * @param   type =E_DayTimeUs  output:2023-05-04 12:12:21:234345
 * @return  const char* out put string
 * @date    2023-05-10 16:51
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API const char* GetTimestamp( TimePoint& time,
                                 ETimestampType type = E_DayTime );

/************************************************************************
 * @brief   Get the Current Time Stamp object
 * @param   type =E_DayTime    output:2023-05-04 12:12:21
 * @param   type =E_DayTimeMs  output:2023-05-04 12:12:21:234
 * @param   type =E_DayTimeUs  output:2023-05-04 12:12:21:234345
 * @return  const char* : out put string
 * @date    2023-05-04 15:14
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API const char* GetCurrentTimestamp( ETimestampType type = E_DayTime );

/************************************************************************
 * @brief   Get the Current Time string
 * @param   format 格式化字符串
 * @return  const char* : 格式化后的时间字符串
 * @date    2023-05-04 15:17
 * **********************************************************************
 * @remarks
 * %a    缩写的星期几名称   Sun
 * %A    完整的星期几名称   Sunday
 * %b    缩写的月份名称   Mar
 * %B    完整的月份名称  March
 * %c    日期和时间表示法  Sun Aug 19 02:56:02 2012
 * %d    一月中的第几天（01-31）  19
 * %H    24 小时格式的小时（00-23） 14
 * %I    12 小时格式的小时（01-12）  05
 * %j    一年中的第几天（001-366）   231
 * %m    十进制数表示的月份（01-12）  08
 * %M    分（00-59）                55
 * %p    AM 或 PM 名称              PM
 * %S    秒（00-61）                02
 * %U    一年中的第几周，以第一个星期日作为第一周的第一天（00-53）    33
 * %w    十进制数表示的星期几，星期日表示为 0（0-6）    4
 * %W    一年中的第几周，以第一个星期一作为第一周的第一天（00-53）    34
 * %x    日期表示法    08/19/12
 * %X    时间表示法    02:50:06
 * %y    年份，最后两个数字（00-99）    01
 * %Y    年份    2012
 * %Z    时区的名称或缩写    CDT
 * %%    一个 % 符号    %
 ************************************************************************/
YY_API const char* GetCurrentTimestamp( const char* format );

/************************************************************************
 * @brief   返回当前时间距离的纪元间的毫秒时间量
 * @return  int64_t
 * @date    2023-05-04 15:17
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API int64_t GetMilliSecondsCount();

YY_API int GetCurrentTimeMinuteCount();

YY_API int64_t GetWriteReadTimeSecondCount( const char* path );

/************************************************************************
 * @brief   设置linux系统时钟
 * @param   year
 * @param   month
 * @param   day
 * @param   hour
 * @param   minute
 * @param   second
 * @return  true:设置成功 false:设置失败
 * @date    2023-05-04 15:17
 * **********************************************************************
 * @remarks
 ************************************************************************/
YY_API bool SetSystemTime( int year,
                           int month,
                           int day,
                           int hour,
                           int minute,
                           int second );

}  // namespace yy
