# Anyvoc 0.26.0 验证报告（Stage 4C：完整 MPE）

记录日期：2026-12-01。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 4C（`0.26.0`）**：接入 **MPE（MIDI Polyphonic Expression）** 的 Zone 划分、**每音符弯音范围 12／24／48／96 半音（默认 ±48）**、三个**每音符表达维度**（Per-Note Pitch Bend、Slide／CC 74、Pressure／Channel Aftertouch）进入调制矩阵，并在关闭 MPE 时把一切还原成普通 MIDI 1.0。参数从 **1,375 扩到 1,379**、状态 schema 从 **20 升到 21**、调制源从 **25 扩到 28**，而前 1,375 个宿主参数、四份核心演示与 27 份缓存 fixture 的**逐字节浮点音频零漂移**。

合同文本在 [MPE.md](MPE.md)：那是本版唯一权威的行为与限制说明，本报告只记录**证据**。

## 一、核心改动范围

1. **4C-1. MPE 数据模型（新文件 [MpeExpression.h](../Source/MpeExpression.h)，纯头文件）**
   - `mpeMaximumMemberChannels = 15`、`mpeLowerMasterChannel = 1`、`mpeUpperMasterChannel = 16`、`mpeBendRangeCount = 4`、`mpeDefaultBendRange = 2`。
   - `mpeBendRangeSemitones (choice)`：`0→12`、`1→24`、`3→96`，其余（含默认 2）`→48`；`mpeBendRangeIndex (semitones)` 为反向映射。
   - `struct MpeZones { int lowerMembers; int upperMembers; }` + `enabled()`／`isValid()`／`isLowerMember()`（`2 … 1+lowerMembers`）／`isUpperMember()`（`16-upperMembers … 15`）／`isMember()`／`memberCount()`；`sanitiseMpeZones()` 各自夹到 `0…15`，和超过 15 时把 upper 压到 `15-lower`。
   - `struct MpeNoteExpression { float bend; float slide; float pressure; }` 与 `sanitiseMpeExpression()`。
   - `mpeBendFromFourteenBit (int)` = `clamp((value-8192)/8191, -1, 1)`；`mpeUnitFromSevenBit (int)` = `clamp(value,0,127)/127`。**无分配、无时钟，可原地调用**。

2. **4C-2. 调制源扩展（[ModulationRoute.h](../Source/ModulationRoute.h)）**
   - `modulationSourceCount` 从 **25 扩到 28**，新增 `mpeBendSource = 25`、`mpeSlideSource = 26`、`mpePressureSource = 27`，**追加在末尾**，旧工程 `routes` 的 `source` id 一个都没动。
   - `isNaturalBipolarSource()` 改为 `lfoIndexForSource (source) >= 0 || source == mpeBendSource`。Bend 的静息值是 0，必须算双极，否则全部弯音会被折叠到一半行程。

3. **4C-3. 引擎接线（[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - `Voice` 新增 `MpeNoteExpression expression`。`initialiseVoice()` 的 `v = Voice {}` 就是抢音归零的**全部机制**——新音符按下时 `bend／slide／pressure` 必为 0。
   - 新增 `float voiceBendSemitones (const Voice&) const`：`mpeEnabled` 为假时**恒返回 `0.0f`**（精确加零，音高逐字节不变）；为真时返回 `expression.bend × mpeBendRangeSemitones (mpeBendRange)`。
   - 新增 `Voice* memberVoice (int channel)`：在正在发声的声部里按 0-based 通道取音。
   - `midi()` 的 `0xE0`／`0xD0`／CC 74 三条分支改为**只对 member 通道**写 `expression`，其余通道沿用 `pitchbend[channel]`／`modwheel[channel]`。`0xD0`（Channel Aftertouch）是本版**新增的分支**——0.25.5 及更早完全没有 aftertouch。
   - `pitchScale` 指数加 `voiceBendSemitones (v)`；频谱声源的 `semitones` 同样叠加（频谱重合成不读 `pitchScale`，漏掉这处会让频谱模式听不出弯音）。
   - `synthSample()` 逐声部写 `sources[mpeBendSource] = v.expression.bend` 等三行；**直接读、不平滑**，弯到哪下一个样本就是哪。
   - `sanitiseSettings()` 夹取 `mpeZones` 与 `mpeBendRange`。

4. **4C-4. 四个尾部参数（[PluginProcessor.cpp](../Source/PluginProcessor.cpp) `makeParameters()` 尾部）**
   - `mpeEnabled`（`AudioParameterBool`，默认 false）、`mpeBendRange`（`AudioParameterChoice` `{"12 semitones","24 semitones","48 semitones","96 semitones"}`，默认 2 = 48）、`mpeLowerMembers`（Int `0…15`，默认 7）、`mpeUpperMembers`（Int `0…15`，默认 0），全部 version hint **21**。
   - 新增 `isMpeParameter()`，接入 `restoreState` 的缺省回填链（`version < 21 && isMpeParameter (...)`）与 `readSettings()` 的夹取。
   - `createState()` 的 `schemaVersion` 20→21；`restoreState()` 的接受上界 `20`→`21`。
   - **教训（沿用 4B）**：新参数必须追加在 `makeParameters()` **尾部**；插进 legacy 前缀会让冻结前缀测试失败。

5. **4C-5. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - 新增 `class MpePanel`（`setComponentID("mpePanel")`），在 SYNTH 页用 `MPE` 按钮打开（`mpeButton.setComponentID("openMpe")`），覆盖层 `{24, 117, 1076, 461}`。
   - 面板主体是 **16 格通道条**：lower member 填充 mint、upper member 填充 blue、master 通道 1 与 16 用 orange 加粗描边，下方两行 zone 文案。控件为 `MPE` 开关、`BEND RANGE` 下拉、`LOWER`／`UPPER` 两枚整数旋钮；MPE 关闭时三者置灰。
   - 源面板（`ModulationSourcePalette`）扩到 28 枚 chip：新增 `MPE BEND`（蓝点）、`MPE SLIDE`（橙点）、`MPE PRESSURE`（橙点），标题改为 `PERFORMANCE  /  MPE EXPRESSION`，计数文案追加 `/  3 MPE`。
   - 所有调制源选择器（`ModulationSourceChoice` 与矩阵页的源选择）从硬编码 25 项改为 `anyvoc::modulationSourceCount` 项；`modulationSourceName`／`modulationSourceColour` 补三项。
   - SYNTH 页右下角新增 `MPE ON`／`MPE OFF` 角标，直接反映 `mpeEnabled`。

## 二、G1–G7 验收

| 判据 | 结果 | 证据 |
| --- | --- | --- |
| G1 功能完整 | 通过 | Zone 划分、四档弯音范围、三表达维度、抢音清理、关闭 MPE 全兼容；`Processor validation: 159 cases` 覆盖 |
| G2 音频质量 | 通过 | 四份核心演示与 27 份缓存 fixture 逐字节零漂移（第三节） |
| G3 演示一致性 | 通过 | `Legacy 3140A289`／`Motion 29A826A0`／`Chaos 4885D2A3`／`Macro 1D5E9AA5`，与冻结 `0.20.4` 完全相同 |
| G4 无爆音 | 通过 | 全部渲染测试带 `peak <= 1.001` 边界断言；per-note 表达不平滑，不存在超调 |
| G5 状态兼容 | 通过 | 前 1,375 个参数的位置与 version hint 未动；schema 21 向后读 20…1；旧工程无 `mpe*` 参数即全部取默认（MPE 关闭） |
| G6 实时安全 | 通过 | `MpeExpression.h` 纯头文件、无分配；`midi()` 只写一个 float 结构体成员 |
| G7 文档同步 | 通过 | 新增 [MPE.md](MPE.md)；本报告与 [TESTING.md](TESTING.md)／[STATUS.md](STATUS.md) 同步 |

### 本版专项

| 验收项 | 结果 | 证据 |
| --- | --- | --- |
| 三 member 通道和弦逐样本零串音 | 通过 | `MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility`：给**未发声**的 member 通道送满程弯音，音频与参照 `audioDifference == 0.0` |
| 弯音确实生效（非死代码） | 通过 | 同一用例：把满程弯音改送到**正在发声**的 member 通道，`audioDifference > 0.01` |
| 弯音范围 12/24/48/96 | 通过 | 同一用例：0.5 行程分别得到 **6／12／24／48** 半音，容差 2% |
| Pressure 进入矩阵 | 通过 | `routes[0] = { mpePressureSource, 6, 1.0f }`（→ Level）后 `rms` 超过静音 1.05 倍 |
| Slide 进入矩阵 | 通过 | `routes[0] = { mpeSlideSource, 6, 1.0f }` 同上 |
| 非 member 通道零影响 | 通过 | ch 10 上送 pressure 与 CC 74，`audioDifference == 0.0` |
| 复用声部无旧值残留 | 通过 | 弯满程 → 松键 → 同通道重按，音频与全新引擎逐样本相等 |
| 关闭 MPE 的弯音仍按 MIDI 1.0 | 通过 | 同一用例：`mpeEnabled = false` 时 ch 2 的 `0xE0` 仍把音高抬到基准的 `1.08…1.3` 倍 |
| 关闭 MPE 后 pressure/CC74 零影响 | 通过 | 同一用例：`audioDifference == 0.0` |
| zone 之外的通道与 MPE 无关 | 通过 | 同一段 MIDI 在 MPE 开／关两套设置下渲染 ch 10，两份音频**逐字节相等** |
| Zone 边界 | 通过 | `{4,0}`：5 是 member、6 与 1 不是；`{0,3}`：15 与 13 是 member、**16 不是**（upper master）、12 不是；`sanitiseMpeZones({12,12}).memberCount() == 15` |
| 参数往返 | 通过 | `MPE zones state, migration and clamping`：四参数写入 → `save()` → 新实例 → `expectParameters` 全等 |
| schema-20 迁移 | 通过 | 同一用例：删掉全部 `mpe*` 子节点并把 `schemaVersion` 降为 20，读回后四参数**均为默认值**（不是 0） |
| 未来 schema 拒绝 | 通过 | 同一用例：`schemaVersion = 22` 时 `save()` 与读回前逐字节相同 |
| 面板开关与换页 | 通过 | `MPE editor panel and per-note bend`：`openMpe` 打开、`DONE` 关闭、换到 FILTER 页不残留；`mpeBendRangeChoice` 4 项且选中索引 2 |
| 关闭 MPE 时面板置灰 | 通过 | 同一用例：三个控件父组件 `isEnabled()` 为假；`beginUserEdit` 打开后恢复 |
| 弯音端到端实测 | 通过 | 同一用例：MPE 关 → 纯音落在 `285…305 Hz`；MPE 开 → 高于 `2000 Hz`（48 半音 = 7,680 Hz） |
| 多分块与多采样率 | 通过 | 既有 128／256／511 分块一致性用例全部保持全绿（`ctest` 六套件 281 组 0 失败） |

## 三、正式构建产物身份

| 文件 | 字节 | SHA-256 |
| --- | --- | --- |
| `Anyvoc.exe`（Standalone） | 9,424,384 | `d809468dacc535e71f799b3648be4d19b7a5e5d3972273959c088f97c7cc903d` |
| `Anyvoc.vst3` | 9,954,816 | `29866a8a4a8f413dcaaf0bb0dcd88cdbc4731b40b44fc57b4bd54ec329fc96c8` |
| `AnyvocProcessorTests.exe` | 10,981,376 | `52b50c80b5f2ce14f571e3a8e6c2f04a460d57040258c19758ed0116e6aa684f` |
| `AnyvocEngineTests.exe` | 8,940,032 | `5557c7bb125c50957ebabedacf61891d1b1ba606d6be0e9f6f1b8f2f09b399fe` |
| `AnyvocWavetableTests.exe` | 8,040,448 | `6fb735ca9a46ae69386865f1d7a1e7fad0b38f5dfd07ddb6ccc96836b22b469e` |
| `AnyvocSfzTests.exe` | 7,956,480 | `a4db2648e65bc4ce774c08b89e87fe82ed128b34d0ef6cbc59bb895b31835bcd` |
| `AnyvocPresetLibraryTests.exe` | 1,155,584 | `42e7a391d76b202cb1eed07659a50cebcc95a675575a37e63842f1b2b69c44ad` |
| `AnyvocSpectralTests.exe` | 7,964,160 | `8800c379a8aa4dbfc40692a3c7a4a247400e763f19b9a67a28af0b7628251134` |
| `AnyvocRealtimeProbe.exe` | 9,545,216 | `db49809fbe8edb6784316fe579554cdb23cdb0a4921930e02000b7239f9978f7` |

发行包由 `powershell -File scripts/package.ps1`（`dist/Anyvoc-0.26.0-Windows` 与 `-Windows-x64.zip`）与 `python scripts/package-source.py`（`-Source.zip`）生成，再由 `python scripts/verify-release.py` 校验。**两份 ZIP 的字节数与 SHA-256 不写在这里**：它们随包内文档改动而变，任何一处文档修订都会让写死的数字立刻失真。权威结果只取包外的 `dist/Anyvoc-0.26.0-PackageVerification.json`（`archives` 两项的 `bytes`／`sha256`／`entries`）。

该次校验的结论：两份 ZIP 的 CRC、路径安全与唯一性、逐文件与输入一致、精确文件集合全部 PASS；`windows_folder_exact_file_set`、`windows_folder_every_file_matches_inputs`、`current_docs_match` 均为 `true`；包内 `Anyvoc.exe`／`Anyvoc.vst3` 的文件版本与 `CMakeLists.txt` 同为 `0.26.0` 且与当前构建逐字节相同。本报告**不证明**构建、DSP、宿主或性能测试通过。

## 四、诚实披露

1. **MPE 证据全部来自合成 MIDI**。本版没有物理 MPE 控制器，也没有在 DAW 里做手感验收。三段和弦的逐样本比对与弯音实测都跑在 `Tests/EngineTests.cpp`／`Tests/ProcessorTests.cpp` 构造的 `MidiBuffer` 上。计划里要求的「真实硬件／虚拟控制器实测」是**未达成项**，留待有设备的一轮。
2. **主通道弯音范围不可配**。要求里的「主通道」在实现中等同于既有全局 `0xE0` 的 ±2 半音，没有单独的 master 范围参数。
3. **没有 MPE 配置文件的导入导出**。Zone 与弯音范围是普通工程参数，跟着 `.anyvoc` 走。
4. **Pressure 只认 Channel Aftertouch**，不把 poly aftertouch 折算成 MPE pressure；**Slide 只认 CC 74**，没有可选的替代映射。
5. **参数选择器没有加 MPE 三源**。`modSources`（10 项）与 `extendedSources`（16 项）保持原样，因为扩张会重解释旧工程的自动化曲线（`old->getNumSteps() == 10 && old->getVersionHint() < 10` 的冻结断言会失败）。MPE 三源通过 `setModulationSource (route, 25|26|27)` 经 Extra 银行生效，界面侧的选择器已列全 28 项。
6. **三种表达没有独立面板**。`MpePanel` 只画通道条与三条路由名，实际连线仍要在 MOD 页的矩阵里做。
7. **Zone 计数不能重叠**：`lowerMembers + upperMembers ≤ 15`；想要更宽的上区必须先把下区缩小。
8. **MPE 不改变声部数与抢音策略**，voice count 仍是 16，抢音规则与关闭 MPE 时完全一致。
9. **只有一轮 60 秒／一台设备／一个缓冲的实时数据**（沿用 `0.25.0` 的 `rack-fx` 采集，本版未新增声卡采集）。
10. **弯音无曲线参数**，每音符弯音是常量斜率，不参与调制平滑。

## 五、云端 CI

head `43175e057d67` 的 [运行 `46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`（20 分 55 秒）：干净 Windows runner 上完成 Release 构建与六套 CTest **281 组**（83／159／12／8／6／13）+ 20／12／7／27 项无设备自检。明细、步骤耗时、附件成员哈希与边界说明见 [GITHUB-CI-0.26.0.md](GITHUB-CI-0.26.0.md)。云端**不跑** pluginval、预览图、演示 WAV 比对与声卡采集，因此本报告第三节的本机产物身份与之无关。
