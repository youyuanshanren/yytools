/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   调用栈采集与打印：崩溃排障利器
 *          跨平台：Linux/Android/QNX 基于 libunwind 的 _Unwind_Backtrace +
 *          dladdr + abi::__cxa_demangle；Windows 基于 CaptureStackBackTrace +
 *          dbghelp SymFromAddr。
 * @file    backtrace.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-09
 * **********************************************************************
 * @remarks
 * - YBacktrace::printBacktrace() 已被 CrashExit 在异常信号处理流程中自动调用，
 *   程序崩溃时会向 stderr 输出可读调用栈。
 * - 也可在任意位置手动调用，用于运行时定位。
 * - 信号处理上下文中 dladdr/demangle 并非严格异步信号安全，此处为"尽力而为"
 *   诊断输出；绝大多数崩溃场景（非 malloc 内部崩溃）均可正常打印。
 * - 显示函数名依赖未剥离的符号表（release 可保留符号或配合 addr2line）。
 ************************************************************************/
#pragma once

#include <cstdio>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   采集当前调用栈，返回可读字符串（每行一帧）
 * @param   skip 跳过最顶层的帧数（传 1 可去掉 backtraceString 自身）
 * @param   maxDepth 最大采集帧数
 * @return  std::string 调用栈文本；不可用时返回空串
 * @date    2026-12-09
 ************************************************************************/
class YBacktrace
{
public:
    static YY_API std::string backtraceString( int skip     = 0,
                                               int maxDepth = 64 );

    /************************************************************************
     * @brief   打印当前调用栈到指定文件流
     * @param   out 输出文件流，默认 stderr
     * @param   skip 跳过最顶层的帧数
     * @param   maxDepth 最大采集帧数
     * @date    2026-12-09
     ************************************************************************/
    static YY_API void printBacktrace( FILE* out    = stderr,
                                       int skip     = 0,
                                       int maxDepth = 64 );
};

}  // namespace yy
