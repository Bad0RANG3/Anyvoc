# Anyvoc 当前状态

核对日期：2026-12-01。**当前版本为 0.26.0（Stage 4C 完整 MPE；自动化门禁全部通过、真实 MPE 硬件验收待补）：接入 MPE Zone 划分（Lower／Upper、Master 与 Member 通道分配）、每音符弯音范围 12／24／48／96 半音（默认 ±48），把 Per-Note Pitch Bend、Slide／CC 74 与 Pressure／Channel Aftertouch 三个每音符表达维度暴露成调制源，并在关闭 MPE 时把一切还原成普通 MIDI 1.0。参数从 1,375 扩到 1,379、schema 从 20 升到 21、调制源从 25 扩到 28，而前 1,375 个宿主参数、默认槽位顺序、28 个工厂音色和四份核心演示的逐字节浮点音频全部零漂移。正式 Release、281 组 CTest、pluginval strictness 5（`--random-seed 0x1cb5a5`）、四份核心演示逐字节回归、27 份缓存回归逐字节对比、98 张界面预览与发行包校验均已通过。** 详见 [0.26.0 验证报告](VALIDATION-0.26.0.md) 与 [MPE 合同](MPE.md)。

本机当前发行版入口为 **`dist/Anyvoc-0.26.0-Windows/Anyvoc.exe`**，最终包校验以包外 `dist/Anyvoc-0.26.0-PackageVerification.json` 为准。此前交付的 `0.25.5`（含 [0.25.5 验证](VALIDATION-0.25.5.md)、[Clip 与所有权合同](CLIP.md) 与 [琶音器约定](ARPEGGIATOR.md)）、`0.25.0`（含 [0.25.0 验证](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md) 与 [声卡回调](REALTIME-0.25.0.md)）、`0.24.0`（含 [0.24.0 验证](VALIDATION-0.24.0.md) 与 [频谱声源](SPECTRAL.md)）、`0.23.5`（含 [0.23.5 验证](VALIDATION-0.23.5.md) 与 [SFZ 子集](SFZ_SUBSET.md)）、`0.23.0`（含 [0.23.0 验证](VALIDATION-0.23.0.md) 与 [混叠量化报告](aliasing-report-0.23.0.json)）、`0.22.0`（含 [0.22.0 验证](VALIDATION-0.22.0.md) 与 [8 场景实机回调](REALTIME-0.22.0.md)）、`0.21.0`、冻结的 `0.20.4`（含 [云端 CI 归档](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)）、`0.20.3` 与 `0.20.2` 发行包及档案保持只读。

Anyvoc 已有独立演奏、调音和音色保存能力，当前优先完善独立版体验。它是原创合成器，**尚未达到完整 Serum 2 功能或声音等价，不支持 Serum 预设**。FL Studio 和其他 DAW 仍须分别实测。

## 这次改善了什么

0.26.0 做的是「让**每个按下的音符**自带一套弯音、滑音与压力，而关掉 MPE 时一切照旧」。

MPE Zone：通道 1 与 16 是 Master（zone 归属），2–15 是 Member（一个按下的音符独占一条）。`mpeLowerMembers` 默认 **7**、`mpeUpperMembers` 默认 **0**，即 Lower Zone 用 2–8，Upper 关闭；两个计数各自夹到 `0…15` 且和不得超过 15。`mpeBendRange` 可选 **12／24／48／96** 半音，默认 **48**（四个八度，MPE 规范默认值）。

三个表达维度：**Per-Note Pitch Bend**（`0xE0` 14-bit，双极，调制源 25）、**Slide**（CC **74**，单极，源 26）、**Pressure**（`0xD0` Channel Aftertouch，单极，源 27）。三者都只在 **member 通道**上写进 `Voice::expression`，并且**不平滑**——弯到哪，下一个样本就是哪（对比全局弯音走 15 ms 一阶平滑，约 75 ms 才到位）。Bend 必须算双极源：它的静息值是 0，写成单极会把全部弯音折叠到一半行程。

抢音与清理：`initialiseVoice()` 的头一行是 `v = Voice {}`，`expression` 是 `Voice` 的成员，所以**抢来或复用的声部在按下瞬间表达值一定归零**。这不是额外的清理分支，而是「声部 = 一次按键」这条既有合同的自然结果。`releaseVoice()` 有意**不清** `expression`：松键后的 Release 尾巴仍用按下时的弯音，否则用弯音做的滑音会在松键瞬间跳回去。

向下兼容：`mpeEnabled` 默认 **off**，因此旧工程与 28 个工厂音色开箱仍是普通 MIDI 1.0——`0xE0` 回到全局 ±2 半音、`0xD0` 与 CC 74 **逐样本零影响**（`audioDifference == 0.0`，不是「值很小」）。前 1,375 个宿主参数的位置、范围、默认值与 version hint 全部未动；schema 20 及更早的工程按默认值补齐；三个新调制源**追加在 28 个源的末尾**，旧 `routes` 的 `source` id 一个都没动。

### Stage 4B 的既有行为（0.25.5 交付，本版未改动）

宿主锁相：`arpSync` 打开且宿主提供 PPQ 时，每一步由**小节网格**决定（`floor(ppq / 步长)`，`1/4`／`1/8`／`1/16`／`1/32` 分别是 1／½／¼／⅛ 拍）。`arpSwing` 把**奇数**置位整体推迟 `swing × 步长` 拍；同一置位编号在一个缓冲内只触发一次，跨块不会重击。宿主暂停立即收掉当前音符，恢复后从当前网格继续；位置**向回跳**超过一个缓冲的 PPQ 时（Seek、Loop 折返）同样先收再排。容差是一个缓冲的 PPQ 加 `1e-9`。

五种模式与 Clip：`arpMode` 选择取音顺序——`Up`／`Down`／`Up-Down`（端点不重复）／`Random`（确定性种子）／`Order`（按按键先后回放）。内置 Clip 是一串按拍计时的音符（上限 64 小节、512 音符），与 ARP 跑同一个网格；分块 64／127／256／511 结果一致。编辑进同一条撤销历史，`<CLIP>` 节点随 `.anyvoc` 与宿主工程保存。

音符所有权：ARP 与 Clip 共用一张 `16 × 128` 表。`claim()` 只在**首位**持有者返回 `true`（发 note-on），`release()` 只在**最后一位**离开时返回 `true`（发 note-off）。**外部 MIDI 与屏幕键盘目前不认领**——宿主 `midi` 是被逐事件转发的，所以这张表永远不可能把演奏者正按着的键静音。

## Stage 4C 验收到哪一步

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

## 冻结的 0.25.5 / 0.24.0 / 0.23.5 / 0.23.0 / 0.22.0 / 0.21.0 / 0.20.4 证据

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
| 波表与 Warp | 每帧 2,048 点、最多 32 帧；绘制、谐波幅相、渐变、导出；**公式生成器**；**七种帧处理（含相位对齐、谱域低通、帧交叉淡化）**；双层 Warp 与 FM/PM/AM/RM | 没有图像／音频转波表、没有帧间频谱插值编辑、没有完整过采样抗混叠。 |
| 滤波与效果 | 双滤波器、低／高／带通、12／24 dB、串并联和声源路由；**8 槽可重排效果机架**（Drive、Chorus、Delay、Reverb、三段参数 EQ、压缩器、Phaser，槽位改序 5 ms 交叉淡化）；**Main／Bus 1／Bus 2 三条效果总线**，各自电平与机架发送量 | 槽位界面是下拉框而非拖拽手柄；EQ 只有三段、无动态频段；压缩器无膝、无侧链，OTT 未实现；Phaser 是近似全通链而非经典陷波，Flanger 未单独实现；总线固定三条；重排期间的峰值 CPU 与持续发声中反复重排的长期行为尚未测量。 |
| 四条包络 | Delay/Attack/Hold/Decay/Sustain/Release、曲率、BPM、Legato 重触发；可拖节点；**SFZ `ampeg_*` 逐区域生效** | Amp 决定声部寿命，其余包络不延长已经结束的声部；区域包络只在文件真正写过 `ampeg_*` 时启用。 |
| 十个 LFO | 基础波形、Random、33 点 Custom、Lorenz/Rössler；Free/Trigger/Envelope、Swing、20–1,000 Hz Audio Rate | Random 与 Chaos 不使用 Phase/Direction；高速不等于全面抗混叠。 |
| 曲线工具 | 网格、吸附、选区、翻转、位移缩放、数值 SET、复制粘贴和 `.anycurve` | 仍为 33 点、参数精度 0.01；工具查看状态不写入音色。系统剪贴板尚无原生验收。 |
| 调制与宏 | **68 个调制目标**：32 行主来源/AUX、极性、曲率、旁通、移动、COPY、批量删除；八个宏既是来源也是目标，含实时 EV | 目标优先级固定为 Ext > Macro > LfoPhase > Warp > DestBank > Dest；全局效果目标按发声声部平均后再平滑，不提供逐声部独立效果。 |
| 演奏与音色管理 | Poly/Mono/Legato、Glide、轮控、独立通道踏板、计数式琶音器；**宿主锁相 ARP 与内置 Clip**；**完整 MPE**（Zone 划分、12／24／48／96 每音符弯音、Slide／Pressure 调制源）；28 音色、搜索收藏、`.anyvoc` 保存、撤销 | Clip 尚无图形化编辑；MPE 只认 Channel Aftertouch 与 CC 74，没有配置文件导入导出，主通道弯音范围不可单独配置；真实 MPE 控制器未实测。 |
| 界面与平台 | 可缩放界面、PLAY 和完整编辑页；Windows 独立版、VST3 | 完整中文化、无障碍、macOS/AU/AAX 未完成；DAW 工作流待实测。 |

## 下一步待办

1. **Stage 5**：音质精炼与多采样率稳定性（下一个子阶段，见[分阶段开发计划](DEVELOPMENT_PLAN.md)）。Stage 4C 的完整 MPE 已交付，合同见 [MPE 合同](MPE.md)；**真实 MPE 控制器验收**与 4B 遗留的「外部 MIDI 与屏幕键盘纳入引用计数」仍是待补项。
2. 外接 MIDI／MPE 控制器、真人听音、ASIO 独占与 FL Studio 等 DAW 工程验收仍未有结论；用户需要 DAW 时先验证 FL Studio。
3. 原生实机手工验收（独立版里走导入音频与 `.sfz`／拖动效果槽位／弹奏 ARP 与 Clip／弹奏 MPE 控制器／拖放／Undo-Redo／SAVE→退出→重启→LOAD）是 0.22.0 以来各版共同的缺口，0.26.0 也不例外。
4. 多采样规模实测只覆盖一条路径：`--multisample-scale` 给出 64 键区／58.6 MB 源库的离线数据（见验证表），但**没有** ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合；0.25.0 的声卡采集覆盖的是**八槽满载机架**负载，不是多采样负载，也不是两者叠加。
5. 0.26.0 的门禁全部通过，**云端 CI 已登记**：head `43175e057d67` 运行 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`（20 分 55 秒，**281 组** + 20／12／7／27 项工具自检，见 [GITHUB-CI-0.26.0.md](GITHUB-CI-0.26.0.md)）；此前是 0.25.5 的 [`46445754396`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46445754396)（278 组 + 20／12／7／27 项工具自检，见 [GITHUB-CI-0.25.5.md](GITHUB-CI-0.25.5.md)）。云端只证明该 head 能构建并跑通测试，不替代 pluginval、预览图、字节回归与声卡测量。

目前没有外接 MIDI、真人听音或跨 DAW 的验收结论。逐字节回归只覆盖固定的四份演示与 27 份缓存 fixture，不代表任意音色或任意素材；离线平均性能与静音探针不保证实时无掉音。

## 已交付版本归档

| 版本 | 交付范围与独立证据 |
| --- | --- |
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
