cmake_minimum_required(VERSION 3.10)

include(${_cmake_tool}/AddGTest.cmake)

include_directories(../include)

set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR}/bin/gtest)

foreach_add_gtest("./*.cpp" "")

if(${TEST_RUN})
    enable_testing()
endif()
