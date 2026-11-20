# 07 · 验证记录

日期：2026-11-20 · 平台：Windows 10 x64 · 编译器：MSVC 19.43 (VS2022, /std:c++17 /O2 /W4)

## 单元测试（tests/test_basic.cpp）— ALL TESTS PASSED

| 用例 | 验证点 | 结果 |
|------|--------|------|
| test_sample | wrap/as 往返、type_index 标签、错误类型返回 nullptr、raw/use_count | ✅ |
| test_inline_pubsub | Inline 投递、订阅计数 | ✅ |
| test_fanout_zerocopy | 两个订阅者拿到同一指针，use_count ≥ 3 | ✅ |
| test_queued_cross_thread | Queued 投递指针不变、回调线程 ≠ 发布线程 | ✅ |
| test_type_mismatch | 类型不符不进回调、mismatch 计数、Bus 统计 | ✅ |
| test_unsubscribe | RAII 析构后不再投递、路由表清空 | ✅ |
| test_overflow_drop_oldest | 容量 2 丢最旧、dropped=1、stop 排空剩余任务 | ✅ |
| test_module_chain | Module input→output 跨模块链路、模块线程回调 | ✅ |

## 流水线示例（examples/pipeline_demo.cpp）— DEMO OK (exit 0)

拓扑：`Source →("frame")→ Gain →("frame/gain")→ Stats →("stats")→ Sink`，
另挂 `Monitor("frame")` 分支与一个故意接错类型的 `Subscriber<int>("stats")`。

实测输出摘录（8 帧）：

```
[source  25676] publish frame 6 data=000001E3F510DCA0
[gain    17544] frame 6 data=000001E3F510DCA0 use_count=5
[monitor 10844] frame 6 data=000001E3F510DCA0 use_count=3  <- same pointer as source
[sink    16940] frame 6 mean=15

wrong-type subscriber mismatches: 8 (expected 8)
bus stats: published=24 delivered=40 no_subscriber=0 type_mismatch=8
```

结论：
- **跨线程**：source/gain/stats/sink/monitor 各在独立线程（线程号互不相同）；
- **零拷贝**：同一帧在 source、gain、monitor 中数据地址完全一致，use_count 3~6（多方共享）；
- **类型安全**：`Subscriber<int>` 挂在 Stats 流上，8 条全部被拦截计数，回调 0 次触发；
- **统计自洽**：published=24（8 帧×3 级发布），delivered=40（16+8+16 路投递），mismatch=8。

## 本机构建环境备注（重要）

1. PATH 中无编译器/CMake；使用 VS2022 Community 自带工具链（vcvars64 + cl）。
2. **CMake 异常**：本机 CMake configure 报成功但 `CMakeCache.txt` 始终不落盘
   （Temp 与用户目录均复现，疑似终端安全软件拦截），`cmake --build` 报
   "could not load cache"。CMakeLists.txt 本身无误，正常机器可用。
3. **可用路径**：`scripts/build_cl.bat`（cl 直接编译，绕过 CMake），已验证通过。
4. 工程位于 UNC 网络共享盘：cmd 不支持 UNC 当前目录，脚本需经 `pushd` 映射盘符调用；
   构建输出目录建议放本地磁盘（`IPB_BUILD_DIR` 环境变量覆盖）。
5. 本次验证的构建产物在 `%USERPROFILE%\ipb-build\`（test_basic.exe / pipeline_demo.exe）。