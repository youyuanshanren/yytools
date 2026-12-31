/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   库内部静态资源生命周期协调（私有头，不安装）
 * @file    library_runtime.h
 * **********************************************************************/
#pragma once

#include <memory>
#include <mutex>

namespace yy {
class CrashExit;
class YTaskThreadPool;

namespace detail {

// 初始化唯一核心静态对象（若尚未初始化），并保证 atexit 协调器在其之后注册。
void ensureRuntimeInitialized();

// 核心内 CrashExit 回调表实例与普通对象成员访问。
CrashExit& crashExitObject();

// 默认池对象由运行时共享持有；停机只停 worker，最终退出时释放对象。
YTaskThreadPool& defaultPoolObject();
YTaskThreadPool* defaultPoolIfRunning() noexcept;
void stopDefaultPoolWorkers();
void destroyDefaultPoolObject();

// 模块私有状态的 shared_ptr 槽位访问，全部通过内部互斥量保护。
std::mutex& runtimeResourceMutex();
std::shared_ptr<void>& runtimeTimerSlot();
std::shared_ptr<void>& runtimeLogSlot();

// 状态门只含原子变量；信号模式只读写这些无锁原子量。
bool runtimeWorkAllowed() noexcept;
bool runtimeLogAllowed() noexcept;
void runtimeSetLogAllowed( bool allowed ) noexcept;

// 各模块的有序物理停机接口（只在普通上下文调用）。
void shutdownTimerSystemServices();
void shutdownLogSystemServices();
bool isInternalLogWorkerThread() noexcept;

void libraryGuardAcquire();
void libraryGuardRelease();

}  // namespace detail
}  // namespace yy
