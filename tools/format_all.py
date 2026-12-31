#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""对仓库自有源码执行格式化：
- C/C++ 源码（.h/.hpp/.cpp/.cc/.c）: clang-format，配置为 tools/.clang-format
- CMake 文件（CMakeLists.txt、*.cmake）: cmake-format，配置为 tools/cmake-format.json

用法:
    python3 tools/format_all.py              # 默认: 格式化 libyytools/ 下的 C/C++ 源码，
                                             #      并从仓库根目录查找全部 CMake 文件格式化
    python3 tools/format_all.py <dir|file>   # 只格式化指定目录或文件

说明:
    - clang-format / cmake-format 从 PATH 中查找（找不到时尝试 ~/.local/bin/），
      不随仓库分发可执行文件；安装方式:
        pip install clang-format cmake-format
    - C/C++ 格式配置固定使用 tools/.clang-format（--style=file:<路径> 显式指定）；
      CMake 格式配置固定使用 tools/cmake-format.json。
    - 排除第三方库（include/yy/3rd）与构建产物目录。
"""

import os
import shutil
import subprocess
import sys
import time

# 不格式化的目录（第三方库、构建产物、工具/文档等）
# 用前缀匹配：实际目录可能是 build-pc / build-android / build-qnx / build-win32
# 等带平台后缀的变体，必须全部排除，否则构建产物里成百上千的 CMake
# 生成文件会被逐个格式化，脚本表现为长时间无输出"卡住"。
EXCLUDED_DIRS = {
    ".git",
    "3rd",           # nlohmann/json 等第三方源码（libyytools/include/yy/3rd）
    "output",
    "dist",
    "backup",
    "tools",         # 本脚本所在目录
    "docs",
    ".vs",
}
EXCLUDED_DIR_PREFIXES = ("build",)

CPP_EXTENSIONS = {".h", ".hpp", ".cpp", ".cc", ".c"}
CMAKE_EXTENSIONS = {".cmake"}
CMAKE_FILENAMES = {"CMakeLists.txt"}
FORMAT_EXTENSIONS = CPP_EXTENSIONS | CMAKE_EXTENSIONS | CMAKE_FILENAMES


def _find_tool(name: str) -> str:
    exe = shutil.which(name)
    if exe:
        return exe
    fallback = os.path.expanduser("~/.local/bin/" + name)
    if os.access(fallback, os.X_OK):
        return fallback
    return ""


def find_tools() -> dict:
    tools = {"clang-format": _find_tool("clang-format")}
    tools["cmake-format"] = _find_tool("cmake-format")
    if not tools["clang-format"]:
        sys.exit(
            "ERROR: 未找到 clang-format。请先安装:\n"
            "  pip install --user clang-format    # 或\n"
            "  sudo apt install clang-format"
        )
    if not tools["cmake-format"]:
        print("WARNING: 未找到 cmake-format，跳过 CMake 文件格式化。", flush=True)
        print("         安装: pip install --user cmake-format", flush=True)
    return tools


def is_cmake_file(path: str) -> bool:
    name = os.path.basename(path)
    return (os.path.splitext(path)[1] in CMAKE_EXTENSIONS
            or name in CMAKE_FILENAMES)


def _is_excluded_dir(name: str) -> bool:
    if name in EXCLUDED_DIRS:
        return True
    return any(name.startswith(p) for p in EXCLUDED_DIR_PREFIXES)


def collect_files(root: str, kinds: str) -> list:
    """遍历目录收集目标文件。kinds: 'cpp' / 'cmake' / 'all'"""
    files = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if not _is_excluded_dir(d)]
        for name in filenames:
            ext = os.path.splitext(name)[1]
            if (ext in CPP_EXTENSIONS
                    and kinds in ("cpp", "all")):
                files.append(os.path.join(dirpath, name))
            elif (name in CMAKE_FILENAMES or ext in CMAKE_EXTENSIONS) \
                    and kinds in ("cmake", "all"):
                files.append(os.path.join(dirpath, name))
    return sorted(files)


def run_tool(exe: str, args: list, path: str) -> bool:
    try:
        result = subprocess.run(
            [exe] + args + [path],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=60,
        )
    except subprocess.TimeoutExpired:
        print("TIMEOUT (60s)! {} [{}]".format(
            os.path.basename(exe), path), flush=True)
        return False
    if result.returncode != 0:
        print("ERROR! {} [{}]: {}".format(
            os.path.basename(exe),
            path,
            result.stderr.decode(errors="replace").strip()), flush=True)
        return False
    return True


def format_file(tools: dict, path: str, repo_root: str) -> bool:
    if is_cmake_file(path):
        if not tools.get("cmake-format"):
            return True  # cmake-format 缺失时已警告过，跳过
        config = os.path.join(repo_root, "tools", "cmake-format.json")
        args = ["-i", "--config", config]
        exe = tools["cmake-format"]
    else:
        config = os.path.join(repo_root, "tools", ".clang-format")
        args = ["-i", "--style=file:" + config]
        exe = tools["clang-format"]
    return run_tool(exe, args, path)


def format_targets(tools: dict, cpp_targets: list, cmake_targets: list,
                   repo_root: str) -> int:
    started = time.monotonic()
    ok = 0
    failed = 0

    def run_batch(label: str, targets: list, kinds: str):
        nonlocal ok, failed
        count = 0
        for path in targets:
            if os.path.isdir(path):
                candidates = collect_files(path, kinds)
            else:
                candidates = [path]
            for f in candidates:
                rel = os.path.relpath(f, repo_root)
                i = ok + failed + 1
                print("[{}/{}] {} ... ".format(i, total, rel), end="", flush=True)
                t0 = time.monotonic()
                good = format_file(tools, f, repo_root)
                dt = time.monotonic() - t0
                if good:
                    ok += 1
                else:
                    failed += 1
                count += 1
                print("{} ({:.1f}s)".format("ok" if good else "FAIL", dt),
                      flush=True)

    # 先收集完整文件列表，才能在进度里显示总数（避免无输出"卡住"的观感）
    all_files = []
    for path in cpp_targets:
        all_files += collect_files(path, "cpp") if os.path.isdir(path) else [path]
    for path in cmake_targets:
        all_files += collect_files(path, "cmake") if os.path.isdir(path) else [path]
    total = len(all_files)
    print("待格式化文件数: {}（C/C++ 与 CMake 合计）".format(total), flush=True)

    run_batch("cpp", cpp_targets, "cpp")
    run_batch("cmake", cmake_targets, "cmake")

    print("##################")
    print("格式化完成: {} 成功, {} 失败, 总耗时 {:.1f}s".format(
        ok, failed, time.monotonic() - started), flush=True)
    print("##################")
    return failed


def main() -> int:
    tools = find_tools()
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for name, exe in tools.items():
        print("{:14}: {}".format(name, exe if exe else "（未安装）"), flush=True)
    print("仓库根目录   : " + repo_root, flush=True)

    args = sys.argv[1:]
    if args:
        cpp_targets, cmake_targets = [], []
        for t in args:
            path = t if os.path.isabs(t) else os.path.join(repo_root, t)
            if not os.path.exists(path):
                sys.exit("ERROR: 路径不存在: " + t)
            if is_cmake_file(path):
                cmake_targets.append(path)
            elif os.path.isdir(path) or os.path.splitext(path)[1] in CPP_EXTENSIONS:
                cpp_targets.append(path)
            else:
                print("skip（非源码文件）: " + path)
    else:
        # 默认: C/C++ 只处理 libyytools/；CMake 从仓库根目录查找全部文件
        cpp_targets = [os.path.join(repo_root, "libyytools")]
        cmake_targets = [repo_root]

    failed = format_targets(tools, cpp_targets, cmake_targets, repo_root)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
