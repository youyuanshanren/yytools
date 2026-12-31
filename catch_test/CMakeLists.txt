cmake_minimum_required(VERSION 3.10)

include_directories(../libyytools/include ./catch)

set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR}/bin/test)

if(MSVC)
  # /utf-8：源码为 UTF-8 无 BOM 注释，否则 MSVC 按系统代码页解码会解析出错
  set(COMMON_COMPILE_OPTIONS /utf-8 /Zc:preprocessor /wd4819 /wd4251)
endif()

if(WIN32)
  # 与库保持一致：测试里直接用 fopen/localtime 等 CRT 函数，不报弃用警告
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# =============================================================================
# Catch2 编译性能约定（改动本文件前请先读）
#   1) Catch2 v2 实现体只在 catch_main.cpp 中展开 —— 它是本目录唯一 #define
#      CATCH_CONFIG_MAIN 的 TU。其余测试源文件只包含声明头。此前每个测试文件
#      各自 #define CATCH_CONFIG_MAIN，同一份 60 万字节实现被重复编译 30 遍，
#      -O3 下单 TU 从约 21s 降到约 2s 的收益即来源于此。
#   2) catch.hpp 由 CatchPch 预编译一次，各测试目标 REUSE_FROM 复用同一份 .gch
#      （约 90MB）；若改为每个目标各自生成，磁盘占用会涨到约 3GB。
#   3) 任何 CATCH_CONFIG_* 宏都必须在 CatchMain / CatchPch / 各测试目标三处保持一致。
#      编译器会比对宏集合，不一致时 PCH 直接失效并静默回退全量解析（等于白做）。
#   4) 需要自定义 main 的用例（CATCH_CONFIG_RUNNER，如 test_yy_share_memory）
#      不链接 CatchMain、也不复用 CatchPch，见下方 foreach 内的特判。
# =============================================================================
set(CATCH_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/catch)
set(CATCH_HEADER ${CATCH_INCLUDE_DIR}/catch.hpp)
set(CATCH_HAVE_PCH FALSE)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.16)
  set(CATCH_HAVE_PCH TRUE)
endif()

# ---- Catch2 实现体：全工程只编译一次 ----
add_library(CatchMain STATIC catch_main.cpp)
target_include_directories(CatchMain PUBLIC ${CATCH_INCLUDE_DIR})

# ---- 预编译头载体：仅为生成唯一一份 catch.hpp 的 PCH，不链接进测试 ----
if(CATCH_HAVE_PCH)
  add_library(CatchPch STATIC catch_pch.cpp)
  target_include_directories(CatchPch PUBLIC ${CATCH_INCLUDE_DIR})
  target_precompile_headers(CatchPch PRIVATE ${CATCH_HEADER})
  # PCH 的编译选项必须与使用方逐一相同，否则编译器会静默丢弃 PCH：
  # 可执行目标拿到的是 PIE 选项（通常是 -fPIE），而静态库的
  # POSITION_INDEPENDENT_CODE 给的是 -fPIC，二者不兼容，这里显式对齐。
  if(CMAKE_CXX_COMPILE_OPTIONS_PIE)
    set_target_properties(CatchPch PROPERTIES POSITION_INDEPENDENT_CODE OFF)
    target_compile_options(CatchPch PRIVATE ${CMAKE_CXX_COMPILE_OPTIONS_PIE})
  endif()
endif()

file(GLOB _src "./test_*.cpp")

foreach(_var ${_src})
  get_filename_component(_file_name ${_var} NAME_WE)
  add_executable(${_file_name} ${_var})
  target_link_libraries(${_file_name} ${PROJECT_NAME})
  if(MSVC)
    target_compile_options(${_file_name} PRIVATE ${COMMON_COMPILE_OPTIONS})
  endif()
  # test_yy_share_memory 用 CATCH_CONFIG_RUNNER 自带 main（多进程 SHM 用例），
  # 既不能链接 CatchMain（main 重复），也不能复用 CatchPch（宏集合不同）
  if(NOT _file_name STREQUAL "test_yy_share_memory")
    target_link_libraries(${_file_name} CatchMain)
    if(CATCH_HAVE_PCH)
      target_precompile_headers(${_file_name} REUSE_FROM CatchPch)
    endif()
  endif()
  # Catch2 在 Android 上会调用 __android_log_write，需要链接 -llog
  if(ANDROID)
    target_link_libraries(${_file_name} log)
  endif()
  add_test(NAME ${_file_name} COMMAND $<TARGET_FILE:${_file_name}> -s -r
                                      compact)
endforeach()

# 生命周期退出场景 helper：不匹配 test_*.cpp，避免被自动注册成 Catch 测试。
add_executable(yy_exit_scenario_helper exit_scenario_helper.cpp)
target_link_libraries(yy_exit_scenario_helper PRIVATE ${PROJECT_NAME})
target_include_directories(yy_exit_scenario_helper PRIVATE
                           ${CMAKE_CURRENT_SOURCE_DIR}/../libyytools/src)
if(MSVC)
  target_compile_options(yy_exit_scenario_helper PRIVATE ${COMMON_COMPILE_OPTIONS})
endif()
if(ANDROID)
  target_link_libraries(yy_exit_scenario_helper PRIVATE log)
endif()

if(TARGET test_yy_lifecycle_exit)
  add_dependencies(test_yy_lifecycle_exit yy_exit_scenario_helper)
  target_compile_definitions(
    test_yy_lifecycle_exit
    PRIVATE YY_EXIT_SCENARIO_HELPER="$<TARGET_FILE:yy_exit_scenario_helper>")
endif()
