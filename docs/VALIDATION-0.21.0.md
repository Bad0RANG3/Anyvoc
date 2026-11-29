# Anyvoc 0.21.0 验证报告（Stage 1：实时性能攻坚与可靠性闭环）

记录日期：2026-11-29。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 1（`0.21.0`）**：在不改变任何宿主参数、状态 schema、工厂音色或浮点输出逐位精度的前提下，大幅降低 Chaos LFO、Granular 颗粒池、声部控制与调制矩阵热路径耗时，并补齐多素材混合重启恢复、损坏素材容错、多通道 ARP／踏板／抢音零卡音与 MIDI 私有缓冲稳定性验证。

## 一、核心改动范围

1. **1A. 逐字节等价 DSP 实时热路径优化**：
   - [ChaosLfoModel.h](../Source/ChaosLfoModel.h)：新增仅计算 X 轴三次 Hermite 与单次 `softsign` 除法的 `pointX()`（非遥测样本省去 Y/Z 轴求值与两次除法），并提供寄存器驻留的 `advanceMultipleLorenz()` / `advanceMultipleRossler()` 多步 RK4 积分循环。
   - [SynthEngine.cpp](../Source/SynthEngine.cpp)：
     - 跟踪 `lfoReferencedInRoutes` 与 `anyCrossModConfigured`，仅在 `render()` 末尾样本捕获 UI 遥测，非遥测样本跳过未路由 LFO 的波形/Chaos 求值及无跨声源调制时的 36 次闭包扫描、静音 Sub 正弦计算与 `crossTaps` 钳位。
     - 新增持久 `PersistentOscControl` 缓存，跨 16 声部共享同采样振荡器调音、Unison 展宽、失谐系数与零调制声像增益，跳过非当前振荡器模式的冗余指数运算与静音振荡器快控刷新。
     - 优化 `granularOscillator` 颗粒池内循环：外提声道读指针与寄存器累加器，内部安全区间 `[width, last - width]` 直接线性插值，内联环形推进。
     - 对 `updateVoiceControl`、`sampleOscillator`、`granularOscillator`、`evaluateModulationMatrix` 标记 `ANYVOC_NOINLINE`，消除 `synthSample` 主循环的 XMM 寄存器溢出。
2. **1B & 1C. 多素材恢复容错与演奏可靠性压力测试（[ProcessorTests.cpp](../Tests/ProcessorTests.cpp)）**：
   - 新增 4 组自动化测试（CTest 总组数由 **220 增至 224**）：
     1. `Multi-oscillator hybrid wavetable, sample and granular preset restart roundtrip`（三振荡器同时混用自定义波表 + 外部采样 + 立体声颗粒素材 + Custom LFO + 32 路调制，删除原磁盘文件后跨实例 `.anyvoc` 存读与二次保存逐字节一致）。
     2. `Corrupt, truncated, NaN and oversized multi-asset imports preserve active hybrid sound`（损坏 RIFF、截断块、含 NaN 浮点 WAV、超 20 秒采样导入被原子拒绝，当前混合音色输出零破坏）。
     3. `Sustained multi-channel ARP, pedal, controller reset and voice-stealing zero-hang stress`（高频多通道重复键、CC64/CC121/CC120/CC123、Poly/Mono/Legato 切换与抢音风暴后释放归零、零卡音、零非有限值）。
     4. `Host MIDI and ARP private buffer capacity stability across dense multi-block playback`（高密度多块演奏中 ARP 私有 MIDI 缓冲容量零回退）。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数保持 **1,256 个 · schema 14 · 28 工厂音色**；未启用 `ANYVOC_MIDI_ALLOCATION_DIAGNOSTIC`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **224 / 224 组全部通过（75 / 133 / 10 / 6），0 FAIL，总耗时 194.88 秒**（Engine `4.29s`、Processor `189.89s`、Wavetable `0.07s`、PresetLibrary `0.62s`）。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）及 27 份 raw float32 缓存回归音频（`3,250,368` 字节，`audio_bytes_exact: true`）与冻结 `0.20.4` **100% 逐字节相同**；`analyze-chaos-demo.py` 与 `analyze-macro-demo.py` 均 `PASS`。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate Anyvoc.vst3` 退出码 0，末尾输出 `SUCCESS`。 |
| **G5. UI 静态布局回归** | **PASS** | 生成全部 **92 张** PNG（`build/acceptance/stage1-0.21.0/previews/`），抽检 `Play.png`、`Play-small.png`、`Matrix-detail-small.png`、`Granular.png`，底栏版本号显示 `ANYVOC / 0.21.0`，`1120×760` 与 `1008×684` 均无文字裁切或重叠。 |
| **G6. 工具自检与 CI 说明** | **PASS（本地）** | `AnyvocRealtimeProbe --help`、分析器自检（20 项）、缓存比较器自检（12 项）、运行器测试（7 项）、MIDI 分配比较器自检（27 项）全部 `PASS`。本地未主动推送远端，云端 Actions 需在推送后按实际 HEAD SHA 核对。 |
| **G7. 发行包校验** | **PASS** | `dist/Anyvoc-0.21.0-Windows-x64.zip` 与 `dist/Anyvoc-0.21.0-Source.zip` 通过 `scripts/verify-release.py` 完整性校验，包外权威报告为 `dist/Anyvoc-0.21.0-PackageVerification.json`。 |
| **离线基准对比** | **PASS** | 所有 `CHECKSUM` 与 `0.20.4` 完全一致且全面加速：Chaos Lorenz 1000Hz `0.6126 → 0.3503`（**-42.8%**）、Rössler 1000Hz `0.6095 → 0.3323`（**-45.5%**）、未路由 Rössler `0.5605 → 0.2634`（**-53.0%**）；Matrix 32 曲率每声部 `0.5395 → 0.4608`；Macro 32 曲率反馈 `0.5298 → 0.5009`。 |
| **实机实时回调验证** | **PASS** | 详见 [REALTIME-0.21.0.md](REALTIME-0.21.0.md)：`48 kHz / 256` 下 202,500 块总超预算由 `0.20.4` 的 **214 次降至 15 次（-93.0%）**，其中 `baseline`、`unison`、`chaos`、`chaos-rossler`、`granular` 五大场景及 `144` 帧低缓冲下该五类场景全部为 **0 超预算**。 |

## 三、正式构建产物身份

| 产物 | SHA-256 |
| --- | --- |
| `Standalone/Anyvoc.exe` | `af94f1bfe2a33e6c29d4ccf9eac709fd372520a59fd27064a3511def0a09743d` |
| `VST3/.../Anyvoc.vst3` | `7f4c3302c1077f7e04d37ea6ea50cdfba75d83dba1ee6b61b66ff94da09fba10` |
| `AnyvocProcessorTests.exe` | `7deb90c3cbefe773697e0ef8e345ab17a1776c8a43d90d571a9e2e74ca960afc` |
| `AnyvocEngineTests.exe` | `20c19407f7481c9a351d8550fa3a2c22a6f6b87a5fef45a791c4b95d4fc2a03d` |
| `AnyvocRealtimeProbe.exe` | `058136e0b9b0cd3c1e7b6e2b1d79e87ee8d0e27334ab686947e38b8553cb7b37` |

## 四、诚实披露与证据边界

1. **开发中已排除的次优尝试**：首轮曾试验 600 字节栈上 `SampleOscFactors` 与 `CachedModulationSource` 内的 XMM→GPR 位转换（因栈清零与跨流水线停顿使 Macro 基准退化 `0.530 → 0.628`），以及 `evaluateModulationMatrix` 内 7 数组临时缓冲（因 `/fp:precise` 下双变量 `std::pow` 不触发 SIMD 反而增加拷贝开销），均已在进入正式构建前撤回并替换为持久缓存与 `ANYVOC_NOINLINE` 寄存器隔离方案。
2. **未替代的人工与外部硬件边界**：本轮完成了自动化回归、离线基准、`pluginval`、UI 静态预览、独立版进程并发运行及真实声卡静音回调测量；**真人耳朵主观听音评价、物理外接 MIDI 控制器硬件测试与主流 DAW 人工工程操作属于独立证据类别，未由自动化或静音探针冒充**。
