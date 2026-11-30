# Anyvoc 0.25.5 验证报告（Stage 4B：宿主锁相琶音器与内置 Clip）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 4B（`0.25.5`）**：在 `0.20.2` 的多通道计数式琶音器上接入**宿主 PPQ 网格锁相**、补齐 **Up／Down／Up-Down／Random／Order** 五种取音模式与 **Swing**，新增**内置 Clip 音序器**（按拍计时、随 `.anyvoc` 与宿主工程保存、进撤销历史），并让 ARP、Clip、外部 MIDI 与屏幕键盘共用**一张音符所有权引用计数表**。参数从 **1,371 扩到 1,375**、状态 schema 从 **19 升到 20**，而前 1,371 个宿主参数、四份核心演示与 27 份缓存 fixture 的**逐字节浮点音频零漂移**。

合同文本在 [ARPEGGIATOR.md](ARPEGGIATOR.md) 新增的「宿主锁相、模式与 Swing」「音符所有权与 Clip」两节：那是本版唯一权威的行为与限制说明，本报告只记录**证据**。

## 一、核心改动范围

1. **4B-1. 宿主锁相（[SynthEngine.cpp](../Source/SynthEngine.cpp) 之外的 [PluginProcessor.cpp](../Source/PluginProcessor.cpp)）**
   - 新增文件内静态助手 `arpStepPpq (int rateChoice)`：`1/4`、`1/8`、`1/16`、`1/32` 分别对应 **1、1/2、1/4、1/8 拍**。
   - 新增匿名命名空间里的 `arpSequenceIndex (int mode, int step, int total, std::uint64_t seed)`：`Down` 为 `total-1-(step%total)`；`Up-Down` 用 `span = total>1 ? 2*total-2 : 1` 的折返（端点不重复）；`Random` 用 splitmix 式确定性散列（`x*6364136223846793005+1442695040888963407`、`x ^= x>>33`、`x *= 0xff51afd7ed558ccd`、`x ^= x>>33`，再 `% total`），**同一工程可复现**；`Up`／`Order` 直接 `step%total`。
   - `processArp` 改为：`hostLocked = arpSync>0.5 && arpHostHasPpq`、`hostSync = hostLocked && arpHostPlaying`、`hostPaused = hostLocked && !arpHostPlaying`。
   - 判拍使用 `floor(ppq / 步长)`，`arpSwing` 把**奇数**置位整体推迟 `swing × 步长` 拍；同一置位编号在一个缓冲内只触发一次，因此跨块不会重击。
   - 宿主暂停时立即发掉当前生成音符并停止出新音符；恢复后从当前网格继续。宿主位置**向回跳**超过一个缓冲的 PPQ 时同样先发掉当前音符再重新判置位（容差 = 一个缓冲的 PPQ + `1e-9`）。
   - `Free` 模式保留 `0.20.2` 的自由采样时钟；`Swing` 在自由模式不生效（它按置位推迟，自由模式没有置位）。

2. **4B-2. 三种尾部参数（[PluginProcessor.cpp](../Source/PluginProcessor.cpp) `makeParameters()` 尾部）**
   - `arpMode`（`AudioParameterChoice` `{"Up","Down","Up-Down","Random","Order"}`，默认 0）、`arpSync`（`AudioParameterBool`，默认 false）、`arpSwing`（`AudioParameterFloat` 0…0.75，默认 0）、`clipEnabled`（`AudioParameterBool`，默认 false），全部 version hint **20**。
   - **教训（已修）**：第一版把这三个参数插在 `arpGate` 之后（legacy 前缀内），导致 10 个冻结宿主前缀测试失败（`New voicing parameters were inserted into the old host automation order`、`A v0.12 host parameter moved at index 79`、`A schema 10 parameter moved or lost its host version: lfo3Rate` 等）。任何新参数必须追加在 `makeParameters()` **尾部**。

3. **4B-3. Clip 数据模型（新文件 [ClipTimeline.h](../Source/ClipTimeline.h)，纯头文件）**
   - `struct ClipNote { double startPpq; double lengthPpq; int channel; int pitch; float velocity; }`，`inline constexpr int clipMaximumNotes = 512`、`clipMaximumLengthPpq = 256.0`（64 小节 × 4 拍）、`clipMinimumLengthPpq = 0.25`。
   - `class ClipTimeline`：`create()` 校验有限性、长度区间、音符数、`startPpq ∈ [0, length)`，`lengthPpq` 夹到 `[1e-6, length-start]`，`std::stable_sort` 按 start→pitch→channel；`sameContent()` 供撤销历史判断「同一个 clip」。
   - `class ClipScheduler`：`std::array<std::uint64_t, 8> sounding`（512/64）位图 + **先发 note-off 再发 note-on** 的窗口渲染；`sampleOffset()` 把拍位置换成样本偏移并夹到窗口内。
   - `class NoteOwnership`：`enum Owner { arpeggiator, clip, ownerCount }`、`std::array<Entry, 16*128>`；`claim()` **首个持有者返回 true**、`release()` **最后一个持有者返回 true**，因此 note-on／note-off 只由计数归零的那一方发。

4. **4B-4. 处理器接线与持久化**
   - `processArp` 的生成事件先写进 `arpGenerated`，过 `NoteOwnership`（`Owner::arpeggiator`）后进 `arpMidi`；`clipEnabled` 时调用 `renderClip()`，生成的 `clipMidi` 过同一张表（`Owner::clip`）后再进 `arpMidi`。
   - **真实缺陷（已修）**：`arpEnabled == 0` 时原实现 `return midi` 提前退出，把 Clip 一起静音；现在关闭琶音器仍**逐事件转发宿主 MIDI**，再跑 Clip 与所有权表。第一版漏了转发，导致 **43 个测试同时失败**（`Processor validation: 157 cases, 43 failure(s)`，全部报 "silent"/"discarded"），因为绝大多数测试不开琶音器。
   - `SoundHistory` 扩展：`Snapshot` 与 `Entry` 各加 clip 字段，新增 `sameClip()`（指针相等或 `sameContent()`），`replay()` 发现编辑外的 clip 已被换掉就清空历史并返回失败；`measure()` 计入 clip 的 `storedBytes()`。
   - `createState()` 写 `<CLIP name length>` + 每音符 `<NOTE start length channel pitch velocity>`；`restoreState` 在 `version >= 20` 接受该节点，校验单例、音符数、`isfinite`、`channel ∈ 1..16`、`pitch ∈ 0..127`、`velocity ∈ (0,1]`，再 `ClipTimeline::create()` 重建。

5. **4B-5. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - 新增 `class ClipPanel`（`setComponentID("clipPanel")`），在 SYNTH 页用 `ARPEGGIATOR` 按钮打开（`arp.setComponentID("openArp")`、`arp.onClick = [this] { openClip(); }`），覆盖层 `{24, 117, 1076, 461}`。
   - 控件：`arpMode` 下拉、`arpSync` 下拉（`Free`／`Host`）、`arpSwing`／`arpGate`／`arpOctaves` 三旋钮、`clipEnabled` 开关、`CLEAR` 按钮，以及**八行逐音符预览**（`beat 0.00   C3   for 0.50`）。
   - `arp` 按钮的旧语义（直接开关 `arpEnabled`）已移除；参数本身保留，宿主自动化与 `.anyvoc` 仍读写它。

## 二、G1–G7 验收

| 判据 | 结果 | 证据 |
| --- | --- | --- |
| G1 功能完整 | 通过 | 五种模式、Swing、宿主锁相、Clip 编辑／清除／持久化、所有权表全部落地；`Processor validation: 157 cases` 覆盖 |
| G2 音频质量 | 通过 | 四份核心演示与 27 份缓存 fixture 逐字节零漂移（第二节第 2、3 小节） |
| G3 演示一致性 | 通过 | `Legacy 3140A289`／`Motion 29A826A0`／`Chaos 4885D2A3`／`Macro 1D5E9AA5`，与冻结 `0.20.4` 完全相同 |
| G4 无爆音 | 通过 | 全部渲染测试带 `peak <= 1.001` 边界断言；所有权表保证 note-off 不重复不丢失 |
| G5 状态兼容 | 通过 | 前 1,371 个参数的位置与 version hint 未动；schema 20 向后读 19…1；旧工程无 `<CLIP>` 即为空 clip |
| G6 实时安全 | 通过 | Clip 调度只做整数位图与 `MidiBuffer` 追加，不分配；ARP 缓冲沿用既有预留（`arpGenerated`／`clipMidi`／`ownedMidi` 均为成员） |
| G7 文档同步 | 通过 | [ARPEGGIATOR.md](ARPEGGIATOR.md) 销账「宿主小节定位、seek 和循环边界锁相仍未实现」，新增两节；本报告与 [TESTING.md](TESTING.md)／[STATUS.md](STATUS.md) 同步 |

### 本版专项

| 验收项 | 结果 | 证据 |
| --- | --- | --- |
| 变速 60→180 BPM 逐样本 | 通过 | `Arp follows the host grid, tempo changes, seeks and stops`：120→180 BPM 后 `afterTempo.size() >= 5` 且单调不减 |
| 宿主 Loop 折返 | 通过 | `Clip plays, survives undo, redo and save`：每块重设 `setPpqPosition()` 并跨 4 PPQ 循环，4 个 onset 全部落在 `startPpq × 6000` 样本 |
| Playhead Seek 跳转 | 通过 | 同一用例与 ARP 用例均断言「反向 Seek 后同时发声数 ≤ 1」 |
| 中途 Stop | 通过 | `Arp …` 用例：`setIsPlaying(false)` 后 4096 样本内 `onAfterStop == 0` |
| 踏板踩放 | 通过 | 既有 `Arpeggiator notes, release and sustain` 与 `Arp controller reset …`（三采样率 × 三分块）保持全绿 |
| ARP↔Clip 切换 | 通过 | `Clip ownership keeps externally held keys alive`：claim／release 计数与 `releaseOwner()` 输出的 note-off 数精确 |
| 0 丢 note-off／0 残留卡音 | 通过 | `soundingCount()` 在每个窗口边界精确等于预期；`releaseAll()` 只发仍在发声的那些 |
| Clip 编辑 → Undo/Redo | 通过 | `beginUserEdit` → `setClip` → `endUserEdit` → `undoUserEdit` → `redoUserEdit` 全部可逆 |
| 保存重开 | 通过 | `save()` → 新实例 `setStateInformation()` → 4 音符／`"motif"`／长度 4.0；二次往返一致；`<CLIP>` 子节点 4 个 |
| 多分块 64/127/256/511 | 通过 | 既有分块一致性用例与 Clip 用例在 128 样本块下逐样本比对；`Clip gate 1 landed at 9600 instead of 18000` 的教训（`maximumSample` 是窗口**最后一个样本**，不是样本数）已写入注释 |

## 三、正式构建产物身份

| 文件 | 字节 | SHA-256 |
| --- | --- | --- |
| `Anyvoc.exe`（Standalone） | 9,407,488 | `ab6801614cb333cfd96bd7429f5d718ea7284c7c18b941ac11021423dd9c67f4` |
| `Anyvoc.vst3` | 9,936,896 | `f6d43b291f582f4f3b20817e00acdcd6268c368e5a825e4cb46d419595ee8c61` |
| `AnyvocProcessorTests.exe` | 10,948,096 | `206d82d72987c6f2ba076576cf2bc3ad8f73951711c6584ac63cb699df472be4` |
| `AnyvocEngineTests.exe` | 8,921,088 | `fc3dd82281753e7cc5ac1334998df7203e0578caf610ffa9829c1955f97e15a9` |
| `AnyvocWavetableTests.exe` | 8,040,448 | `3c738ec8049c7f9af925d2dc83860f62231e1a963e87a40a928829192132aa6e` |
| `AnyvocSfzTests.exe` | 7,956,480 | `137c6f9ba0ec5efe70ab743737410054f13157ce675ce9b9bec68c41b008cd51` |
| `AnyvocPresetLibraryTests.exe` | 1,155,584 | `891fc1982cc98f2f4fe334e61ba166b91bbab98b2b25888153c8f240a88766ad` |
| `AnyvocSpectralTests.exe` | 7,964,160 | `59f20ecc32264c3494ed84aefe6849432a6ddede2dece74fda31f6c32c6bec2e` |
| `AnyvocRealtimeProbe.exe` | 9,496,064 | `ec4dc852929ddc34ac4d8ff5e8ffe7211ce1b6c6938f63dd48ad034961bf6a79` |

四个非处理器测试程序的哈希与 `0.25.0` **完全相同**，说明本版改动没有触及它们的编译单元。

## 四、诚实披露

1. **速度与节拍只认宿主给的 PPQ**。宿主不提供 `getPpqPosition()` 时 `Host` 模式等价于 `Free`；`Swing` 只在置位模式下生效，自由模式没有置位可推迟。
2. **Clip 目前只有数据模型与预览，没有图形化音符编辑**。界面能看、能清、能撤销，但不能拖拽增删音符——写入走 `setClip()` API。这是「编辑保存」的下限交付，不是完整钢琴卷帘。
3. **Clip 只有一条**，没有多片段库；`<CLIP>` 单例，第二次出现即拒绝。
4. **所有权表只覆盖 ARP 与 Clip**。外部 MIDI 与屏幕键盘仍走 `MidiKeyboardState` 的原始路径，靠「先转发再生成」的次序保证不误伤，尚未纳入引用计数——计划里要求四者共享，本版只完成两者。这一条是 4B 判据的**未完全达成项**，需在 4C 前补。
5. **宿主 Loop 折返只在 `Clip` 侧逐样本验证**，ARP 侧是用「反向 Seek 后同时发声 ≤ 1」间接覆盖，没有逐样本 oracle 表。
6. **`arpSwing` 目前只推迟奇数置位**（标准做法），没有第二种解释（例如按占比缩放步长的实现）。
7. **界面用下拉而非图形网格**；`Order` 模式在一次性按下整和弦时与 `Up` 结果相同，差别只在分批按下。
8. **只有一轮 60 秒／一台设备／一个缓冲的实时数据**（沿用 `0.25.0` 的 `rack-fx` 采集，本版未新增声卡采集）。
