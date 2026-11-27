# yytools — C++ 基础工具库（预编译包）

yytools 是跨平台 C++ 基础工具库（字符串/编码/日志/线程池/共享内存/消息总线等）。
本工程只集成**预编译产物**，源码仓库位于 `/mnt/hdd_data/05-git/yytools`。

## 目录结构

```
3rd/yytools/
├── include/yy/            工具库头文件（与库版本一致，见 MANIFEST.txt）
├── lib/
│   ├── linux-x64/         libyytools.a
│   ├── android-arm64/     libyytools.a
│   └── qnx-aarch64/       libyytools.a
├── cmake/yytools/         find_package(yytools) 配置
└── MANIFEST.txt           产物来源 commit 与 sha256（更新产物必须刷新）
```

## 使用

```cmake
find_package(yytools REQUIRED HINTS ${CMAKE_SOURCE_DIR}/3rd/yytools/cmake/yytools
             NO_CMAKE_FIND_ROOT_PATH)
target_link_libraries(app PRIVATE yytools::yytools)
```

## 更新产物

在 yytools 源仓库运行 `scripts/package.sh --platform <平台>`，将 `dist/yytools/`
内容同步到本目录，MANIFEST.txt 会在打包时自动重写（commit / sha256）。
