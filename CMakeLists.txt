# yytools
#
cmake_minimum_required(VERSION 3.14)
set(CMAKE_EXPORT_COMPILE_COMMANDS
    ON
    CACHE INTERNAL "")

project(
  yytools
  VERSION 1.0.0
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_SHARED_LIBS "Build shared library" ON)
option(BUILD_DEMO "Build demo programs" ON)
option(BUILD_TESTS "Build unit tests" ON)

add_subdirectory(libyytools)

if(BUILD_DEMO)
  add_subdirectory(demo)
endif()

if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(catch_test)
endif()
