# yytools — C++ 基础工具库（预编译包）

yytools 是跨平台 C++ 基础工具库（字符串/编码/日志/线程池/共享内存/消息总线等）。
本工程只集成**预编译产物**，源码仓库位于 `/mnt/hdd_data/05-git/yytools`。

## 目录结构

```
3rd/yytools/
├── include/yy/            工具库头文件（与库版本一致，见 MANIFEST.txt；含 yy/3rd 第三方头与许可）
├── lib/
│   ├── linux-x64/         libyytools.a + libyytools.so
│   ├── android-arm64/     libyytools.a + libyytools.so
│   └── qnx-aarch64/       libyytools.a + libyytools.so
├── cmake/yytools/         find_package(yytools) 配置
└── MANIFEST.txt           产物来源 commit 与 sha256（更新产物必须刷新）
```

## 使用

```cmake
find_package(yytools REQUIRED HINTS ${CMAKE_SOURCE_DIR}/3rd/yytools/cmake/yytools
             NO_CMAKE_FIND_ROOT_PATH)
# 默认静态链接 libyytools.a；动态链接打开选项：
#   set(YYTOOLS_USE_SHARED ON)   # find_package 之前
target_link_libraries(app PRIVATE yytools::yytools)
```

注意：`android-arm64/libyytools.so` 带 `DT_NEEDED libandroid.so`（share_memory 在
API≥26 直调 ASharedMemory_create），**vendor 分区进程无法加载**（namespace 隔离），
这类场景请用默认的静态链接；静态版经 --gc-sections 不产生该运行时依赖。

## 更新产物

在 yytools 源仓库运行 `scripts/package.sh --platform <平台>`，将 `dist/yytools/`
内容同步到本目录，MANIFEST.txt 会在打包时自动重写（commit / sha256）。
