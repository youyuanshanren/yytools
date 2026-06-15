cmake_minimum_required(VERSION 3.14)

# ============================================
# Demo executables
# ============================================

# Include directories
set(DEMO_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/../libyytools/include
)

# Common compile options
set(COMMON_COMPILE_FEATURES cxx_std_20)

if(MSVC)
    set(COMMON_COMPILE_OPTIONS /Zc:preprocessor /wd4819 /wd4251)
endif()

# ##############################################################################
# 使用 foreach 自动遍历当前目录下的所有 cpp 文件，生成独立的 demo 程序
# 参考: d:\03-Work\06-yytools\yytools\backup\db_mid_common\test\CMakeLists.txt
# ##############################################################################
file(GLOB _src "./*.cpp")

foreach(_var ${_src})
    get_filename_component(_file_name ${_var} NAME_WE)
    add_executable(${_file_name} ${_file_name}.cpp)
    target_include_directories(${_file_name} PRIVATE ${DEMO_INCLUDES})
    target_compile_features(${_file_name} PRIVATE ${COMMON_COMPILE_FEATURES})
    if(MSVC)
        target_compile_options(${_file_name} PRIVATE ${COMMON_COMPILE_OPTIONS})
    endif()
    # 链接 yytools 库
    target_link_libraries(${_file_name} PRIVATE yytools)
endforeach()