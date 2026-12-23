/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   日期时间工具演示
 * @file    demo_datatime.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 ************************************************************************/
#include <iostream>

#include "yy/YDateTime.h"

using namespace yy;

int main()
{
    std::cout << "=== YDateTime demo ===" << std::endl;

    // 当前时间戳
    std::cout << "  getCurrentTimestamp(): " << YDateTime::getCurrentTimestamp() << std::endl;
    std::cout << "  getCurrentTimestamp(E_DayTimeMs): " << YDateTime::getCurrentTimestamp( E_DayTimeMs ) << std::endl;

    // 自定义格式
    std::cout << "  getCurrentTimestamp(\"%Y-%m-%d %H:%M:%S\"): "
              << YDateTime::getCurrentTimestamp( "%Y-%m-%d %H:%M:%S" ) << std::endl;

    // 单调时钟
    std::cout << "  getMilliSecondsCount(): " << YDateTime::getMilliSecondsCount() << std::endl;

    // 当天分钟数
    std::cout << "  getCurrentTimeMinuteCount(): " << YDateTime::getCurrentTimeMinuteCount() << std::endl;

    std::cout << "=== demo completed ===" << std::endl;
    return 0;
}
