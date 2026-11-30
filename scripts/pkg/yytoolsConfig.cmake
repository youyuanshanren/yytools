# =============================================================================
# yytoolsConfig.cmake — find_package(yytools) 支持（预编译包）
#
# 用法（消费方，任选其一）：
#   find_package(yytools REQUIRED HINTS ${CMAKE_SOURCE_DIR}/3rd/yytools/cmake/yytools
#                NO_CMAKE_FIND_ROOT_PATH)
#   target_link_libraries(<tgt> PRIVATE yytools::yytools)
#
# 提供目标：
#   yytools::yytools        —— 按 YYTOOLS_USE_SHARED 指向下面两者之一（默认静态）
#   yytools::yytools_static —— libyytools.a
#   yytools::yytools_shared —— libyytools.so
#
# 输出变量：
#   YYTOOLS_FOUND / YYTOOLS_VERSION / YYTOOLS_INCLUDE_DIR / YYTOOLS_LIBRARY
#   YYTOOLS_RUNTIME_LIBS —— 选择动态链接时需要随可执行文件部署的 .so 列表
#
# 选项：
#   YYTOOLS_USE_SHARED  ON=动态链接 libyytools.so，OFF=静态链接 libyytools.a
#                       （默认 OFF，与 xms 历史用法一致）
#
# 平台目录（lib/<dir>）由工具链自动选择：
#   Android(NDK arm64) → android-arm64；QNX → qnx-aarch64；Linux x86_64 → linux-x64
#
# 注意：imported 库目标是 GLOBAL 的，但 ALIAS（yytools::yytools）只有目录作用
# 域；同一工程多处 find_package 时对"目标已存在"的情形只做补建 ALIAS。
# =============================================================================

# 本文件位于 3rd/yytools/cmake/yytools/
get_filename_component(_YYTOOLS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

set(YYTOOLS_VERSION "1.0.0")
set(YYTOOLS_INCLUDE_DIR "${_YYTOOLS_ROOT}/include")

option(YYTOOLS_USE_SHARED "Link yytools as a shared library (default: static)" OFF)

if(NOT TARGET yytools::yytools_static AND NOT TARGET yytools::yytools_shared)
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
    if(NOT EXISTS "${_YYTOOLS_LIBDIR}/libyytools.a" AND NOT EXISTS "${_YYTOOLS_LIBDIR}/libyytools.so")
        message(FATAL_ERROR "yytools: ${_YYTOOLS_LIBDIR} 下没有 libyytools.a / libyytools.so")
    endif()

    include(FindPackageHandleStandardArgs)
    find_package(Threads)

    # ---- 静态库目标 ----
    if(EXISTS "${_YYTOOLS_LIBDIR}/libyytools.a")
        add_library(yytools::yytools_static STATIC IMPORTED GLOBAL)
        set_target_properties(yytools::yytools_static PROPERTIES
            IMPORTED_LOCATION "${_YYTOOLS_LIBDIR}/libyytools.a"
            INTERFACE_INCLUDE_DIRECTORIES "${YYTOOLS_INCLUDE_DIR}"
            INTERFACE_COMPILE_DEFINITIONS "YY_TOOLS_STATIC")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_link_libraries(yytools::yytools_static INTERFACE Threads::Threads)
        elseif(CMAKE_SYSTEM_NAME STREQUAL "QNX")
            target_link_libraries(yytools::yytools_static INTERFACE socket Threads::Threads)
        endif()
        # Android：bionic 自带 pthread，无需补链
        # xms 无全局 gc-sections，依赖此传导在最终链接期剔除未用函数控体积
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE)
            target_link_options(yytools::yytools_static INTERFACE -Wl,--gc-sections)
        endif()
    endif()

    # ---- 动态库目标 ----
    if(EXISTS "${_YYTOOLS_LIBDIR}/libyytools.so")
        add_library(yytools::yytools_shared SHARED IMPORTED GLOBAL)
        set_target_properties(yytools::yytools_shared PROPERTIES
            IMPORTED_LOCATION "${_YYTOOLS_LIBDIR}/libyytools.so"
            IMPORTED_SONAME "libyytools.so"
            INTERFACE_INCLUDE_DIRECTORIES "${YYTOOLS_INCLUDE_DIR}")
        if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
            target_link_libraries(yytools::yytools_shared INTERFACE socket)
        endif()
    endif()
else()
    # 目标已由其它目录的 find_package 创建：仅回填本次调用需要的变量
    if(TARGET yytools::yytools_shared)
        get_target_property(_yytools_so_path yytools::yytools_shared IMPORTED_LOCATION)
        get_filename_component(_YYTOOLS_LIBDIR "${_yytools_so_path}" DIRECTORY)
    elseif(TARGET yytools::yytools_static)
        get_target_property(_yytools_a_path yytools::yytools_static IMPORTED_LOCATION)
        get_filename_component(_YYTOOLS_LIBDIR "${_yytools_a_path}" DIRECTORY)
    endif()
endif()

# ---- 默认目标选择（ALIAS 只有目录作用域，每次 include 都补建）----
if(NOT TARGET yytools::yytools)
    if(YYTOOLS_USE_SHARED)
        if(NOT TARGET yytools::yytools_shared)
            message(FATAL_ERROR "yytools: YYTOOLS_USE_SHARED=ON，但当前平台没有 libyytools.so")
        endif()
        add_library(yytools::yytools ALIAS yytools::yytools_shared)
    else()
        if(NOT TARGET yytools::yytools_static)
            message(FATAL_ERROR "yytools: YYTOOLS_USE_SHARED=OFF，但当前平台没有 libyytools.a")
        endif()
        add_library(yytools::yytools ALIAS yytools::yytools_static)
    endif()
endif()
if(YYTOOLS_USE_SHARED)
    set(YYTOOLS_LIBRARY yytools::yytools_shared)
else()
    set(YYTOOLS_LIBRARY yytools::yytools_static)
endif()

# 裸名兼容：源码集成时代目标名就是 yytools，xms 链接行无需改动。
# 注意指向具体的 static/shared 目标而非 yytools::yytools（后者本身就是 ALIAS，
# ALIAS 套 ALIAS 在部分 CMake 下报错）；ALIAS 只有目录作用域，每次 include 补建。
if(NOT TARGET yytools)
    if(YYTOOLS_USE_SHARED)
        add_library(yytools ALIAS yytools::yytools_shared)
    else()
        add_library(yytools ALIAS yytools::yytools_static)
    endif()
endif()

# ---- 运行期需随可执行文件部署的 .so ----
set(YYTOOLS_RUNTIME_LIBS "")
if(YYTOOLS_USE_SHARED AND TARGET yytools::yytools_shared)
    get_target_property(_yytools_so yytools::yytools_shared IMPORTED_LOCATION)
    list(APPEND YYTOOLS_RUNTIME_LIBS "${_yytools_so}")
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(yytools
    REQUIRED_VARS YYTOOLS_INCLUDE_DIR YYTOOLS_LIBRARY
    VERSION_VAR YYTOOLS_VERSION)

if(NOT yytools_FIND_QUIETLY)
    message(STATUS "yytools ${YYTOOLS_VERSION}: static/shared 均在 ${_YYTOOLS_LIBDIR}, "
                   "默认 ${YYTOOLS_LIBRARY}, runtime-so: ${YYTOOLS_RUNTIME_LIBS}")
endif()
