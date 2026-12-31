set(YYTOOLS_SOURCES
    src/YAes.cpp
    src/YBacktrace.cpp
    src/YChunkedFile.cpp
    src/YCmdLine.cpp
    src/crash_exit.cpp
    src/YCsv.cpp
    src/YDaemon.cpp
    src/YDebugLog.cpp
    src/YDynamicThreadPool.cpp
    src/YEncoding.cpp
    src/YException.cpp
    src/YFifo.cpp
    src/YFile.cpp
    src/YFileCipher.cpp
    src/YFlag.cpp
    src/YFramePool.cpp
    src/YFs.cpp
    src/YFsExt.cpp
    src/YFileSystemWatcher.cpp
    src/YHash.cpp
    src/YLibraryGuard.cpp
    src/library_runtime.cpp
    src/YLockFile.cpp
    src/YLoopTaskQueue.cpp
    src/YMappedFile.cpp
    src/YMemory.cpp
    src/YMessageBus.cpp
    src/YMsgQueue.cpp
    src/YOs.cpp
    src/YProcess.cpp
    src/YReadWriteLock.cpp
    src/YSemaphore.cpp
    src/YSaveFile.cpp
    src/YSettings.cpp
    src/YShareMemory.cpp
    src/YString.cpp
    src/YSysInfo.cpp
    src/YTaskThreadPool.cpp
    src/YTimer.cpp
    src/YUrl.cpp
    src/YVersion.cpp
    src/YDateTime.cpp
    src/YLibrary.cpp
    src/YThread.cpp
    # pugixml v1.16 实现体：唯一 TU include yy/3rd/pugixml/pugixml.cpp，
    # 编入 yytools 一次，调用方经 yy/YXml.h 只见声明头（编译负担不外泄）
    src/xml_impl.cpp)

# debug_log_save.cpp 已重写为纯 POSIX/Win32 实现（不再依赖 std::filesystem），
# 三端（Linux/Android/QNX）统一使用正常落盘实现；debug_log_save_stub.cpp
# 仅作为无文件系统平台的降级备选保留，不再参与默认构建。
# crash_exit.cpp 提供正常退出外部清理回调表；内部工具类生命周期由
# library_runtime.cpp 与各类自身 RAII 管理，不再由 CrashExit 兜底。
list(APPEND YYTOOLS_SOURCES src/debug_log_save.cpp)

set(YYTOOLS_HEADERS
    include/yy/export.h
    include/yy/YFramePool.h
    include/yy/YObjectPool.h
    include/yy/YRingBuffer.h
    include/yy/YLockFreeQueue.h
    include/yy/global_macro.h
    include/yy/YLoopTaskQueue.h
    include/yy/YMessageBus.h
    include/yy/YVersion.h
    include/yy/YAes.h
    include/yy/YBacktrace.h
    include/yy/YBase64.h
    include/yy/YBitArray.h
    include/yy/YBlockingQueue.h
    include/yy/YCache.h
    include/yy/YChecksum.h
    include/yy/YChunkedFile.h
    include/yy/YCmdLine.h
    include/yy/YCbor.h
    include/yy/YCsv.h
    include/yy/YDaemon.h
    include/yy/YDebugLog.h
    include/yy/YDtoa.h
    include/yy/standalone/debug_simple.h
    include/yy/YEncoding.h
    include/yy/YEnumStr.h
    include/yy/YException.h
    include/yy/YFifo.h
    include/yy/YFile.h
    include/yy/YFileCipher.h
    include/yy/YFlag.h
    include/yy/YFs.h
    include/yy/YFsExt.h
    include/yy/YFileSystemWatcher.h
    include/yy/YHash.h
    include/yy/YHashFast.h
    include/yy/YJson.h
    include/yy/YLibraryGuard.h
    include/yy/YLockFile.h
    include/yy/YMappedFile.h
    include/yy/YMemory.h
    include/yy/YMsgQueue.h
    include/yy/YOs.h
    include/yy/YProcess.h
    include/yy/YRandom.h
    include/yy/YRateLimit.h
    include/yy/YReadWriteLock.h
    include/yy/YSaveFile.h
    include/yy/YScopeGuard.h
    include/yy/YSemaphore.h
    include/yy/YSettings.h
    include/yy/YShareMemory.h
    include/yy/YSignalSlot.h
    include/yy/YStopWatch.h
    include/yy/YStreamBuffer.h
    include/yy/YString.h
    include/yy/YSync.h
    include/yy/YSysInfo.h
    include/yy/YTaskThreadPool.h
    include/yy/YTimer.h
    include/yy/YToml.h
    include/yy/standalone/serialize.h
    include/yy/standalone/struct_out_str.h
    include/yy/YTree.h
    include/yy/YTripleBuffer.h
    include/yy/YUrl.h
    include/yy/YUuid.h
    include/yy/YBuffer.h
    include/yy/YByteArray.h
    include/yy/YDateTime.h
    include/yy/YEndian.h
    include/yy/YGeometry.h
    include/yy/YLibrary.h
    include/yy/YSharedDataPointer.h
    include/yy/YThread.h
    include/yy/YXml.h
    include/yy/yypack_reflect.h
    include/yy/yypack_data_stream.h
    include/yy/yypack_struct_str.h
    include/yy/yypack_json.h
    include/yy/yypack_xml.h
    include/yy/yypack_toml.h
    include/yy/yypack/yypack_config.h
    include/yy/yypack/yypack_traits.h
    include/yy/yypack/yypack_numeric.h
    include/yy/yypack/yypack_util.h
    include/yy/yypack/yypack_extend.h
    include/yy/yypack/yypack_expand.h
    include/yy/yypack/yypack_macro.h
    include/yy/yypack/yypack_encoder.h
    include/yy/yypack/yypack_decoder.h
    include/yy/yypack/yypack_json_encoder.h
    include/yy/yypack/yypack_json_decoder.h
    include/yy/yypack/yypack_json_pack.h
    include/yy/yypack/yypack_xml_encoder.h
    include/yy/yypack/yypack_xml_decoder.h
    include/yy/yypack/yypack_xml_pack.h
    include/yy/yypack/yypack_toml_encoder.h
    include/yy/yypack/yypack_toml_decoder.h
    include/yy/yypack/yypack_toml_pack.h
    include/yy/YDoubleBuffer.h
    include/yy/YDynamicThreadPool.h)

# 动态/静态双模式（YYTOOLS_BUILD_SHARED，默认静态）。两种模式目标名都是
# yytools，工程内 demo / catch_test 无需区分。
if(YYTOOLS_BUILD_SHARED)
    add_library(yytools SHARED ${YYTOOLS_SOURCES} ${YYTOOLS_HEADERS})
else()
    add_library(yytools STATIC ${YYTOOLS_SOURCES} ${YYTOOLS_HEADERS})
endif()
add_library(yy::yytools ALIAS yytools)

# YY_TOOLS_STATIC / YY_TOOLS_LIBRARY 的导出语义见 include/yy/export.h：
# - 静态库：YY_TOOLS_STATIC 必须带给所有消费方，YY_API 置空（MSVC 下若按
#   dllimport 声明会去找 __imp_ 符号，全部 LNK2019）。
# - 动态库：构建时 YY_TOOLS_LIBRARY 使 YY_API = dllexport；消费方不定义任何
#   宏，YY_API = dllimport（MSVC）/ visibility default（GNU）。
if(YYTOOLS_BUILD_SHARED)
    target_compile_definitions(yytools PRIVATE YY_TOOLS_LIBRARY)
else()
    target_compile_definitions(yytools PUBLIC YY_TOOLS_STATIC)
endif()

target_include_directories(
    yytools
    # 第三方头随公共头一起放在 include/yy/3rd/ 下（nlohmann/json、
    # pugixml、toml++），由公共头以 "yy/3rd/..." 路径包含；同一
    # include 目录同时服务构建期与安装后消费端，无需额外 include 路径
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
           $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(yytools PUBLIC
    # toml++ 走 no-exception 模式：parse 返回 parse_result（含错误状态），
    # 与本库"bool + err 出参"的非抛式风格一致；异常路径编译期即关闭。
    # 必须 PUBLIC：yypack_toml_decoder/encoder 公共头直接 include toml.hpp，
    # 消费方（测试 / demo / 外部工程）若按默认异常模式展开 toml.hpp，
    # parse_result 会退化为 table 别名，failed()/error()/table() 全部消失。
    TOML_EXCEPTIONS=0
    # pugixml 同样走 no-exception 模式：解析失败经 xml_parse_result
    # 状态码返回（yy/YXml.h 的 xmlParse 据此转 bool+err），对齐本库风格。
    # 同样 PUBLIC：YXml.h 是公共头，消费方 include 时需同语义。
    PUGIXML_NO_EXCEPTIONS
)

# 日志落盘默认启用（重写后的 debug_log_save.cpp 已不依赖 std::filesystem，
# QNX 也可正常落盘）；宿主工程若完全不需要文件日志（如 xms），可设
# YYTOOLS_LOG_NO_FILE_SAVE=ON 以剔除整块 LogSaveCtrl 实现。
option(YYTOOLS_LOG_NO_FILE_SAVE "Disable yytools built-in file log persistence" OFF)
if(YYTOOLS_LOG_NO_FILE_SAVE)
    target_compile_definitions(yytools PRIVATE YY_LOG_NO_FILE_SAVE)
endif()

# C++17 是硬基线；主目录新增头全部纯 C++17 实现。
# standalone/ 下的独立单文件头保留各自原有的多标准兼容逻辑。
target_compile_features(yytools PUBLIC cxx_std_17)

# ---- 版本与构建信息：git 短码 + __DATE__/__TIME__，每次构建刷新 ----
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/YyBuildInfo.cmake)
yy_add_build_info(yytools
    SOURCE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/..
    HEADER      yy/YVersion.h
    GEN_FILE    yytools_build_info.cpp
    LABEL       yytools
    NAMESPACE   yy
    VERSION     ${PROJECT_VERSION}
    LOG_HEADER  yy/YDebugLog.h
    LOG_MACRO   yyInfo)

# 未使用函数剔除：库自身按函数/数据分 section；--gc-sections 通过 INTERFACE
# 传给所有链接本库的目标（xms_service / xms_vlm 等），调用方无需额外配置。
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE)
    target_compile_options(yytools PRIVATE -ffunction-sections -fdata-sections)
    target_link_options(yytools INTERFACE -Wl,--gc-sections)
endif()

if(WIN32)
    target_compile_definitions(yytools PRIVATE _CRT_SECURE_NO_WARNINGS)
    # NOMINMAX / WIN32_LEAN_AND_MEAN 走 PUBLIC：公共头（debug_simple.h /
    # platform_compat.h）会拉进 windows.h，必须让调用方 TU 也是同样语义，
    # 否则 std::numeric_limits<int>::min() 之类会被 min/max 宏打断。
    target_compile_definitions(yytools PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    # bcrypt：random.h 的 secureRandomBytes 用 BCryptGenRandom（系统 CSPRNG）；
    # dbghelp：backtrace.cpp 的符号解析用 SymInitialize/SymFromAddr
    target_link_libraries(yytools PRIVATE ws2_32 bcrypt dbghelp)
    if(MSVC)
        # 源码是 UTF-8（无 BOM）注释：不加 /utf-8 时 MSVC 按系统代码页（936）
        # 解码，中文注释中的字节会吞掉换行，导致行号错位与语法解析崩坏。
        target_compile_options(yytools PRIVATE /utf-8)
        target_compile_options(yytools PRIVATE /Zc:preprocessor)
        target_compile_options(yytools PRIVATE /wd4251)
    endif()
endif()

if(UNIX)
    # Android bionic 把 pthread / rt 整合进了 libc，不能显式链接；
    # QNX 的 libc 已含 pthread，rt 亦不需要（且 QNX 无 librt）。
    if(NOT ANDROID AND NOT QNX AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX")
        target_link_libraries(yytools PUBLIC pthread rt)
    endif()
    if(QNX OR CMAKE_SYSTEM_NAME STREQUAL "QNX")
        # QNX 平台链接库：
        # - iconv：encoding.cpp 的 iconv_open/iconv/iconv_close（QNX 的
        #   iconv 在独立库 libiconv 中，glibc 则内置于 libc）；
        # - socket：share_memory.cpp 的 socket/bind/listen/accept/connect/
        #   sendmsg/recvmsg（QNX 的 BSD socket 在 libsocket，Linux 在 libc）。
        target_link_libraries(yytools PRIVATE iconv socket)
    endif()
    if(ANDROID)
        # share_memory.cpp 在 API>=26 直调 ASharedMemory_create/getSize
        # （<26 走 dlopen 兼容层）。动态库需要 DT_NEEDED libandroid.so；
        # 静态库经 --gc-sections 只保留被引用对象，不产生运行时依赖。
        target_link_libraries(yytools PRIVATE android)
    endif()
    # backtrace.cpp 用 dladdr 解析符号：QNX 的 libc 已内置 dladdr，其余
    # UNIX 平台需显式链接 libdl（glibc<2.34 / Android 旧 NDK）。
    if(NOT QNX AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX")
        target_link_libraries(yytools PRIVATE ${CMAKE_DL_LIBS})
    endif()
endif()

include(GNUInstallDirs)
install(
    TARGETS yytools
    EXPORT yytoolsTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# include/yy 为公共适配头，include/yy/3rd 为随包分发的第三方头
# （nlohmann/json、pugixml、toml++、xpack 许可）；3rd 位于 yy 下，
# 随 include/yy 整目录安装/拷贝，不会遗漏。
install(DIRECTORY include/yy DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
# 第三方许可文本随包分发：MIT（nlohmann/json、toml++、pugixml）与
# Apache-2.0（yypack/ 移植自 xpack）
install(FILES include/yy/3rd/nlohmann/LICENSE.MIT
        include/yy/3rd/tomlplusplus/LICENSE
        include/yy/3rd/pugixml/LICENSE.md
        include/yy/3rd/xpack/LICENSE
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/yytools)
install(FILES src/crash_exit.h src/debug_log_save.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/yy)

# ---- find_package(yytools) 支持 ----
# 生成 yytoolsConfig.cmake / yytoolsConfigVersion.cmake 并连同
# yytoolsTargets.cmake（install(EXPORT)）安装到 <prefix>/<libdir>/cmake/yytools/，
# 第三方工程 find_package(yytools CONFIG REQUIRED) 即可拿到 yy::yytools 导入目标。
include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/yytoolsConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/yytoolsConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/yytools)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/yytoolsConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(
    EXPORT yytoolsTargets
    NAMESPACE yy::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/yytools)
install(
    FILES "${CMAKE_CURRENT_BINARY_DIR}/yytoolsConfig.cmake"
          "${CMAKE_CURRENT_BINARY_DIR}/yytoolsConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/yytools)
