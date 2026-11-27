# =============================================================================
# 3rd/yytools — yytools 工具库预编译包（头文件 + 各平台静态库 + CMake 配置）
#
# 本目录只是"预编译产物 + 查找配置"，不参与源码编译：
#   - find_package(yytools REQUIRED)  → 见 cmake/yytools/yytoolsConfig.cmake
#   - add_subdirectory(3rd/yytools)   → 等价入口（直接 include 查找配置）
#
# 更新产物：在 yytools 源仓库重新编译后运行 scripts/package.sh，
# 拷贝整个目录内容到这里，并刷新 MANIFEST.txt 中的来源 commit。
# =============================================================================
include("${CMAKE_CURRENT_LIST_DIR}/cmake/yytools/yytoolsConfig.cmake")
