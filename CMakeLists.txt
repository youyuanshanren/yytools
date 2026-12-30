# yytools
#
cmake_minimum_required(VERSION 3.14)
set(CMAKE_EXPORT_COMPILE_COMMANDS
    ON
    CACHE INTERNAL "")

project(
  yytools
  VERSION 1.2.0
  LANGUAGES CXX)

# 本工程三端（QNX GCC 8.3 / Android clang 18 / PC GCC 13）统一 C++17。
# 主目录新增头全部纯 C++17 实现；standalone/ 下的独立单文件头保留各自
# 原有的多标准兼容逻辑。
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_CXX_EXTENSIONS OFF)

# 库默认 STATIC（xms 按静态库链接）；YYTOOLS_BUILD_SHARED=ON 可切动态库，
# 两种模式目标名都是 yytools，demo/tests 无需改动。不依赖 BUILD_SHARED_LIBS，
# 避免 FORCE 全局缓存变量影响宿主工程其他库。demo/tests 默认不编，
# 独立构建时可显式打开；作为 xms 子目录时保持 OFF。
option(BUILD_DEMO "Build demo programs" OFF)
option(BUILD_TESTS "Build unit tests" OFF)
option(BUILD_BENCH "Build micro benchmarks" OFF)
option(YYTOOLS_BUILD_SHARED "Build yytools as a shared library (default: static)" OFF)
option(YYTOOLS_BUILD_DOC "Build Doxygen documentation (requires Doxygen installed)" OFF)
option(YYTOOLS_BUILD_DOC_PDF "Also generate PDF documentation (requires LaTeX)" OFF)

# QNX 7.1 SDP + GNU libstdc++（gcc_ntoaarch64le_gpp 变体）已知冲突：
# <yvals.h> 定义 _C2=1，破坏 libstdc++ <map>/<multimap> 的模板参数 _C2。
# 用前缀头先展开 yvals.h 再 #undef _C2（见 platform/qnx/qnx_gpp_fix.h）。
# 必须在顶层全局生效：demo/catch_test 也包含 <map>，仅 libyytools 目录级
# add_compile_options 覆盖不到子目录（历史原因见 libyytools/CMakeLists.txt）。
# 严格 c++17 下 <chrono>/<mutex> 解析异常（ratio/steady_clock::period 报错），
# 同样需要全局启用 gnu++17 扩展（与 zmw 的 zmwOptions.cmake 一致）。
if(QNX OR CMAKE_SYSTEM_NAME STREQUAL "QNX")
    add_compile_options(
        "-include"
        "${CMAKE_CURRENT_SOURCE_DIR}/libyytools/platform/qnx/qnx_gpp_fix.h")
    set(CMAKE_CXX_EXTENSIONS ON)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/YyBuildEnv.cmake")
yy_print_build_env(
    PREFIX "[yytools]"
    VARS   YYTOOLS_BUILD_SHARED BUILD_DEMO BUILD_TESTS BUILD_BENCH)

add_subdirectory(libyytools)

if(YYTOOLS_BUILD_DOC)
    include("${CMAKE_CURRENT_SOURCE_DIR}/docs/doxygen/generate_docs.cmake")
endif()

if(BUILD_DEMO)
  add_subdirectory(demo)
endif()

if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(catch_test)
endif()

if(BUILD_BENCH)
  add_subdirectory(bench)
endif()
