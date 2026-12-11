# ======================================================================
# MinGW-w64 i686（32 位 Windows）交叉编译工具链
#
# 用途：在 Linux 上产出 Win10 x86 可用的 PE32 二进制，用于编译正确性验证。
#       编译器是 GCC 而非 MSVC，产物是原生 Windows 程序（不走兼容层），
#       但 MSVC 语义差异、Win32 运行期行为需另行校验。
#
# 依赖：sudo apt install g++-mingw-w64-i686
# 用法：cmake -S . -B build-win32 -G Ninja \
#            -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.toolchain.cmake \
#            -DBUILD_TESTS=ON -DBUILD_DEMO=ON
# ======================================================================

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)

# CMAKE_SYSTEM_NAME=Windows 时 CMake 自动置位 WIN32，
# 供代码里的 #if defined(_WIN32) / platform_compat.h 分支生效。
set(CMAKE_C_COMPILER   i686-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++)
set(CMAKE_RC_COMPILER  i686-w64-mingw32-windres)
set(CMAKE_AR           i686-w64-mingw32-ar)
set(CMAKE_RANLIB       i686-w64-mingw32-ranlib)

set(CMAKE_FIND_ROOT_PATH /usr/i686-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# 交叉环境下 try_compile 无法运行目标程序，改为只编译不链接
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 产物不依赖 libstdc++/libgcc/winpthread 的 DLL，可直接拷到 Win10 运行
set(CMAKE_EXE_LINKER_FLAGS_INIT    "-static -static-libgcc -static-libstdc++")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++")
