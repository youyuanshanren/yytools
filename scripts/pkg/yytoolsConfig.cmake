# =============================================================================
# yytoolsConfig.cmake — find_package(yytools) 支持（预编译包）
#
# 用法（消费方，任选其一）：
#   find_package(yytools REQUIRED HINTS ${CMAKE_SOURCE_DIR}/3rd/yytools/cmake/yytools
#                NO_CMAKE_FIND_ROOT_PATH)
#   target_link_libraries(<tgt> PRIVATE yytools::yytools)
#
# 提供目标：
#   yytools::yytools  —— libyytools.a（纯静态工具库）
#
# 输出变量：
#   YYTOOLS_FOUND / YYTOOLS_VERSION / YYTOOLS_INCLUDE_DIR / YYTOOLS_LIBRARY
#
# 平台目录（lib/<dir>）由工具链自动选择：
#   Android(NDK arm64) → android-arm64；QNX → qnx-aarch64；Linux x86_64 → linux-x64
# =============================================================================

# 本文件位于 3rd/yytools/cmake/yytools/
get_filename_component(_YYTOOLS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

set(YYTOOLS_VERSION "1.0.0")
set(YYTOOLS_INCLUDE_DIR "${_YYTOOLS_ROOT}/include")

if(NOT TARGET yytools::yytools)
    # ---- 平台目录判定 ----
    if(ANDROID)
        set(_YYTOOLS_PLATFORM "android-arm64")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "QNX")
        set(_YYTOOLS_PLATFORM "qnx-aarch64")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8
           AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$" AND NOT CMAKE_CROSSCOMPILING)
        set(_YYTOOLS_PLATFORM "linux-x64")
    else()
        message(FATAL_ERROR
            "yytools: 无匹配的预编译平台目录（当前 ${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}）。"
            "已提供：linux-x64 / android-arm64 / qnx-aarch64。")
    endif()

    set(_YYTOOLS_LIBDIR "${_YYTOOLS_ROOT}/lib/${_YYTOOLS_PLATFORM}")
    if(NOT EXISTS "${_YYTOOLS_LIBDIR}/libyytools.a")
        message(FATAL_ERROR "yytools: ${_YYTOOLS_LIBDIR} 下没有 libyytools.a")
    endif()

    include(FindPackageHandleStandardArgs)
    find_package(Threads)

    # ---- 静态库目标 ----
    add_library(yytools::yytools STATIC IMPORTED GLOBAL)
    set_target_properties(yytools::yytools PROPERTIES
        IMPORTED_LOCATION "${_YYTOOLS_LIBDIR}/libyytools.a"
        INTERFACE_INCLUDE_DIRECTORIES "${YYTOOLS_INCLUDE_DIR}")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_libraries(yytools::yytools INTERFACE Threads::Threads)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "QNX")
        target_link_libraries(yytools::yytools INTERFACE socket Threads::Threads)
    endif()
    # Android：bionic 自带 pthread，无需补链
endif()

# ---- 目标别名（ALIAS 只有目录作用域，每次 include 都补建）----
if(NOT TARGET yytools)
    add_library(yytools ALIAS yytools::yytools)
endif()
set(YYTOOLS_LIBRARY yytools::yytools)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(yytools
    REQUIRED_VARS YYTOOLS_INCLUDE_DIR YYTOOLS_LIBRARY
    VERSION_VAR YYTOOLS_VERSION)

if(NOT yytools_FIND_QUIETLY)
    message(STATUS "yytools ${YYTOOLS_VERSION}: ${_YYTOOLS_LIBDIR}/libyytools.a")
endif()
