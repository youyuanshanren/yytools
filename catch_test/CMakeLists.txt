cmake_minimum_required(VERSION 3.10)

include_directories(../libyytools/include ./catch)

set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR}/bin/test)

if(MSVC)
  set(COMMON_COMPILE_OPTIONS /Zc:preprocessor /wd4819 /wd4251)
endif()

set(CATCH_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/catch)
add_library(Catch INTERFACE)
target_include_directories(Catch INTERFACE ${CATCH_INCLUDE_DIR})

file(GLOB _src "./*.cpp")

foreach(_var ${_src})
  get_filename_component(_file_name ${_var} NAME_WE)
  add_executable(${_file_name} ${_file_name}.cpp)
  target_link_libraries(${_file_name} ${PROJECT_NAME})
  # Catch2 在 Android 上会调用 __android_log_write，需要链接 -llog
  if(ANDROID)
    target_link_libraries(${_file_name} log)
  endif()
  add_test(NAME ${_file_name} COMMAND $<TARGET_FILE:${_file_name}> -s -r
                                      compact)
endforeach()
