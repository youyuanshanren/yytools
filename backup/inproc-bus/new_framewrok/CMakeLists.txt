# nbus —— 单主对象进程内消息总线（新设计评估原型，独立构建，不影响旧 ipb 库）
# 构建：cmake -S . -B build && cmake --build build && ctest --test-dir build
cmake_minimum_required(VERSION 3.16)
project(nbus VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

# header-only：唯一的库产物就是一个 INTERFACE 目标
add_library(nbus INTERFACE)
add_library(nbus::nbus ALIAS nbus)
target_include_directories(nbus INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(nbus INTERFACE Threads::Threads)
if(MSVC)
    target_compile_options(nbus INTERFACE /utf-8)
endif()

add_executable(nbus_demo examples/demo.cpp)
target_link_libraries(nbus_demo PRIVATE nbus)

enable_testing()
add_executable(nbus_test tests/test_nbus.cpp)
target_link_libraries(nbus_test PRIVATE nbus)
add_test(NAME nbus COMMAND nbus_test)

if(MSVC)
    target_compile_options(nbus_demo PRIVATE /utf-8)
    target_compile_options(nbus_test PRIVATE /utf-8)
else()
    target_compile_options(nbus_demo PRIVATE -Wall -Wextra)
    target_compile_options(nbus_test PRIVATE -Wall -Wextra)
endif()