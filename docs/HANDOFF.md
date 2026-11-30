# 开发交接（2026-11-30）

日期：**2026-11-30 08:55（Asia/Shanghai）**。本轮按 [分阶段开发计划](DEVELOPMENT_PLAN.md) 从 0.23.0 继续推进。**Stage 0、Stage 1（`0.21.0`）、Stage 2（`0.22.0` / schema 15）、Stage 3A（`0.23.0` / schema 16）、Stage 3B（`0.23.5` / schema 17）均已完成、通过全部门禁并已打包。** 上一份交接（0.23.0）保存在 Git 历史 `f4ebac1`；Stage 2 的完成版交接保存在 `cf2bcc8`。

> [!IMPORTANT]
> 1. 0.23.5 在 `feat/stage3b-multisample-sfz` 分支上完成（从 `9f288ac` 分出）。**Stage 3B 的合入与推送状态以本轮最后的 `git log`／Actions 核对为准**；上一版 `main` = `f4ebac1`。
> 2. 0.23.5 的 8 个 PE 产物、92 张预览、发行包全部落在 `build/`、`dist/` 下，这两个目录被 Git 忽略；**可回溯的部分是 `docs/images/`（92 张界面图）、`docs/SFZ_SUBSET.md`（支持范围合同）与 `docs/VALIDATION-0.23.5.md`**，其余只能在本机复现。
> 3. 0.23.5 **本地门禁全绿**（252 组、pluginval seed `0x1cb5a5`、四演示与 27 份缓存回归逐字节一致）。若已推送，须按完整 HEAD SHA 另核 Actions；**本轮不以本地结果代替云端结论**。

## 一、仓库与环境

| 项目 | 当前状态 |
| --- | --- |
| 分支 | `feat/stage3b-multisample-sfz`（从 `main@9f288ac` 分出） |
| 版本 | `0.23.5` · schema **17** · 宿主参数 **1,326** · 调制目标 **68** · 每行路由 **21** 字段 |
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

### Stage 3A：0.23.0 音质与波表编辑升级（本轮完成）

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

### Stage 3B：0.23.5 多采样与 SFZ 键区（本轮完成）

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

## 四、后续阶段（未开始）

Stage 3C 是效果总线、完整元数据管理，以及把 `ampeg_*` 做成**逐区域包络**（需声部级多包络与独立 `EnvelopeRates`）；Stage 3D 起是频谱声源、锁相 ARP、Clip、MPE、滤波过采样、DAW 集成、本地化与 1.0。范围与完成标准见 [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md)。

以下几类验证都需要人工参与，不能用自动化替代：真人听音、外接 MIDI/MPE 硬件、FL Studio 中的交互验收、独立版退出重启流程（含导入 `.sfz` 与拖放）。

## 五、操作注意

- `AnyvocRealtimeProbe --output` 必须使用**绝对路径**，且每次使用新的目录名，不会覆盖已有输出。
- `run_realtime_probe.py` 会在每次采集前后校验探针 EXE 的哈希。采集期间不要重新构建，也不要运行高 CPU 负载任务；也不要改 `Tests/RealtimeProbe.cpp`。
- 每次版本号变更，都必须在 `scripts/verify-release.py` 的 `FEATURE_POLICIES` 中加入对应条目。0.23.5 的条目在 `:142-157` 附近，`headers` 里必须出现 `Source/SfzInstrument.*`、`Tests/SfzTests.cpp`、`docs/SFZ_SUBSET.md`、`docs/VALIDATION-0.23.5.md`。
- 每次新增尾部参数，都要同步 `Tests/ProcessorTests.cpp` 的尾部计数常量（现为 `highQualityParameterCount = 3` + `multisampleParameterCount = 3`）、`:10172` 的总数与 `"must append N parameters"` 文案、所有 `schemaVersion` 断言、以及 `scripts/analyze_realtime_probe.py:29` 的 `PARAMETER_COUNT`（现为 **1326**）与 `scripts/verify-preset-roundtrip.py` 的 `SCHEMA_PARAMETER_COUNTS`（现 `{14:1256,15:1320,16:1323,17:1326}`）。
- 不要覆盖 `dist/Anyvoc-0.20.4-*`、`dist/Anyvoc-0.21.0-*`、`dist/Anyvoc-0.22.0-*`、`dist/Anyvoc-0.23.0-*`、`build/frozen-0.20.4-*`、`build/realtime-probe-0.20.4`、`build/realtime-probe-0.21.0*`、`build/realtime-probe-0.22.0`、`build/g3-0.22.0*`、`build/cache-regression-0.2[23]*`。
- 正常构建必须保持 `ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`，不要分发带插桩的诊断二进制。
- PowerShell 5 中，Python 子进程把内容写到 stderr 时，`Tee-Object` 会被当作错误；用 `> file 2>&1` 重定向即可。
- 需要推送和查看云端 CI 时，先征得用户同意再 `git push`，然后按完整 HEAD SHA 核对 Actions 运行。
- `git worktree` 用完要 `git worktree remove <path> --force`；`build/` 在 worktree 里不存在时，`third_party/JUCE` 需要 `robocopy` 手动补齐才能构建。
- 混叠报告与 CPU 基准都要重新生成时：`AnyvocEngineTests.exe --aliasing-report <绝对 json>`、`AnyvocEngineTests.exe --benchmark-interpolation`，输出不要落到 `build/frozen-*` 或已有冻结目录里。
