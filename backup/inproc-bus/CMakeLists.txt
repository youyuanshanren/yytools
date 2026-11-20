cmake_minimum_required(VERSION 3.16)
project(inprocbus VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(ipb src/bus.cpp src/executor.cpp)
add_library(ipb::ipb ALIAS ipb)
target_include_directories(ipb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ipb PUBLIC Threads::Threads)
if(MSVC)
    target_compile_options(ipb PRIVATE /W4 /utf-8)
else()
    target_compile_options(ipb PRIVATE -Wall -Wextra)
endif()

# Module 是示例级封装（examples/module.hpp/.cpp），不属于核心库
add_executable(pipeline_demo examples/pipeline_demo.cpp examples/module.cpp)
target_link_libraries(pipeline_demo PRIVATE ipb)

# 纯 lambda 最小示例：不依赖 Module，单个 main 演示核心 API
add_executable(lambda_demo examples/lambda_demo.cpp)
target_link_libraries(lambda_demo PRIVATE ipb)

enable_testing()
add_executable(test_basic tests/test_basic.cpp examples/module.cpp)
target_include_directories(test_basic PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/examples)
target_link_libraries(test_basic PRIVATE ipb)
add_test(NAME basic COMMAND test_basic)

if(MSVC)
    target_compile_options(pipeline_demo PRIVATE /utf-8)
    target_compile_options(lambda_demo PRIVATE /utf-8)
    target_compile_options(test_basic PRIVATE /utf-8)
endif()