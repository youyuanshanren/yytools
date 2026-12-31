#!/bin/bash
# =============================================================================
# count.sh — 一键刷新《yytools已实现模块.md》规模统计数字（P-03 台账纪律）
#
# 目的：规模数字（公开头 / 实现源 / demo / 单测 / 第三方依赖）易漂移，
#       每次落地模块后跑一遍，把真实计数与文档表格对齐。
#
# 用法:
#   scripts/count.sh              # 打印真实计数与文档当前值对比
#   scripts/count.sh --write      # 对比后直接改写文档中的规模统计表
#   scripts/count.sh -h|--help    # 帮助
#
# 计数口径（与《已实现》规模统计表一致）：
#   公开头文件 = include/yy/*.h（顶层）+ include/yy/yypack/*.h +
#                include/yy/standalone/*.h
#   实现源文件 = libyytools/src/*.cpp（含 crash_exit.h 等内部私有头不计）
#   demo       = demo/demo_*.cpp
#   Catch2 单测 = catch_test/test_*.cpp
#   第三方依赖 = libyytools/include/yy/3rd/ 下的顶层目录（每个目录算 1 个）
# =============================================================================
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
_PROJ_DIR="$(cd "$_SCRIPT_DIR/.." && pwd)"
_DOC="$_PROJ_DIR/docs/yytools已实现模块.md"
_DO_WRITE=0

while [ $# -gt 0 ]; do
    case "$1" in
        --write)    _DO_WRITE=1; shift ;;
        -h|--help)  sed -n '2,25p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)          echo "[count] ERROR: 未知参数 $1" >&2; exit 1 ;;
    esac
done

# ---- 真实计数 ----
_count_top_headers=$(find "$_PROJ_DIR/libyytools/include/yy" -maxdepth 1 -name "*.h" | wc -l)
_count_yypack_headers=$(find "$_PROJ_DIR/libyytools/include/yy/yypack" -name "*.h" 2>/dev/null | wc -l)
_count_standalone_headers=$(find "$_PROJ_DIR/libyytools/include/yy/standalone" -name "*.h" 2>/dev/null | wc -l)
_count_public=$((_count_top_headers + _count_yypack_headers + _count_standalone_headers))

_count_src=$(find "$_PROJ_DIR/libyytools/src" -maxdepth 1 -name "*.cpp" | wc -l)
_count_demo=$(find "$_PROJ_DIR/demo" -maxdepth 1 -name "demo_*.cpp" | wc -l)
_count_test=$(find "$_PROJ_DIR/catch_test" -maxdepth 1 -name "test_*.cpp" | wc -l)
_count_vendor=$(find "$_PROJ_DIR/libyytools/include/yy/3rd" -maxdepth 1 -mindepth 1 -type d | wc -l)

# ---- 文档当前值（抓规模统计表各行）----
doc_val() {
    # 从《已实现》规模统计表抓第二列数字；找不到返回空
    grep -E "^\| $1 \|" "$_DOC" | head -1 | awk -F'|' '{gsub(/ /,"",$3); print $3}'
}
_doc_public=$(doc_val "公开头文件")
_doc_src=$(doc_val "实现源文件")
_doc_demo=$(doc_val "demo")
_doc_test=$(doc_val "Catch2 单测")
_doc_vendor=$(doc_val "第三方依赖")

# ---- 输出对比 ----
fmt() { printf "%-14s 真实=%-4s  文档=%-4s  %s\n" "$1" "$2" "$3" "$4"; }
echo "[count] 规模统计对比（$_DOC）"
fmt "公开头文件" "$_count_public" "$_doc_public" "$( [ "$_count_public" = "$_doc_public" ] && echo OK || echo 不一致 )"
fmt "实现源文件" "$_count_src" "$_doc_src" "$( [ "$_count_src" = "$_doc_src" ] && echo OK || echo 不一致 )"
fmt "demo"       "$_count_demo" "$_doc_demo" "$( [ "$_count_demo" = "$_doc_demo" ] && echo OK || echo 不一致 )"
fmt "Catch2 单测" "$_count_test" "$_doc_test" "$( [ "$_count_test" = "$_doc_test" ] && echo OK || echo 不一致 )"
fmt "第三方依赖" "$_count_vendor" "$_doc_vendor" "$( [ "$_count_vendor" = "$_doc_vendor" ] && echo OK || echo 不一致 )"

# ---- 可选：直接改写文档规模统计表的数字列 ----
if [ "$_DO_WRITE" -eq 1 ]; then
    # 用 perl 原地替换（macOS/Linux 通用）：定位每行 | 项 | 数字 | 说明 |，替换数字列
    _tmp="$_DOC.tmp"
    cp "$_DOC" "$_tmp"
    PUB="$_count_public" SRC="$_count_src" DEMO="$_count_demo" TEST="$_count_test" VENDOR="$_count_vendor" \
        perl -i -pe '
            if (/^\| 公开头文件 \| \d+ \|/) {
                s/^\| 公开头文件 \| \K\d+/$ENV{PUB}/;
            } elsif (/^\| 实现源文件 \| \d+ \|/) {
                s/^\| 实现源文件 \| \K\d+/$ENV{SRC}/;
            } elsif (/^\| demo \| \d+ \|/) {
                s/^\| demo \| \K\d+/$ENV{DEMO}/;
            } elsif (/^\| Catch2 单测 \| \d+ \|/) {
                s/^\| Catch2 单测 \| \K\d+/$ENV{TEST}/;
            } elsif (/^\| 第三方依赖 \| \d+ \|/) {
                s/^\| 第三方依赖 \| \K\d+/$ENV{VENDOR}/;
            }
        ' "$_tmp"
    mv "$_tmp" "$_DOC"
    echo "[count] 已改写 $_DOC 规模统计表数字列"
fi
