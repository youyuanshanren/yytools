/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   pugixml 实现体编译单元（唯一 TU include pugixml.cpp）
 * @file    xml_impl.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-22
 * **********************************************************************
 * @remarks
 * pugixml 是"一 h 一 cpp"分发而非纯头文件库：实现体 pugixml.cpp
 * （36 万字节）只在本 TU 编译一次，编入 yytools 库；调用方通过
 * include/yy/YXml.h 只拿声明（pugixml.hpp 5.7 万字节），避免每个
 * 使用者 TU 重复展开实现（与 toml++ 的 TOML_EXCEPTIONS=0 隐藏
 * 方案同类，见 libyytools/CMakeLists.txt 的 include 路径注释）。
 * PUGIXML_NO_EXCEPTIONS 在 CMake 中全局定义（对齐本库非抛式
 * 风格）；PUGIXML_COMPACT 未启用（默认模式内存更省树、速度更快）。
 ************************************************************************/

#include "yy/3rd/pugixml/pugixml.cpp"
