cmake_minimum_required(VERSION 3.10)

# ##############################################################################
# project info
# ##############################################################################
project(db_mid_common
        # VERSION 1.0.0
        LANGUAGES CXX
)

include_directories(include/db_mid_common)

file(
    GLOB
    _src
    src/*.cpp
    src/*.h
    include/db_mid_common/*.h
)

include(${_cmake_tool}/RedefinedFile.cmake)

add_library(${PROJECT_NAME} SHARED ${_src})
# add_library(${PROJECT_NAME}_static STATIC ${_src})
redefine_file_macro2(${PROJECT_NAME})

target_compile_definitions(
    ${PROJECT_NAME} PRIVATE BST_MID_COMMON_LIBRARY BST_MID_DBG_LEV=8
                            DEFINE_MOD_NAME="MDC"
)

# add_definitions( -Wno-builtin-macro-redefined)

target_link_libraries(${PROJECT_NAME} rt stdc++fs pthread)

target_include_directories(
    ${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(${PROJECT_NAME} PRIVATE ${_LIB_CXX_FLAGS})

# ##############################################################################
# unit test
# ##############################################################################

option(_common_test "enable test" OFF)

if(${_common_test})
    add_subdirectory(gtest)
endif()

add_custom_command(
    TARGET db_mid_common
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/include" ${_common_include}
)

add_custom_command(
    TARGET db_mid_common
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:db_mid_common>
            "${_common_lib}/$<TARGET_FILE_NAME:db_mid_common>"
)
