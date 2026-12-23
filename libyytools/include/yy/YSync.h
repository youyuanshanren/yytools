/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   同步原语聚合头：读写锁 + 计数信号量
 *          （跨平台 Windows/Linux/Android/QNX）
 * @file    sync.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 本文件原为同步原语的完整实现（读写锁 + 信号量，全部内联），
 * 2026-12-23 起按「一个类一个独立文件」拆分：
 *   - yy::YReadWriteLock  -> yy/YReadWriteLock.h（实现 src/YReadWriteLock.cpp）
 *   - yy::YSemaphore      -> yy/YSemaphore.h（实现 src/YSemaphore.cpp）
 *
 * 本头保留为聚合兼容层：老代码 #include "yy/YSync.h" 无需改动；
 * 新代码请按需直接包含对应类的头文件。
 ************************************************************************/
#pragma once

#include "yy/YReadWriteLock.h"
#include "yy/YSemaphore.h"
