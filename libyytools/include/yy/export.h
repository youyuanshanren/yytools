/************************************************************************
 * @copyright Copyright (c) 2023
 *            All rights reserved.
 * **********************************************************************
 * @brief   库的符号导出 / 导入宏定义
 *          定义跨平台的 YY_DECL_EXPORT / YY_DECL_IMPORT 底层宏，
 *          并在此基础上归一化出对外统一使用的 YY_API 宏，
 *          用于标注公共接口的链接属性。
 * @file    export.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-21 15:59
 * **********************************************************************
 * @remarks
 * - YY_API 的取值由编译宏决定：
 *   1. 定义 YY_TOOLS_STATIC —— 静态库，YY_API 置空（无导入/导出语义）；
 *      MSVC 下若仍按 dllimport 声明，链接时会去找 __imp_ 前缀符号而全部
 *      LNK2019，因此静态库必须置空；
 *   2. 定义 YY_TOOLS_LIBRARY —— 构建库本身，YY_API = YY_DECL_EXPORT；
 *   3. 两者都未定义 —— 使用库的一方，YY_API = YY_DECL_IMPORT。
 * - 可在包含本头之前自行定义 YY_API 覆盖默认行为（#ifndef 保护）。
 * - 平台差异：MSVC / ARMCC(Windows) 用 __declspec；
 *   GCC / Clang 在 Windows 下用 __declspec，在
 *   Linux / Android / QNX 等 ELF 平台用
 *   __attribute__((visibility("default")))。
 * - 本头是全库的基础头，被几乎所有其它头依赖，请勿在其中引入
 *   其它头文件，避免循环依赖。
 ************************************************************************/
#pragma once

#if defined( _MSC_VER )
#define YY_DECL_EXPORT __declspec( dllexport )
#define YY_DECL_IMPORT __declspec( dllimport )
#elif defined( __ARMCC__ ) || defined( __CC_ARM )
#if defined( ANDROID ) || defined( __linux__ ) || defined( __linux )
#define YY_DECL_EXPORT __attribute__( ( visibility( "default" ) ) )
#define YY_DECL_IMPORT __attribute__( ( visibility( "default" ) ) )
#else
#define YY_DECL_EXPORT __declspec( dllexport )
#define YY_DECL_IMPORT __declspec( dllimport )
#endif
#elif defined( __GNUC__ )
#if defined( WIN32 ) || defined( _WIN32 ) || defined( __WIN32__ ) \
    || defined( __NT__ ) || defined( WIN64 ) || defined( _WIN64 ) \
    || defined( __WIN64__ )
#define YY_DECL_EXPORT __declspec( dllexport )
#define YY_DECL_IMPORT __declspec( dllimport )
#else
#define YY_DECL_EXPORT __attribute__( ( visibility( "default" ) ) )
#define YY_DECL_IMPORT __attribute__( ( visibility( "default" ) ) )
#endif
#else
#define YY_DECL_EXPORT __attribute__( ( visibility( "default" ) ) )
#define YY_DECL_IMPORT __attribute__( ( visibility( "default" ) ) )
#endif

#ifndef YY_API
#if defined( YY_TOOLS_STATIC )
/* 静态库：没有导入/导出语义。MSVC 下若仍按 dllimport 声明，链接时会
 * 去找 __imp_ 前缀的符号而全部 LNK2019（Linux/Android 静态库无此问题，
 * 但统一置空更安全）。本工程的 yytools 固定为 STATIC。 */
#define YY_API
#elif defined( YY_TOOLS_LIBRARY )
#define YY_API YY_DECL_EXPORT
#else
#define YY_API YY_DECL_IMPORT
#endif
#endif /*YY_API*/
