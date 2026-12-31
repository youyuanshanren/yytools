# yytools

A cross-platform (Windows / Linux / Android / QNX) C++17 foundational utility library that wraps commonly used small features (logging, command-line parsing, strings, date/time, thread pool, loop task queue, timers, shared memory, FIFO, serialization, tree, lock-free triple buffer, in-process message bus, structured printing, version comparison, exception handling, etc.) into directly reusable modules.

[English](README.en.md) | [中文](README.md)

#### Motivation

`QtCore` is an excellent library with well-wrapped classes that are convenient to use, but it usually cannot be used directly in many places — its Qt runtime / moc / event-loop dependencies make it hard to drop into embedded, QNX, Android NDK, or Qt-free projects, or into modules that only need a small subset of its features. `coost` (a lightweight Boost-style utility library) is a similar reference.

This repository takes its interface style from `QtCore` and `coost`, and combines it with the features that are actually used frequently in our own projects but hard to land with existing libraries (cross-platform shared memory, named pipes, lock-free triple buffer, in-process message bus, signal-slot, etc.), into a **dependency-free, standalone-compilable, directly embeddable** foundational utility library.

#### Features

- **Cross-platform**: same API, Windows and Linux/Android automatically switch underlying implementations (shared memory, FIFO, thread ID, process path, file watching, etc.).
- **C++17 baseline**: whole project unified on C++17 (QNX 7.1 libc++8 / Android NDK / MSVC all compilable); new main-directory `yypack_*` headers are pure C++17, while multi-standard standalone single-file headers are collected under `standalone/`.
- **Only 2 third-party components**: nlohmann/json (MIT, single header, bundled) + xpack (Apache-2.0, single header, ported and renamed to `yypack/`); encryption (AES), hashing, CSV, cache, rate limiting all self-developed.
- **No std::filesystem dependency**: filesystem capabilities based on POSIX / WinAPI native APIs, for QNX libc++8 compatibility.
- **Pimpl style**: stable headers, binary compatible; public interface decoupled from implementation.
- **Async logging + file rotation**: independent log thread, supports rotation by size/date/sequence, console colored output.
- **Thread-safe**: thread pool, timers, shared memory, FIFO, token bucket rate limiter all consider concurrency.
- **Lock-free triple buffer**: for "writer thread high-frequency update, reader thread on-demand take latest" scenarios (rendering/capture).
- **In-process message bus**: single master object topic routing, zero-copy fanout, per-subscriber serial FIFO, reentrant callbacks, worker thread pool reuses `TaskThreadPool`.
- **Signal-slot**: pure header implementation (C++17+), supports Direct / Queued / BlockingQueued / Auto, reuses `TaskThreadPool` dispatch, `Receiver` destructor auto-disconnects.
- **Serialization**: header implementation, auto-detects C++03 / C++14 / C++17 / C++20.

---

## File Structure

```
yytools/
├── CMakeLists.txt              # Top-level CMake: build options, subdirectories
├── README.md                   # This file
├── .clang-format               # Code style config
├── .gitignore
│
├── libyytools/                 # Core library
│   ├── CMakeLists.txt          # Library build config
│   ├── include/yy/             # Public headers (public API)
│   │   ├── aes.h               # AES-128/192/256 self-developed + CTR/CFB streaming modes
│   │   ├── backtrace.h         # Call stack backtrace (crash site location)
│   │   ├── base64.h            # Base64 / Base64url / Base32 encode/decode (RFC 4648)
│   │   ├── bit_array.h         # Bitmap / bit flag set
│   │   ├── blocking_queue.h    # Blocking queue (producer-consumer)
│   │   ├── cache.h             # LRU cache + TTL cache (pure header template)
│   │   ├── checksum.h          # Checksum algorithms (CRC etc.)
│   │   ├── cmd_line.h          # Command-line argument parsing
│   │   ├── csv.h               # CSV read/write (quoting/escaping/newlines in fields)
│   │   ├── daemon.h            # Daemonization (double-fork + pidfile)
│   │   ├── yypack_fields.h    # Shared backend for the serialization macro families
│   │   ├── yypack_reflect.h   # Struct member reflection (internal header, not user-facing)
│   │   ├── yypack_data_stream.h # Binary data stream (QDataStream style: streaming + byte order + version)
│   │   ├── yypack_struct_str.h # Struct -> readable string (C++17, YY_STRUCT_STR / yy::structToStr)
│   │   ├── yypack_text.h      # TEXT family: struct -> string (YY_PACK_TEXT / yy::text::toString)
│   │   ├── yypack_print.h     # PRINT family: operator<< overload (YY_PACK_PRINT)
│   │   ├── yypack_buffer.h    # BUFFER family: binary rw in a caller-provided buffer
│   │   ├── yypack_stream.h    # STREAM family: streaming binary serialization (YY_PACK_STREAM)
│   │   ├── yypack_json.h      # JSON codec entry (YY_PACK_JSON + yypack::json_pack)
│   │   ├── yypack/            # Internal yypack implementation headers (not directly included; ported from xpack, Apache-2.0)
│   │   ├── standalone/        # Standalone single-file headers (multi-C++ standard compatible)
│   │   │   ├── debug_simple.h
│   │   │   ├── serialize.h
│   │   │   └── struct_out_str.h
│   │   ├── datatime.h          # Date/time / timestamp
│   │   ├── debug_log.h         # Tiered logging (console + file)
│   │   ├── double_buffer.h     # Double buffer (lossless hand-off; complements triple_buffer.h)
│   │   ├── encoding.h          # Encoding detection and conversion (GBK/UTF-8/UTF-16/Latin1)
│   │   ├── enum_str.h          # Enum <-> string bidirectional mapping (macro registration, pure header)
│   │   ├── exception.h         # Exception classification and unified handling
│   │   ├── export.h            # Export macro (YY_API)
│   │   ├── fifo.h              # Named pipe (FIFO) read/write
│   │   ├── file.h              # File object / FileInfo (QFile / QFileInfo style)
│   │   ├── file_cipher.h       # Whole-file streaming encrypt/decrypt (AES-CTR + SHA256 checksum)
│   │   ├── flag.h              # Startup-flag macros (DEF_bool/int32/... + FLG_xxx, default declared once)
│   │   ├── frame_pool.h        # Frame slot pool + intrusive count handle (fixed-size frame reuse for MessageBus)
│   │   ├── fs.h                # Filesystem (file/dir/path/temp file/permissions)
│   │   ├── fs_ext.h            # Filesystem extensions (recursive traversal/glob/dir copy)
│   │   ├── fs_watcher.h        # Filesystem watching (inotify / ReadDirectoryChangesW)
│   │   ├── global_macro.h      # Common macros (type conversion, Pimpl macro, disable copy, etc.)
│   │   ├── hash.h              # MD5 / SHA1 / SHA256 (streaming)
│   │   ├── hash_fast.h         # xxHash32/64, MurmurHash3 (non-cryptographic, pure header)
│   │   ├── json.h              # nlohmann/json adapter layer (exception wrapping)
│   │   ├── library_guard.h     # Library lifecycle guard (RAII: construct init / destruct ordered release)
│   │   ├── lock_file.h         # Cross-process file lock (PID + heartbeat, stale lock preemption)
│   │   ├── loop_task_queue.h   # Loop task queue (resident periodic tasks)
│   │   ├── mapped_file.h       # Memory-mapped file mmap (RAII)
│   │   ├── memory.h            # Memory allocator + STL allocator wrapper
│   │   ├── message_bus.h       # In-process message bus (topic routing + async callbacks)
│   │   ├── os.h                # System info + process liveness / process list
│   │   ├── platform_compat.h   # Platform compatibility macros
│   │   ├── process.h           # Subprocess launch / output capture / timeout / env vars / detached session
│   │   ├── random.h            # Random numbers (seedable, thread-safe)
│   │   ├── rate_limit.h        # Token bucket rate limiter (pure header template)
│   │   ├── save_file.h         # Atomic file write (temp file + rename)
│   │   ├── scope_guard.h       # Scope guard / defer
│   │   ├── settings.h          # INI config read/write (QSettings style)
│   │   ├── share_memory.h      # Shared memory (POSIX / SysV / anonymous / DMA / fd passing)
│   │   ├── signal_slot.h       # Signal-slot (Direct / Queued / BlockingQueued / Auto)
│   │   ├── stop_watch.h        # Timer (RAII scope timing)
│   │   ├── stream_buffer.h     # Stream buffer (fixed slots + dual-watermark producer/consumer)
│   │   ├── string.h            # String utilities (split, path, escape, etc.)
│   │   ├── sync.h              # ReadWriteLock / counting Semaphore
│   │   ├── sys_info.h          # Memory info / disk space / standard path location / platform identity SysInfo
│   │   ├── task_thread_pool.h  # Task thread pool
│   │   ├── timer.h             # Queue timer (one-shot / periodic)
│   │   ├── tree.h              # N-ary tree (iterator traversal)
│   │   ├── triple_buffer.h     # Lock-free triple buffer (read/write separation)
│   │   ├── url.h               # URL parsing and encoding
│   │   ├── uuid.h              # UUID v4 generation
│   │   └── version.h           # Version comparison
│   │   ├── 3rd/                # Third-party headers and license notices (installed/copied with include/yy)
│   │   │   ├── nlohmann/       # nlohmann/json (MIT)
│   │   │   │   ├── LICENSE.MIT
│   │   │   │   └── nlohmann/json.hpp
│   │   │   └── xpack/          # xpack (Apache-2.0): license text only, source ported into include/yy/yypack/
│   │   │       └── LICENSE
│   │
│   ├── src/                    # Library implementation (all .cpp + internal private .h)
│   │   ├── aes.cpp
│   │   ├── backtrace.cpp
│   │   ├── cmd_line.cpp
│   │   ├── crash_exit.cpp/h    # Cleanup callbacks on crash / normal exit (signal + atexit)
│   │   ├── csv.cpp
│   │   ├── daemon.cpp
│   │   ├── datatime.cpp
│   │   ├── debug_log.cpp
│   │   ├── debug_log_save.cpp/h       # Log file persistence + rotation implementation
│   │   ├── debug_log_save_stub.cpp    # QNX empty implementation (no std::filesystem)
│   │   ├── encoding.cpp
│   │   ├── exception.cpp
│   │   ├── fifo.cpp
│   │   ├── file.cpp
│   │   ├── file_cipher.cpp
│   │   ├── flag.cpp
│   │   ├── frame_pool.cpp
│   │   ├── fs.cpp
│   │   ├── fs_ext.cpp
│   │   ├── fs_watcher.cpp
│   │   ├── hash.cpp
│   │   ├── library_guard.cpp
│   │   ├── lock_file.cpp
│   │   ├── loop_task_queue.cpp
│   │   ├── mapped_file.cpp
│   │   ├── memory.cpp
│   │   ├── message_bus.cpp
│   │   ├── os.cpp
│   │   ├── process.cpp
│   │   ├── save_file.cpp
│   │   ├── settings.cpp
│   │   ├── share_memory.cpp
│   │   ├── string.cpp
│   │   ├── sys_info.cpp
│   │   ├── task_thread_pool.cpp
│   │   ├── timer.cpp
│   │   ├── url.cpp
│   │   └── version.cpp
│   └── platform/qnx/qnx_gpp_fix.h     # QNX <yvals.h> _C2 macro conflict fix
│
├── catch_test/                 # Unit tests (Catch2, single header, slow compile)
│   ├── catch/catch.hpp         # Catch2 single header
│   ├── CMakeLists.txt          # Auto-generates an executable for each test_*.cpp
│   └── test_*.cpp
│
├── demo/                       # Demo programs (each demo_*.cpp is an executable)
│   ├── CMakeLists.txt          # file(GLOB) auto-includes all demo_*.cpp
│   ├── demo_aes.cpp
│   ├── demo_backtrace.cpp
│   ├── demo_cache.cpp
│   ├── demo_cmd_line.cpp
│   ├── demo_csv.cpp
│   ├── demo_daemon.cpp
│   ├── demo_data_stream.cpp
│   ├── demo_datatime.cpp
│   ├── demo_debug_log.cpp
│   ├── demo_double_buffer.cpp
│   ├── demo_encoding.cpp
│   ├── demo_enum_str.cpp
│   ├── demo_escape.cpp
│   ├── demo_exception.cpp
│   ├── demo_file.cpp
│   ├── demo_flag.cpp
│   ├── demo_fs.cpp
│   ├── demo_fs_ext.cpp
│   ├── demo_fs_watcher.cpp
│   ├── demo_hash_base64.cpp
│   ├── demo_hash_fast.cpp
│   ├── demo_json.cpp
│   ├── demo_loop_task_queue.cpp
│   ├── demo_mapped_file.cpp
│   ├── demo_memory.cpp
│   ├── demo_message_bus.cpp
│   ├── demo_platform_info.cpp
│   ├── demo_process.cpp
│   ├── demo_rate_limit.cpp
│   ├── demo_settings.cpp
│   ├── demo_share_memory.cpp
│   ├── demo_signal_slot.cpp
│   ├── demo_small_tools.cpp
│   ├── demo_stream_buffer.cpp
│   ├── demo_string.cpp
│   ├── demo_standalone_struct_out_str.cpp
│   ├── demo_sync.cpp
│   ├── demo_sys_info.cpp
│   ├── demo_task_thread_pool.cpp
│   ├── demo_timer.cpp
│   ├── demo_tree.cpp
│   ├── demo_triple_buffer.cpp
│   ├── demo_url.cpp
│   ├── demo_standalone_serialize.cpp
│   ├── demo_yypack_all.cpp
│   └── demo_yypack_all.cpp
│
├── docs/                       # Module ledgers, usage guide and API docs
│   ├── yytools已实现模块.md      # Implemented capability ledger (module/header/demo/unit test/platform limits)
│   ├── yytools待实现模块.md      # Pending capability pool (by priority, moved to above when implemented)
│   ├── yypack宏使用指南.md       # Complete usage guide for yypack macro families
│   └── doxygen/                 # Doxygen documentation generation
│       ├── Doxyfile             # Doxygen configuration file
│       └── generate_docs.cmake  # CMake script: find Doxygen → configure → generate
│
├── tools/                      # Helper scripts
│   ├── format_all.py           # Batch clang-format
│   ├── search_chinese_literal.py
│   ├── clang-format.exe
│   ├── cmake-format.exe / .json
│   └── .clang-format
```

---

## Feature Design

### 1. Command-line Parsing `yy::CmdLineParser` + Startup Flags `yy::flag` (`cmd_line.h` / `flag.h`)

**Low-level parser `yy::CmdLineParser`** turns argv into a `key=value` map:

- `-k=v` / `--k=v` / `-k v` / `--k v`; `-` and `--` are equivalent
- Bool switches can be bare (`--debug`) or given a value (`--debug=false` / `--debug 0`)
- Everything after `--` becomes positional; negative numbers such as `-8` are positional
- Values may contain `=` (`--expr=a=b`); `--key=` yields an empty string
- `has/find/size/str/cmdLine/getArg/args/flags`; `operator[]` returns an empty string for missing keys with **no side effect**
- Construct from `argc/argv`, a string list, or a single string (first token is the program name)
- `getSysCmdline()`: system command line from `/proc/<pid>/cmdline` (Linux) or `CommandLineToArgvW` (Windows)

**Startup flag layer `yy::flag`**: coost-style declarative macros; the default value and help text are written once:

```cpp
DEF_bool( verbose, false, "verbose logging" );
DEF_int32( port, 8080, "listen port" );
DEF_string( cfg, "app.conf", "config file" );

int main( int argc, const char** argv )
{
    std::string err;
    if ( !yy::flag::parse( argc, argv, &err ) ) { std::cerr << err; return 1; }
    std::cout << FLG_port << FLG_cfg << FLG_verbose << std::endl;
}
```

`yy::flag::helpText()` renders usage/defaults/help; parse failures return false + err instead of exiting the process (easy to unit-test). Deliberately excluded: config-file overrides, subcommands, env binding, aliases and unit suffixes.

### 2. Date/Time `yy::datatime` (`datatime.h`)

- `getTimestamp(time_point, type)`: format to seconds / milliseconds / microseconds
- `getCurrentTimestamp(format)`: custom `strftime` format
- `getMilliSecondsCount()`, `getCurrentTimeMinuteCount()`: monotonic / calendar time counts
- `setSystemTime(...)`: set system time (Linux requires root)
- `getWriteReadTimeSecondCount(path)`: get file modification time

### 3. Tiered Logging `yy::MessageLogger` / `MessageLoggerCtrl` (`debug_log.h`)

- 9 levels: `Fatal / Critica / Error / Warning / Notice / Info / Debug / Trace`
- Output targets: console (ANSI color), file, user callback (combinable)
- Async write: default handled by independent worker thread; `setSyncType()` switches to synchronous
- File rotation: four naming strategies (fixed / sequence / date / datetime); max file size and max file count supported
- Crash protection: registers `SIGTERM / SIGSEGV / SIGABRT` signals, flushes before exit
- Macros: `yyFatal / yyCritica / yyError / yyWarning / yyNotice / yyInfo / yyDebug / yyTrace`, auto-injects filename, line number, function name

### 4. Lightweight Debug Print `standalone/debug_simple.h`

No file write, console only, suitable for temporary debugging.

### 5. Exception Handling `yy::exception` (`exception.h`)

- Unified catch: `processCatchException()` classifies and prints `std::logic_error / runtime_error / system_error / bad_alloc` etc.
- Cross-compiler: MSVC / GCC / Clang exception info all correctly output

### 6. Task Thread Pool `yy::TaskThreadPool` (`task_thread_pool.h`)

- `pushBack / pushFront`: enqueue tasks
- `startRun(n)`: start n worker threads
- `tryStop()`: request stop (no wait)
- `waitStop()`: request stop and join
- `clearTask()`: clear task queue
- `getDefaultQueue()`: global default single-thread pool (for internal use by logging, timers, etc.)
- Lifecycle: the default pool is owned by the library runtime instead of intentionally leaked. After workers stop and join, `pushBack` returns `false` and `pushFront` enqueues nothing (`commit` keeps its synchronous stopped-pool behavior); `startRun()` resets stop flags on restart. `yy::LibraryGuard` reference-counts shutdown, and the unified `atexit` coordinator releases the pool object on normal process exit (see §20).

### 7. Queue Timer `yy::QueueTimer` (`timer.h`)

- One-shot / periodic modes
- Bindable callback `TimerTask`
- Internally managed by `TimerSystem` singleton, multi-map sorted by time
- `laterWorkOnce(task, ms)`: static convenience method, auto-released after one execution

### 8. Shared Memory (referencing zmw/zshm multi-platform shm design)

- `PosixShareMemory`: named segment based on `shm_open + mmap` (Linux/QNX; Android has no shm_open). Attacher only unmaps, never unlinks (only creator deletes name); attacher uses actual segment size, only allows growth, never shrink
- `SysvShareMemory`: based on `shmget + shmat` (Linux/Android) or `CreateFileMapping` (Windows, named by key derivation)
- `AnonymousShareMemory`: anonymous segment — Linux `memfd_create`, Android `ASharedMemory_create` (API < 26 auto dlopen compat), QNX `shm_open` then immediately `shm_unlink`, Windows unnamed file mapping; segment reclaimed by kernel when last fd/mapping closes; cross-process via `getFd()` + `initFromFd()` with fd passing
- `DmaShareMemory`: DMA segment — Linux/Android allocates dmabuf from dma-heap (default `/dev/dma_heap/system`, dmabuf fd directly usable by Vulkan/EGL/V4L2/DSP zero-copy), QNX typed memory (`init(size, "/dev/mem/ram/contig-4M")`, `posix_typed_mem_open + MAP_PHYS` physically contiguous memory, peers mmap the same path independently, no fd passing needed), `initFromFd()` takes over externally exported fd (gralloc/AHardwareBuffer/V4L2); Windows not supported
- `ShmFdTransfer`: cross-process fd passing (AF_UNIX + SCM_RIGHTS), for anonymous / DMA segments without global names; address `"@name"` is abstract socket, `"/path/sock"` is filesystem socket
- Caller-owned RAII lifecycle: destructor and explicit `release()` clean only this instance and **do not register `CrashExit` callbacks**. On forced kill/crash, the OS reclaims mappings and fds; persistent POSIX names / SysV segment entries follow the caller's own business cleanup policy.

### 9. Named Pipes `CFifoWrite / CFifoRead` (`fifo.h`)

- Linux: POSIX FIFO (`mkfifo + open`)
- Windows: named pipes (`CreateNamedPipe / CreateFile`)
- Reader polls on independent thread, writer non-blocking
- Sends `@exit` marker on destruction

### 10. String Utilities `yy::string` (`string.h`)

- `stringSplit` / `stringSplitChar`: split by delimiter
- `getFileBaseName`: extract filename from path
- `getSelfProcessName`: get current process executable name (Windows `GetModuleFileName` / Linux `/proc/self/exe`)
- `htmlEscape` / `htmlUnescape`, `xmlEscape` / `xmlUnescape`: injection escaping and unescaping (XML drops illegal control chars in 1.0, numeric entity decoding discards illegal chars entirely)
- `shellQuote`: POSIX single-quote wrapping (internal `'` written as `'\''`, empty string outputs `''`); `shellEscape(str, ShellFlavor::Windows)`: cmd.exe double-quote wrapping, `"` → `\"`, `%` → `%%`
- Escaping only handles injection semantics, distinct from `encoding.h`'s "charset transcoding", not interchangeable

### 11. Struct Serialization Macro Families (one macro per purpose)

Struct serialization capabilities are split **by purpose** into families. Each family has its own macro, and a single macro call per struct is enough for that purpose. Family metadata is independent, so modifiers never leak across families.

| Family | Base macro | MEMBER macro | Purpose | Header |
|---|---|---|---|---|
| JSON | `YY_PACK_JSON` | — | JSON codec (XML / YAML to follow) | `yy/yypack_json.h` |
| TEXT | `YY_PACK_TEXT` | `YY_PACK_TEXT_MEMBER` | struct -> string (for code generators) | `yy/yypack_text.h` |
| PRINT | `YY_PACK_PRINT` | `YY_PACK_PRINT_MEMBER` | `operator<<` overload, `std::cout << obj` | `yy/yypack_print.h` |
| BUFFER | `YY_PACK_BUFFER` | `YY_PACK_BUFFER_MEMBER` | binary write / parse in a caller-provided buffer | `yy/yypack_buffer.h` |
| STREAM | `YY_PACK_STREAM` | `YY_PACK_STREAM_MEMBER` | streaming binary serialization (file-friendly) | `yy/yypack_stream.h` |

Every non-JSON family offers **two mutually exclusive** macros that generate exactly the same traits (a type may use only one of them):

```cpp
// Base macro: plain members, written bare
YY_PACK_PRINT( DeviceConfig, id, name, channels );

// MEMBER macro: needed for per-member customization, must list every member
YY_PACK_PRINT_MEMBER( DeviceConfig,
                      C( fmtPrice, price ),      // customized members go to C
                      O( id, name, channels ) ); // the rest go to O
```

```cpp
#include "yy/yypack_json.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};

// One declaration: JSON codec (no YY_PACK_REFLECT needed)
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),       // omit empty string
              M(serial),            // throw if missing on decode
              X(F(SL), channels) ); // single-line array in pretty output

DeviceConfig cfg { 1, "cam0", "SN-ABC", { 1, 2, 3 } };
std::string text = yypack::json_pack::encode( cfg, 4, ' ' ); // 4-space pretty

DeviceConfig out;
std::string  err;
bool ok = yypack::json_pack::decode( text, out, &err );      // non-throwing: false + err
```

- **Group syntax is family-specific**: JSON's `O / M / X / A / AF / I / B / C / E` groups and `OE / EN / M / SL` flags apply **only to the JSON family**; the MEMBER macros of TEXT / PRINT / BUFFER / STREAM only accept `O(...)` and `C(...)`;
- **Third-party container extension**: `yy/yypack_fields.h` provides `YY_PACK_AS_SEQUENCE` / `YY_PACK_AS_ASSOC` / `YY_PACK_AS_TEXT` / `YY_PACK_AS_BYTES`, which plug Qt's `QList` / `QMap` / `QString` / `QByteArray` and similar class-like containers into serialization (yytools itself does not depend on Qt; the macros only generate trait specializations);
- **per-member customization in every family**: TEXT / PRINT use `C( func, member )` (`std::string func(const MemberType&, const char*)`); BUFFER / STREAM use `C( encFunc, decFunc, member )` (`bool func(yy::DataStream&, ...)`);
- JSON supports `O / M / X / A / AF / I / B / C / E` groups and `OE / M / EN / SL` flags; third-party structs (e.g. `timeval`) work the same way;
- convenience API: `yypack::json_pack::encode(val, indentCount = -1, indentChar = ' ')`, `decode(text, val, &err)`, `decode_file(file, val, &err)`;
- macros must be invoked in the **global namespace**; nested structs need their own macro declaration; up to 30 members per family;
- **full usage guide: [`docs/yypack宏使用指南.md`](docs/yypack宏使用指南.md)**;
- standalone object serialization remains in `standalone/serialize.h` (original `serialize.h`, C++03~C++20 single-file).

### 12. Struct Printing (`yypack_struct_str.h`)

Pure C++17, driven by `YY_PACK_STRUCT_STR`:

```cpp
#include "yy/yypack_struct_str.h"

struct Person { int id; std::string name; float score; };
YY_PACK_STRUCT_STR( Person, id, name, score );

Person p { 1, "John Doe", 95.5F };
std::string txt;
YY_STRUCT_STR( p, txt );                       // same as yy::structToStr(p, "p")
std::string txt2 = yy::structToStr( p, "p" );
```

- Supports nested structs, struct arrays, C arrays and third-party structs; scalar floats use 4 decimals, char prints as integer;
- standalone version remains in `standalone/struct_out_str.h` (original C++20 full output, C++17 no-op).

### 13. N-ary Tree `TreeNode<Key, Value>` (`tree.h`)

- `shared_ptr` node management
- Pre-order traversal iterator, directly `for (auto node : *root)`

### 14. Lock-Free Triple Buffer `TripleBuffer<T>` (`triple_buffer.h`)

- Three pre-allocated buffers: write buffer / idle buffer / read buffer
- Read/write switching via `atomic` pointer exchange, zero lock contention
- Suitable for "writer thread high-frequency update, reader thread on-demand take latest" scenarios

### 15. Version Comparison `yy::Version` (`version.h`)

- Supports `major.minor.patch.build` four-segment version
- Overloads `< > ==`, convenient for comparison

### 16. Exit Cleanup Callbacks (`CrashExit`) and Internal Release (`crash_exit.h` / `YLibraryGuard.h`)

- `CrashExit` is a **normal-exit external cleanup callback registry** owned with normal static lifetime. It never leaks a heap instance and does not own internal yytools objects or objects allocated by callers with `new`.
- `regeditSigalWork(handle, task)` keeps its legacy name but now registers callbacks for the **normal `atexit` path only**; duplicate `handle` registration is ignored. Callbacks execute once in true registration order, and removing a callback from inside a callback does not deadlock. Built-in logging and shared memory no longer use it.
- On normal exit (`main` return or `exit`), a single library-registered `atexit` coordinator runs: external cleanup callbacks → stop and join timers → stop and reap default pool workers → drain and join the log worker and release file-log and smart-pointer snapshots. Objects are still alive while these callbacks run.
- **Abnormal signals never run the `ExitTask` table or release caller-owned objects.** The built-in signal handler prints best-effort diagnostics, explicitly calls `yy::releaseInternalResources(SignalHandler)`, and terminates with `_Exit` instead of `exit()` (which would run full global destructors). Applications using their own signal handlers must explicitly call the same function:

```cpp
#include <cstdlib>
#include "yy/YLibraryGuard.h"

void mySignalHandler( int sig )
{
    // Only manages internal yytools runtime state; no user callbacks or objects.
    yy::releaseInternalResources( yy::InternalReleaseMode::SignalHandler );
    std::_Exit( 128 + sig );  // The OS reclaims remaining memory, fds, and mappings
}
```

- `SignalHandler` mode uses only lock-free atomic state transitions—no mutex locks, `join`, or `delete`. If the process survives and later reaches normal cleanup, `releaseInternalResources(Normal)` performs the actual wake-up, `join`, and physical release exactly once.

### 17. In-Process Message Bus `yy::MessageBus` (`message_bus.h`)

Design references nng / nanomsg / zenoh: caller only faces one `MessageBus` master object, subscribe with write callback, handle destructor auto-unsubscribes.

```cpp
#include "yy/message_bus.h"

yy::MessageBus::Options opts;
opts.workers = 2;                       // Worker thread count (reuses TaskThreadPool)
yy::MessageBus bus( opts );             // Master object, can create multiple, mutually isolated

// Subscribe: callback runs async on worker thread, handle destructor / reset() unsubscribes
auto sub = bus.subscribe<int>( "sensor", []( std::shared_ptr<const int> v ) {
    // process *v ...
} );

bus.emplace<int>( "sensor", 42 );       // In-place construct and publish
bus.publish( "sensor", std::make_shared<const int>( 43 ) );  // Zero-copy publish

bus.unsubscribe( sub );                 // Unsubscribe single (equivalent to sub.reset())
bus.unsubscribe( "sensor" );            // Batch unsubscribe by topic, returns count

bus.close();                            // Drain in-flight tasks then stop (destructor auto-calls)
```

Core guarantees:

- **Thread-safe, reentrant**: all public APIs callable from any thread, callbacks can re-publish, re-subscribe, unsubscribe
- **Per-subscriber serial FIFO**: callbacks of the same subscriber execute serially in publish order (strand); different subscribers can run in parallel
- **Zero-copy fanout**: message body is `shared_ptr<const void>` + `type_index`, all subscribers of the same topic share the same data
- **Type-safe**: type-mismatched subscriptions don't trigger callbacks, only increment `mismatch` count
- **Exception isolation**: callback exceptions caught at boundary, only increment `callback_errors`, don't affect other subscriptions
- **Backpressure drop**: per-subscriber pending queue bounded (`Options::queue_capacity`), drops on full per `Overflow::DropOldest / DropNewest` (no Block, avoids callback reentrancy deadlock)

Configuration and stats:

- `Options`: `workers` (worker count, default 1), `queue_capacity` (per-subscriber queue limit, default 1024), `overflow` (drop policy, default DropOldest)
- `Stats`: `published / delivered / no_subscriber / type_mismatch / callback_errors / dropped`, snapshot via `bus.stats()`
- `Subscription`: RAII handle, movable but not copyable; `mismatchCount()` queries this subscription's type mismatch count

Unsubscribe methods (all idempotent, thread-safe, callable in callbacks):

- Handle `reset()` / destructor: RAII auto-unsubscribe
- `bus.unsubscribe( sub )`: unsubscribe by handle, symmetric convenience entry to `subscribe`
- `bus.unsubscribe( topic )`: batch unsubscribe all by topic, no need to track handles individually; after unsubscribe the handle is still non-null but no longer receives messages, its `reset()`/destructor remains safe

Lifecycle conventions:

- `Subscription` handle can safely outlive `MessageBus` (internal `weak_ptr` fallback)
- `close()` / destructor drains in-flight tasks and stops worker threads, idempotent; **must not be called in worker thread callbacks**
- When `close()` and `publish()` are called concurrently, boundary messages may be dropped

#### Frame Pool: automatic reuse of fixed-size frames (`frame_pool.h`)

In algorithm pipelines the frame structure is fixed and each frame's size is fixed; allocating with `make_shared` per frame is high-frequency "allocate + free". Bus holds a `FramePool<T>` per type: slot address stable for life, recycled in place when refcount hits zero (no destructor), `std::vector` / `cv::Mat` member capacity preserved across frames.

```cpp
yy::MessageBus::Options opts;
opts.queue_capacity = 2;          // Real-time link recommended 1~2, with DropOldest naturally "only process latest frame"
opts.pool_capacity = 32;          // 0 = auto-derived from queue_capacity
opts.enable_frame_pool = true;    // false = acquire / emplace fully falls back to make_shared
yy::MessageBus bus( opts );

// Form A (default, zero API break): get pooled frame, returns ordinary shared_ptr, callback signature unchanged
auto f = bus.acquire<ImageFrame>();
f->id = 1;
bus.publish( "raw", std::shared_ptr<const ImageFrame>( std::move( f ) ) );
// bus.emplace<ImageFrame>( "raw", ... ) also auto-uses pool, caller unaware

// Form B (hot single hop, steady-state 0 allocations): self-developed intrusive count handle, no control block allocation
auto g = bus.acquireFrame<ImageFrame>();
g.writable().id = 2;                     // Use only before publish (internal assert ref==1)
bus.publish( "raw", std::move( g ) );    // publish( topic, Frame<T> ) overload
auto sub = bus.subscribeFrame<ImageFrame>( "raw", []( ImageFrame h ) {
    // h->id read-only view; copy only atomic +1, returns to pool on last destructor
} );

auto ps = bus.poolStats<ImageFrame>();  // capacity / slots / inUse / recycled / fallback
```

Recycling customization points (compile-time detection, no registration):

1. `T::reset()` — optimal, in-place clear, container capacity preserved
2. `*p = T{}` — no `reset()` but default-constructible and assignable, also no destructor
3. Destructor + placement new — fallback, reuses slot memory but doesn't preserve member buffer

Semantics and boundaries:

- **Publish transfers ownership**: frames obtained via `acquire` must not be rewritten after publish (multiple subscribers share the same const view); `reset()` on a local reference after publish just returns it to pool sooner, late return is harmless
- Recycling point = last reference disappears (including copies in each subscriber's pending queue), so no tearing where frame content is overwritten by the next frame
- Pool full: Form A falls back to normal heap allocation, Form B expands slots and permanently retains (cap 4096), both counted as `pool_fallback`; neither blocks nor drops frames, worst case degrades to pre-change behavior
- `pool_fallback` persistently > 0 means in-flight frames exceed `pool_capacity`, enlarge capacity accordingly
- Destruction order safe: recycling deleter / `Frame<T>` holds strong reference to pool, pool memory lives until last frame released
- Form mismatch (pooled frame published to `subscribe<T>` shared_ptr subscriber, or vice versa) reuses existing `type_mismatch` channel, doesn't trigger callback
- Extreme micro-benchmark (single thread, empty payload, frame interval 0): locked idle stack may not be faster than glibc tcache; pool's benefit is **per-frame allocation count 2 → 1 → 0, constant memory high-water mark, internal buffer reuse across frames, no allocator jitter and fragmentation**, see `demo/demo_message_bus.cpp` Test 6

### 18. Loop Task Queue `yy::LoopTaskQueue` (`loop_task_queue.h`)

`TaskThreadPool` tasks execute once and are removed; `LoopTaskQueue` tasks are **resident** after registration, repeatedly polled in registration order by a dedicated loop thread, suitable for heartbeat, periodic collection, polling checks, etc.

```cpp
#include "yy/loop_task_queue.h"

yy::LoopTaskQueue queue;                        // Min sleep per loop 1ms (specifiable at construction)
auto hb   = queue.addTask( [] { /* heartbeat */ }, 200 );  // Min interval 200ms
auto tick = queue.addTask( [] { /* fast task */ } );   // Interval 0 = execute every loop
queue.start();

queue.removeTask( tick );                       // Dynamically remove at runtime, returns whether found
queue.stop();                                   // Exit after current task completes (destructor auto-calls)
```

Core semantics:

- **Single-thread polling**: tasks naturally serial, one slow task drags the whole loop; for parallel isolation use `QueueTimer` + thread pool
- **Per-task independent interval**: `intervalms` is min interval between two executions; if execution time exceeds interval, next loop executes immediately, no backfill
- **Dynamic add/remove**: `addTask` / `removeTask` thread-safe, callable in task callbacks (including self-delete); currently executing task finishes this round, then never executes
- **Exception isolation**: task exceptions caught at boundary, only increment `errors`, don't affect other tasks
- **Stats**: `stats()` returns `executed` (success count) / `errors` (exception count) snapshot

Division of labor with related modules:

| Module | Role |
| --- | --- |
| `TaskThreadPool` | One-shot tasks, removed after execution, multi-thread parallel |
| `QueueTimer` | One object per task, independent timing, dispatched to thread pool on expiry (parallel) |
| `LoopTaskQueue` | Central registration of resident tasks, single-thread serial polling, dynamic add/remove by id |

Lifecycle conventions:

- Does not auto-start after construction, needs `start()`; `start()` / `stop()` both idempotent, can `start()` again after `stop()`
- `stop()` / destructor waits for current task to finish then exits; **must not be called in task callbacks** (would join self)

### 19. Signal-Slot `yy::Signal` / `yy::Receiver` (`signal_slot.h`)

Pure header lightweight signal-slot (C++17+), no Qt / Boost dependency, thread dispatch reuses `TaskThreadPool`.

```cpp
#include "yy/signal_slot.h"

yy::Signal<int, std::string> sig;
auto conn = sig.connect( []( int ) { /* direct */ } );                 // Auto: synchronous when no queue bound
sig.connect( &obj, &Obj::onValue, yy::ConnectionType::Queued );      // Default async via thread pool
sig.emit( 1, "hi" );
conn.disconnect();
```

- Connection types: `Direct` (sync), `Queued` (async), `BlockingQueued` (async and wait for slot completion), `Auto` (async when queue bound, else sync).
- Queue selection priority: explicit thread pool in `connect` > `Receiver` bound queue > `TaskThreadPool::getDefaultQueue()`; degrades to Direct when queue stopped.
- `Receiver` destructor releases live token, emit and queued task execution both skip its slots and auto-clean connections; `Connection` can explicitly `disconnect()` (destructor doesn't auto-disconnect).
- Slot parameters can be fewer than signal parameters (take first N), incompatible types fail at compile time.
- emit copies connection snapshot before calling, connect / disconnect in slot doesn't deadlock; public methods thread-safe.
- Slot functor copied by value, internal mutable state doesn't accumulate across emits (use `shared_ptr` capture for shared state); `BlockingQueued` slot exceptions propagate to emit caller thread, `Queued` slot exceptions caught by thread pool.
- `BlockingQueued` emit in the slot's own worker thread deadlocks, caller must avoid.

### 20. Library Lifecycle Guard `yy::LibraryGuard` (`library_guard.h`)

Create one instance on `main`'s stack to complete library init and release, timing determined by scope:

```cpp
int main()
{
    yy::LibraryGuard guard;  // Construct = init library common resources
    ...
    return 0;                // Destruct = release in deterministic order
}
```

- Construct (init): increments the internal service reference count; the first guard applies default log config and pre-starts the default pool, while nested guards leave running services untouched.
- Destruct (shutdown, reference-counted and idempotent): only the last guard stops services in fixed order—stop and join timers → stop and join default pool workers and clear remaining tasks → drain and join the async log worker → release file-log state and callback/pattern snapshots. The default pool shell is released by the runtime on normal process exit.
- After all guards are destroyed, the default pool is stopped: `pushBack` returns `false` and `pushFront` does not enqueue (`commit` still runs synchronously). Constructing a new guard restarts services.
- Without `LibraryGuard`, resources are created lazily and released by the unified `atexit` coordinator on normal exit—**never intentionally leaked**. In ordinary (non-signal) context, callers may also call `yy::releaseInternalResources(yy::InternalReleaseMode::Normal)` explicitly; it manages only internal runtime services and does not run `CrashExit` external tasks.

### 21. Recursive Traversal and Glob `yy::fs::walkDir` / `glob` (`fs_ext.h`)

Fills the gap of `fs.h` having only single-level `dir` iteration, provides recursive traversal and fnmatch-style matching.

```cpp
#include "yy/fs_ext.h"

// Recursive traversal: depth-first, callback per entry
yy::fs::WalkOptions opt;
opt.skipHidden = true;
opt.maxDepth   = 3;
yy::fs::walkDir( "/var/log", []( const std::string& path,
                                const std::string& name,
                                bool isDir, int depth ) {
    std::printf( "%*s%s\n", depth * 2, "", name.c_str() );
}, opt );

// Glob: "**" crosses directories, "*" doesn't cross '/'
auto files = yy::fs::glob( "/project/**/*.cpp" );   // Returns sorted path list

// Standalone pattern matching
yy::fs::matchPattern( "report_2024.csv", "report_*.csv" );  // true
```

- `walkDir` returns entry total via callback (0 on failure); `WalkOptions` controls symlink following, dir/file inclusion, max depth, hidden skipping (starts with `.`).
- `glob` splits pattern by last `/` into "dir prefix + filename pattern"; when filename pattern contains `**`, degrades to recursive traversal of prefix dir then per-file match.
- Traversal doesn't follow symlinks into subdirectories (avoids loops), `followSymlinks` can explicitly enable.

### 22. Recursive Directory Copy and File Permissions (`fs_ext.h`)

```cpp
#include "yy/fs_ext.h"

// Recursively copy directory tree (dst auto-created if missing)
yy::fs::copyTree( "/data/src", "/data/dst", /*overwrite=*/true );

// Permission set and check
yy::fs::chmod( "/data/app.sh", 0755 );
bool can = yy::fs::access( "/data/app.sh", yy::fs::AccessMode::Execute );

// Read permission bits (StatInfo::mode, POSIX style 0777)
auto info = yy::fs::getInfo( "/data/app.sh" );
std::printf( "%s\n", yy::fs::modeToString( info.mode ).c_str() );  // rwxr-xr-x
```

- `copyTree` recursively creates subdirectories and copies file contents; with `overwrite=false`, existing target files preserved.
- Copy process **does not follow symlinks** (links treated as regular files), avoids copying loops.
- `chmod` uses `chmod(2)` on POSIX, `_chmod` on Windows (only read/write attributes mappable).
- `access` uses `access(2)` on POSIX; Windows `_access` doesn't support execute bit, so `AccessMode::Execute` is always false on Windows with a log.
- `StatInfo::mode` is POSIX permission bits; on Windows mapped from read-only / writable attributes to 0400 / 0200.

### 23. Memory-Mapped File `yy::MappedFile` (`mapped_file.h`)

RAII wrapper for large-file zero-copy read and shared config mapping, destructor auto `munmap` / `UnmapViewOfFile`.

```cpp
#include "yy/mapped_file.h"

yy::MappedFile mf;
if ( mf.open( "config.bin", 4096, /*writable=*/true ) )
{
    std::memcpy( mf.data(), payload, payload_size );
    mf.flush();                       // Flush to disk
}
// Destructor auto-unmaps and closes handle
```

- Read-only: `open( path )`; read-write: `open( path, size, writable )`, write mapping first extends file to `size`.
- Supports move construct / move assign (source invalid after move), copy forbidden.
- POSIX uses `open` + `mmap`, Windows uses `CreateFileMapping` + `MapViewOfFile`; QNX / Android go through the POSIX branch (bionic provides `sys/mman.h`).
- `flush()` goes through `msync(MS_SYNC)` / `FlushViewOfFile`, only valid for write mappings.

### 24. Memory / Disk / Standard Paths (`sys_info.h`)

```cpp
#include "yy/sys_info.h"

// Memory info (total / available / free / process RSS / swap)
auto mem = yy::os::memInfo();
std::printf( "total=%.2f GiB rss=%.2f MiB\n",
             mem.totalBytes / 1073741824.0,
             mem.rssBytes / 1048576.0 );

// Free space of the volume containing the given path
auto disk = yy::os::diskFree( "/var" );

// Standard path location (QStandardPaths style)
std::string cfg = yy::os::stdPath( yy::os::StdPath::ConfigDir );
```

| Capability | Linux / Android | Windows | QNX |
| --- | --- | --- | --- |
| `memInfo` | `sysinfo()` + `/proc/self/statm` for RSS | `GlobalMemoryStatusEx` | Parses `/proc/meminfo`, 0 when unavailable |
| `diskFree` | `statvfs` (distinguishes free / available) | `GetDiskFreeSpaceExW` | `statvfs` |
| `stdPath` | XDG variables (`XDG_CONFIG_HOME` etc.) | `%APPDATA%` / `%LOCALAPPDATA%` | XDG variables, RuntimeDir falls back to `/tmp` |

- On Android it's recommended to have the host inject the `YY_ANDROID_APP_HOME` environment variable pointing to the app private directory; when unset, falls back to subdirectories under `/data/local/tmp/yytools_<exeName>`.

### 25. Daemonization `YDaemon::daemonize` (`daemon.h`)

```cpp
#include "yy/daemon.h"

yy::DaemonOptions opt;
opt.workingDir = "/var/lib/myapp";
opt.pidFile    = "/var/run/myapp.pid";
if ( YDaemon::daemonize( opt ) )
{
    // Already in daemon mode, stdin/stdout/stderr redirected to /dev/null
}
```

- POSIX flow: `fork` → parent `_exit(0)` → `setsid` → fork again → grandchild continues, fully detaches from controlling terminal; then optionally `chdir` / `umask`, and redirect 0/1/2 to `/dev/null`.
- With `keepStdio = true`, stdio is kept (for debugging and external log shipping).
- `workingDir` and `pidFile` are absolutized before `chdir`, avoiding writes to the wrong location after the directory switch.
- Windows not supported, returns false and suggests using the Service Control Manager instead.

### 26. CSV Read/Write `YCsv::csvRead` / `csvWrite` (`csv.h`)

```cpp
#include "yy/csv.h"

std::vector<yy::CsvRow> rows;
YCsv::csvRead( "data.csv", rows, /*header=*/true );

YCsv::csvWrite( "out.csv", rows, { "名称", "描述" } );
```

- Correctly handles quoted fields, double-quote escaping (`""`), **newlines inside quoted fields**, both CRLF and LF.
- Writing auto-quotes and escapes double quotes as needed; trailing extra commas producing empty fields are preserved.
- `csvParseLine` parses a single line of text, convenient for streaming data.

### 27. LRU / TTL Cache `yy::LruCache` / `yy::TtlCache` (`cache.h`)

Pure header templates, no out-of-heap resources, suitable for device state cache, session tables, rate-limit tables.

```cpp
#include "yy/cache.h"

yy::LruCache<std::string, int> lru( 100 );   // Capacity 100, evicts least recently used when full
lru.put( "a", 1 );
if ( int* v = lru.get( "a" ) ) { /* hit, promoted to most recently used */ }

yy::TtlCache<std::string, int> ttl( std::chrono::milliseconds( 500 ) );
ttl.put( "k", 1 );
ttl.purgeExpired();                          // Actively sweep expired entries
```

- `LruCache` internally `std::list` + `std::unordered_map`, `get` hit promotes to most recently used; `setCapacity` evicts extras when shrinking; `forEach` iterates "most recent → least recent".
- `TtlCache` uses lazy expiry: access判定 expired and deletes on the spot, plus `purgeExpired()` for active sweeping.
- **Neither is thread-safe**, external locking required for multi-threaded use.

### 28. Token Bucket Rate Limiter `yy::TokenBucket` (`rate_limit.h`)

```cpp
#include "yy/rate_limit.h"

yy::TokenBucket bucket( 100.0 /* 100 tokens per second */, 200.0 /* bucket capacity = max burst */ );
if ( bucket.tryAcquire() ) { /* process request */ }
bucket.acquire();   // Block until a token is obtained
```

- `rate` determines token refill speed, `capacity` limits burst; `rate <= 0` always rejects.
- **Internally locked, thread-safe**; `available()` returns current token count.

### 29. AES Encryption `YAes::aesEncryptBlock` / `aesCtrCrypt` (`aes.h`)

Self-developed AES implementation (FIPS-197), **no third-party crypto library introduced**.

```cpp
#include "yy/aes.h"

uint8_t key[ 32 ] = { /* ... */ };
uint8_t iv[ 16 ];
YAes::aesRandomIv( iv );                    // Random IV

uint8_t out[ 16 ];
YAes::aesEncryptBlock( key, sizeof( key ), plain, out );   // Single block ECB (self-test only)

// Streaming CTR mode: same key+iv always yields same ciphertext, iv must never repeat for the same key
YAes::aesCtrCrypt( key, sizeof( key ), iv, in, inLen, out );
```

- Supports AES-128 / 192 / 256, full KeyExpansion and inverse transforms; correctness guaranteed by **official FIPS-197 test vectors** (see `demo/demo_aes.cpp`).
- Provides CTR and CFB streaming modes; keys and IVs never written to any log.

### 30. Whole-File Encrypt/Decrypt `yy::FileCipher` (`file_cipher.h`)

Fixed segmentation (default 64KB) streaming processing, memory footprint doesn't grow with file size, file carries built-in SHA256 integrity check.

```cpp
yy::FileCipherOptions opt;
opt.key          = "my-key";
opt.segment_size = 64 * 1024;
std::string err;
yy::FileCipher::encrypt( "plain.bin", "cipher.bin", opt, &err );
yy::FileCipher::decrypt( "cipher.bin", "out.bin", opt, &err );
```

- **Built-in algorithm is AES-256-CTR** (key derived from `SHA256(key)`), random IV generated per encryption and written into the file header — same key + same plaintext yields different ciphertext.
- Each segment's CTR counter start derived from `SHA256(IV || segment number)`: keystreams independent between segments, standard CTR continuous increment within a segment.
- File format (magic `YYFC2`, 66-byte header): `magic(6) | segment_size(4) | original length(8) | SHA256(32) | IV(16)`.
- Old format `YYFC1` (50-byte header, XOR placeholder keystream algorithm) **still decryptable**, for reading historical files.
- Custom `StreamCipher` implementation can also be injected via `FileCipherOptions::cipher`.

### 31. Filesystem Watcher `yy::FileSystemWatcher` (`fs_watcher.h`)

```cpp
#include "yy/fs_watcher.h"

yy::FileSystemWatcher watcher;
watcher.setCallback( []( yy::FsEvent event, const std::string& path ) {
    std::printf( "[%d] %s\n", static_cast<int>( event ), path.c_str() );
} );
watcher.addPath( "/data/watch" );     // Directories recursively watch subdirectories
watcher.start();
watcher.poll( 1000 );                  // Non-blocking wait for a batch of events
// Or watcher.run();                   // Block until stop()
```

- Linux / Android use `inotify` (`IN_CREATE|IN_DELETE|IN_MODIFY|IN_MOVED_*|IN_ATTRIB`), directories recursively register a watch per subdirectory.
- `poll( timeoutMs )` non-blockingly waits for a batch of events and returns the count processed, suitable for integration into an existing event loop; `run()` blocks until `stop()`.
- Callbacks fire **synchronously on the thread calling `poll` / `run`** (no extra background thread).
- QNX has no inotify, `start()` returns false and logs; Windows branch compiles.

### 32. Base64url / Base32 (`base64.h`)

```cpp
const std::string u = yy::base64UrlEncode( data, len );  // '-' / '_', no padding by default
const std::string b = yy::base32Encode( data, len );     // A-Z2-7, '=' padding by default
std::string raw;
yy::base64UrlDecode( u, raw );
yy::base32Decode( b, raw );
```

- Verified against official RFC 4648 §5 / §6 vectors one by one; encode/decode round-trips consistent.
- All decoders are strict mode: validate alphabet, padding layout and length; base32 also requires trailing padding bits to be 0.
- `base64UrlDecode` accepts both url and standard alphabets; `base32Decode` ignores case.
- Extended from existing `base64.h`, no new class, consistent style with `base64Encode/base64Decode`.

### 33. Non-Cryptographic Hashes `hash_fast.h`

```cpp
uint32_t h32 = yy::xxHash32( data, len );            // Empty string seed=0 -> 0x02CC5D05
uint64_t h64 = yy::xxHash64( data, len );            // Empty string seed=0 -> 0xEF46DB3751D8E999
uint32_t m32 = yy::murmurHash3_x86_32( data, len );
uint64_t m1, m2;
yy::murmurHash3_x64_128( data, len, 0, m1, m2 );

yy::XxHash64 streaming;                              // Streaming, result identical to one-shot
streaming.update( chunk1, n1 );
streaming.update( chunk2, n2 );
h64 = streaming.digest();
```

- Pure header, no third-party dependency; reads little-endian, results correct on big-endian platforms too.
- `XxHash32/XxHash64` provide `update/digest/reset`, `digest()` doesn't change state, repeatable.
- Semantics are **non-cryptographic** hashes (hash tables / sharding / consistent hashing / idempotency keys); use `hash.h` for integrity checks.
- PC single-thread 64MB measured: xxHash32 ≈ 2.5 GB/s, xxHash64 ≈ 6.2 GB/s, MurmurHash3-32 ≈ 1.8 GB/s.

### 34. Enum <-> String `YY_ENUM_DEFINE` (`enum_str.h`)

```cpp
YY_ENUM_DEFINE( Color, (Red, 1), (Green, 2), (Blue, 3) )

yy::enumToString( Color::Red );          // "Red"
yy::stringToEnum<Color>( "Green" );      // std::optional<Color>
yy::enumFromString( "Blue", out );       // bool version, out unchanged on failure
yy::enumCount<Color>();                  // 3
```

- One macro generates both `enum class Color { ... }` and the full `yy::EnumTraits<Color>` specialization.
- Mapping table lives in a static array inside an inline member function, shared across translation units, no ODR conflicts.
- Unregistered values: `enumToString` returns `""`, `stringToEnum` returns `nullopt`, never throws.
- Up to 32 entries; names are case-sensitive; enums not registered via macro fail at compile time when called directly (avoids silent empty strings).

### 35. Process Liveness / Process List / Subprocess Environment (`os.h` / `process.h`)

```cpp
const bool alive = yy::os::isProcessAlive( pid );   // Zombie processes treated as "exited"
for ( const auto& e : yy::os::listProcesses() )      // pid / ppid / name / cmdline
{
    std::printf( "%lld %s\n", (long long)e.pid, e.cmdline.c_str() );
}

yy::Process p;
p.setEnvironment( { { "FOO", "bar" } } );  // Affects only the child, parent env unchanged
p.clearEnvironment();                      // Equivalent to env -i (only explicitly set items kept)
p.setWorkingDir( "/tmp" );
p.startDetached( "sh", { "-c", "sleep 1; do-something" } );  // double-fork + setsid
```

- POSIX uses `kill(pid,0)` + `/proc/<pid>/{stat,cmdline}`; Windows uses `OpenProcess` + `CreateToolhelp32Snapshot` + `QueryFullProcessImageNameA`; QNX relies only on `/proc`.
- `startDetached` on POSIX goes double-fork (grandchild adopted by init, no zombies), Windows uses `DETACHED_PROCESS`; since it doesn't wait, **exec failure cannot be reported** — true only means spawning succeeded.

---

### 36. Read/Write Lock & Counting Semaphore (`sync.h`)

```cpp
yy::ReadWriteLock lock;
{
    auto guard = lock.readLock();     // RAII read guard (auto unlock on scope exit)
    // ... multiple readers may enter concurrently
}
{
    auto guard = lock.writeLock();    // RAII write guard (writer exclusive)
}
lock.tryLockReadFor( 120 );           // timed acquire (std::shared_mutex cannot do this)

yy::Semaphore sem( 3 );               // 3 resource tokens
sem.acquire();                        // blocking acquire
sem.acquireFor( 500 );                // timed acquire
sem.release();                        // give one back
```

- Built on `std::shared_timed_mutex` (deliberately **not** `std::shared_mutex`, which has no
  timed acquire), so no reader/writer starvation bugs are hand-rolled; writer priority is
  **not** guaranteed.
- `yy::Semaphore` is self-implemented with `mutex + condition_variable` because
  `std::counting_semaphore` is C++20 while this library targets C++17.
- **Trap**: POSIX forbids acquiring a read lock on a rwlock already write-locked by the same
  thread (EDEADLK). On Linux this fails *immediately* (0 ms) instead of waiting for the timeout.

### 37. Double Buffer (`double_buffer.h`)

```cpp
yy::DoubleBuffer<Frame> buf;
// writer
Frame* w = buf.acquireForWrite();    // blocks until the write slot is safe to use
w->score = 0.9;
buf.commit();                        // publish (waits until the previous frame is consumed)
// reader
const Frame* r = buf.acquireForRead();  // blocks until a new frame arrives
use( *r );
buf.release();
```

- **Not a replacement for `yy::TripleBuffer` — the semantics differ**:
  `TripleBuffer` is latest-wins (intermediate frames are dropped, the writer never blocks);
  `DoubleBuffer` is **lossless** (the writer waits for the reader to finish the previous frame,
  so it is back-pressured) but read and write can overlap in a pipeline.
- Use `TripleBuffer` for rendering/preview, `DoubleBuffer` for frame-by-frame consumption.

### 38. Platform Identity (`yy::SysInfo` in `sys_info.h`)

```cpp
yy::SysInfo::kernelType();             // "linux" / "windows" / "macos" / "qnx" / "android"
yy::SysInfo::kernelVersion();          // "7.0.0-44-generic"
yy::SysInfo::productType();            // same set, Android reported separately
yy::SysInfo::productVersion();         // "22.04"
yy::SysInfo::prettyProductName();      // "Linux Mint 22.3"
yy::SysInfo::machineUniqueId();        // /etc/machine-id or registry MachineGuid
yy::SysInfo::hostName();
yy::SysInfo::currentCpuArchitecture(); // "x86_64" / "arm64"
yy::SysInfo::buildAbi();               // "linux-gnu" / "windows-msvc"
```

- Fills a category that was completely absent from the library: the existing `os.h` /
  `sys_info.h` expose resource values, these expose *platform identity*.
- Linux reads `/etc/os-release`; Android uses the compile-time API level; Windows reads the
  registry `MachineGuid`.

### 39. Binary Data Stream (`yypack_data_stream.h`)

```cpp
yy::DataStream ds;
ds.setByteOrder( yy::ByteOrder::LittleEndian );
ds.writeHeader();                    // magic + version + byte order

ds << name << id << score;           // write several objects in a row
std::vector<int>    v { 1, 2, 3 };
std::map<std::string, std::vector<int>> m;
ds << v << m;                        // full STL container coverage, incl. nesting

yy::DataStream in( ds.data() );
in.readHeader();
in >> name >> id >> score >> v >> m; // read them back in order
```

- **Different scope from `standalone/serialize.h`**: `serialize.h` is *object-level* (one struct to
  JSON/XML/binary); `yypack_data_stream.h` is *stream-level* (many objects in one byte stream, with
  byte order and version control).
- Covers `vector` (incl. `vector<bool>`) / `list` / `deque` / `set` / `unordered_*` / `map` /
  `array` / `pair` / `tuple` / `optional` / `variant` and arbitrary nesting.
- **Big endian by default** (same as QDataStream); container length prefixes are bounded by
  `maxElementCount` to defend against corrupt or hostile data.

### 40. File Object / File Information (`file.h`)

```cpp
yy::File f( "/data/config.ini", yy::FileMode::ReadOnly );
const std::string first = f.readLine();
const std::string all   = f.readAll();

yy::FileInfo info( "/data/config.ini" );
info.exists();  info.isFile();  info.size();  info.lastModified();
info.baseName();          // "config"
info.completeBaseName();  // "config"
info.suffix();            // "ini"
info.completeSuffix();    // "ini"
info.absolutePath();      // absolute path of the containing directory
info.canonicalPath();     // canonical path (symlinks resolved on POSIX)
```

- `yy::File` / `yy::FileInfo` are an **additive layer** over `yy::fs`: they reuse `fs::file`
  and `fs::getInfo` and do **not** reimplement `fopen` / `stat`. Name derivation follows Qt
  semantics exactly.
- All I/O is **binary** (no newline translation); `readLine()` strips a trailing `
`.

### 41. Streaming Producer / Consumer Buffer (`stream_buffer.h`)

```cpp
yy::StreamBuffer<std::string> buf( 8, 2 );   // 8 slots, low watermark 2

// producer: feed a large file in chunks
std::thread producer( [ & ] {
    yy::produceFileChunks( buf, "/data/big.iso", 64 * 1024, 5000 );
    buf.close();
} );
// consumer
std::string chunk;
while ( buf.read( chunk, -1 ) ) { consume( chunk ); }
```

- **Fixed slots, zero allocation in steady state** (unlike `BlockingQueue`, whose `std::deque`
  still allocates nodes at run time).
- **Dual-watermark flow control**: once free slots pass the low watermark the producer is
  woken up; when all slots are taken the producer blocks (back-pressure).
- **Never drops frames** (the opposite of `MessageBus`'s DropOldest/DropNewest back-pressure);
  after `close()` the remaining elements can still be drained, and `read` then returns false.

---

## Build & Install

### Dependencies

- CMake ≥ 3.14
- C++20-capable compiler: MSVC 2019+ / GCC 10+ / Clang 12+
- Linux: `pthread`, `rt` (auto-linked)
- Windows: `ws2_32`, `Shell32` (auto-linked)

### Build

```bash
cmake -S yytools -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Build Options

| Option | Default | Description |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | ON | Build dynamic library (OFF builds static) |
| `BUILD_DEMO` | ON | Build demo programs |
| `BUILD_TESTS` | ON | Build unit tests |
| `YYTOOLS_BUILD_DOC` | OFF | Build Doxygen documentation (requires Doxygen installed; auto-skipped if not found) |
| `YYTOOLS_BUILD_DOC_PDF` | OFF | Also generate PDF documentation (requires LaTeX/pdflatex installed) |

### Documentation

Source code already contains Doxygen-style comments (`@brief` / `@param` / `@return`, etc.). HTML documentation can be generated with Doxygen:

```bash
# Requires Doxygen installed locally (https://www.doxygen.nl/)
cmake -S yytools -B build -DYYTOOLS_BUILD_DOC=ON
cmake --build build --target docs
# Docs output: build/docs/doxygen/html/index.html
```

Generate PDF documentation (requires LaTeX installed locally, e.g. texlive or tectonic):

```bash
cmake -S yytools -B build -DYYTOOLS_BUILD_DOC=ON -DYYTOOLS_BUILD_DOC_PDF=ON
cmake --build build --target docs
# PDF output: build/docs/doxygen/latex/refman.pdf
```

If Doxygen is not installed, documentation generation is automatically skipped — library and demo builds are unaffected.

### Install

```bash
cmake --install build --prefix /usr/local
```

After install:

- Headers: `<prefix>/include/yy/*.h`
- Libraries: `<prefix>/lib/libyytools.so` (or `.a` / `.dll`)

---

## Testing

```bash
cd build
ctest --output-on-failure
```

Unit tests are based on Catch2 (`catch_test/catch/catch.hpp`); `catch_test/CMakeLists.txt` auto-generates one executable per `test_*.cpp` under `catch_test/` and registers it with ctest. Coverage includes: command-line parsing, logging, frame pool, loop task queue, message bus, shared memory, signal-slot, thread pool, timers, version comparison, strings (incl. HTML/XML/shell escaping), encoding, hashing, non-cryptographic hashes (xxHash/MurmurHash3), Base64 / Base64url / Base32, enum-string mapping, file encryption, memory allocators, filesystem, atomic writes, file locks, INI config, JSON, URL, process control (env vars / detached sessions), process liveness and process lists, checksums, HMAC, backtrace, blocking queues, timers, read/write lock and semaphore, double buffer, binary data stream, file object and file information, platform identity, and the streaming producer/consumer buffer.

> Catch2 is a single-header library; every test file re-expands it during compilation, so the full unit-test build takes noticeably longer than the library itself. For a quick functional check, build only the library and demos: `bash temp_scripts/build_yytools_pc.sh --no-tests`

### Running Demos

Demos are **executable-level functional verification**: each `demo/demo_*.cpp` corresponds to an executable whose output self-proves correctness (standard test vectors, round-trip consistency, cross-process data consistency, etc.):

```bash
# PC: batch-run all demos and summarize PASS/FAIL
bash temp_scripts/run_demos.sh build-pc/shared/demo /tmp/yytools_demo_pc

# Android: NDK cross-compile -> push to device -> batch-run
bash temp_scripts/build_yytools_android.sh --no-tests
bash temp_scripts/deploy_android.sh <device serial>
```

Demos covered (43):

| Category | demos |
| --- | --- |
| Basic tools | `demo_small_tools` `demo_string` `demo_escape` `demo_enum_str` `demo_datatime` `demo_url` `demo_tree` |
| Encoding / crypto | `demo_encoding` `demo_hash_base64` `demo_hash_fast` `demo_aes` |
| Config / data | `demo_settings` `demo_json` `demo_csv` `demo_cache` `demo_rate_limit` `demo_data_stream` |
| Filesystem | `demo_fs` `demo_fs_ext` `demo_fs_watcher` `demo_mapped_file` `demo_daemon` `demo_sys_info` `demo_file` |
| Concurrency | `demo_task_thread_pool` `demo_timer` `demo_loop_task_queue` `demo_message_bus` `demo_signal_slot` `demo_triple_buffer` `demo_double_buffer` `demo_sync` `demo_stream_buffer` |
| IPC / processes | `demo_share_memory` `demo_process` |
| Platform info | `demo_platform_info` |
| Others | `demo_cmd_line` `demo_flag` `demo_debug_log` `demo_exception` `demo_memory` `demo_backtrace` `demo_standalone_struct_out_str` `demo_standalone_serialize` `demo_yypack_all` |

### Cross-Platform Verification Status

| Platform | Status | Notes |
| --- | --- | --- |
| Linux x86-64 (GCC 13) | ✅ Verified | 0 error / 0 warning, all 44 demos pass, 49 unit tests green |
| Android arm64-v8a (NDK r27d) | ✅ Verified (as of the 2026-12-11 batch) | 0 error / 0 warning, all 43 demos pass, 40 unit tests 0 failures (`test_yy_share_memory` skips its SysV case on this platform but exits normally) (real device Android 16). The 6 modules added on 2026-12-11 (`data_stream` / `double_buffer` / `file` / `stream_buffer` / `sync` / `member_reflect`) have been re-validated on device; a `vector<bool>` write-path fix was required for NDK libc++ proxy references. The `flag` module and the 8 P-01 batch-1 unit tests were added on PC only and have not been validated on an Android device yet |
| Windows (MSVC) | ⚠️ Compile report only | Historical compile report archived under `backup/docs_archive_20261231/Windows平台MSVC编译测试报告.md`; no real-machine regression yet |
| QNX 7.1 (aarch64) | ⚠️ Not verified | No SDP and target machine in current environment; code isolated by platform macros, needs BSP-environment regression |

See `docs/yytools已实现模块.md` §5 for the current verification ledger (historical dual-platform report archived under `backup/docs_archive_20261231/`).

---

## Contributing

1. Fork this repository
2. Create a `Feat_xxx` branch
3. Commit code (run `tools/format_all.py` first to unify style)
4. Naming conventions: type names UpperCamelCase (`TaskThreadPool`), function names lowerCamelCase (`pushBack`), macros ALL_CAPS (`YY_API`)
5. Open a Pull Request

---

## License

Copyright (c) 2023, Wang Yongliang (youyuanshanren@163.com)

---

## Third-Party Components & Licenses

This library bundles the following third-party code; license statements:

| Component | Version | License | Location | Purpose |
|---|---|---|---|---|
| nlohmann/json | v3.11.3 | MIT | `libyytools/include/yy/3rd/nlohmann/nlohmann/json.hpp` (full license text in `libyytools/include/yy/3rd/nlohmann/LICENSE.MIT`) | JSON parsing/generation; `include/yy/json.h` is its non-throwing adapter layer |
| xpack | v1.0.6 | Apache-2.0 | `include/yy/yypack/` (full license text in `libyytools/include/yy/3rd/xpack/LICENSE`) | JSON codec core ported and renamed to `yypack/`: macro expansion, FLAG/alias, encoder/decoder templates |

nlohmann/json copyright notice:

```
MIT License

Copyright (c) 2013-2022 Niels Lohmann and contributors.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
```

xpack copyright notice:

```
Copyright (C) 2021 Duowan Inc. All rights reserved.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
```

