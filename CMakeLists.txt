cmake_minimum_required(VERSION 3.14)
project(
  yytools
  VERSION 1.0.0
  LANGUAGES CXX)

# C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Options
option(BUILD_SHARED_LIBS "Build shared library" ON)
option(BUILD_DEMO "Build demo programs" ON)
option(BUILD_TESTS "Build unit tests" OFF)

# ============================================
# yytools library
# ============================================
set(YYTOOLS_SOURCES
    libyytools/cmd_line.cpp
    libyytools/datatime.cpp
    libyytools/debug_log.cpp
    libyytools/exception.cpp
    libyytools/fifo.cpp
    libyytools/init.cpp
    libyytools/share_memory.cpp
    libyytools/string.cpp
    libyytools/task_thread_pool.cpp
    libyytools/timer.cpp
    libyytools/version.cpp
    libyytools/crash_exit.cpp
    libyytools/debug_log_save.cpp)

set(YYTOOLS_HEADERS
    libyytools/include/yy/export.h
    libyytools/include/yy/global_macro.h
    libyytools/include/yy/version.h
    libyytools/include/yy/cmd_line.h
    libyytools/include/yy/datatime.h
    libyytools/include/yy/debug_log.h
    libyytools/include/yy/debug_simple.h
    libyytools/include/yy/exception.h
    libyytools/include/yy/fifo.h
    libyytools/include/yy/share_memory.h
    libyytools/include/yy/string.h
    libyytools/include/yy/task_thread_pool.h
    libyytools/include/yy/timer.h
    libyytools/include/yy/serialize.h
    libyytools/include/yy/struct_out_str.h
    libyytools/include/yy/Tree.h
    libyytools/crash_exit.h
    libyytools/debug_log_save.h)

add_library(yytools ${YYTOOLS_SOURCES} ${YYTOOLS_HEADERS})

target_include_directories(
  yytools
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libyytools/include>
         $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libyytools>
         $<INSTALL_INTERFACE:include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/libyytools)

# Define export macro for building the library
target_compile_definitions(yytools PRIVATE YY_TOOLS_LIBRARY)

# Platform-specific settings
if(WIN32)
  target_compile_definitions(yytools PRIVATE _CRT_SECURE_NO_WARNINGS)
  # link ws2_32 for winsock
  target_link_libraries(yytools PRIVATE ws2_32)
  # MSVC: enable standards-conformant preprocessor (required for variadic macro expansion)
  if(MSVC)
    target_compile_options(yytools PRIVATE /Zc:preprocessor)
    # Disable C4251 warning: 'class': class needs to have dll-interface to be used by clients of class 'class2'
    # This warning occurs when exporting classes that contain STL types
    target_compile_options(yytools PRIVATE /wd4251)
  endif()
endif()

if(UNIX)
  target_link_libraries(yytools PRIVATE pthread rt)
endif()

# Install
include(GNUInstallDirs)
install(
  TARGETS yytools
  EXPORT yytoolsTargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY libyytools/include/yy DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES libyytools/crash_exit.h libyytools/debug_log_save.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/yy)

# ============================================
# Demo
# ============================================
if(BUILD_DEMO)
  add_subdirectory(demo)
endif()

# ============================================
# Tests (Catch2)
# ============================================
if(BUILD_TESTS)
  enable_testing()
  # Users need to provide Catch2, e.g. via FetchContent or system package
  find_package(Catch2 QUIET)
  if(Catch2_FOUND)
    # add test targets here
  endif()
endif()
