cmake_minimum_required(VERSION 3.14)

# ============================================
# yy_bench 微基准（BUILD_BENCH=ON 时构建）
# 与 BUILD_DEMO / BUILD_TESTS 的开关风格一致（开关在顶层 CMakeLists.txt）
# ============================================

add_executable(yy_bench bench_main.cpp)
target_include_directories(yy_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(yy_bench PRIVATE yytools)
target_compile_features(yy_bench PRIVATE cxx_std_17)

if(MSVC)
    # /utf-8：源码为 UTF-8 无 BOM 注释，否则 MSVC 按系统代码页解码会解析出错
    target_compile_options(yy_bench PRIVATE /utf-8 /Zc:preprocessor /wd4251)
endif()

set_target_properties(yy_bench PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                                           ${CMAKE_BINARY_DIR}/bin/bench)
