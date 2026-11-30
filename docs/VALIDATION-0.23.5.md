# Anyvoc 0.23.5 验证报告（Stage 3B：多采样与 SFZ 键区）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 3B（`0.23.5`）**：加入一套**受约束的 SFZ 读取器**、**键区／力度层多采样引擎**与**工程自包含的多采样状态**，把乐器定义成「一份 `.sfz` + 若干 WAV，一次导入、随工程带走」。参数从 **1,323 扩到 1,326**、状态 schema 从 **16 升到 17**，而前 1,323 个宿主参数、四份核心演示与 27 份缓存 fixture 的逐字节浮点音频上**零漂移**。

## 一、核心改动范围

1. **3B-1. SFZ 读取器（[SfzInstrument.h](../Source/SfzInstrument.h)、[SfzInstrument.cpp](../Source/SfzInstrument.cpp)）**
   - `SfzParser` 支持 4 个 header（`<control>`／`<global>`／`<group>`／`<region>`，按 control→global→group→region 逐层继承）与 **22 个 opcode**；30 个常见但本版不处理的 opcode 被**显式忽略并给出一次警告**，未知名字同样忽略并警告。
   - 硬性上限：文件 2 MB、region 512、文本 4 MB。
   - 14 条硬性拒绝规则写在 [SFZ_SUBSET.md](SFZ_SUBSET.md)，包括缺 `sample`、缺 `<region>`、`lokey > hikey`、`lovel > hivel`、`loop_start >= loop_end`、`pan` 超 ±100、`volume` 超 −96…24 dB、`ampeg_*` 越界。
   - **路径安全分两步**：先拒绝含 `..`、以 `/` 或 `\` 开头、第二位是 `:` 的相对路径，再把解析后的绝对路径规范化，要求它仍位于乐器目录之内；两步都在读取任何音频**之前**完成。
2. **3B-2. 多采样引擎（[SynthEngine.h](../Source/SynthEngine.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)、[SampleData.h](../Source/SampleData.h)）**
   - 新 `OscSettings::mode == 3`（Multisample）：每个声部按 `(note, velocity)` 选定区域，区域携带自己的根音、移调、增益、声像与循环点；声部共享只读 `SampleData`，音频线程零分配。
   - 循环播放沿用既有的 **5 ms 无缝交叉淡化**（`loopFadeLength` = min(5 ms, 循环段 1/4)），多采样与 Sample 模式共用同一条读取路径。
   - 修掉一个真实缺陷：`sampleOscillator` 原先读 `settings.sampleLoop/sampleReverse` 而不是声部状态里的循环标记，导致区域自带的循环点完全不生效。
   - 预览选区修掉一个真实缺陷：`getSamplePreview` 原先取 map 里第一个有音频的区域，若该区域增益极小（测试里 `volume=-96` 的力度层）预览恒为 0、波形区域整片空白；改为优先返回第一个可听区域。
3. **3B-3. 桥接与工程自包含（[PluginProcessor.h](../Source/PluginProcessor.h)、[PluginProcessor.cpp](../Source/PluginProcessor.cpp)）**
   - `importSfzWithReport`：把 `SfzInstrument` 解码成 `SampleMap`，每个采样按与 WAV 导入相同的守卫链校验（64 MB、可解码、1–2 声道、8–192 kHz、2 帧–20 秒、非有限样本拒绝），重采样到 48 kHz 并编码成 24-bit WAV 嵌入状态。
   - 内存上限分两级，且**导入判据与恢复判据完全相同**：单份乐器编码后超过 **16 MB** 拒绝，三个振荡器合计超过 **32 MB** 拒绝（`maximumSampleMapEncodedBytes` / `maximumProjectAudioBytes`）。判据按 base64 长度计：24-bit WAV 每帧 3 字节、base64 膨胀 4/3，故 base64 长度恰等于未压缩 float 字节数，导入期算出的数与 `restoreState` 复查的数是同一个。整工程预算之所以必要，是因为三份乐器存在同一个状态块里，单乐器上限无法保证工程可恢复。
   - **这修掉一条真实的数据丢失路径**：先前导入侧按「40 MB 未压缩音频」放行、恢复侧按「16 MB base64」拒绝，16–40 MB 之间的乐器能导入成功、存盘后却无法恢复。回归用例 `Multisample audio budgets`（Processor 第 145 组）覆盖超单乐器预算拒绝、恰好通过、两份叠加翻倍、越工程预算拒绝、替换乐器释放配额、状态往返后 `getStoredSampleMapBytes()` 一致。
   - `createState` 新增 `<SAMPLEMAP osc name root embedded warnings>`，子节点 `<SOURCE path name wav>` 与 `<ZONE source lowKey highKey lowVelocity highVelocity keyCenter tune gain pan loop loopStart loopEnd>`；WAV 以 base64 嵌入，因此**删掉原始采样目录后工程仍能完整还原**。
   - `restoreState` 接受 `1..17`；schema<17 的旧状态缺三个新参数时按默认补齐，schema 17 的坏 `<SAMPLEMAP>`（缺 source、索引越界、键区反向、`loopStart="12abc"`、base64 解不出合法 48 kHz PCM24）**原子拒绝**且不改动当前音色。
   - 撤销粒度：`SoundHistory` 的资产槽从 6 个扩到 **9 个**（3 波表 + 3 采样 + 3 多采样），一次 SFZ 导入是一步可撤销操作，撤销后区域数与名称一起回退；切换工厂音色会清空多采样槽。
4. **3B-4. 参数与界面（[PluginProcessor.cpp](../Source/PluginProcessor.cpp)、[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - 参数尾部追加 3 个 `AudioParameterBool`：`osc1Multisample`／`osc2Multisample`／`osc3Multisample`，version hint **17**，默认 `false`，label `SFZ instrument`。
   - **`oscNMode` 保持三项不变**。这是刻意的：把第 4 项塞进同一个 choice 会让旧工程保存的归一化值映射到别的模式，属于 [TESTING.md](TESTING.md) 明令禁止的「悄然改变旧宿主自动化映射」。新增的布尔开关与既有 choice 组合成四态，由 `setSourceMode` 在**一个撤销步骤**里同时写两个参数。
   - SYNTH 页每个振荡器的模式控件变成四项下拉（`Wavetable`／`Sample`／`Granular`／`Multisample`，componentID `oscNSourceMode`）；WAV 按钮同时接受 `.wav` 与 `.sfz`，拖放同理；导入 SFZ 成功后自动切到 Multisample。
   - Source Lab 的模式控件同步变成四项，多采样时显示区域数与「导入 SFZ 后 WAV 会随音色嵌入」的说明。
5. **3B-5. 验证工具**
   - 新增 `Tests/SfzTests.cpp`（8 组）：每个受支持 opcode、继承链、重叠区域优先级、循环边界、路径穿越与缺失文件。
   - [analyze_realtime_probe.py](../scripts/analyze_realtime_probe.py) 参数量常量 1,323 → **1,326**；[verify-preset-roundtrip.py](../scripts/verify-preset-roundtrip.py) 支持 schema 14／15／16／17 四口径（1,256／1,320／1,323／1,326）并能校验 `<SAMPLEMAP>` 的嵌入音频与键区。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数 **1,326 个 · schema 17 · 68 目标 · 28 工厂音色**；`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **252 / 252 组全部通过（81 / 145 / 12 / 8 / 6），0 FAIL，总耗时 216.29 秒**（Engine、Processor、Wavetable、SFZ、PresetLibrary 五套）。Processor 由 139 增至 145（新增 5 组多采样用例 + 1 组音频预算用例），并新增 SFZ 8 组。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）与冻结 `0.20.4` 基线 **SHA-256 完全一致**；27 份 raw float32 缓存回归（9 组 fixture × 3 采样率 × 3 缓冲，`3,250,368` 字节）`audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []`。证据在 `build/g3-0.23.5-final/`。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate-in-process --skip-gui-tests` 退出码 0，末尾 `SUCCESS`，random seed `0x1cb5a5`；日志 [pluginval-0.23.5.txt](pluginval-0.23.5.txt)。 |
| **G5. UI 静态布局回归** | **PASS** | 重新生成全部 **92 张** PNG（`9,270,197` 字节）并替换 `docs/images/`；1120×760、1008×684、1568×1064 三种尺寸无裁切或重叠，底栏版本号显示 `ANYVOC / 0.23.5`；SYNTH 页三个四项模式下拉、Source Lab 四项模式与 `IMPORT` 按钮均完整可见。**首轮预览图暴露了真实缺陷**：`SourceModeChoice` 缺 `resized()`，内嵌 `ComboBox` 一直是 0×0，SYNTH 页根本看不到模式控件——已修复并重新出图。 |
| **G6. 工具自检与 CI 说明** | **PASS** | `analyze_realtime_probe.py --self-test`（参数量口径 1,326）、`compare-cache-regression.py --self-test`、`verify-release.py --self-test-paths`（`4 canonical names, 21 rejected names`）、`Tests/RealtimeRunnerTests.py` 7 项、`Tests/MidiAllocationComparatorTests.py` 27 项全部通过。云端 Actions 四次 success：[运行 46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413)（`85edf363`，18 分 41 秒）、[运行 46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965)（`68cbd723`，14 分 45 秒）、[运行 46337469804](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46337469804)（`606b7c6`，19 分 39 秒）各 251 组且用例名集合逐行相同，以及音频预算修复后的 [运行 46345075854](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46345075854)（`b586b81`，17 分 55 秒，**252 组**）；32 个成员已逐字节归档，见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)、`docs/github-ci-0.23.5-*`／`-run2-*`／`-run3-*`／`-run4-*`。 |
| **G7. 发行包校验** | **PASS** | `dist/Anyvoc-0.23.5-Windows` 与 `dist/Anyvoc-0.23.5-Source.zip` 通过 `scripts/verify-release.py` 的路径安全唯一、CRC、精确文件集合、逐文件内容、PE 版本与必需演示／文档校验；包外权威报告为 `dist/Anyvoc-0.23.5-PackageVerification.json`。 |
| **SFZ 子集（Stage 3B 专项）** | **PASS** | [SFZ_SUBSET.md](SFZ_SUBSET.md) 冻结 4 header / 22 opcode / 30 显式忽略项 / 14 条硬性拒绝；`Tests/SfzTests.cpp` 的 `testDocumentedOpcodeListMatchesTheReader` 保证文档与读取器不漂移。8 组用例覆盖继承、重叠优先级、循环边界、路径穿越（`../`、盘符、绝对根、`back\..\down.wav`）与缺失文件。 |
| **多采样桥接（Stage 3B 专项）** | **PASS** | `SFZ import builds a playable multisample`：四区域（双力度层 + 循环层 + 兜底）从两个采样构建，`getSampleMapRegionCount()==4`、`getSampleMapName()=="Keys"`、`report.message == "Loaded 4 regions from 2 samples."`，note 48／66／90 均发声，同键区低力度层被 `volume=-96` 压到不可闻（rms < 1e-4），每 osc 的 revision 独立自增，一次导入只占一步撤销。 |
| **导入拒绝（Stage 3B 专项）** | **PASS** | `SFZ import rejections are safe`：17 条拒绝路径（不存在、空文件、非 `.sfz`、缺 `<region>`、缺 sample、`../`、盘符绝对路径、缺失 WAV、越界 `default_path`、`lokey>hikey`、`loop_start>loop_end`、`lovel>hivel`、`pan=400`、坏 WAV、1 字节垃圾、osc 槽 3、600 region）全部安全拒绝，每条之后 `save(processor)` 与导入前逐字节相同、撤销计数不变。 |
| **工程自包含（Stage 3B 专项）** | **PASS** | `Multisample state roundtrip embeds audio`：状态往返后 1,326 个参数在 2e-5 内一致、`WAVETABLE`／`SAMPLE`／`SAMPLEMAP` 子树逐节点等价；**删掉整个采样目录**后重开工程仍有 3 个区域并正常发声；`.anyvoc` 保存→新实例载入同样通过。 |
| **坏状态拒绝（Stage 3B 专项）** | **PASS** | `Multisample state rejections`：11 个坏状态（schema 16 带 `<SAMPLEMAP>`、缺 `<SOURCE>` 的 `wav`、键区反向、力度反向、`keyCenter=200`、`source=9` 越界、`loopStart="12abc"`、清空子节点、重复 `<SAMPLEMAP>`、不合法 base64 WAV）全部原子拒绝且不污染当前音色。 |
| **四态与撤销（Stage 3B 专项）** | **PASS** | `Source selector and multisample history`：编辑器里 `osc1SourceMode` 有 4 项、初始 `Wavetable`；选 `Sample` 写入 `osc1Mode≈1` 且 `osc1Multisample` 保持 0，占一步撤销；导入 SFZ 后自动切到 Multisample（`osc1Mode<0.5`、开关为 1）而 `oscNMode` 的三项映射未变；撤销两次分别回退开关与导入，重做恢复。 |
| **音频预算（Stage 3B 专项）** | **PASS** | `Multisample audio budgets`：单份乐器超过 16 MB 编码预算时拒绝（消息含 `16 MB`）；恰好等于预算时通过；两份合规乐器叠加使存储翻倍到 32 MB 量级；第三份再导入触发工程预算拒绝（消息含 `project audio budget`）；替换掉一份乐器后重新获得配额；状态往返后 `getStoredSampleMapBytes()` 与导入时报的数一致。这组用例同时锁住了「导入判据 = 恢复判据」这一不变量。 |
| **多采样规模实测（Stage 3B 专项）** | **PASS** | `--multisample-scale`：8 个 192 kHz／5 秒／立体声 32-bit 源文件共 **58.6 MB** 源库，铺成 **64 个键区 × 力度层**的乐器。导入 **1.20 s**、保存 **0.10 s**、恢复 **0.09 s**；存储后音频 **14.6 MB**、状态块 **14.7 MB**；进程峰值工作集从 27.7 MB 涨到 87.4 MB（导入增量 **27.8 MB**，含解码缓冲与一次 `save()` 的状态副本）；**16 复音**渲染 2 个音频秒耗时 **0.1436 s**，`wall/audio = 0.0718`（即 16 声部同时发声约占单核 7.2%，远低于实时）。工作目录 `build/scale-0.23.5`。 |
| **实机实时回调** | 沿用 0.22.0 | 多采样走的是与 Sample 模式**同一条** `sampleOscillator` 读取路径，默认工程不含 `.sfz`，DSP 指令流与 0.23.0 相同，因此 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 的 8 场景 × 60 秒 × 3 轮 24 次采集仍代表默认路径；**本版本没有重跑实机探针**，也没有为多采样做 60 秒三轮采集——多采样的开销目前只有上一条的离线实测。 |

## 三、正式构建产物身份

| 产物 | SHA-256 | 版本 |
| --- | --- | --- |
| `Standalone/Anyvoc.exe` | `a0477ad9011d0151f4a58382b6cf7783fe5c04ed5040bee36e57bd776af16ea3` | 0.23.5 |
| `VST3/.../Anyvoc.vst3` | `9f340f1bfb45458fbbccc0ac6a7a825da67b8e6011d88a0705a0ff41c0cca80a` | 0.23.5 |
| `AnyvocProcessorTests.exe` | `07f6960071e860b3cc604791abfa897607c5e7de4dc5c1114865517e2f559447` | 0.23.5 |
| `AnyvocEngineTests.exe` | `0c4eb3ab9573ed6ba4423513e2af381d7605fa50aba6675889136e2ea2efbc31` | 0.23.5 |
| `AnyvocWavetableTests.exe` | `548ec57f8aec2f05c89861d8bc06d3c1cc9a5c4231c53d749198db49b59d791e` | 0.23.5 |
| `AnyvocSfzTests.exe` | `a7ee97ce62af2882fadd368815dbdc803990e2bd3630458c6b4a2f3e8d33ec07` | 0.23.5 |
| `AnyvocPresetLibraryTests.exe` | `ddd7e7012e3c67425446fe352570cf1fb0a902799ecaa7937b82d3e091b9a307` | 0.23.5 |
| `AnyvocRealtimeProbe.exe` | `ea2610403918204d642638d89993da34dcbb2797b3fb10b6d7d1a40835317dbd` | 0.23.5 |

包内二进制的权威哈希以 `dist/Anyvoc-0.23.5-PackageVerification.json` 为准。

## 四、诚实披露与证据边界

1. **`ampeg_*` 没有逐区域生效**：SFZ 的 `ampeg_attack/decay/sustain/release` 被读取、被校验、被拒绝越界值，但**没有写进区域**。原因是 Anyvoc 的放大包络是**声部级单例**（`Voice::amp` + 单份 `EnvelopeRates`），要让每个区域有独立包络必须给声部加逐区域包络数组并改写 `updateEnvelopeModels`，属于 Stage 3C 的改动量。当前行为是：区域沿用振荡器所属声部的放大包络，[SFZ_SUBSET.md](SFZ_SUBSET.md) 已如实写明，并被测试守护。
2. **`oscNMode` 仍是三项**：四态由 `oscNMode` + `oscNMultisample` 组合。代价是宿主里单独自动化 `oscNMode` 无法选到 Multisample——必须同时把开关推上去。这是为了不改变 0.19–0.23.0 工程的归一化映射而付的明确代价。
3. **循环点不随重采样缩放**：`<ZONE>` 里的 `loopStart/loopEnd` 是**源文件帧号**，导入时按 48 kHz 重采样后原样保留。源采样率高于 48 kHz 时循环点会落在音频中更靠后的位置（不会越界，`restoreState` 与 `setUserSampleMap` 都会校验）。这一点在文档里写明，未做缩放是为了让同一份 `.sfz` 在两种采样率下读到相同的**时间位置语义**。
4. **规模实测只覆盖一条路径**：`--multisample-scale` 记录了 64 键区／58.6 MB 源库的峰值内存（27.8 MB 增量）、导入／保存／恢复耗时（1.20／0.10／0.09 秒）与 16 复音离线渲染比（`wall/audio = 0.0718`）。这是**离线渲染**，不是声卡回调；64 个**力度层**（而非键区）同时覆盖、以及 ≥50 MB **存储后**音频的极端组合仍未逐一实测。这条从「没有数据」降级为「有数据但有边界」。关于内存上限：单份乐器编码后 **16 MB**、整工程 **32 MB**，两者判据一致（见第一节 3B-3）。
5. **没有真实进程重启**：`Multisample state roundtrip embeds audio` 用的是同一进程内的新处理器实例 + 删源目录，**不是**关掉独立版再启动。真实进程重启加载仍属人工验收类别。
6. **云端 CI 只证明 head 能构建与跑测试**：`85edf363`（运行 46332312413）、`68cbd723`（运行 46334896965）、`606b7c6`（运行 46337469804）与 `b586b81`（运行 46345075854）四次 success，五套 CTest 分别为前三次 251 组、第四次 252 组，四个无设备自检全过，前三次的用例名集合逐行相同。云端**不运行** pluginval、不生成预览图、不比较演示 WAV、不接触声卡，因此它不改变本报告里其它任何「未做」的结论。`0.23.5` 的发行包是在本地构建与校验的，云端产物不入包。**注意**：前三次运行早于本轮的音频预算修复，251 组是它们当时的规模；`b586b81` 已带上第 252 组 Multisample audio budgets。
7. **没有重跑实机探针**：默认工程不含 `.sfz`，多采样与 Sample 共用读取路径，故沿用 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 的 24 次采集；开启多采样后的实时开销**没有** 60 秒三轮数据。
8. **未替代的人工与外部硬件边界**：真人耳朵主观听音、物理外接 MIDI／MPE 控制器、ASIO 独占低延迟、主流 DAW 工程操作、macOS／AU／AAX 仍属独立证据类别。独立版里手工走导入 `.sfz`／拖放／Undo-Redo／SAVE→退出→重启→LOAD 的原生验收仍未完成。
9. **逐字节回归的覆盖范围**：四份演示与 27 份缓存 fixture 证明这些固定信号未被改动；它们**不**包含多采样内容，因此不构成「任意 SFZ 乐器音色未变」的证据。
