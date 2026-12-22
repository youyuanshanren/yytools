set(YYTOOLS_SOURCES
    src/aes.cpp
    src/backtrace.cpp
    src/cmd_line.cpp
    src/crash_exit.cpp
    src/csv.cpp
    src/daemon.cpp
    src/datatime.cpp
    src/debug_log.cpp
    src/dynamic_thread_pool.cpp
    src/encoding.cpp
    src/exception.cpp
    src/fifo.cpp
    src/file.cpp
    src/file_cipher.cpp
    src/flag.cpp
    src/frame_pool.cpp
    src/fs.cpp
    src/fs_ext.cpp
    src/fs_watcher.cpp
    src/hash.cpp
    src/library_guard.cpp
    src/lock_file.cpp
    src/loop_task_queue.cpp
    src/mapped_file.cpp
    src/memory.cpp
    src/message_bus.cpp
    src/msg_queue.cpp
    src/os.cpp
    src/process.cpp
    src/save_file.cpp
    src/settings.cpp
    src/share_memory.cpp
    src/string.cpp
    src/sys_info.cpp
    src/task_thread_pool.cpp
    src/timer.cpp
    src/toml_settings.cpp
    src/url.cpp
    src/version.cpp
    # pugixml v1.16 实现体：唯一 TU include third_party/pugixml/pugixml.cpp，
    # 编入 yytools 一次，调用方经 yy/xml.h 只见声明头（编译负担不外泄）
    src/xml_impl.cpp)

# debug_log_save.cpp 依赖 std::filesystem，QNX libc++ 8 无 filesystem_error 的
# typeinfo（见 3rd/README.md），QNX 上改用空实现 stub 满足 debug_log.cpp 的链接。
# crash_exit.cpp 必须保留：share_memory.cpp 强依赖 CrashExit::getCrashExit()。
if(QNX OR CMAKE_SYSTEM_NAME STREQUAL "QNX")
    # _C2 前缀头修复与 CMAKE_CXX_EXTENSIONS 已在顶层 CMakeLists.txt 全局设置
    # （demo/catch_test 同样需要），此处仅保留源文件列表差异。
    list(APPEND YYTOOLS_SOURCES src/debug_log_save_stub.cpp)
else()
    list(APPEND YYTOOLS_SOURCES src/debug_log_save.cpp)
endif()

set(YYTOOLS_HEADERS
    include/yy/export.h
    include/yy/frame_pool.h
    include/yy/object_pool.h
    include/yy/ring_buffer.h
    include/yy/lockfree_queue.h
    include/yy/global_macro.h
    include/yy/loop_task_queue.h
    include/yy/message_bus.h
    include/yy/version.h
    include/yy/aes.h
    include/yy/backtrace.h
    include/yy/base64.h
    include/yy/bit_array.h
    include/yy/blocking_queue.h
    include/yy/cache.h
    include/yy/checksum.h
    include/yy/cmd_line.h
    include/yy/cbor.h
    include/yy/csv.h
    include/yy/daemon.h
    include/yy/datatime.h
    include/yy/debug_log.h
    include/yy/dtoa.h
    include/yy/standalone/debug_simple.h
    include/yy/encoding.h
    include/yy/enum_str.h
    include/yy/exception.h
    include/yy/fifo.h
    include/yy/file.h
    include/yy/file_cipher.h
    include/yy/flag.h
    include/yy/fs.h
    include/yy/fs_ext.h
    include/yy/fs_watcher.h
    include/yy/hash.h
    include/yy/hash_fast.h
    include/yy/json.h
    include/yy/library_guard.h
    include/yy/lock_file.h
    include/yy/mapped_file.h
    include/yy/memory.h
    include/yy/msg_queue.h
    include/yy/os.h
    include/yy/process.h
    include/yy/random.h
    include/yy/rate_limit.h
    include/yy/save_file.h
    include/yy/scope_guard.h
    include/yy/settings.h
    include/yy/share_memory.h
    include/yy/signal_slot.h
    include/yy/stop_watch.h
    include/yy/stream_buffer.h
    include/yy/string.h
    include/yy/sync.h
    include/yy/sys_info.h
    include/yy/task_thread_pool.h
    include/yy/timer.h
    include/yy/toml_settings.h
    include/yy/standalone/serialize.h
    include/yy/standalone/struct_out_str.h
    include/yy/tree.h
    include/yy/triple_buffer.h
    include/yy/url.h
    include/yy/uuid.h
    include/yy/xml.h
    include/yy/yypack_reflect.h
    include/yy/yypack_data_stream.h
    include/yy/yypack_struct_str.h
    include/yy/yypack_json.h
    include/yy/yypack_xml.h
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
    include/yy/double_buffer.h
    include/yy/dynamic_thread_pool.h)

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
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
           # nlohmann/json（MIT，v3.11.3，第三方许可证见
           # ../third_party/nlohmann/LICENSE.MIT），供 include/yy/json.h 使用
           $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../third_party/nlohmann>
           # pugixml（MIT，v1.16，许可证见 ../third_party/pugixml/LICENSE.md），
           # 供 include/yy/xml.h 使用：只包含声明（pugixml.hpp/pugiconfig.hpp），
           # 实现（pugixml.cpp）经 src/xml_impl.cpp 唯一编译进 yytools
           $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../third_party/pugixml>
           $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            # toml++（MIT，v3.4.0，第三方许可证见
            # ../third_party/tomlplusplus/LICENSE），仅 src/toml_settings.cpp
            # 内部包含，不外露到公共头
            ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/tomlplusplus)

target_compile_definitions(yytools PRIVATE
    # xms 三端都用 LOGI/LOGE（No_*_Output 关掉了 yytools 自带日志宏），
    # 不实例化 LogSaveCtrl 全局对象，--gc-sections 才能剔除整块日志落盘实现。
    YY_LOG_NO_FILE_SAVE
    # toml++ 走 no-exception 模式：parse 返回 parse_result（含错误状态），
    # 与本库"bool + err 出参"的非抛式风格一致；异常路径编译期即关闭。
    TOML_EXCEPTIONS=0
    # pugixml 同样走 no-exception 模式：解析失败经 xml_parse_result
    # 状态码返回（yy/xml.h 的 xmlParse 据此转 bool+err），对齐本库风格。
    PUGIXML_NO_EXCEPTIONS
)

# C++17 是硬基线；主目录新增头全部纯 C++17 实现。
# standalone/ 下的独立单文件头保留各自原有的多标准兼容逻辑。
target_compile_features(yytools PUBLIC cxx_std_17)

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
install(DIRECTORY include/yy DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
# json.h / xml.h 为纯头文件适配层，安装时需连带第三方单头文件/声明头，
# 消费端才能 include
install(DIRECTORY ../third_party/nlohmann/nlohmann
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ../third_party/pugixml/pugixml.hpp
        ../third_party/pugixml/pugiconfig.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
# 第三方许可文本随包分发：MIT（nlohmann/json、toml++、pugixml）与
# Apache-2.0（yypack/ 移植自 xpack）
install(FILES ../third_party/nlohmann/LICENSE.MIT
        ../third_party/tomlplusplus/LICENSE
        ../third_party/pugixml/LICENSE.md
        ../third_party/xpack/LICENSE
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
