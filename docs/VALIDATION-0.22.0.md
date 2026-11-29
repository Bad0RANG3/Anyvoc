# Anyvoc 0.22.0 验证报告（Stage 2：扩展调制目标）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 2（`0.22.0`）**：调制目标从 **36 个扩到 68 个**，参数量从 **1,256 扩到 1,320**、状态 schema 从 **14 升到 15**、每行路由从 **19 字段扩到 21 字段**（镜像 **672** 个原子槽位），而在前 1,256 个宿主参数、0–35 号历史目标、0–24 号调制源、28 个工厂音色与四份核心演示的逐字节浮点音频上**零漂移**。

## 一、核心改动范围

1. **2A. 参数与状态扩展（纯尾部追加）**：
   - [PluginProcessor.cpp](../Source/PluginProcessor.cpp)：32 行路由各追加 `modNExtEnabled`（bool，默认 `false`）与 `modNExtTarget`（choice，默认 0，version hint **15**）两个参数，位置固定在既有 `modN MacroTarget` 之后，因此 `0..1255` 的全部参数 ID、顺序、范围、默认值与 version hint 与 0.21.0 完全相同。新增 32 项目标名表按 `Osc A/B/C Level(36-38) → Pan(39-41) → Detune(42-44) → Fine(45-47) → Grain Size(48-50) → Grain Density(51-53) → Grain Spray(54-56) → Sub Level(57) → Noise Level(58) → Filter A/B Key Track(59-60) → Drive(61) → Chorus Mix(62) → Delay Mix(63) → Delay Time(64) → Delay Feedback(65) → Reverb Mix(66) → Reverb Size(67)` 排列。
   - 目标优先级固定为 **`Ext > Macro > LfoPhase > Warp > DestBank > Dest`**：启用 `ExtEnabled` 时原子清空其余五层，因此新版新增的第六层不会抢走旧工程里已有的宏、LFO 相位或 Warp 路由。
   - `storedRouteFieldCount` 由 **19 → 21**，`publishedRouteFields` 由 608 → **672**；schema 15 遇到缺字段、重复字段或越界值**原子拒绝**，schema 14 旧状态按明确默认值迁移。
2. **2B. DSP 落地（[SynthEngine.cpp](../Source/SynthEngine.cpp)、[ModulationRoute.h](../Source/ModulationRoute.h)）**：
   - 每声部窃听目标：三振荡器 `Level/Pan/Detune/Fine`、颗粒 `Size/Density/Spray`、`Sub`、`Noise`、双滤波 `Key Track`。
   - 全局效果目标 61–67：跨全部发声声部**取平均**后经 **15 ms** 一阶平滑写入；只要存在效果路由，就把音频块切成 **16 样本**子块重算效果系数，无效果路由时保持原整块路径。
   - 扩展层读取全部由两个控制率标志（`extendedVoiceModActive`、`extendedSubNoiseModActive`）守卫，未启用时不触碰扩展半段——这是把 0.21.0 热路径性能完整保住的关键。
3. **2C. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)、[ModulationView.h](../Source/ModulationView.h)）**：
   - 矩阵目标下拉由 36 项扩到 **68 项**；SYNTH／FILTER／FX／PLAY 四页共 **15 个旋钮**注册为 `juce::DragAndDropTarget` 并绘制调制外环（`playEcho`／`playReverb`、`osc2Level/Fine/Detune/Pan`、`subLevel`、`noiseLevel`、`filterKeyTrack`、`filter2KeyTrack`、`drive`、`chorusMix`、`delayTime`、`delayFeedback`、`reverbSize`）。
   - Source Lab 新增颗粒三参数（48..56）的拖放可见性分支与 `grainControl(index)` 映射。
4. **2D. 验证工具**：
   - [RealtimeProbe.cpp](../Tests/RealtimeProbe.cpp) 新增 `matrix-extended` 与 `matrix-fx` 两个满载压测场景，[run_realtime_probe.py](../scripts/run_realtime_probe.py) 新增 `--cases` 参数（默认仍是历史六场景，保持脚本向后兼容）。
   - [analyze_realtime_probe.py](../scripts/analyze_realtime_probe.py) 的参数量常量由 1256 改为 **1320**（否则 0.22.0 快照会被判为不完整）。
   - [verify-preset-roundtrip.py](../scripts/verify-preset-roundtrip.py) 支持 schema 14／15 双口径（1,256／1,320）。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数 **1,320 个 · schema 15 · 68 目标 · 28 工厂音色**；`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **230 / 230 组全部通过（78 / 136 / 10 / 6），0 FAIL，总耗时 207.82 秒**（Engine `5.26s`、Processor `201.88s`、Wavetable `0.06s`、PresetLibrary `0.62s`）。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）与冻结 `0.20.4` 基线 **SHA-256 完全一致**；27 份 raw float32 缓存回归（9 组 fixture × 3 采样率 × 3 缓冲，`3,250,368` 字节）`audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []`；`analyze-chaos-demo.py` 与 `analyze-macro-demo.py` 均 `PASS`。证据在 `build/g3-0.22.0-opt/`。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate-in-process --skip-gui-tests` 退出码 0，末尾 `SUCCESS`，random seed `0x53014f5`；日志 [pluginval-0.22.0.txt](pluginval-0.22.0.txt)。 |
| **G5. UI 静态布局回归** | **PASS** | 重新生成全部 **92 张** PNG（`build/previews-0.22.0/`，9,212,027 字节）；1120×760、1008×684、1568×1064 三种尺寸无裁切或重叠，底栏版本号显示 `ANYVOC / 0.22.0`；矩阵下拉实际条目数 **68**，36–67 每个目标都能被选中并回读。 |
| **G6. 工具自检与 CI 说明** | **PASS** | 本地：`analyze_realtime_probe.py --self-test` 通过；`verify-release.py --self-test-paths` 报告 `4 canonical names, 21 rejected names, case alias rejection passed`；`AnyvocRealtimeProbe --list` 正确枚举 8 个场景。云端：提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa` 的 Actions 运行 `46295228019` **success**，四套 CTest **230 组（78／136／10／6）**、分析器 20 项、缓存比较器 12 项、运行器 7 项、MIDI 分配比较器 27 项全部通过，7 成员附件逐字节归档于 [0.22.0 云端 CI](GITHUB-CI-0.22.0.md)。云端未开音频设备、未跑 pluginval，故本行不延伸为实时或宿主验收结论。 |
| **G7. 发行包校验** | **PASS** | `dist/Anyvoc-0.22.0-Windows-x64.zip` 与 `dist/Anyvoc-0.22.0-Source.zip` 通过 `scripts/verify-release.py` 的路径安全唯一、CRC、精确文件集合、逐文件内容、PE 版本与必需演示／文档校验；包外权威报告为 `dist/Anyvoc-0.22.0-PackageVerification.json`。 |
| **目标覆盖率（Stage 2 专项）** | **PASS** | 36–67 每个目标都有独立数学／音频参考测试（无调制 vs 正向 vs 负向 vs AUX 门控 vs 旁通），与「直接改写基础参数」的 oracle 比对，全部 `audioDifference < 1.0e-6`；不存在「菜单里有选项但声音没接通」的目标。 |
| **离线基准对比** | **PASS** | 用 `git worktree` 检出 `98847da` 单独构建 0.21.0，与本版**交替各跑 3 轮**：两侧 `CHECKSUM` 完全一致（matrix `0.204156`、macros `0.039300`），证明执行的是同一条 DSP 指令流。矩阵四场景中位数 `0.062798→0.063093`、`0.085853→0.085597`、`0.180098→0.179602`、`0.461577→0.463447`（最大偏差 +0.41%）；宏四场景 `0.156436→0.152017`、`0.505365→0.510944`、`0.249743→0.242912`、`0.267933→0.258290`（三快一略慢 +1.10%）。 |
| **实机实时回调验证** | **PASS** | 详见 [REALTIME-0.22.0.md](REALTIME-0.22.0.md)：48 kHz／256 帧、8 场景 × 60 秒 × 3 轮 = 24 次采样、270,000 块全部 `valid`；新增的 `matrix-extended`（32 路扩展目标 + 400 Hz 音频速率 LFO）与 `matrix-fx`（32 路全局 FX 目标）均 **0 次超预算**，最大单块 4.658／3.636 ms（预算 5.333 ms）。 |

## 三、正式构建产物身份

| 产物 | SHA-256 | 版本 |
| --- | --- | --- |
| `Standalone/Anyvoc.exe` | `ddab6860bc9c89c09656995bd00b64fbe07e7744615d09d7e9d20e4b9e5c1c2c` | 0.22.0 |
| `VST3/.../Anyvoc.vst3` | `6ed09b192ae741e541eab9d14259fe7ed9f7c64542762248093b43d17a110429` | 0.22.0 |
| `AnyvocProcessorTests.exe` | `038508a6448b0485abea3163a8feef33d589115b5b19a70de1ab28f0fa7464f0` | 0.22.0 |
| `AnyvocEngineTests.exe` | `c6a6a494b03346abf8db52c2ee0d051a5b77ab5168d569720353c2956d4b5050` | 0.22.0 |
| `AnyvocRealtimeProbe.exe` | `4578befefbd6b111fe0973f05d773f13439ee73555637b164c16296e14b2ec1a` | 0.22.0 |

`AnyvocRealtimeProbe.exe` 的这一份哈希同时是 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 中 24 次正式采集的绑定身份。

**云端复核**：提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa`（`Merge feat/stage2-mod-targets (0.22.0)`）的 Actions 运行 [`46295228019`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46295228019) 于 2026-11-29 18:26:23–18:42:57 UTC 完整成功（16 分 31 秒）：Release 构建、四套 CTest **230 组（78／136／10／6，JUnit 计 225.176 秒）**、分析器 20 项、缓存比较器 12 项、运行器 7 项、MIDI 分配比较器 27 项全绿，7 成员附件（12,067 字节，`d85cb048…614d`）已逐字节归档到 [GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md)。云端与本地是**两套独立证据**：本机 230 组耗时 207.82 秒、由 `windows-2022` 之外的本地 MSVC 19.44 构建；两边组数一致但不等价，且云端未开音频设备、未跑 pluginval。

## 四、诚实披露与证据边界

1. **开发中已排除的次优尝试**：首版扩展层实现把 `mod` 数组从 36 项零初始化扩到 68 项，并让每个音频块都声明 FX 累加器与活动声部计数；离线 A/B 实测矩阵四场景退步 **1.5–4%**。据此改为：扩展半段不参与逐次清零（只有 `extendedVoiceModActive || hasGlobalFxMod` 时才填）、FX 累加器与计数提升为成员、扩展读取全部由控制率标志短路、`detuneMod`/`fineMod` 在未启用时恒为零。改后回退归零。**另一次失败尝试**：最初把 `matrix-extended` 的目标分配写成模式取模（`(r*7+3)%25`），实测 32 条路由只覆盖 26 个不同目标，漏掉 57 号 `Sub Level`；改为 `route r → 目标 36+r` 的严格一一对应后 32 个目标全覆盖。
2. **`matrix` 场景超预算计数不可作为版本判据**：本轮 `matrix` 记录 32 次超预算，而 0.21.0 历史记录为 15 次。同机交替 A/B 显示，**0.21.0 自己的同一个 EXE** 在今天跑出 54 次、均值却只差 0.2%（2.705 vs 2.699 ms），p99 区间完全重叠。该计数由 Windows 11 WASAPI 共享模式下的线程抢占与内核 DPC 墙钟暂停决定。`analyze_realtime_probe.py` 的 PASS 判据不依赖超预算计数（校验记录自洽、块数完整、样本全有限、清空前非静音／清空后静音），24 份全部 `PASS`。
3. **未替代的人工与外部硬件边界**：本轮完成了自动化回归、逐字节音频回归、离线同机 A/B 基准、`pluginval`、92 张 UI 静态预览、8 场景实机静音回调测量与发行包校验；**真人耳朵主观听音、物理外接 MIDI／MPE 控制器、ASIO 独占低延迟、主流 DAW 工程操作、macOS／AU／AAX 属于独立证据类别，未由自动化或静音探针冒充**。静音探针证明回调耗时与数值有限性，不证明驱动零掉音（`native_xruns.supported == false`，24 份记录 `no_dropouts_proven` 均为 `false`）。
4. **逐字节回归的覆盖范围**：四份演示与 27 份缓存 fixture 是固定的、有明确段落语义的回归装置，证明这些固定信号未被改动；它**不**代表任意音色、任意素材或任意宿主配置下的音频等价性。
