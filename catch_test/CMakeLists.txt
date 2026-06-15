# catch2 unti test
cmake_minimum_required(VERSION 3.10)

include(${_cmake_tool}/RedefinedFile.cmake)

include_directories(../include ./catch)

set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR}/bin/test)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/catch/libCatch.a)
    message("find libCatch exists")
    link_directories(./catch)
else()
    # building catch2 lib
    set(CATCH_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/catch)
    message("build libCatch")
    add_library(Catch INTERFACE)
    target_include_directories(Catch INTERFACE ${CATCH_INCLUDE_DIR})
endif()

# ##############################################################################
file(GLOB _src "./*.cpp")

foreach(_var ${_src})
    get_filename_component(_file_name ${_var} NAME_WE)
    add_executable(${_file_name} ${_file_name}.cpp)
    target_link_libraries(${_file_name} ${PROJECT_NAME}) # Catch
    #redefine_file_macro2(${_file_name})
    add_test(NAME ${_file_name} COMMAND $<TARGET_FILE:${_file_name}> -s -r
                                        compact
    )
endforeach()
