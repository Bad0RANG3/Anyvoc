# 开发交接（2026-12-01）

日期：**2026-12-01 07:00（Asia/Shanghai）**。本轮按 [分阶段开发计划](DEVELOPMENT_PLAN.md) 从 0.26.0 继续推进。**Stage 0、Stage 1（`0.21.0`）、Stage 2（`0.22.0` / schema 15）、Stage 3A（`0.23.0` / schema 16）、Stage 3B（`0.23.5` / schema 17）、Stage 3C（`0.24.0` / schema 18）、Stage 4A（`0.25.0` / schema 19）、Stage 4B（`0.25.5` / schema 20）、Stage 4C（`0.26.0` / schema 21）、Stage 5（`0.27.0` / schema 23）均已完成、通过全部门禁并已打包。** 上一份交接（0.26.0）保存在 Git 历史 `c2a9dc3`；Stage 4C 的完成版交接保存在 `43175e0`。

> [!IMPORTANT]
> 1. 0.27.0 在 `main` 上直接完成（自 `c2a9dc3` 起改 `Source/StateVariableFilter.h`、`Source/SynthEngine.h/.cpp`、`Source/PluginProcessor.cpp`、`Source/PluginEditor.cpp`、`CMakeLists.txt`、`Tests/EngineTests.cpp`、`Tests/ProcessorTests.cpp` 并新增 `docs/FILTERS.md`、`docs/QUALITY.md`、`docs/reports/`、`scripts/run_quality_matrix.py`）。**Stage 5 的合入与推送状态以本轮最后的 `git log`／Actions 核对为准**。
> 2. 0.27.0 的 9 个 PE 产物、98 张预览、发行包、四份定量报告全部落在 `build/`、`dist/` 下，这两个目录被 Git 忽略；**可回溯的部分是 `docs/images/`（98 张界面图）、`docs/FILTERS.md`、`docs/QUALITY.md`、`docs/VALIDATION-0.27.0.md`、`docs/reports/*.json` 与 `scripts/run_quality_matrix.py`**，其余只能在本机复现。
> 3. 0.27.0 **本地门禁全绿**（290 组、pluginval **strictness 10** `--random-seed 0x1cb5a5 --validate-in-process`、四演示与 27 份缓存回归逐字节一致、98 张预览、56+12 个定量 case），**云端 CI 已登记**（运行 [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188) `success`，21 分 16 秒，290 组，见 [GITHUB-CI-0.27.0.md](GITHUB-CI-0.27.0.md)）；对照是 0.26.0 在 `43175e057d67` 运行 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905)。云端结论不覆盖 pluginval、预览图与声卡测量。**本版未新增声卡采集**，沿用 0.25.0 的 `rack-fx` 记录。

## 一、仓库与环境

| 项目 | 当前状态 |
| --- | --- |
| 分支 | `main`（自 `aba1cf2` 分出工作树改动，未另开分支） |
| 版本 | `0.27.0` · schema **23** · 宿主参数 **1,384** · 调制源 **28** · 调制目标 **68** · 每行路由 **21** 字段 · 效果槽位 **8** · 效果总线 **3** · 时间线参数 **4** · MPE 参数 **4** · 滤波模型参数 **2** · 质量参数 **3** |
| Git 作者 | 已在仓库本地配置 `Bad0RANG3 <110911829+Bad0RANG3@users.noreply.github.com>` |
| JUCE | 子模块固定 `29396c22c93392d6738e021b83196283d6e4d850`（8.0.12），未改动 |
| CMake | 不在默认 PATH。每条构建命令前先执行：`$env:PATH = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;$env:PATH"` |
| 工具链 | VS 2022 BuildTools，MSVC 19.44.35228，Windows SDK 10.0.26100，CMake 3.31.6 |
| pluginval | `tools/pluginval/pluginval.exe`（v1.0.4，目录被 Git 忽略） |
| 声卡 | `扬声器 (NICEHCK HiFi Audio)`，WASAPI 共享，仅 48000 Hz，缓冲 144–2048 帧 |
| 本机 DAW | `C:\Program Files\Image-Line\FL Studio 2025`（尚未用于任何验收） |

## 二、已完成的阶段

### Stage 0：0.20.4 收口（提交 `72c631a`）

| 项目 | 结果 |
| --- | --- |
| 云端 CI | Actions 运行 `44302253865`，对应 `af1ebdd`，success；220 组 CTest 与 20/12/7/27 项工具自检通过。见 [GITHUB-CI-0.20.4.md](GITHUB-CI-0.20.4.md) |
| 本地回归 | 220/220 CTest，pluginval strictness 5 通过，生成 92 张预览图 |
| 冻结基线 | `build/frozen-0.20.4-baseline/`（4 份演示 WAV）；`build/frozen-0.20.4-cache-regression/`（27 份 raw float32 + manifest） |
| 实机回调基线 | 6 种负载 × 60 秒 × 3 轮，共 202,500 块，超预算 **214** 次，见 [REALTIME-0.20.4.md](REALTIME-0.20.4.md) |
| 发行包 | `dist/Anyvoc-0.20.4-*`，`verify-release.py` 通过，**已冻结** |

**未完成：** 计划 Stage 0 中的独立版 S01–S12 **真人听音验收没有做**；只做了窗口启动和正常关闭的冒烟检查。这一项至今仍未做。

### Stage 1：0.21.0 实时性能与可靠性（提交 `dd07a4b`，合并 `98847da`）

| 项目 | 结果 |
| --- | --- |
| DSP 优化 | Chaos LFO 的 `pointX()` 与多步 RK4、未路由 LFO 惰性求值、跨声部共享振荡器控制缓存、颗粒内循环、`ANYVOC_NOINLINE` 隔离热点函数 |
| 逐字节等价 | 4 份演示 WAV 与 27 份缓存回归音频**和 0.20.4 逐字节相同** |
| 新增测试 | 4 组：多素材重启恢复、损坏素材容错、ARP/踏板/抢音压力、MIDI 缓冲容量；CTest **224/224** |
| 实机回调 | 202,500 块中超预算 **214 → 15**；`matrix` 剩 15 次 |
| 文档 | [VALIDATION-0.21.0.md](VALIDATION-0.21.0.md)、[REALTIME-0.21.0.md](REALTIME-0.21.0.md) |
| 发行包 | `dist/Anyvoc-0.21.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |

### Stage 2：0.22.0 扩展调制目标（提交 `3c4ecf1`，合并 `7f6d8da`，文档修正 `cf2bcc8`）

| 项目 | 结果 |
| --- | --- |
| 参数与状态 | 目标 **36 → 68**，参数 **1,256 → 1,320**（每行尾部追加 `modNExtEnabled`/`modNExtTarget`，version hint 15），`storedRouteFieldCount` **19 → 21**，`publishedRouteFields` 608 → **672**，schema **14 → 15**。前 1,256 个参数与 0–35 号目标、0–24 号调制源零重排 |
| 目标优先级 | `Ext > Macro > LfoPhase > Warp > DestBank > Dest`；启用 Ext 时原子清空其余五层，旧工程路由不被抢占 |
| DSP | 每声部：三振荡器 Level/Pan/Detune/Fine、颗粒 Size/Density/Spray、Sub、Noise、双滤波 Key Track；全局 FX 61–67 按发声声部取平均 + 15 ms 平滑，仅在存在 FX 路由时切 16 样本子块 |
| 全量测试 | **230/230（78 / 136 / 10 / 6）**，0 FAIL，207.82 秒 |
| 逐字节回归 | 4 份演示 SHA-256 与冻结 0.20.4 **完全一致**；27 份 raw float32 `audio_bytes_exact: true`；Chaos／Macro 独立分析均 `PASS` |
| pluginval | strictness 5 `SUCCESS`，seed `0x53014f5`，日志 [pluginval-0.22.0.txt](pluginval-0.22.0.txt) |
| 实机回调 | 8 场景 × 60 秒 × 3 轮 = 24 次采集、270,000 块全部 `valid`；新增 `matrix-extended` 与 `matrix-fx` **各 0 超预算** |
| 云端 CI | `main` = `7f6d8da`，运行 `46295228019` success（16 分 31 秒），7 成员附件逐字节归档为 `docs/github-ci-0.22.0-*`，见 [GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md) |
| 发行包 | `dist/Anyvoc-0.22.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |

### Stage 3A：0.23.0 音质与波表编辑升级（已收口）

| 项目 | 结果 |
| --- | --- |
| 插值内核 | 新增四点 Catmull-Rom 读法（`cubicBlend`/`periodicCubic`/`readTableHigh`/`readAudioHigh`），覆盖波表级内相位、样本位置、颗粒 grain 三条读取路径；warped/cross-warped 读取也一并分派 |
| 质量开关 | `OscSettings::highQuality` → 宿主参数 `osc1..3HighQuality`（`AudioParameterBool`，version hint **16**），参数 **1,320 → 1,323**、schema **15 → 16**；前 1,320 个参数与全部路由字段零重排 |
| 逐字节保真 | 默认关。四份演示 SHA-256 与冻结 0.20.4 **完全一致**，27 份缓存回归 `audio_bytes_exact: true` |
| 波表编辑器 | 公式生成器（`Source/WavetableFormula.h/.cpp`，变量 `t`、常量 `pi/tau/e`、`+ - * / % ^`、19 个函数、长度 512／深度 32 上限）+ 三个新帧工具 `ALIGN PHASE`、`SMOOTH SPECTRUM`（保留 1–8 次谐波）、`CROSSFADE`（与下一帧 50% 混合）；Lab 里共 7 个处理按钮 + 公式框 + `GENERATE` |
| 导入健壮性 | `ImportReport` 回报源采样率／位深／整型或浮点／是否重采样／失败原因；采样 16/24/32-bit int 与 32-bit float 全部覆盖测试 |
| 混叠量化 | `AnyvocEngineTests --aliasing-report`（Hann 16384 点 FFT + 5-bin notch + 单音最小二乘拟合），14 个用例，归档 [aliasing-report-0.23.0.json](aliasing-report-0.23.0.json)；24 kHz 源 6 kHz 纯音在 ×1.498 变调下 **−26.39 → −42.84 dB（+16.45 dB）** |
| CPU 代价 | `AnyvocEngineTests --benchmark-interpolation`：采样 +4.31%／+4.01%，颗粒 **+41.06%**，16 声部波表 unison **+54.10%** |
| 全量测试 | **236/236（79 / 139 / 12 / 6）**，0 FAIL，204.78 秒 |
| pluginval | strictness 5 `SUCCESS`，seed **`0x50173ef`**，日志 [pluginval-0.23.0.txt](pluginval-0.23.0.txt) |
| 预览图 | 92 张全量重生成；84 张与上一版逐字节相同，8 张（LFO 曲线／Chaos 动态页）因实时轨迹噪声不同而重写；已替换 `docs/images/` |
| 文档 | [VALIDATION-0.23.0.md](VALIDATION-0.23.0.md)、[AUDIO_QUALITY.md](AUDIO_QUALITY.md)、[GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)；STATUS／README／BUILDING／TESTING／ROADMAP／USER_GUIDE／DEVELOPMENT_PLAN／VALIDATION 全部改为 0.23.0 口径 |
| 发行包 | `dist/Anyvoc-0.23.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |
| 云端 CI | `main` = `f4ebac1`，运行 `46310022758` success（16 分 32 秒）：236 组（79／139／12／6，JUnit 232.153 秒）+ 20／12／7／27 项工具自检；7 成员附件 12,492 字节逐字节归档为 `docs/github-ci-0.23.0-*` |

**与计划完成标准的差距，需如实保留：**

- 「完整资源快照」只做到**逐帧撤销**（`WavetableDocument` 的 undo 历史，上限 20 步），**没有做整个资源（多帧 + 相位 + 谐波批量）的一次性快照与恢复**。Stage 3A 的 Exit Gate 已按此打勾并注明未完成项。
- 插值升级只做到 **4 点 Catmull-Rom**，**没有做带限 Sinc 重采样**。混叠报告已量化说明：多 partial 与 Warp 场景的带外能量由 mip 带限与 Warp 自身谐波决定，换更宽的核收益接近 0；真正的带限重采样留给后续阶段。
- 0.23.0 **没有重跑 60 秒实机回调采集**，实时数据沿用 0.22.0 的 `build/realtime-probe-0.22.0`（EXE 哈希不同，不能直接引用为 0.23.0 结论）。HQ 开启后的实时表现只有离线 `wall/audio` 数字。
- 0.23.0 **已推送，云端 CI 已成功**：`main` = `f4ebac1`，运行 `46310022758`，236 组（79／139／12／6）+ 20／12／7／27 项工具自检全绿，7 成员附件（12,492 字节）逐字节归档为 `docs/github-ci-0.23.0-*` 并记入 [GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)。云端仍未开音频设备，也未跑 pluginval、混叠报告或插值基准。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW（FL Studio）工程验收、独立版退出重启手工流程，全部仍未做。
- 96 kHz 实测仍不可做：设备在共享模式下只开放 48 kHz。

### Stage 3B：0.23.5 多采样与 SFZ 键区（已收口；`ampeg_*` 遗留项已在 3C 结清）

| 项目 | 结果 |
| --- | --- |
| SFZ 读取器 | 新文件 `Source/SfzInstrument.h/.cpp`（95 + ~515 行）：`SfzParser` 支持 4 header（`control`／`global`／`group`／`region`，逐层继承）、**22 opcode**、30 个显式忽略项；未知名字只警告一次；文件 2 MB / 512 region / 文本 4 MB 上限；14 条硬性拒绝规则。支持范围冻结在 [SFZ_SUBSET.md](SFZ_SUBSET.md)，由 `Tests/SfzTests.cpp` 的 `testDocumentedOpcodeListMatchesTheReader` 守护不漂移 |
| 路径安全 | 两步判定（**先拒绝再解析**）：`safeRelativePath` 拒 `..`、以 `/` 或 `\` 开头、第二位 `:`；随后把绝对路径规范化，要求 `startsWith(canonicalRoot)`。两步都在读取任何音频之前完成 |
| 多采样引擎 | `Source/SampleData.h` 抽出 `SampleData`；`SynthEngine.h` 新增 `SampleZone`／`SampleMap`；`OscSettings::mode == 3` 为 Multisample。`Voice` 新增 `zoneSample/zoneRootNote/zoneGain/zonePan`，`voiceSource()` 统一取源；音频线程每块 `atomic_load` map，变化即重置声部；**音频线程零分配** |
| 修掉的真缺陷 | ①`sampleOscillator` 原读 `settings.sampleLoop/sampleReverse` 而非 `state.loop/reverse`，导致 zone 自带循环点完全不生效；②`getSamplePreview` 原取 map 里第一个有音频的 zone，若该 zone 增益极小（`volume=-96` 层 ≈1.58e-5）预览恒为 0、波形区整片空白——改为优先返回第一个 `zone.gain > 0.001f` 的区域 |
| 桥接 | `buildSampleMap()` 按绝对路径去重解码，每个采样走与 WAV 导入相同的守卫链（64 MB／reader／1–2 声道／8–192 kHz／2 帧–20 秒／非有限样本拒绝），重采样到 48 kHz 后 `encodeSample` 成 24-bit WAV；单乐器编码后超过 **16 MB**、三个振荡器合计超过 **32 MB** 直接报错，导入与恢复用同一个数。`importSfzWithReport()` 用 `SoundHistory::Scope` + `ExternalPublication`，成功消息 `"Loaded N regions from M samples."` |
| 工程自包含 | `createState()` 新增 `<SAMPLEMAP osc name root embedded warnings>`，子节点 `<SOURCE path name wav>` 与 `<ZONE source lowKey highKey lowVelocity highVelocity keyCenter tune gain pan loop loopStart loopEnd>`；WAV 以 base64 嵌入，**删掉原始采样目录工程仍能还原** |
| 状态兼容 | `schemaVersion` **16 → 17**；`restoreState` 接受 `1..17`，`version>=17` 才解析 `<SAMPLEMAP>`；坏 map（缺 source／索引越界／键区反向／`loopStart="12abc"`／坏 base64）**原子拒绝**；缺三个新参数时按默认补齐 |
| 撤销粒度 | `SoundHistory` 资产槽 6 → **9**（3 波表 + 3 采样 + 3 多采样），`AssetState` 增 `map` 字段，`sameAsset` 先比 map 指针；一次 SFZ 导入 = 一步撤销 |
| 参数与四态 | 尾部追加 3 个 `AudioParameterBool` `osc1..3Multisample`（version hint **17**，默认 false，label `SFZ instrument`），参数 **1,323 → 1,326**。**`oscNMode` 保持三项**——加 choice 项会改变旧工程的归一化映射；第四态由 `setSourceMode(oscillator, mode)` 在一个撤销步骤里同时写 choice 与开关 |
| 界面 | 新 `class SourceModeChoice`（四态下拉，componentID `oscNSourceMode`）用在 SYNTH 页与 Source Lab；WAV 按钮与 WaveDisplay 拖放同时接受 `.wav` 与 `.sfz`；导入 SFZ 成功后自动切 Multisample；`paintSynth`／`OscillatorDetail::paint` 支持第四态文案 |
| 新增测试 | Processor 由 139 → **145** 组：SFZ 导入建图、17 条拒绝路径、状态往返（删源目录仍发声）、11 个坏状态、四态与撤销、音频预算；新增 `Tests/SfzTests.cpp` **8 组**。CTest **246 → 252** |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**；27 份缓存回归 `audio_bytes_exact: true`（3,250,368 字节） |
| pluginval | strictness 5 `SUCCESS`，seed **`0x1cb5a5`**，日志 [pluginval-0.23.5.txt](pluginval-0.23.5.txt) |
| 预览图 | 92 张全量重生成并替换 `docs/images/`。**首轮出图暴露真缺陷**：`SourceModeChoice` 缺 `resized()`，内嵌 `ComboBox` 一直 0×0、SYNTH 页看不到模式控件——补 `resized()` 后重建 |
| 文档 | [VALIDATION-0.23.5.md](VALIDATION-0.23.5.md)、[SFZ_SUBSET.md](SFZ_SUBSET.md)、[GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／DEVELOPMENT_PLAN／快速开始 改为 0.23.5 口径 |
| 发行包 | `dist/Anyvoc-0.23.5-Windows`、`-Windows-x64.zip`、`-Source.zip` 与包外 `-PackageVerification.json`；四项一致性标志全 `true`、两份 ZIP 的 CRC／safe_unique_paths／exact_file_set 全 PASS。**逐字节数与 SHA-256 不写进本文档**——文档本身就是包内文件，写下哈希会随下一次文档改动立刻失效；权威数字只取 `dist/Anyvoc-0.23.5-PackageVerification.json` |
| 云端 CI | 四次 success：`main` = `85edf363`（运行 `46332312413`，18 分 41 秒）、归档提交 `68cbd723`（运行 `46334896965`，14 分 45 秒）与打包修复提交 `606b7c6`（运行 `46337469804`，19 分 39 秒）各 251 组（当时规模），音频预算修复提交 `b586b81`（运行 `46345075854`，17 分 55 秒）为 **252 组**；四次均含 20／12／7／27 项自检，前三次用例名集合逐行相同，第四次多出 `Multisample audio budgets`；32 个成员逐字节归档为 `docs/github-ci-0.23.5-*`／`-run2-*`／`-run3-*`／`-run4-*`，见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md) |

**与计划完成标准的差距，需如实保留：**

- **`ampeg_*` 没有逐区域生效**：SFZ 的 `ampeg_attack/decay/sustain/release` 被读取、校验、拒绝越界值，但没有写进区域。Anyvoc 的放大包络是**声部级单例**（`Voice::amp` + 单份 `EnvelopeRates` + `updateEnvelopeModels` 统一 `prepare`），要逐区域包络必须给声部加包络数组并改写速率表——属 Stage 3C 改动量。当前行为是区域沿用振荡器所属声部的放大包络，[SFZ_SUBSET.md](SFZ_SUBSET.md) 已如实写明。
- **多采样规模实测只覆盖一条路径**：--multisample-scale 记录了 64 键区／58.6 MB 源库的导入 1.20 秒／保存 0.10 秒／恢复 0.09 秒、存储 14.6 MB、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718。这是**离线渲染**，没有声卡回调下的 60 秒采集，也没有 ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合。
- **没有真实进程重启**：状态往返用的是同一进程内的新处理器实例 + 删源目录，不是关掉独立版再启动。
- **`loop_start/loop_end` 不随重采样缩放**：存的是源文件帧号，重采样到 48 kHz 后原样保留（不越界，两侧都校验）。这是为了让同一份 `.sfz` 在不同源采样率下有相同的**时间位置语义**，代价是 >48 kHz 源上循环点会偏后。
- **没有重跑 60 秒实机探针**：多采样与 Sample 共用 `sampleOscillator` 路径，默认工程不含 `.sfz`，实机数据沿用 0.22.0；开启多采样后的实时开销没有三轮数据。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW 工程验收、独立版退出重启手工流程，全部仍未做。

### Stage 3C：0.24.0 频谱声源（本轮完成）

| 项目 | 结果 |
| --- | --- |
| 分析内核 | 新文件 `Source/SpectralAnalysis.h/.cpp`：STFT（2,048 点 Hann／512 跳距／1,025 bin），幅度与相位量化成每 bin 4 字节的 `SpectralFrameCache`，`Σw²` 归一化（`steadyScale = 2/3`）。上限 20 秒／8,192 帧；拒绝 8–192 kHz 之外、少于 2,048 采样、多声道先平均成单声道 |
| 重合成 | `SpectralVoice` 用 Laroche–Dolson 同相锁定（每帧两趟爬山让 bin 归属能量最大的邻域峰，**相位累加每区域只能做一次**），独立变速（扫描头逐样本积分，`head = position + travelled`）与变调（源 bin 划分、`ratio<1` 时对覆盖区幅度求和、`ratio≥1` 时线性插值并乘 `sqrt(ratio)`）。`latencySamples = 0` |
| 引擎接入 | `OscSettings::mode == 4`；新增 `spectralSpeed`（0–4，1 = 原速、0 = 冻结）、`spectralFormant`（±24 半音，只移共振峰）、`spectralTilt`（±1，改亮度）。`Voice` 持 `std::array<SpectralVoice,3>` 与 `std::array<double,3> spectralHead`（扫描头放声部而非振荡器，改 Speed 不回溯已走音符） |
| 参数与状态 | 尾部追加 12 个参数（version hint **18**）：`osc1..3Spectral`（bool）、`SpectralSpeed`（0–4，默认 1）、`SpectralFormant`（±24，默认 0）、`SpectralTilt`（±1，默认 0）。参数 **1,326 → 1,338**，schema **17 → 18**。`oscNMode` 仍然三项，第五态由 `oscNSpectral` 承载 |
| 状态自包含 | `<SPECTRAL osc frames rate>` 只写标记，**不落盘 15 MB 级的 STFT**——分析是嵌入录音的确定函数。恢复时 marker 存在但没有音频直接拒绝；帧数／采样率越界、重复 marker 也整份拒绝 |
| 真实频谱图 | `WaveDisplay::ensureSpectrogram` 按 `getSpectralRevision` 与图像尺寸缓存，逐像素映射。**两处真实缺陷由预览图暴露**：频率轴原本线性，音乐内容全压在底部一行 → 改对数轴（40 Hz–`min(sr/2, 20 kHz)`）；亮度原本 `sqrt(幅度)` → 改 −60 dB 映射 |
| 界面 | 五态下拉（`SourceModeChoice` 加第五项，componentID 不变）；SOURCE LAB 里 GRAIN 与 SPECTRAL 两组旋钮同排 → **原用 `setAlpha(0.3f)` 幽灵化导致两套标签叠印不可读，改为按模式 `setVisible`**；SYNTH 页 position caption 补 `ZONE`／`POSITION` 两支并把 mode 来源改为 `effectiveMode`（否则 Multisample 也显示 CENTRE） |
| 结清 3B 遗留项① | `ampeg_*` 现在**逐区域生效**：`SfzRegion`／`SampleZone` 增 `hasAmpEnvelope` 标记，`Voice` 增 `zoneAmp[3]`／`zoneAmpSettings[3]`／`zoneAmpRates[3]`／`zoneEnvActive[3]`，note-on 时按当前 BPM 现算速率。**没写过 `ampeg_*` 的区域继续走全局包络**，因此 0.23.5 及更早的渲染逐字节不变——靠标记而不是靠四个默认值猜 |
| 新增测试 | `Tests/SpectralTests.cpp` **13 组**（纯正弦、双音、脉冲串、扫频、冻结、变速、变调、静音、边界、16 复音、状态往返、状态拒绝）；Processor **145 → 149** 组（频谱三例 + `SFZ region amp envelope applies per region`）。CTest **252 → 269** |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）；27 份缓存回归 `audio_bytes_exact: true`（3,250,368 字节），`ampeg` 改动之后重跑确认 |
| pluginval | strictness 5 `SUCCESS`，seed **`0x1cb5a5`**，日志 [pluginval-0.24.0.txt](pluginval-0.24.0.txt) |
| 实机回调 | 新采集 `--case spectral`：`扬声器 (NICEHCK HiFi Audio)` 48 kHz／256，11,250 次回调／2,880,000 帧，`process` p99 **3.0434 ms**／预算 **5.333 ms**，超预算 6 次。记录 [REALTIME-0.24.0.md](REALTIME-0.24.0.md)、原始 [realtime-spectral-0.24.0.json](realtime-spectral-0.24.0.json) |
| 预览图 | **95 张**全量重生成并替换 `docs/images/`（新增 `Spectral.png`、`Spectral-Lab.png`、`Spectral-Lab-small.png`）。首轮出图暴露出上面三处界面缺陷，修完重出 |
| 文档 | [VALIDATION-0.24.0.md](VALIDATION-0.24.0.md)、[SPECTRAL.md](SPECTRAL.md)、[REALTIME-0.24.0.md](REALTIME-0.24.0.md)；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／DEVELOPMENT_PLAN／SFZ_SUBSET／快速开始 改为 0.24.0 口径 |
| 构建修复 | `CMakeLists.txt` 的 JUCE 资源依赖补丁循环漏了 `AnyvocSfzTests`，导致该 EXE 的 PE 版本一直停在 0.23.0；已补入 |
| 云端 CI | `main` = `38204c43`（`Merge Stage 3C: the spectral source`），运行 [`46375884843`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46375884843) success，20 分 4 秒：**269 组**（81／149／12／8／6／13，JUnit 258 秒）+ 20／12／7／27 项工具自检，7 成员附件 13,805 字节逐字节归档为 `docs/github-ci-0.24.0-*`，见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md) |

**与计划完成标准的差距，需如实保留：**

- **变调时单分音电平不守恒**：上移时部分分音落在输出 bin 之间，相邻 bin 按不同分析相位相加只部分相长（实测升 12 半音后 3 的倍数谐波约 0.97 倍、其余约 0.52 倍）。这是相位声码器的固有性质，不是 bug，但用户会听到音色略薄。脉冲串用例只断言「整族移动、保持有序、间隙为空」，不断言电平。
- **频谱模式只读 Unison 索引 0**：把 UNISON 推高不会加厚频谱声源（7×unison×36 KB 的缓存装不下）。
- **20 秒上限且强制单声道**：96 kHz 源在 24 kHz 以上没有内容，>20 秒的录音必须自己先裁剪。
- **分析在导入线程完成**：导入 20 秒素材会让界面停顿一次（离线 16 复音渲染 wall 0.0525 秒，分析本身未单独计时）。
- **实机采集只覆盖一条路径**：只测了频谱用法，Wavetable／Multisample 的 60 秒数据仍沿用旧版本。
- **没有真实进程重启**：状态往返仍是同一进程内的新处理器实例。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW 工程验收、独立版退出重启手工流程，全部仍未做。
## 三、本轮踩到的坑与修正（供后续参考）

1. **`Tests/ProcessorTests.cpp` 里所有「从参数表尾部倒数」的断言**必须先减去新增参数数：本轮新增 `constexpr int highQualityParameterCount = 3;`，并把 `all.size() - extendedDestinationParameterCount - N` 之类全部改成再减 3，聚合断言改成再加 3。漏掉任一处都会报「新参数被插进旧宿主自动化顺序」「did not append exactly … host controls」「A schema 10 parameter moved」这类误导性错误。
2. **`edit` 工具写文件会丢 UTF-8 BOM**：`docs/快速开始.txt` 改完必须用 `[System.IO.File]::ReadAllBytes/WriteAllBytes` 把 `EF BB BF` 补回去；用 Python 改写时用 `io.open(..., encoding='utf-8-sig', newline='')` 同时保住 BOM 与 CRLF。
3. **pluginval 是 GUI 子系统程序**：`pluginval.exe … > file 2>&1` 得到 0 字节文件和空 `$LASTEXITCODE`。必须用 `Start-Process -Wait -PassThru -NoNewWindow -RedirectStandardOutput … -RedirectStandardError …`。
4. **`ctest` 不在 PATH 时** PowerShell 会打印 CommandNotFoundException 但退出码仍为 0；要么用绝对路径 `…\CMake\bin\ctest.exe`，要么查 `$LASTEXITCODE`。
5. **FFT 长度必须 ≤ 渲染长度**：`--aliasing-report` 首版用 65536 点 FFT 配 12000 帧渲染，直接触发 `Not enough steady audio for an aliasing spectrum`。
6. **采样用例要开 `sampleLoop`**：单次触发在 0.5 秒后结束，后段全零会让混叠统计报 `The aliasing fixture was silent`。
7. **整数八度测不出插值差异**：24 kHz 源在 48 kHz 输出、根音 60 下按 note 84/96/108 演奏时步进正好是整数，根本不需要插值，增益恒为 0 dB。必须用非整数倍率（note 67/73/77）。
8. **混叠要用「带外能量」和「正弦拟合残差」两种度量**：带外能量在 mip 带限的波表与自生谐波的 Warp 上恒为 0 dB；只有低采样率源上的单音才能用拟合残差看出 16 dB 级的差别。
9. **`(Get-Content -Raw) -replace … | Set-Content -Encoding utf8` 会写坏中文 Markdown**（变 GBK 乱码）。一律用 `edit`/`write`。
10. **新增测试函数写在文件末尾容易漏命名空间闭合**，编译器报 `error C1075: “{”: 未找到匹配令牌` 时先数花括号。
11. **`Tests/ProcessorTests.cpp` 是 ASCII/Latin-1 文件**（711 KB 里只有 3 个非 ASCII 字节）：批量插入必须用 `[System.Text.Encoding]::GetEncoding(28591)` 读写 `[System.IO.File]::ReadAllBytes`，不能用 `Set-Content -Encoding utf8`，否则整份文件被改编码。
12. **同一进程里的 `render()` 不会重置引擎**：前一音符的尾音会污染下一条 rms 断言。多采样测试要先 `render(processor, 8192, {{0, allNotesOff(1)}})` 清尾音再渲染目标音。
13. **`juce::File::replaceWithData(ptr, 0)` 等于 `deleteFile()`**（见 `third_party/JUCE/modules/juce_core/files/juce_File.cpp:777-786`）：想造「1 字节垃圾文件」必须 `replaceWithData("x", 1)`。
14. **`save()` 字节比较对含浮点参数的工程不可靠**：`lfo1Rate` 在 0.05–20 Hz 上归一化，1.0 不是可精确表示的归一化值，往返后差 1 ulp（实测首个差异在偏移 8240：`1.000000238418579` vs `1.000000357627869`）。改用 `expectParameters(restored, parameters(source))`（容差 2e-5）+ 逐资产子树 `isEquivalentTo` 比较。
15. **新增 `Component` 子类必须写 `resized()`**：`SourceModeChoice` 首版漏了它，内嵌 `ComboBox` 一直 0×0，纯自动测试全绿但 SYNTH 页根本看不到模式控件——**按预览图验收能抓到这一类缺陷**。
16. **`edit` 的 `old_string` 以换行结尾而 `new_string` 没有，会把下一条语句粘到同一行**（曾出现 `raise VerificationError(...)    require(...)`），改完必须回读拼接处。
17. **预览图是唯一能抓到「控件重叠／轴映射错误」的验收手段**：`OscillatorDetail` 的 GRAIN 与 SPECTRAL 两组旋钮同排同摆位，纯自动测试全绿，但只把另一组 `setAlpha(0.3f)` 幽灵化会让两套标签叠印；频谱图原本用线性频率轴，钟声在 90 像素高的图里只剩底部一条线。**每次改界面都要重出 95 张图并逐张看，不要只看构建结果。**
18. **`WaveDisplay::ensureSpectrogram` 类的缓存必须同时比较「版本号」与「图像尺寸」**：只比版本号会在窗口缩放时留旧图；只比尺寸会在换素材时不刷新。
19. **`Tests/ProcessorTests.cpp` 是 Latin-1 且 LF 行尾**：用 `[System.Text.Encoding]::GetEncoding(28591)` 读写，拼锚点时不要用 `` `r`n ``，会一直 MISS。`String.Replace` 只有两参数重载，三参数调用会抛 MethodException。
20. **`getChildWithProperty("osc", 0)` 会命中 `<SAMPLE>` 子节点而不是 `<SPECTRAL>`**（两者都带 `osc` 属性）。查特定标记要 `hasType(...) && hasProperty("osc", ...)` 双条件。
21. **`scripts/compare-cache-regression.py` 用 `open("x")` 预留输出文件**：同名报告第二次运行直接 `FileExistsError: [Errno 17] File exists`，每次换新文件名。
22. **`AnyvocEngineTests.exe --demo <dir>` 是错的**：它把参数当**文件路径**再拼 `Anyvoc-Demo.wav`，会在仓库根建出 `--demo/` 目录。四个演示要用 `AnyvocProcessorTests.exe --demo`／`--lfo-motion-demo`／`--chaos-demo`／`--macro-demo`，各自接一个 wav 文件路径。
23. **JUCE 8 资源依赖补丁的循环目标清单要手工维护**：`CMakeLists.txt` 里 `foreach(resourceTarget IN ITEMS ...)` 漏掉某个测试 target 时，增量构建不会重跑 `Info.txt` 资源生成，该 EXE 的 PE 版本会永远停在上一个版本号。新增 target 必须同时加进这个循环。
24. **`docs/快速开始.txt` 是 UTF-8 BOM + LF，其余 docs 是 UTF-8 无 BOM**：`[System.IO.File]::WriteAllText` 一定会丢掉 BOM，改完必须手工把 `EF BB BF` 拼回去（`$blob` 前插三字节再 `WriteAllBytes`），否则 `git diff` 会把整份文件算成改写；用 Latin-1 读 UTF-8 文档会让所有 `Contains` 判断 MISS。

25. **`--demo` 之外的四个演示参数只是文件名**：`AnyvocProcessorTests.exe --demo <wav>` 等的第二个参数是**目标文件**，不是目录；`--preview <dir>` 才是目录。同一个 flag 写错类型不会报错，只会静默写入奇怪的位置。
26. **测试 EXE 的时间戳早于 `Anyvoc_SharedCode.lib` 就是过期二进制**：`cmake --build build --config Release --target Anyvoc` 只重编共享库，不重链接插件与测试；报告里出现的 SHA-256 必须来自同一次**全量**构建（`cmake --build build --config Release` 不带 target）。首次比对时 `Anyvoc.exe` 的 SHA-256 与 0.26.0 报告完全相同（`d809468d…`）就是这个坑。
27. **中文里「琶」= U+7436、「琴」= U+7434**：批量替换时写了 `\u7434` 会把「琶音器」变成「琴音器」，`Select-String` 不会报错。改完中文文档要回读关键行。

### Stage 5：0.27.0 音质精炼与多采样率稳定性（本轮完成）

| 项目 | 结果 |
| --- | --- |
| 滤波模型枚举 | `Source/SynthEngine.h:91` 新增 `enum FilterModel { filterModelSvf = 0, filterModelLadder, filterModelNotch, filterModelPeak, filterModelAllpass, filterModelFormant, filterModelComb, filterModelCount };`。**`filterModelSvf = 0` 是 0.26.0 的状态变量滤波原体，逐字符保留**，所以未改动的工程渲染出的样本一个不差；新模型只能追加，数值是保存与自动化的形式。`SynthSettings` 尾部加 `int filterModel = 0, filter2Model = 0;`（`SynthEngine.h:121`）。 |
| 滤波器内核 | `Source/SynthEngine.cpp:528` 的 `StateVariableFilter` 加 `float ladderGain, ladderFeedback;`、`std::array<float,4> ladder {};`、`std::array<float,3> bandIc1 {}, bandIc2 {}, bandA1 {}, bandA2 {}, bandA3 {};`、`std::array<float,4> bandGain {};`、`std::array<float,3> bandRatio {};`，并把 `process()` 拆成 `processLegacy(x,type)`（`:585`，0.26.0 原体逐字）、`processLadder(x,type)`（`:595`，四极零延迟反馈，`ladderFeedback = jlimit(0,4.2,4×resonance)`，反馈经 `tanh` 软限幅并把四极状态夹在 ±12，`type==1` 用 4/−6/4/−1 的二阶差分抽头）、`processBands(x)`（`:617`，三段并联带通 + 一路直通权重，Formant 的 `bandRatio={2.4,3.9,5.6}`/`bandGain={.52,.38,.26,.17}`，Comb 是另一组系数）。`sf.set()`（`:550`）按 model 分别算系数，`operator==` 扩到含 `ladder*`/`band*`。`FilterTopology` 加 `std::array<int,2> model`，`filterTopology()` 传 `{ settings.filterModel, settings.filter2Model }`。 |
| 三档质量 | `SynthEngine.h:102` 新增 `enum QualityTier { qualityDraft = 0, qualityNormal, qualityHigh, qualityTierCount };`。`SynthSettings` 尾部加 `int qualityTier = qualityNormal; int renderQualityTier = -1; bool sampleRateInvariance = false;`（`:190-199`）。`Impl::effectiveQualityTier()`（`SynthEngine.cpp:3850`）在 `offlineRendering && renderQualityTier >= 0` 时用渲染档，否则用实时档，两者都 `jlimit(0, qualityTierCount-1, …)`。 |
| 控制网格与时间窗 | `Impl::controlInterval()`（`:3864`）：`base = 16`，Draft → **32**、High → **8**，Normal 保持 **16**（正是 0.27.0 之前的参考值，所以 Normal @ 48 kHz 逐样本不变）。`sampleRateInvariance` 打开时按 `lround(base × sampleRate / 48000)` 缩放，`jmax(1, …)` 夹底。`Impl::fadeLength()`（`:3889`）同理：关 → **64**，开 → `lround(64 × rate/48000)`。`SynthEngine::getControlInterval()`/`getFadeLength()`（`:3991-3992`）暴露给测试。 |
| Draft 表读 | `Impl::draftTables()`（`:3881`）返回 `effectiveQualityTier() == qualityDraft`；`SynthEngine.cpp:2824` 与 `:2896` 的 `auto read = settings.highQuality && ! draftTables() ? readTableHigh : readTable;` 让 Draft **强制退回两点线性核**，即使振荡器开了 HQ。 |
| Drive 级过采样 | `Impl::driveOversamplingFactor()`（`:3899`）：High → **4**，其余 → 1。`FxChain::configureDriveOversampling(int maxBlock, int factor = 1)`（`:1268`）：`factor <= 1` 直接 `driveOversampler.reset()`、`driveOverFactor = 1`（回到逐样本 `tanh`）；同 factor 只 `initProcessing`；否则重建 `juce::dsp::Oversampling<float>(2, factor==2 ? 1 : 2, filterHalfBandPolyphaseIIR, true, true)` 并开 `maxBlock*4` 的 `driveInput`/`driveOutput`。`Impl::applyQualityToChains()`（`:3904`）遍历两条链下发。 |
| 离线渲染接线 | `SynthEngine::setOfflineRendering(bool offline)`（`:3994`）：值未变直接返回，变了设 `impl->offlineRendering` 再 `applyQualityToChains()`。`PluginProcessor.cpp` 的 `processBlock` 首行加 `engine.setOfflineRendering (isNonRealtime());`，宿主 bounce 才走渲染档。`prepare()`（`:1322`）在 `chain.prepare` 之后调 `configureDriveOversampling(maxBlock, driveOversamplingFactor())`；`reset`/`readSettings` 路径（`:1391`）调 `applyQualityToChains()`。 |
| 参数与状态 | `PluginProcessor.cpp:1142-1151` **尾部**追加 5 个参数：hint **22** 的 `filterModel`／`filter2Model`（Choice 7 项）与 hint **23** 的 `qualityTier`（Choice 3 项，默认 `qualityNormal`）／`renderQualityTier`（Choice 4 项 `{Follow live, Draft, Normal, High}`，默认索引 0 → 存 −1）／`sampleRateInvariance`（Bool，false）。`:1308-1311` 读入时 `renderQualityTier = index <= 0 ? -1 : index - 1`。`isFilterModelParameter`（`:128` 附近的 `id=="qualityTier" || …`）参与 backfill。参数 **1,379 → 1,384**，schema **21 → 22 → 23**，`Source/PluginProcessor.cpp:1913` 写 `state.setProperty("schemaVersion",23,nullptr)`。 |
| 界面 | FX 页新增 `QUALITY` 入口（`setComponentID("openQuality")`）与覆盖层 `class QualityPanel`（`setComponentID("qualityPanel")`）：`qualityTierChoice`（3 项）、`renderQualityTierChoice`（4 项 `{Follow live, Draft, Normal, High}`）、`sampleRateInvarianceButton` 开关、三档代价说明与 `filterModel` 语义提示；`PluginEditor.cpp:5713-5751` 读值刷新。FILTER 页的 Filter A／Filter B 各多一个 `MODEL` 下拉。`FilterResponse` 曲线按 model 变形状。 |
| 新增测试 | Engine 84 → **90**（+6：`Filter models survive audio-rate modulation, self-oscillation and hostile bursts`、`Filter models stay quantified and stable`、`Quality tiers change cost not silence`、`Quality tiers survive repeated switching`、`Sample-rate invariance keeps the timing window`、`Sample-rate invariance matches across rates`；`Sample rate pitch and envelope agreement` 为既有用例改名后的同一条）。Processor 159 → **161**（+2：`Filter models round trip, default and reach the audio`、`Render quality tiers state, migration and audio`）。CTest **290 组**（90／161／12／8／6／13），本轮实测 `Engine validation: 90 cases, 0 failure(s)` 与 `Processor validation: 161 cases, 0 failure(s)`。 |
| 三条测试教训 | ①**斜率比看的是两点 −3 dB 带宽**：`resonance=0` 时 `damping=2.0`（Q=0.5），二极点低通的实际 −3 dB 在标称截止的 **0.6436 倍**，不是 1.0 倍。②Formant／Comb 是**多带并联**，没有单一 −3 dB 穿越点，报告里必须写 `"has_cutoff": false` 而不是硬判截止误差。③`require` 只收 `std::string&`，传 `juce::String` 要 `.toStdString()`；`audioDifference` 定义在 `Tests/EngineTests.cpp:1334`，更早的用例要自带 `difference` lambda。 |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**（`3140A289`／`29A826A0`／`4885D2A3`／`1D5E9AA5`）；27 份缓存回归 `audio_bytes_exact: true`、`manifest_fields_exact: true`。**关键决策**：27 份回归按 44100／48000／96000 分成 9 组时显示 `44100 identical 0/9`、`48000 9/9`、`96000 0/9`——**没有**为此重设冻结参考，而是把三个时间窗挂到 `sampleRateInvariance` 开关（默认 false = 定点样本数 = 逐字节 PASS；打开后才按 `sampleRate/48000` 缩放）。 |
| 四份定量报告 | `docs/reports/filter-response-0.27.0.json`（56 case，worst cutoff error **0.000355054**、worst flatness **1.09262 dB**、worst slope ratio **0.002563**）、`quality-aliasing-0.27.0.json`（12 case：**Draft 与 Normal 逐位相同**；High 的收益几乎全在 44.1 kHz 的 Drive 级 **+12.07 dB**，其余 ±0.035 dB）、`quality-cost-0.27.0.json`（Draft **0.945×**、High **1.152×**；实测 `Draft 0.938774x`／`High 1.14974x`，报告值与实测一致到 3 位）、`quality-matrix-0.27.0.json`（16 组合 → **2 measured / 14 refused**，本机 WASAPI 只协商 48 kHz）。入口分别是 `AnyvocEngineTests.exe --filter-report`／`--quality-report`／`--quality-cost`（各接一个 JSON 路径）与 `scripts/run_quality_matrix.py`。另有 `chaos-analysis-0.27.0.json`、`macro-analysis-0.27.0.json`、`cache-audio-comparison-0.27.0.json`。 |
| pluginval | **`--strictness-level 10 --random-seed 0x1cb5a5 --validate-in-process` `SUCCESS`**（151 行 0 `FAILED`），日志 [pluginval-0.27.0.txt](pluginval-0.27.0.txt)（16066 B）。 |
| 预览图 | **98 张**全量重生成并替换 `docs/images/`（新增 `Quality.png`；Chaos 与 LFO-Motion-Chaos 的 6 张每次渲染外观不同——`evolveChaosPreview` 有实时时钟驱动——但**与归档图逐像素对比 `pixels>4 == 0 / 851,200`**，差异是抗锯齿亚像素抖动）。 |
| 文档 | 新建 [FILTERS.md](FILTERS.md)（七模型合同）、[QUALITY.md](QUALITY.md)（三档合同）、[VALIDATION-0.27.0.md](VALIDATION-0.27.0.md)；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／快速开始／DEVELOPMENT_PLAN／AUDIO_QUALITY 全链改口径。`scripts/verify-release.py` 加 `"0.27.0"` 条目（`headers` 含 `Source/*`、`docs/FILTERS.md`、`docs/QUALITY.md`、四份 `docs/reports/*-0.27.0.json`、`docs/VALIDATION-0.27.0.md`），`CMakeLists.txt:2` → `0.27.0`。 |
| 云端 CI | **运行 [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188)**（`success`，21 分 16 秒，290 组 + 20／12／7／27 项自检，[归档](GITHUB-CI-0.27.0.md)）。对照是 0.26.0 在 `43175e057d67` 的运行 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905)（`success`，281 组 + 20／12／7／27 项自检）。 |

**与计划完成标准的差距，需如实保留：**

- **过采样只做到 Drive 级**：Warp、FM、Fold 自身生成的谐波没有过采样保护，High 档对它们同样无效。计划允许的「Dry/Wet 双路径 + 专门混叠测试」也没做。
- **只有 4×，没有 2× 与 8×**：`configureDriveOversampling` 里 `factor == 2 ? 1 : 2` 已经预留了 2× 的分支，但没有暴露成档位。
- **44.1／88.2／96 kHz 没有逐字节证据**：`sampleRateInvariance` 打开后只有「跨采样率一致」的量化窗口测试，不是与独立参考渲染的逐字节比对；关闭时的逐字节证据**只覆盖 48 kHz**。
- **真机多采样率矩阵未达成**：`quality-matrix-0.27.0.json` 是 **2 measured / 14 refused**——本机 WASAPI 只协商 48 kHz，其余 14 个组合被设备拒绝，逐个记为拒绝而不是静默跳过。
- **High 档没有 60 秒回调采集**：`1.152×` 是稳态渲染比，**不是**音频回调预算的实测；唯一一份 60 秒实时记录仍是 0.25.0 的 `rack-fx`。
- **Draft 与 Normal 逐位相同的实测结论**说明三档当前只在控制率与表读上分档，**听觉差异要靠 Drive 级**；`quality-aliasing` 报告已写明这一点，不能宣传成「全面降混叠」。
- **`--case` 组合未补**：`scripts/analyze_realtime_probe.py:29` 的 `PARAMETER_COUNT` 仍是 **1371**（只覆盖 0.25.0 的采集口径），`verify-preset-roundtrip.py` 的 `SCHEMA_PARAMETER_COUNTS` 已补到 `{…, 20: 1375, 21: 1379, 22: 1381, 23: 1384}`。
- 真人听音、真实多采样率声卡、DAW 工程验收仍未做。

### Stage 4C：0.26.0 完整 MPE（上一轮完成）

| 项目 | 结果 |
| --- | --- |
| 合同头 | 新文件 `Source/MpeExpression.h`（130 行，纯头文件、无分配无时钟）：`mpeMaximumMemberChannels = 15`、`mpeLowerMasterChannel = 1`、`mpeUpperMasterChannel = 16`、`mpeBendRangeCount = 4`、`mpeDefaultBendRange = 2`；`mpeBendRangeSemitones(choice)` 0→12／1→24／3→96／default→48，`mpeBendRangeIndex()` 反向；`struct MpeZones { int lowerMembers, upperMembers; }` + `enabled()`／`isValid()`／`isLowerMember()`／`isUpperMember()`／`memberCount()` 与 `sanitiseMpeZones`（先各夹 0..15，和超 15 时 `upperMembers = 15 - lowerMembers`）；`struct MpeNoteExpression { float bend, slide, pressure; }` + `==`／`!=`／`sanitiseMpeExpression`；`mpeBendFromFourteenBit()`（`(clamp(v,0,16383) - 8192)/8191` 夹 ±1）与 `mpeUnitFromSevenBit()`（`clamp(v,0,127)/127`）。 |
| 调制源 | `Source/ModulationRoute.h` 的 `modulationSourceCount` 25 → **28**，新增 `mpeBendSource = 25`／`mpeSlideSource = 26`／`mpePressureSource = 27`，**追加在末尾**（旧工程 source id 不变）。`isNaturalBipolarSource()` 原只认 LFO，改为 `lfoIndexForSource (source) >= 0 || source == mpeBendSource`（bend 以 0 为静息 → 双极；slide／pressure 单极）。 |
| 引擎接线 | `Voice` 加 `MpeNoteExpression expression;`；`initialiseVoice` 里的 **`v = Voice {}` 就是抢音清理的全部契约**（复用 member 通道的旧值不可能残留），`releaseVoice()` **有意不清** expression，Release 尾巴保留弯音。`voiceBendSemitones (v)` 只在 `target.mpeEnabled` 时返回 `v.expression.bend × mpeBendRangeSemitones(mpeBendRange)`，叠加在 `pitchScale`（`Source/SynthEngine.cpp:2191`）与频谱 `semitones`（`:2627`）两处——频谱路径不读 `pitchScale`，少一处就只有波表跟着弯。三源写入 `synthSample` 的 `sources[]`（`sources[mpeBendSource]` 等三项，在 macro 循环之后、`macroReadValid` 之前）。 |
| 通道号差一（最难的一处真缺陷） | `midi()` 的 `channel = data[0] & 15` 是 **0-based 内部通道**，而 `MpeZones::isMember()` 用 1..16 的 MIDI 通道号。第一版直接把 `channel` 传进去，**所有 member 通道都被当成普通 MIDI 1.0 通道，MPE 表达完全失效**。修法：`midi()` 里加一个 `const bool memberChannel = target.mpeEnabled && target.mpeZones.isMember (static_cast<int> (channel) + 1);`，`0xE0`／`0xD0`／CC 74 三处分支统一用它。 |
| 消息分支 | `0xE0`：member 通道写 `v->expression.bend = mpeBendFromFourteenBit (a + (b << 7))`，否则仍写全局 `pitchbend[channel] = (float(a + (b<<7)) - 8192) * (2.0f/8192.0f)`。`0xD0`（**原来完全没有 aftertouch 分支**）：只有 member 通道写 `expression.pressure`。`0xB0` 的 CC 74：member 通道写 `expression.slide`，否则 `a == 1` 才写 `modwheel[channel]`。 |
| 处理器参数 | `makeParameters()` **尾部**追加 4 个 version hint **21** 参数：`mpeEnabled`（Bool，false）、`mpeBendRange`（Choice `{12,24,48,96 semitones}`，默认 `mpeDefaultBendRange` = 48）、`mpeLowerMembers`（Int 0..15，默认 7）、`mpeUpperMembers`（Int 0..15，默认 0）。参数 **1,375 → 1,379**，schema **20 → 21**，backfill 链尾加 `|| (version<21 && isMpeParameter(param->paramID))`，未来 schema 拒绝测试用 22。`readSettings` 走 `sanitiseMpeZones` 夹取，所以界面能写出的非法组合不会进引擎。 |
| 界面 | SYNTH 页新增 `MPE` 按钮（`setComponentID("openMpe")`，`buildSynth` 里用 `button(...)` 辅助函数建控件，**不能在 `paintSynth` 里 `addAndMakeVisible`**），右下角常驻 `MPE ON`／`MPE OFF` 角标；`class MpePanel`（`setComponentID("mpePanel")`，覆盖层 `{24,117,1076,461}`）画 **16 格通道条**（ch1／16 orange 描边、lower mint、upper blue）、`BEND RANGE` 下拉、`LOWER`／`UPPER` 两旋钮、三条表达维度说明与关闭时的补充行。MOD 页 `MOD SOURCES` 面板新增 `PERFORMANCE / MPE EXPRESSION` 一组三枚 chip（`MPE BEND`／`MPE SLIDE`／`MPE PRESSURE`），源选择器循环从写死的 `<= 24` 改成 `< modulationSourceCount`，否则界面上根本选不到这三个源。 |
| 新增测试 | Engine 82 → **83**：`MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility`（八段：无音 member 通道收 bend 零影响／正在发声的 member 改变 > 0.01／四档弯音范围的半程比值／pressure 与 CC 74 各自可听且非 member 通道零影响／复用声部与全新引擎逐样本相等／MPE off 时 `0xE0` 仍按 legacy 抬 8–30% 且 `0xD0`／CC 74 零影响／**MPE 开关对 zone 之外的 ch10 逐样本恒等**／Zone 边界含 `sanitiseMpeZones({12,12}) → 15`）。Processor 157 → **159**：`MPE zones state, migration and clamping`、`MPE editor panel and per-note bend`。CTest **278 → 281 组**（83／159／12／8／6／13）。 |
| 三条测试教训 | ①`isUpperMember` 上界是 **15**、16 是 upper master 不是 member，第一版断言写成「从 16 往下数」直接 `FAIL`。②`EngineTests.cpp:1621` 的双极判断写死了 `source <= 2 || (source >= 10 && source <= 17)`，不认识新的 `mpeBendSource = 25`，必须改用 `anyvoc::isNaturalBipolarSource`。③`ProcessorTests.cpp:5745` 拿 `25` 当「刚越界」的非法源 id，但 25 现在是合法的 `mpeBendSource`，改 28。 |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**（`3140A289`／`29A826A0`／`4885D2A3`／`1D5E9AA5`）；27 份缓存回归 `audio_bytes_exact: true`（`3,250,368` 字节）。加 `0.0f` 在二进制浮点里是精确操作，关掉 MPE 的分支因此逐字不变。 |
| pluginval | strictness 5 `SUCCESS`，**`--random-seed 0x1cb5a5`**（**注意：真实参数名是 `--random-seed`，历史文档里写的 `--seed` 是错的**），日志 [pluginval-0.26.0.txt](pluginval-0.26.0.txt) |
| 预览图 | **98 张**全量重生成并替换 `docs/images/`（新增 `MPE.png`）。出图暴露的排版问题：`mpeButton` 一度写进 `paintSynth`（paint 期间增删子组件）。 |
| 文档 | 新建 [MPE.md](MPE.md)（8 节合同）、[VALIDATION-0.26.0.md](VALIDATION-0.26.0.md)；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／HANDOFF／DEVELOPMENT_PLAN 全链改口径。 |
| 云端 CI | head `43175e057d67` 运行 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`（20 分 55 秒，281 组 + 20／12／7／27 项自检，见 [GITHUB-CI-0.26.0.md](GITHUB-CI-0.26.0.md)）；上一版 0.25.5 在 `ec12251370d0` 的 [`46445754396`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46445754396) 已登记（[GITHUB-CI-0.25.5.md](GITHUB-CI-0.25.5.md)） |

**与计划完成标准的差距，需如实保留：**

- **MPE 证据全部来自合成 MIDI**：没有任何真实 MPE 控制器（LinnStrument、Osmose、Roli 等）或 DAW 的实测数据。这是本阶段判据「真实硬件/虚拟控制器实测」的未完全达成项。
- **4B 遗留仍未补**：外部 MIDI 与屏幕键盘的引用计数（4B 判据的原未完全达成项）在本版没有改动。
- **MPE 配置文件（PIC）没有导入导出**：Zone 只能通过四个宿主参数配置，没有解析 MPE 标准配置文件。
- **主通道弯音范围不可单独配置**：只有 member 通道的四档 `mpeBendRange`。
- **Slide 只认 CC 74，Pressure 只认 Channel Aftertouch**：没有 CC 1 以外的替代映射，也没有 Poly Aftertouch。
- **Zone 计数不可重叠**：lower 与 upper 的成员数之和 ≤ 15（`sanitiseMpeZones` 强制），不能像部分硬件那样超出 15 通道。
- **弯音走直通曲线**：没有每音符弯音曲线、没有微调音阶（microtuning）。
- **本版未新增声卡采集**：MPE 表达无实时数据。


### Stage 4B：0.25.5 宿主锁相琶音器与内置 Clip（上一轮完成）

| 项目 | 结果 |
| --- | --- |
| 琶音时钟 | `processArp` 从自由样本计数器换成宿主 PPQ 网格：`hostLocked = arpSync>0.5 && arpHostHasPpq`、`hostSync = hostLocked && arpHostPlaying`、`hostPaused = hostLocked && !arpHostPlaying`；判拍 `floor(ppq / 步长)`，步长由 `arpStepPpq(rateChoice)` 给出（`1/4`、`1/8`、`1/16`、`1/32` = 1、½、¼、⅛ 拍）。**暂停即发掉当前音符并停止出新音符**，恢复后从当前网格继续；位置向回跳超过一个缓冲的 PPQ 时同样先收再排（容差 = 一个缓冲的 PPQ + `1e-9`）。 |
| 模式与 Swing | 新增 `arpSequenceIndex (mode, step, total, seed)`：`Down` 为 `total-1-(step%total)`；`Up-Down` 用 `span = total>1 ? 2*total-2 : 1` 折返（端点不重复）；`Random` 用 splitmix 式确定性散列（**同一工程可复现**）；`Up`／`Order` 直接 `step%total`。`arpSwing` 把**奇数**置位整体推迟 `swing × 步长`，同一置位号在一个缓冲内只触发一次。 |
| Clip 数据模型 | 新文件 `Source/ClipTimeline.h`（纯头文件）：`struct ClipNote { startPpq, lengthPpq, channel, pitch, velocity }`、`clipMaximumNotes = 512`、`clipMaximumLengthPpq = 256.0`（64 小节）、`clipMinimumLengthPpq = 0.25`。`ClipTimeline::create()` 校验有限性／长度／音符数／`startPpq ∈ [0, length)`，夹取并稳定排序 `start→pitch→channel`；`sameContent()` 供撤销历史判断「同一个 clip」。**不可变快照**，所以音频线程无锁读、Undo 按指针换回。 |
| 网格调度 | `ClipScheduler`：8 个 `uint64` 发声位图（512/64）、**先发 note-off 再发 note-on**、`sampleOffset()` 把拍换成样本并夹进窗口、`releaseAll()` 供 Seek／Loop／停播／panic。**不需要相信任何累计样本数**。坑：`maximumSample` 是窗口**最后一个样本编号**而非样本数，传错会让所有偏移被夹到同一处（测试真踩过：`Clip gate 1 landed at 9600 instead of 18000`）。 |
| 音符所有权 | `NoteOwnership`：`enum Owner { arpeggiator, clip, ownerCount }`、`std::array<Entry,16*128>`；`claim()` **只在首位**返回 true（发 note-on）、`release()` **只在最后一位离开**返回 true（发 note-off），中间加入或离开静默；`releaseOwner()` 是整体退出。因此 ARP 与 Clip 同时按住的键不会被任何一方提前切断。 |
| 处理器接线 | `processArp` 生成事件先进 `arpGenerated` → 过 `Owner::arpeggiator` → `arpMidi`；`clipEnabled` 时 `renderClip()` 生成 `clipMidi` → 过 `Owner::clip` → `arpMidi`。**真实缺陷（已修）**：`arpEnabled==0` 时原实现 `return midi` 提前退出把 Clip 一起静音；改为逐事件转发宿主 MIDI 再跑 Clip 与所有权表。第一版漏了转发，**43 个测试同时失败**（`157 cases, 43 failure(s)`，全部报 silent／discarded）。 |
| 撤销与持久化 | `SoundHistory` 的 `Snapshot`／`Entry` 各加 clip 字段 + `sameClip()`，`replay()` 发现编辑外的 clip 已被换掉就清空历史并返回失败；`measure()` 计入 `storedBytes()`。`createState()` 写 `<CLIP name length>` + 每音符 `<NOTE start length channel pitch velocity>`；`restoreState` 在 `version >= 20` 接受，校验单例／音符数／`isfinite`／`channel ∈ 1..16`／`pitch ∈ 0..127`／`velocity ∈ (0,1]`；只有 `<CLIP>` 头没有音符即拒绝，没有 `<CLIP>` 是合法旧工程。 |
| 参数与状态 | `makeParameters()` **尾部**追加 4 个 version hint **20** 参数：`arpMode`（Choice `{Up,Down,Up-Down,Random,Order}`）、`arpSync`（Bool）、`arpSwing`（0…0.75）、`clipEnabled`（Bool）。**教训**：第一版插进 `arpGate` 之后的 legacy 前缀，10 个冻结宿主前缀测试立刻失败，必须追加在尾部。schema 19 → **20**，未来 schema 拒绝测试用 21。 |
| 界面 | SYNTH 页 `ARPEGGIATOR` 按钮改为打开 `class ClipPanel`（`setComponentID("clipPanel")`，覆盖层 `{24,117,1076,461}`）：`arpMode`／`arpSync` 下拉、`arpSwing`／`arpGate`／`arpOctaves` 三旋钮、`clipEnabled` 开关、`CLEAR` 按钮、**八行逐音符预览**（`beat 0.00   C3   for 0.50`）。`arp` 按钮的旧语义（直接开关 `arpEnabled`）已移除，参数本身保留。 |
| 新增测试 | Processor 153 → **157**：`Arp follows the host grid, tempo changes, seeks and stops`、`Clip scheduler fires on the grid and releases what it started`、`Clip ownership keeps externally held keys alive`、`Clip plays, survives undo, redo and save`。另有 `The FX page exposes the new stages and the bus map` 等 0.25.0 起的既有用例。 |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**（`3140A289`／`29A826A0`／`4885D2A3`／`1D5E9AA5`）；27 份缓存回归 `audio_bytes_exact: true` |
| pluginval | strictness 5 `SUCCESS`，seed **`0x1cb5a5`**，日志 [pluginval-0.25.5.txt](pluginval-0.25.5.txt) |
| 预览图 | **97 张**全量重生成并替换 `docs/images/`（新增 `Arp-Clip.png`）。出图暴露 **四处** 布局缺陷（卡高被压后空白、`summary` 与提示行重叠、音符行只有 4 行、底部说明被截断），已改坐标与文案。 |
| 文档 | 新建 [CLIP.md](CLIP.md)、[VALIDATION-0.25.5.md](VALIDATION-0.25.5.md)；[ARPEGGIATOR.md](ARPEGGIATOR.md) 销账「宿主小节定位、seek 和循环边界锁相仍未实现」并新增两节；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／DEVELOPMENT_PLAN 全链改口径。 |
| 云端 CI | head `ec12251370d0` 的 [`46445754396`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46445754396) 已登记（`success`，278 组 + 20／12／7／27 项自检，见 [GITHUB-CI-0.25.5.md](GITHUB-CI-0.25.5.md)）；此前为 0.25.0 在 `cf3bb4c6` 的运行 [`46417383741`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46417383741) |

**与计划完成标准的差距，需如实保留：**

- **外部 MIDI 与屏幕键盘尚未纳入引用计数**。计划要求「ARP、Clip、外部 MIDI、屏幕键盘共享引用计数」，本版只完成 ARP 与 Clip 两者；外部输入靠「先转发再生成」的次序保证不误伤，因此永远不会被静音，但也没有被记账。这是 4B 判据的未完全达成项，需在 4C 前补。
- **没有图形化音符编辑**。界面能看、能清、能撤销，写入走 `setClip()` API；钢琴卷帘未实现。
- **只有一条 Clip**，`<CLIP>` 单例，没有多片段库。
- **ARP 侧的 Loop 折返是间接验证**（「反向 Seek 后同时发声 ≤ 1」），没有逐样本 oracle 表；Clip 侧是逐样本验证的。
- **`arpSwing` 只推迟奇数置位**（标准做法），没有第二种解释。
- **没有量化吸附、力度曲线、和弦识别**——Clip 是数据结构与调度，不是编曲工具。
- **本版未新增声卡采集**；Clip／ARP 调度尚无实机实时数据。

### Stage 4A：0.25.0 可重排效果机架与效果总线（上一轮完成）

| 项目 | 结果 |
| --- | --- |
| 机架内核 | `SynthEngine.h` 新增 `enum FxType { fxNone = -1, fxDrive = 0, fxChorus, fxDelay, fxReverb, fxEq, fxCompressor, fxPhaser, fxTypeCount }` 与 `inline constexpr int fxSlotCount = 8`（数值是保存形式，新效果只能追加）。`SynthSettings` 尾部加 `std::array<int,8> fxSlots`（默认 `{Drive,Chorus,Delay,Reverb,Off,Off,Off,Off}`）。`SynthEngine.cpp` 新增 `RackBiquad`（RBJ 低架／峰／高架，Q=0.9，`|gainDb|<1e-4` 直接塌成直通）、`RackCompressor`（dB 域、立体声联动检测、`ratio<=1.0001 && |makeup|<1e-4` 早退）、`RackPhaser`（一阶全通串级 + 反馈 + 半干半湿，**是近似不是经典陷波**）、`FxChain`（每链独立的 chorus／reverb／延迟环／三个 biquad／压缩器／phaser 与 `prepare`／`reset`） |
| 渲染路径 | `processStage(type, chainIndex, ...)` 分派七种级、`processChain(chainIndex, order, ...)` 遍历 8 槽、`updateRackLayout()` 检测顺序变化后 `std::swap(activeChain, previousChain)` 并重置新链、`fxFadeRemaining = fxFadeLength`（= `jmax(1, lround(sampleRate*0.005))`，48 kHz 下 240 样本）。`renderRange` 在淡化期把 dry 输入复制到 `fxCrossfade`、两条链各跑一份再线性混合 |
| Drive 搬家 | 原来在 `synthSample` 里逐样本做的 `tanh(x*driveGain)*driveCompensation` 搬到机架的 `fxDrive` 级（**算术逐字保留**），`synthSample` 只算系数写进 `driveGainValue`／`driveCompensationValue`，`renderRange` 用 6 条控制缓冲（0 master、1 delayTime、2 delayMix、3 delayFeedback、4 driveGain、5 driveCompensation）把它们传给机架 |
| 效果总线 | `SynthSettings` 加 `busRoute[5]`（0 Main／1 Bus 1／2 Bus 2，顺序 A、B、C、Sub、Noise）、`busLevel[3]`（0…2）、`busRackSend[3]`（0…1）。`Voice` 加 `busFilterBanks[2][2]` 使 Bus 1／Bus 2 各持独立 `FilterNetwork` 状态——**把输入拆到不同总线不等于把输出线性相加**，共用积分器会得出错误的拆分结果。`synthSample` 签名改为 `std::array<StereoSignal,3>& buses`，`busesIdle`（五个 route 全 0）时走与 0.24.0 逐字相同的语句 |
| 1 ULP 发散（最难的一处真缺陷） | 把 Drive 搬进机架后 27 份缓存回归出现 18/21168 个样本差 1 ULP，首个差异样本全在 3564–3672。`git stash push -u -- Source Tests` 回到 HEAD 证明基线完好；逐项排除总线求和、只给 activeChain 设参数、跳过 chorus。**真因：声部输出被拆成「总线贡献」与「retrigger tail」两次独立浮点累加，浮点加法不满足结合律。** 改为先合成 `voiceBus[3]` 再统一累加一次后逐字节复原 |
| 尾巴与延迟 | `getTailLengthSeconds()` 改为遍历 8 槽：`fxDelay` 用 `delayTime*jmax(1.0, log(0.0001)/log(max(0.001, delayFeedback)))`、`fxReverb` 且 `reverb>0.0001` 时算 15 s、**Chorus／EQ／Compressor／Phaser 一条都不加**（曾给 Chorus 加 0.05 打挂既有尾巴测试）。`prepareToPlay` 显式 `setLatencySamples(0)` 并写注释说明重排是 5 ms 淡化不是延迟 |
| 参数与状态 | 尾部追加 33 个参数（version hint **19**）：8 个 `fxSlot1..8`（`AudioParameterChoice`，默认 1..4/0 保证开箱即旧顺序）、`eqLow`／`eqMid`／`eqHigh`／`eqMidFreq`、5 个 `comp*`、5 个 `phaser*`、5 个 `bus*` 路由、3 个 `busNLevel`、3 个 `busNSend`。参数 **1,338 → 1,371**，schema **18 → 19**，backfill 链尾加 `version<19 && isRackParameter(...)` |
| 界面 | FX 页新增 `EFFECT RACK` 卡（`{24,117,1076,112}`、8 个槽位下拉、副标题「Slot 1 runs first. An empty slot is skipped.」）+ 每张 legacy 卡右上角 `SLOT n` 摘要；`STAGES & BUSES` 按钮打开 `class RackPanel`（覆盖层，EQ／压缩器／Phaser／总线四分区，空槽旋钮灰化）。**两处布局缺陷由预览图暴露**：副标题被下拉压住、Delay 卡的槽位摘要与 MIX 旋钮重叠。**一处崩溃由预览图暴露**：脚本写了不存在的参数 id（`compressorRatio`／`eqMidFrequency`），`SoundSliderAttachment` 解引用空指针直接 0xC0000005 |
| 新增测试 | Engine 81 → **82**（`FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder`）；Processor 149 → **153**（`Rack order, slot bypass, signal buses and declared latency`、`Rack order, new stages and bus map roundtrip with instance isolation`、`Reported tail describes the rack that is actually built`、`The FX page exposes the new stages and the bus map`）。CTest **269 → 274** |
| 逐字节保真 | 四份演示 SHA-256 与冻结 0.20.4 **完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）；27 份缓存回归 `audio_bytes_exact: true` |
| pluginval | strictness 5 `SUCCESS`，seed **`0x1cb5a5`**，日志 [pluginval-0.25.0.txt](pluginval-0.25.0.txt) |
| 实机回调 | 新采集 `--case rack-fx`：`扬声器 (NICEHCK HiFi Audio)` 48 kHz／256，八槽满载 + 三总线，11,250 次计入回调／2,880,000 帧，`process` 均值 **0.5574 ms**、p99 **0.9077 ms**、预算 5.333 ms、**超预算 0 次**、非有限样本 0。记录 [REALTIME-0.25.0.md](REALTIME-0.25.0.md) |
| 预览图 | **96 张**全量重生成并替换 `docs/images/`（新增 `FX-Stages.png`） |
| 文档 | 新建 [FX_RACK.md](FX_RACK.md)、[VALIDATION-0.25.0.md](VALIDATION-0.25.0.md)、[REALTIME-0.25.0.md](REALTIME-0.25.0.md)；STATUS／README／VALIDATION／ROADMAP／BUILDING／TESTING／USER_GUIDE／DEVELOPMENT_PLAN／快速开始 改为 0.25.0 口径 |
| 云端 CI | 已在 `cf3bb4c6` 为 0.25.0 登记：运行 [`46417383741`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46417383741) success（274 组 + 20／12／7／27 项自检，见 [GITHUB-CI-0.25.0.md](GITHUB-CI-0.25.0.md)）；上一版 0.24.0 的 `38204c43` 运行 `46375884843` 见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md) |

**与计划完成标准的差距，需如实保留：**

- **槽位界面是下拉框而不是拖拽手柄**：计划原文要求「可拖拽重排槽位」。当前实现改变顺序要改下拉值，功能等价但操作方式不同，合同与验证报告都写明这一点。
- **压缩器没有膝、没有侧链，OTT 未实现**：计划里写的是「Compressor/OTT」，交付的是单段立体声联动压缩器（阈值／比率／起振／释放／补偿）。
- **Phaser 是近似全链通，Flanger 没有单独实现**：当前用一阶全通串级 + 反馈 + 半干半湿，不是经典陷波相位器；Flanger 可以由 Chorus 的短延迟近似，但没有独立级。
- **总线固定三条**，不能新增第四条或做发送矩阵。
- **重排期间的峰值 CPU 未测**：淡化期两条链各跑一份，理论上翻倍；`--case rack-fx` 采的是稳态满载，不是重排瞬间。
- **持续发声中反复重排的长期行为未测**：`testEffectRackOrderBypassAndStages` 只在 48,000 样本处改一次顺序。
- **多采样 + 满载机架叠加没有实机数据**：`rack-fx` 场景不含 `.sfz`。
- **原始分位只保留一份**：`rack-fx` 只采集了一轮 60 秒，没有 0.22.0 那样的三轮重复。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW 工程验收、独立版退出重启手工流程，全部仍未做。


## 四、后续阶段（未开始）

`ampeg_*` 逐区域包络、频谱声源、可重排效果机架／效果总线、宿主锁相 ARP／内置 Clip、完整 MPE 与 Stage 5 的第一轮音质精炼都已在 0.24.0、0.25.0、0.25.5、0.26.0 与 0.27.0 交付。**Stage 6 起**仍是演奏工作流剩余项（外部输入纳入所有权表、图形化 Clip 编辑）、Warp／FM／Fold 级过采样与 2×／8× 档位、完整元数据管理、DAW 集成、本地化与 1.0。**开工前先补**：外部 MIDI 与屏幕键盘的引用计数（4B 未完全达成项）、真实 MPE 控制器验收（4C 未完全达成项）、多采样率声卡与 44.1／88.2／96 kHz 逐字节证据、High 档 60 秒回调采集（5 未完全达成项）。范围与完成标准见 [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md)。

以下几类验证都需要人工参与，不能用自动化替代：真人听音、外接 MIDI/MPE 硬件、FL Studio 中的交互验收、独立版退出重启流程（含导入 `.sfz` 与拖放）。

## 五、操作注意

- `AnyvocRealtimeProbe --output` 必须使用**绝对路径**，且每次使用新的目录名，不会覆盖已有输出。
- `run_realtime_probe.py` 会在每次采集前后校验探针 EXE 的哈希。采集期间不要重新构建，也不要运行高 CPU 负载任务；也不要改 `Tests/RealtimeProbe.cpp`。
- 每次版本号变更，都必须在 `scripts/verify-release.py` 的 `FEATURE_POLICIES` 中加入对应条目。0.27.0 的条目紧跟 0.26.0 条目之后，`headers` 里必须出现 `docs/FILTERS.md`、`docs/QUALITY.md`、四份 `docs/reports/*-0.27.0.json` 与 `docs/VALIDATION-0.27.0.md`。
- 每次新增尾部参数，都要同步 `Tests/ProcessorTests.cpp` 的尾部计数常量（现为 `highQualityParameterCount = 3` + `multisampleParameterCount = 3` + `spectralParameterCount = 12` + `rackParameterCount = 22` + `busParameterCount = 11` + `arpTimelineParameterCount = 4` + `mpeParameterCount = 4` + `filterModelParameterCount = 2` + `qualityParameterCount = 3`，链式公式写作 `(rackParameterCount + busParameterCount + arpTimelineParameterCount + mpeParameterCount + filterModelParameterCount + qualityParameterCount)`，**括号不能省**，否则减号链会算错）、总数断言（现为 **1384**）与 `"must append N parameters"` 文案、所有 `schemaVersion` 断言（未来 schema 拒绝测试用 **24**）、以及 `scripts/analyze_realtime_probe.py:29` 的 `PARAMETER_COUNT`（仍为 **1371**，只覆盖 0.25.0 的采集口径）与 `scripts/verify-preset-roundtrip.py` 的 `SCHEMA_PARAMETER_COUNTS`（现 `{14:1256,15:1320,16:1323,17:1326,18:1338,19:1371,20:1375,21:1379,22:1381,23:1384}`）。**新增调制源时还要同步 `Tests/EngineTests.cpp:1621` 的双极判断（用 `anyvoc::isNaturalBipolarSource`）与任何「刚越界」的源 id 断言**——`25` 现在是合法的 `mpeBendSource`。
- 不要覆盖 `dist/Anyvoc-0.20.4-*`、`dist/Anyvoc-0.21.0-*`、`dist/Anyvoc-0.22.0-*`、`dist/Anyvoc-0.23.0-*`、`dist/Anyvoc-0.23.5-*`、`dist/Anyvoc-0.24.0-*`、`dist/Anyvoc-0.25.0-*`、`dist/Anyvoc-0.26.0-*`、`build/frozen-0.20.4-*`、`build/realtime-probe-0.20.4`、`build/realtime-probe-0.21.0*`、`build/realtime-probe-0.22.0`、`build/g3-0.22.0*`、`build/cache-regression-0.2[234]*`、`build/g3-0.24.0`、`build/preview-0.24.0`、`build/realtime-0.24.0`、`build/g3-4a-final2`、`build/cache-4a-final`、`build/realtime-0.25.0`、`build/g3-0.26.0`、`build/preview-0.26.0`、`build/g3-0.27.0`、`build/cache-5c-final-cmp.json`
- 正常构建必须保持 `ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`，不要分发带插桩的诊断二进制。
- PowerShell 5 中，Python 子进程把内容写到 stderr 时，`Tee-Object` 会被当作错误；用 `> file 2>&1` 重定向即可。
- 需要推送和查看云端 CI 时，先征得用户同意再 `git push`，然后按完整 HEAD SHA 核对 Actions 运行。
- `git worktree` 用完要 `git worktree remove <path> --force`；`build/` 在 worktree 里不存在时，`third_party/JUCE` 需要 `robocopy` 手动补齐才能构建。
- 混叠报告与 CPU 基准都要重新生成时：`AnyvocEngineTests.exe --aliasing-report <绝对 json>`、`AnyvocEngineTests.exe --benchmark-interpolation`，输出不要落到 `build/frozen-*` 或已有冻结目录里。
