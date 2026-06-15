cmake_minimum_required(VERSION 3.14)

# ============================================
# Demo executables
# ============================================

add_executable(serialize_demo serialize_demo.cpp)

target_include_directories(
  serialize_demo
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../libyytools/include)

# C++20
target_compile_features(serialize_demo PRIVATE cxx_std_20)

# MSVC: enable standards-conformant preprocessor
if(MSVC)
  target_compile_options(serialize_demo PRIVATE /Zc:preprocessor)
endif()
