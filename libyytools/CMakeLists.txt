set(YYTOOLS_SOURCES
    cmd_line.cpp
    datatime.cpp
    debug_log.cpp
    exception.cpp
    fifo.cpp
    init.cpp
    loop_task_queue.cpp
    message_bus.cpp
    share_memory.cpp
    string.cpp
    task_thread_pool.cpp
    timer.cpp
    version.cpp
    crash_exit.cpp
    debug_log_save.cpp)

set(YYTOOLS_HEADERS
    include/yy/export.h
    include/yy/global_macro.h
    include/yy/loop_task_queue.h
    include/yy/message_bus.h
    include/yy/version.h
    include/yy/cmd_line.h
    include/yy/datatime.h
    include/yy/debug_log.h
    include/yy/debug_simple.h
    include/yy/exception.h
    include/yy/fifo.h
    include/yy/share_memory.h
    include/yy/signal_slot.h
    include/yy/string.h
    include/yy/task_thread_pool.h
    include/yy/timer.h
    include/yy/serialize.h
    include/yy/struct_out_str.h
    include/yy/tree.h
    include/yy/triple_buffer.h
    crash_exit.h
    debug_log_save.h)

add_library(yytools ${YYTOOLS_SOURCES} ${YYTOOLS_HEADERS})

target_include_directories(
    yytools
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
           $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(yytools PRIVATE YY_TOOLS_LIBRARY)

if(WIN32)
    target_compile_definitions(yytools PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(yytools PRIVATE ws2_32)
    if(MSVC)
        target_compile_options(yytools PRIVATE /Zc:preprocessor)
        target_compile_options(yytools PRIVATE /wd4251)
    endif()
endif()

if(UNIX)
    # Android bionic 把 pthread / rt 整合进了 libc，不能显式链接
    if(NOT ANDROID)
        target_link_libraries(yytools PRIVATE pthread rt)
    endif()
    target_compile_options(yytools PRIVATE -fvisibility=hidden)
endif()

include(GNUInstallDirs)
install(
    TARGETS yytools
    EXPORT yytoolsTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/yy DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES crash_exit.h debug_log_save.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/yy)
