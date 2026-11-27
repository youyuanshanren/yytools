cmake_minimum_required(VERSION 3.14)

# ============================================
# Demo executables
# ============================================

# Include directories
set(DEMO_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/../libyytools/include)

set(COMMON_COMPILE_FEATURES cxx_std_20)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(COMMON_COMPILE_OPTIONS /wd4819 /wd4251 /Zc:preprocessor) #
    add_compile_options(/utf-8)
    # 与库保持一致：demo 里直接用 fopen 等 CRT 函数，不报弃用警告
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# ##############################################################################
# 使用 foreach 自动遍历当前目录下的所有 cpp 文件，生成独立的 demo 程序 参考:
# d:\03-Work\06-yytools\yytools\backup\db_mid_common\test\CMakeLists.txt
# ##############################################################################
file(GLOB _src "./*.cpp")

# 收集项目中使用的模板头文件，加入到工程中供 IDE 识别 file(GLOB _headers
# "../libyytools/include/yy/*.h")

foreach(_var ${_src})
    get_filename_component(_file_name ${_var} NAME_WE)
    # add_executable(${_file_name} ${_file_name}.cpp ${_headers})
    add_executable(${_file_name} ${_file_name}.cpp)
    target_include_directories(${_file_name} PRIVATE ${DEMO_INCLUDES})
    target_compile_features(${_file_name} PRIVATE ${COMMON_COMPILE_FEATURES})
    if(MSVC)
        target_compile_options(${_file_name} PRIVATE ${COMMON_COMPILE_OPTIONS})
    endif()
    # 链接 yytools 库
    target_link_libraries(${_file_name} PRIVATE yytools)
endforeach()
