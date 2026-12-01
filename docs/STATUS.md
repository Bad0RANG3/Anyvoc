# Anyvoc 当前状态

核对日期：2026-12-01。**当前版本为 0.27.0（Stage 5 音质精炼与多采样率稳定性；自动化门禁全部通过、真机多采样率与原生验收待补）：把单一 SVF 滤波器扩成 7 种模型（SVF 仍是默认值 0 且逐字未改）、把渲染成本拆成 Draft／Normal／High 三档（High 在 Drive 级引入 4× 过采样）、并把时间窗从「固定样本数」改成可选按采样率缩放。参数从 1,379 扩到 1,384、schema 从 21 升到 22（滤波模型）再到 23（质量档位），而前 1,379 个宿主参数、28 个工厂音色、四份核心演示的逐字节浮点音频与 27 份缓存回归全部零漂移。正式 Release、290 组 CTest、pluginval strictness 10（`--random-seed 0x1cb5a5`）、56 个滤波频响 case、12 个混叠 case、98 张界面预览与发行包校验均已通过。** 详见 [0.27.0 验证报告](VALIDATION-0.27.0.md)、[滤波模型合同](FILTERS.md) 与 [质量档位合同](QUALITY.md)。

本机当前发行版入口为 **`dist/Anyvoc-0.27.0-Windows/Anyvoc.exe`**，最终包校验以包外 `dist/Anyvoc-0.27.0-PackageVerification.json` 为准。此前交付的 `0.26.0`（含 [0.26.0 验证](VALIDATION-0.26.0.md) 与 [MPE 合同](MPE.md)）、`0.25.5`（含 [0.25.5 验证](VALIDATION-0.25.5.md)、[Clip 与所有权合同](CLIP.md) 与 [琶音器约定](ARPEGGIATOR.md)）、`0.25.0`（含 [0.25.0 验证](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md) 与 [声卡回调](REALTIME-0.25.0.md)）、`0.24.0`（含 [0.24.0 验证](VALIDATION-0.24.0.md) 与 [频谱声源](SPECTRAL.md)）、`0.23.5`（含 [0.23.5 验证](VALIDATION-0.23.5.md) 与 [SFZ 子集](SFZ_SUBSET.md)）、`0.23.0`（含 [0.23.0 验证](VALIDATION-0.23.0.md) 与 [混叠量化报告](aliasing-report-0.23.0.json)）、`0.22.0`（含 [0.22.0 验证](VALIDATION-0.22.0.md) 与 [8 场景实机回调](REALTIME-0.22.0.md)）、`0.21.0`、冻结的 `0.20.4`（含 [云端 CI 归档](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)）、`0.20.3` 与 `0.20.2` 发行包及档案保持只读。

Anyvoc 已有独立演奏、调音和音色保存能力，当前优先完善独立版体验。它是原创合成器，**尚未达到完整 Serum 2 功能或声音等价，不支持 Serum 预设**。FL Studio 和其他 DAW 仍须分别实测。

## 这次改善了什么

0.27.0 做的是「**同样一个旋钮转出来的声音更干净、更便宜，而且换采样率不再走样**」。

七种滤波模型：`filterModelSvf`（值 **0**）就是 0.26.0 的原始 SVF，函数名 `processLegacy`，一行未改——默认值仍是它，所以旧工程、旧预设、旧自动化曲线渲染出的样本与 0.26.0 逐字节一致。往尾部追加的六个：`Ladder`（四极零延迟反馈梯形，逐极 `tanh` 限幅）、`Notch`（`low + high`）、`Peak`（`x + damping * band`）、`Allpass`（`x - 2 * damping * band`）、`Formant`（三带并联 SVF，中心 `cutoff * {2.4, 3.9, 5.6}`）、`Comb`（梳状，比率为整数倍才能保证周期性）。切换模型的瞬间 `FilterNetwork::transition()` 重置积分器——把另一个模型的历史状态留给新模型会响一下。

三档质量：`Draft` 把控制网格放到 **32** 样本并强制线性读表核；`Normal` 是 **16** 样本、读核仍由 `osc.highQuality` 决定；`High` 是 **8** 样本且在 **Drive 级**引入 **4×** 过采样（`filterHalfBandPolyphaseIIR`，整数延迟）。实测代价是 Draft **0.945×**、High **1.152×**（相对 Normal）。**只有 Drive 级有真实过采样器**：混叠报告里 High 对所有非 Drive fixture 的收益都在 **±0.035 dB** 以内（等于零），对 Drive 在 44.1 kHz 下是 **+12.07 dB**——给没有折叠的级联硬塞过采样只会变慢。

采样率不变性：`sampleRateInvariance` 打开时三段时间窗（淡入淡出、Drive 平滑、LFO 平滑）按 `sampleRate / 48000` 缩放，关掉时保持**固定样本数**。默认是**关**，因为 27 份冻结缓存回归显示：固定样本数在 48 kHz 下 9／9 逐字节一致，在 44.1 kHz 与 96 kHz 下 0／9——重采样会改变这些窗口的时长，从而改变波形。打开后才是「同一音色在任何采样率下听起来一样」。

向下兼容：`filterModel`／`filter2Model` 默认 `filterModelSvf`，`qualityTier` 默认 `Normal`，`renderQualityTier` 默认 **−1**（跟随 `qualityTier`），`sampleRateInvariance` 默认 **false**。前 1,379 个宿主参数的位置、范围、默认值与 version hint 全部未动；schema 22 及更早的工程按默认值补齐即为旧声音；五个新参数只在**尾部**（hint 22 两个、hint 23 三个），28 个调制源与 68 个目标零重排。

### Stage 4C 的既有行为（0.26.0 交付，本版未改动）

MPE Zone：通道 1 与 16 是 Master（zone 归属），2–15 是 Member（一个按下的音符独占一条）。`mpeLowerMembers` 默认 **7**、`mpeUpperMembers` 默认 **0**。三个每音符表达维度：Per-Note Pitch Bend（`0xE0`，双极，源 25）、Slide（CC **74**，单极，源 26）、Pressure（Channel Aftertouch，单极，源 27），只在 member 通道写进 `Voice::expression` 且**不平滑**。`mpeEnabled` 默认 off，此时 `0xE0` 回到全局 ±2 半音、`0xD0` 与 CC 74 逐样本零影响。

### Stage 4B 的既有行为（0.25.5 交付，本版未改动）

宿主锁相：`arpSync` 打开且宿主提供 PPQ 时，每一步由**小节网格**决定（`floor(ppq / 步长)`，`1/4`／`1/8`／`1/16`／`1/32` 分别是 1／½／¼／⅛ 拍）。`arpSwing` 把**奇数**置位整体推迟 `swing × 步长` 拍；同一置位编号在一个缓冲内只触发一次，跨块不会重击。宿主暂停立即收掉当前音符，恢复后从当前网格继续；位置**向回跳**超过一个缓冲的 PPQ 时（Seek、Loop 折返）同样先收再排。容差是一个缓冲的 PPQ 加 `1e-9`。

五种模式与 Clip：`arpMode` 选择取音顺序——`Up`／`Down`／`Up-Down`（端点不重复）／`Random`（确定性种子）／`Order`（按按键先后回放）。内置 Clip 是一串按拍计时的音符（上限 64 小节、512 音符），与 ARP 跑同一个网格；分块 64／127／256／511 结果一致。编辑进同一条撤销历史，`<CLIP>` 节点随 `.anyvoc` 与宿主工程保存。

音符所有权：ARP 与 Clip 共用一张 `16 × 128` 表。`claim()` 只在**首位**持有者返回 `true`（发 note-on），`release()` 只在**最后一位**离开时返回 `true`（发 note-off）。**外部 MIDI 与屏幕键盘目前不认领**——宿主 `midi` 是被逐事件转发的，所以这张表永远不可能把演奏者正按着的键静音。

## Stage 5 验收到哪一步

| 项目 | 当前结论 |
| --- | --- |
| 参数与状态兼容 | 前 1,379 个宿主参数 ID／顺序／范围／默认值／version hint 全部未动，新增 5 个参数只在 `makeParameters()` **尾部**：hint 22 的 `filterModel`／`filter2Model`（Choice 7 项，默认 `filterModelSvf`）与 hint 23 的 `qualityTier`／`renderQualityTier`／`sampleRateInvariance`。`oscNMode` 仍是三项；schema 23 可读 22 及更早，旧工程无新参数即取默认（SVF／Normal／跟随／关）＝ 0.26.0 的声音。 |
| 滤波模型 | 七个模型全部实现于 `StateVariableFilter`；`processLegacy` 是 0.26.0 原体，`processLadder` 是四极 ZDF，`processBands` 覆盖 Notch／Peak／Allpass／Formant／Comb。频响报告 56 case（7 模型 × 2 斜率 × 4 采样率）：最坏截止点误差 **0.000355054**、最坏通带平坦度 **1.09262 dB**、最坏阻带斜率比 **0.002563**。 |
| 质量档位 | `qualityDraft`／`qualityNormal`／`qualityHigh`；`Impl::controlInterval()` = 32／16／8，`draftTables()` 让 Draft 强制线性读核，`driveOversamplingFactor()` 让 High 走 4×。混叠报告 12 case：**Draft 与 Normal 逐位相同**（不是「接近」），High 收益集中于 Drive 级 **+12.07 dB**（44.1 kHz），其余 fixture 在 **±0.035 dB** 内。耗时报告：Draft **0.945×**、High **1.152×**。 |
| 采样率不变性 | `sampleRateInvariance` 是三段时间窗（淡入淡出 / Drive 平滑 / LFO 平滑）的缩放开关。**关＝固定样本数**：27 份冻结缓存回归在 48 kHz 下 **9／9 逐字节一致**，在 44.1 kHz 与 96 kHz 下 **0／9**。打开后按 `sampleRate / 48000` 缩放。本版**没有**为 44.1／88.2／96 kHz 提供逐字节证据。 |
| 逐字节声音回归 | Legacy、LFO Motion、Chaos、Macro 四份演示与冻结 0.20.4 基线 **SHA-256 完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`），由 `AnyvocProcessorTests.exe` 的四个 demo flag 各接一个 WAV 路径重新渲染；27 份 raw float32 缓存回归逐字节一致，`audio_bytes_exact: true`。 |
| 滤波代数证明 | `Filter model response and switching` 系列逐模型断言传递函数形状：Ladder 的滚降斜率比 SVF 更陡、Notch 在中点凹陷、Peak 在中点抬升、Allpass 幅度恒定而相位改变、Formant 的三个峰位与权重、Comb 的整数比率周期性；切换模型时断言 `transition()` 清零积分器（切换后的头 64 样本不含旧模型残留）。 |
| 处理器与界面证明 | 三个质量参数四态往返、schema-22 迁移（删掉全部新子节点后读回**均为默认值**）、未来 schema **24** 拒绝；`QualityPanel` 覆盖层打开／`DONE` 关闭／换页不残留；三级下拉与 `renderQualityTier` 的「跟随」项；FilterResponse 曲线按 `filterModel` 画出不同形状。 |
| 实时性能 | **沿用 0.25.0 的采集，本版未新增**：八槽满载 + 三总线，48 kHz／256 样本 60 秒，`process` 均值 **0.5574 ms**、p99 **0.9077 ms**、超预算 **0** 次（[REALTIME-0.25.0.md](REALTIME-0.25.0.md)）。**High 档未在声卡上跑过 60 秒**：1.152× 是离线渲染耗时比，不是回调预算证据。 |
| 正式构建与测试 | 无插桩 Release 成功；**290／290（90／161／12／8／6／13）**。九个 PE 版本均为 0.27.0，`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`。 |
| 插件与界面 | pluginval **strictness 10** PASS，`--random-seed 0x1cb5a5 --validate-in-process`；**98 张**预览全量重生成并替换 `docs/images/`；版本角标确认为 `Anyvoc / 0.27.0`。 |
| 真机多采样率矩阵（未达成） | `scripts/run_quality_matrix.py` 的 16 组合里，本机 WASAPI 共享端点**只协商 48 kHz**，因此只有 **2 个 measured、14 个 refused**。被设备明文拒绝的组合已逐个记为拒绝，不能写成「通过」（[quality-matrix-0.27.0.json](reports/quality-matrix-0.27.0.json)）。 |
| 原生与外部边界 | 仍**未验收**：独立版里手工切换七种滤波模型听差别、切换三档质量听差别、44.1／88.2／96 kHz 声卡下试听；ASIO 独占、DAW 宿主工程、外接 MIDI、真人听音、macOS／AU／AAX。本轮不据自动测试、离屏快照或静音探针宣布这些通过。 |

## Stage 4C 验收到哪一步（0.26.0 交付）

| 项目 | 当前结论 |
| --- | --- |
| 参数与状态兼容 | 前 1,375 个宿主参数 ID／顺序／范围／默认值／version hint 全部未动，新增 4 个 MPE 参数（`mpeEnabled`／`mpeBendRange`／`mpeLowerMembers`／`mpeUpperMembers`，version hint 21）只在 `makeParameters()` **尾部**；`oscNMode` 仍是三项；schema 21 可读 20 及更早，旧工程无 `mpe*` 参数即全部取默认（MPE 关闭）。 |
| 调制源扩展 | `modulationSourceCount` **25 → 28**，追加 `mpeBendSource = 25`／`mpeSlideSource = 26`／`mpePressureSource = 27`；`isNaturalBipolarSource()` 改为 `lfoIndexForSource (source) >= 0 || source == mpeBendSource`；矩阵页源选择器与源面板 chip 全部改用 `modulationSourceCount`，新增 `MPE BEND`／`MPE SLIDE`／`MPE PRESSURE` 三枚。`modSources`／`extendedSources` 仍为 10／16 项（扩张会重解释旧自动化曲线），MPE 三源经 Extra 银行生效。 |
| 逐字节声音回归 | Legacy、LFO Motion、Chaos、Macro 四份演示与冻结 0.20.4 基线 **SHA-256 完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）；27 份 raw float32 缓存回归逐字节一致，`audio_bytes_exact: true`。关掉 MPE 时 `voiceBendSemitones()` 恒返回 `0.0f`，精确加零。 |
| 每音符独立性证明 | `MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility` 八段：给**未发声**的 member 通道送满程弯音后 `audioDifference == 0.0`（零串音）；同一弯音改送正在发声的 member 通道则 `> 0.01`（证明不是死代码）；弯音范围 0.5 行程分别得 **6／12／24／48** 半音（容差 2%）；Pressure→Level 与 CC74→Level 各自 `rms` 超过静音 1.05 倍；非 member（ch 10）上两条消息逐样本零影响；弯满程→松键→同通道重按的音频与全新引擎**逐样本相等**；MPE off 时 ch 2 仍按 ±2 半音抬音高；zone 之外的 ch 10 在 MPE 开／关两套设置下**逐字节相等**；Zone 边界 `{4,0}` 与 `{0,3}` 全部正确（后者含「通道 16 是 master 不是 member」）。 |
| 处理器与界面证明 | `MPE zones state, migration and clamping`：四参数往返、schema-20 迁移（删掉全部 `mpe*` 子节点后读回**均为默认值**）、未来 schema 22 拒绝、`sanitiseMpeZones({12,12}).memberCount() == 15`。`MPE editor panel and per-note bend`：`openMpe` 打开／`DONE` 关闭／换页不残留、`mpeBendRangeChoice` 4 项且选中索引 2、关闭 MPE 时三个控件父组件 `isEnabled()` 为假、端到端弯音实测（关 285…305 Hz；开 > 2000 Hz）。 |
| 实时性能 | **沿用 0.25.0 的采集，本版未新增**：八槽满载 + 三总线，48 kHz／256 样本 60 秒，`process` 均值 **0.5574 ms**、p99 **0.9077 ms**、超预算 **0** 次（[REALTIME-0.25.0.md](REALTIME-0.25.0.md)）。**MPE 表达尚无实机采集**：`midi()` 只写一个 float 结构体成员、`MpeExpression.h` 纯头文件无分配，理论上可忽略，但没有数据就不写「通过」。 |
| 正式构建与测试 | 无插桩 Release 成功；**281／281（83／159／12／8／6／13）**，总 230.31 秒。九个 PE 版本均为 0.26.0，`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`。 |
| 插件与界面 | pluginval strictness 5 PASS，`--random-seed 0x1cb5a5`；**98 张**预览全量重生成并替换 `docs/images/`（新增 `MPE.png`），16 格通道条、`BEND RANGE` 下拉、`LOWER`／`UPPER` 两枚整数旋钮与三条路由名均无裁切重叠；SYNTH 页右下新增 `MPE ON`／`MPE OFF` 角标。 |
| 通道号差一（真实缺陷） | **本版最难的一处**：`midi()` 的通道来自 `data[0] & 15`（0-based 内部通道），`MpeZones::isMember()` 收 1…16 的 MIDI 通道号。第一版直接 `isMember (channel)`，于是**所有 member 通道都被当成普通通道，MPE 表达完全失效**——声音照常，只是弯音全走了全局路径，**不报警**。现在用一个 `memberChannel` 布尔统一换算 `channel + 1`，三处分支共用。 |
| 原生与外部边界 | 仍**未验收**：独立版里手工开 MPE 覆盖层→设 zone→弹奏→SAVE→退出→重启→LOAD；**物理 MPE 控制器**与 DAW 里的手感验收（本版 MPE 证据全部来自合成 MIDI）；外接 MIDI、真人听音、ASIO 独占、DAW 宿主工程、macOS／AU／AAX。本轮不据自动测试、离屏快照或静音探针宣布这些通过。 |

## 冻结的 0.26.0 / 0.25.5 / 0.24.0 / 0.23.5 / 0.23.0 / 0.22.0 / 0.21.0 / 0.20.4 证据

[0.26.0 验证记录](VALIDATION-0.26.0.md)保留 281 组、完整 MPE（Zone 划分、每音符弯音 12／24／48／96、三调制源）、通道号差一这个真实缺陷的定位与修复、`0x1cb5a5` pluginval 与云端运行 `46483501905`；[MPE 合同](MPE.md) 冻结 Zone 语义、表达维度与已知限制。

[0.25.5 验证记录](VALIDATION-0.25.5.md)保留 278 组、宿主 PPQ 网格判置位与 Swing、五种取音模式、按拍计时的内置 Clip 与 `<CLIP>` 持久化、ARP／Clip 音符所有权表（含「外部 MIDI 与屏幕键盘尚未记账」这条未完全达成项）、`0x1cb5a5` pluginval 与云端运行 `46445754396`；[Clip 与所有权](CLIP.md) 冻结网格调度、引用计数与已知限制；[琶音器约定](ARPEGGIATOR.md) 记录宿主锁相合同。

[0.24.0 验证记录](VALIDATION-0.24.0.md)保留 269 组、离线 STFT 分析缓存、相位声码器重合成（变速不改音高、变调不改时长、零额外块延迟）、真实频谱图与 SFZ `ampeg_*` 逐区域生效、`0x1cb5a5` pluginval 与云端运行 `46375884843`；[频谱声源](SPECTRAL.md)冻结算法与已知限制；[声卡回调](REALTIME-0.24.0.md)保留 16 复音三振荡器全频谱 60 秒采集；[云端 CI 归档](GITHUB-CI-0.24.0.md)对应 `38204c43`。

[0.23.5 验证记录](VALIDATION-0.23.5.md)保留 252 组、受约束 SFZ 读取器（4 header／22 opcode／30 忽略项／14 条硬性拒绝）、键区与力度层多采样引擎、工程自包含、四态声源与 pluginval seed `0x1cb5a5`；[SFZ 子集](SFZ_SUBSET.md)冻结支持范围；[云端 CI 归档](GITHUB-CI-0.23.5.md)对应 `85edf363`／`68cbd723`／`606b7c6`／`b586b81` 四次运行。

[0.23.0 验证记录](VALIDATION-0.23.0.md)保留 236 组、逐振荡器高质量插值、公式生成器、七种帧工具、14 个混叠量化 case（门禁行改善 16.45 dB）与 pluginval seed `0x50173ef`；[混叠量化报告](aliasing-report-0.23.0.json)与 [AUDIO_QUALITY.md](AUDIO_QUALITY.md) 保留两种度量与逐 case 解释；[云端 CI 归档](GITHUB-CI-0.23.0.md)对应提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a` 的运行 `46310022758`。

[0.22.0 验证记录](VALIDATION-0.22.0.md)保留 230 组、68 个调制目标、schema 15、672 个路由槽位、四演示逐字节与 pluginval seed `0x53014f5`；[0.22.0 实时记录](REALTIME-0.22.0.md)保留 8 场景 × 60 秒 × 3 轮（270,000 块），其中新增的 `matrix-extended` 与 `matrix-fx` 均 0 次超预算；[云端 CI 归档](GITHUB-CI-0.22.0.md)对应提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa` 的运行 `46295228019`。`matrix` 场景的超预算计数在同机 A/B 中由 15 漂到 54 次、均值仅差 0.2%，因此该计数不构成跨版本性能结论。

[0.21.0 验证记录](VALIDATION-0.21.0.md)保留 224 组、四演示逐字节、27 例缓存对比与 pluginval seed `0x63446cc`；[0.21.0 实时记录](REALTIME-0.21.0.md)保留六负载 60 秒三轮（202,500 块）与 144 帧低缓冲、UI 打开并发测量。[0.20.4 候选验证](VALIDATION-0.20.4.md)保留 ARP 私有缓冲改造前后的分配计数（43→0、4,096→0 字节）、12 份 raw float32 回归与 220 组测试；交付时的云端 CI 见 [GITHUB-CI-0.20.4.md](GITHUB-CI-0.20.4.md)。

## 冻结的 0.20.3 / 0.20.2 / 0.20.1 / 0.20 历史验收

[0.20.3 缓存优化记录](VALIDATION-0.20.3.md)保留完整 220 组、27 例精确音频、最终 pluginval、四演示和候选包校验，以及离线部分场景变慢和原生设备失败；[a956 指定 CI](GITHUB-CI-0.20.3.md) SUCCESS。0.20.2 的多通道／重复按键 ARP 修复见[历史验证](VALIDATION-0.20.2.md)与[云端运行](GITHUB-CI-0.20.2.md)（220 PASS）；[0.20.2 实际设备测量](REALTIME-0.20.2.md)保留六种负载各 60 秒三轮的原始证据（矩阵／Lorenz／Rössler／颗粒 27／40／58／81 次超预算，最大回调体 9.4735 ms）。0.20.1 为 **213／213（75／122／10／6）**、pluginval seed `0x3e22679`，见[历史版本记录](VALIDATION-0.20.1.md)与[云端结果](GITHUB-CI-0.20.1.md)。0.20 为 **210 组（75／119／10／6）**，附 PLAY／COPY 原生操作记录与真实退出重启验证，见[0.20 验证记录](VALIDATION-0.20.md)、[云端 210 组](GITHUB-CI-0.20.md)与[重启验证](NATIVE_RESTART-0.20.md)。旧记录与旧 ZIP 不改写。

## 已有能力与主要缺口

下表概括当前实现范围，交付结论仅限上述实际检查。

| 范围 | 已有能力 | 主要边界 |
| --- | --- | --- |
| 声源 | 三个波表／采样／颗粒／多采样／**频谱**振荡器、Sub、Noise；16 复音、1–7 路 Unison；**逐振荡器高质量插值开关**；**SFZ 键区／力度层多采样**（音频嵌入工程）；**相位声码器频谱重合成**（零额外块延迟） | 频谱源上限 20 秒且强制单声道、96 kHz 源在 24 kHz 以上为空；改音高时单分音电平不守恒（相位声码器固有性质）；频谱模式只读 Unison 索引 0，推 Unison 不加厚；`loop_start/loop_end` 不随重采样缩放；单份乐器编码后上限 16 MB、整工程 32 MB；只提供两档读内核，没有按变调比自动切换的带限重采样。 |
| 波表与 Warp | 每帧 2,048 点、最多 32 帧；绘制、谐波幅相、渐变、导出；**公式生成器**；**七种帧处理（含相位对齐、谱域低通、帧交叉淡化）**；双层 Warp 与 FM/PM/AM/RM | 没有图像／音频转波表、没有帧间频谱插值编辑；**过采样只做到 Drive 级**——Warp／FM／Fold 级仍是标称采样率运算，没有各自的抗混叠。 |
| 滤波与效果 | 双滤波器、**7 种模型**（`SVF`（= 0.26.0 原实现）／`Ladder`／`Notch`／`Peak`／`Allpass`／`Formant`／`Comb`）× 低／高／带通、12／24 dB、串并联和声源路由；**8 槽可重排效果机架**（Drive、Chorus、Delay、Reverb、三段参数 EQ、压缩器、Phaser，槽位改序 5 ms 交叉淡化）；**Main／Bus 1／Bus 2 三条效果总线**，各自电平与机架发送量 | 槽位界面是下拉框而非拖拽手柄；EQ 只有三段、无动态频段；压缩器无膝、无侧链，OTT 未实现；Phaser 是近似全通链而非经典陷波，Flanger 未单独实现；总线固定三条；重排期间的峰值 CPU 与持续发声中反复重排的长期行为尚未测量；Formant／Comb 的「截止」频率是效果强度标度而非 −3 dB 穿越点。 |
| 音质与开销 | **三档质量**：`Draft`（32 样本控制网格、强制线性读核）／`Normal`／`High`（8 样本 + Drive 级 4× 过采样）；`renderQualityTier` 可让离线渲染强制另一档（−1 = 跟随）；三段时间窗可按采样率缩放 | 只有 **4×**，没有 2×／8×；档位差异在非 Drive 级等于零；1.152× 是离线渲染耗时不是回调预算；High 档未在声卡上跑过 60 秒；44.1／88.2／96 kHz 无声卡实测。 |
| 四条包络 | Delay/Attack/Hold/Decay/Sustain/Release、曲率、BPM、Legato 重触发；可拖节点；**SFZ `ampeg_*` 逐区域生效** | Amp 决定声部寿命，其余包络不延长已经结束的声部；区域包络只在文件真正写过 `ampeg_*` 时启用。 |
| 十个 LFO | 基础波形、Random、33 点 Custom、Lorenz/Rössler；Free/Trigger/Envelope、Swing、20–1,000 Hz Audio Rate | Random 与 Chaos 不使用 Phase/Direction；高速不等于全面抗混叠。 |
| 曲线工具 | 网格、吸附、选区、翻转、位移缩放、数值 SET、复制粘贴和 `.anycurve` | 仍为 33 点、参数精度 0.01；工具查看状态不写入音色。系统剪贴板尚无原生验收。 |
| 调制与宏 | **68 个调制目标**：32 行主来源/AUX、极性、曲率、旁通、移动、COPY、批量删除；八个宏既是来源也是目标，含实时 EV | 目标优先级固定为 Ext > Macro > LfoPhase > Warp > DestBank > Dest；全局效果目标按发声声部平均后再平滑，不提供逐声部独立效果。 |
| 演奏与音色管理 | Poly/Mono/Legato、Glide、轮控、独立通道踏板、计数式琶音器；**宿主锁相 ARP 与内置 Clip**；**完整 MPE**（Zone 划分、12／24／48／96 每音符弯音、Slide／Pressure 调制源）；28 音色、搜索收藏、`.anyvoc` 保存、撤销 | Clip 尚无图形化编辑；MPE 只认 Channel Aftertouch 与 CC 74，没有配置文件导入导出，主通道弯音范围不可单独配置；真实 MPE 控制器未实测。 |
| 界面与平台 | 可缩放界面、PLAY 和完整编辑页；Windows 独立版、VST3 | 完整中文化、无障碍、macOS/AU/AAX 未完成；DAW 工作流待实测。 |

## 下一步待办

1. **Stage 6**：按[分阶段开发计划](DEVELOPMENT_PLAN.md)的下一子阶段推进。Stage 5 的音质精炼已交付，合同见 [滤波模型](FILTERS.md) 与 [质量档位](QUALITY.md)；本版遗留的三条待补项——Warp／FM／Fold 级没有过采样、44.1／88.2／96 kHz 没有逐字节证据、真机矩阵只测到 48 kHz——一并记在 [验证报告](VALIDATION-0.27.0.md) 第四节。4C 的**真实 MPE 控制器验收**与 4B 的「外部 MIDI 与屏幕键盘纳入引用计数」仍是待补项。
2. 外接 MIDI／MPE 控制器、真人听音、ASIO 独占与 FL Studio 等 DAW 工程验收仍未有结论；用户需要 DAW 时先验证 FL Studio。
3. 原生实机手工验收（独立版里走导入音频与 `.sfz`／拖动效果槽位／弹奏 ARP 与 Clip／弹奏 MPE 控制器／切换七种滤波模型与三档质量／拖放／Undo-Redo／SAVE→退出→重启→LOAD）是 0.22.0 以来各版共同的缺口，0.27.0 也不例外。
4. 多采样规模实测只覆盖一条路径：`--multisample-scale` 给出 64 键区／58.6 MB 源库的离线数据（见验证表），但**没有** ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合；0.25.0 的声卡采集覆盖的是**八槽满载机架**负载，不是多采样负载，也不是两者叠加。
5. 0.27.0 的门禁全部通过，**云端 CI 已登记**：运行 [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188) `success`，21 分 16 秒，290 组，归档 [GITHUB-CI-0.27.0.md](GITHUB-CI-0.27.0.md)（对照 0.26.0 的 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`，20 分 55 秒，281 组）。云端只证明该 head 能构建并跑通测试，不替代 pluginval、预览图、字节回归与声卡测量。

目前没有外接 MIDI、真人听音或跨 DAW 的验收结论。逐字节回归只覆盖固定的四份演示与 27 份缓存 fixture，不代表任意音色或任意素材；离线平均性能与静音探针不保证实时无掉音。

## 已交付版本归档

| 版本 | 交付范围与独立证据 |
| --- | --- |
| 0.27.0 | 音质精炼与多采样率稳定性（7 种滤波模型、Draft／Normal／High 三档质量与 Drive 级 4× 过采样、采样率缩放开关；1,379→1,384 参数、schema 21→22→23）；[本机验证](VALIDATION-0.27.0.md)、[滤波模型合同](FILTERS.md)、[质量档位合同](QUALITY.md)、[pluginval](pluginval-0.27.0.txt)。 |
| 0.26.0 | 完整 MPE（Zone 划分、每音符弯音 12／24／48／96、Per-Note Bend／Slide／Pressure 三调制源、抢音清理、关闭时 100% MIDI 1.0；1,375→1,379 参数、schema 20→21、调制源 25→28）；[本机验证](VALIDATION-0.26.0.md)、[MPE 合同](MPE.md)、[pluginval](pluginval-0.26.0.txt)。 |
| 0.25.5 | 宿主锁相琶音器与内置 Clip（PPQ 网格判置位、Swing、五种取音模式、按拍计时的 Clip 与 `<CLIP>` 持久化、ARP／Clip 音符所有权表；1,371→1,375 参数、schema 19→20）；[本机验证](VALIDATION-0.25.5.md)、[Clip 与所有权合同](CLIP.md)、[琶音器约定](ARPEGGIATOR.md)、[pluginval](pluginval-0.25.5.txt)。 |
| 0.25.0 | 可重排效果机架与效果总线（八槽位 + 三段 EQ／压缩器／Phaser、5 ms 交叉淡化、Main／Bus 1／Bus 2、按槽位计算的尾巴；1,338→1,371 参数、schema 18→19）；[本机验证](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md)、[声卡 60 秒回调](REALTIME-0.25.0.md)、[pluginval](pluginval-0.25.0.txt)、[云端 CI](GITHUB-CI-0.25.0.md)。 |
| 0.24.0 | 频谱声源（STFT 分析缓存、相位声码器重合成、零额外块延迟、真实频谱图）+ `ampeg_*` 逐区域生效（1,326→1,338 参数、schema 17→18）；[本机验证](VALIDATION-0.24.0.md)、[频谱声源](SPECTRAL.md)、[声卡 60 秒回调](REALTIME-0.24.0.md)、[pluginval](pluginval-0.24.0.txt)、[云端 CI](GITHUB-CI-0.24.0.md)。 |
| 0.23.5 | 多采样与 SFZ 键区（受约束 SFZ 读取器、键区／力度层引擎、工程自包含、四态声源；1,323→1,326 参数、schema 16→17）；[本机验证](VALIDATION-0.23.5.md)、[SFZ 子集](SFZ_SUBSET.md)、[pluginval](pluginval-0.23.5.txt)、[云端 CI](GITHUB-CI-0.23.5.md)。 |
| 0.23.0 | 音质与波表编辑升级（逐振荡器高质量插值、公式生成器、三种新帧工具、导入报告；1,320→1,323 参数、schema 15→16）；[本机验证](VALIDATION-0.23.0.md)、[插值质量说明](AUDIO_QUALITY.md)、[混叠量化报告](aliasing-report-0.23.0.json)、[pluginval](pluginval-0.23.0.txt)、[云端 CI](GITHUB-CI-0.23.0.md)。 |
| 0.22.0 | 扩展调制目标（36→68 目标、1,256→1,320 参数、schema 14→15、19→21 字段）；[本机验证](VALIDATION-0.22.0.md)、[8 场景实机回调记录](REALTIME-0.22.0.md)、[目标合同](MODULATION_TARGETS_V2.md)、[云端 CI](GITHUB-CI-0.22.0.md)。 |
| 0.21.0 | 实时性能攻坚与可靠性闭环（Chaos／颗粒／共享控制／矩阵热路径）；[本机验证](VALIDATION-0.21.0.md)、[254 块低缓冲与并发实时记录](REALTIME-0.21.0.md)。原发行包保持冻结。 |
| 0.20.4 | ARP 私有 MIDI 缓冲，消除前五 fixture 的 43 次 HeapBlock 分配；[本机验证](VALIDATION-0.20.4.md)、[云端 CI](GITHUB-CI-0.20.4.md)、[实机基线](REALTIME-0.20.4.md)。 |
| 0.20.2 | ARP 通道与计数式按键所有权；[本机验证](VALIDATION-0.20.2.md)、[指定提交的 220 组云端测试](GITHUB-CI-0.20.2.md)。原发行包保持冻结。 |
| 0.20.1 | CC121 踏板复位；[本机验证](VALIDATION-0.20.1.md)、[213 组云端测试](GITHUB-CI-0.20.1.md)。 |
| 0.20 | PLAY、完整路由发布与 COPY；[本机验证](VALIDATION-0.20.md)、[210 组云端测试](GITHUB-CI-0.20.md)、[发布后重启验证](NATIVE_RESTART-0.20.md)。原 ZIP 保留交付时快照。 |
| 0.19 | 宏目标、EV 与示例音色；[本机验证](VALIDATION-0.19.md)、[201 组云端测试](GITHUB_CI-0.19.md)。原 ZIP 与包内文档保留交付时快照。 |
| 0.18 | LFO 绘图和 `.anycurve`；[本机验证](VALIDATION-0.18.md)、[云端记录](GITHUB_CI-0.18.md)。 |
| 0.17 | Lorenz/Rössler Chaos；[本机验证](VALIDATION-0.17.md)、[云端记录](GITHUB_CI-0.17.md)。 |
| 0.16 | LFO 运动扩展与可复现源码基线；[本机验证](VALIDATION-0.16.md)、[GitHub 交接](GITHUB_HANDOFF.md)。 |

新手操作见[快速开始](快速开始.txt)；构建与验收方法见[BUILDING](BUILDING.md)和[TESTING](TESTING.md)。历史证据只适用于对应版本和记录范围。
