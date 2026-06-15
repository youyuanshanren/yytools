cmake_minimum_required(VERSION 3.14)
project(
  yytools
  VERSION 1.0.0
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_SHARED_LIBS "Build shared library" ON)
option(BUILD_DEMO "Build demo programs" ON)
option(BUILD_TESTS "Build unit tests" OFF)

add_subdirectory(libyytools)

if(BUILD_DEMO)
  add_subdirectory(demo)
endif()

if(BUILD_TESTS)
  enable_testing()
  find_package(Catch2 QUIET)
  if(Catch2_FOUND)
  endif()
endif()