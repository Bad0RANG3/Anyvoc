# MPE：MPE Zone、每音符表达与 MIDI 1.0 兼容约定

本页定义 `0.26.0` 起的 **MPE（MIDI Polyphonic Expression）** 行为：Zone 如何划分、每音符的三个表达维度如何进入调制矩阵、抢音与复用声部时表达值如何清理，以及关闭 MPE 时必须还原成什么。实际交付和验证状态以对应版本记录为准。

这三件事合起来保证一句话：**每个按下的音符自带一套弯音／滑音／压力，互不串音；关掉 MPE，同一个工程和同一段 MIDI 与 0.25.5 逐字节相同。**

## 1. Zone 是怎么划的

MPE 的通道 1 与 16 是 **Master Channel**（zone 的归属），2–15 是 **Member Channel**（每个按下的音符独占一条）。

| 参数 | 含义 | 范围 | 默认 |
|---|---|---|---|
| `mpeEnabled` | 总开关 | Bool | **false** |
| `mpeBendRange` | 每音符弯音范围（Choice） | `12`／`24`／`48`／`96` 半音 | **48**（索引 2） |
| `mpeLowerMembers` | Lower Zone 的 Member 数 | `0…15` | **7** |
| `mpeUpperMembers` | Upper Zone 的 Member 数 | `0…15` | **0** |

- Lower Zone 的 member 是 `2 … 1 + mpeLowerMembers`；Upper Zone 的 member 是 `16 - mpeUpperMembers … 15`。**两个范围永不重叠**，因为 `sanitiseMpeZones` 把两个计数各自夹到 `0…15`，和在超过 15 时把 upper 压到 `15 - lower`。
- `MpeZones::isMember()` 说的是**从 1 数起的 MIDI 通道号**（1…16），而引擎内部声部的 `channel` 是**从 0 数起的**（`data[0] & 15`）。两者差一，见第 6 节第一条教训。
- 默认 `7 + 0`：Lower Zone 用 2–8 这七条 member，Upper Zone 关闭。这是最常见的「一条 MPE 键盘」布置，也让默认工程不占用上区通道。

## 2. 三个表达维度

| 维度 | MIDI 消息 | 值域 | 双极 | 调制源 id |
|---|---|---|---|---|
| Per-Note Pitch Bend | `0xE0`（14-bit） | `-1 … +1` | **是**（中心 0 = 不弯） | `25`（`mpeBendSource`） |
| Slide | `0xB0` 控制器 **74** | `0 … 1` | 否 | `26`（`mpeSlideSource`） |
| Pressure | `0xD0` Channel Aftertouch（7-bit） | `0 … 1` | 否 | `27`（`mpePressureSource`） |

- **只有 member 通道**上的这三条消息才写进 `Voice::expression`；master 通道与 zone 之外的通道照旧走全局路径。
- `modulationSourceCount` 从 25 扩到 **28**，三个新源**追加在末尾**，因此旧工程里 `routes` 的 `source` id 一个都没动。
- `isNaturalBipolarSource()` 现在返回 `lfoIndexForSource (source) >= 0 || source == mpeBendSource`。Bend 必须算双极：它的静息值是 0，写成单极会把全部弯音折叠到一半行程。
- 三个源在 `synthSample()` 里逐声部直接读 `v.expression.{bend,slide,pressure}`，因此**不需要平滑**——弯到哪，下一个样本就是哪。对比全局弯音走 15 ms 一阶平滑，需要约 75 ms 才到位。

## 3. 弯音范围怎么落到音高

`voiceBendSemitones()` 只在 `mpeEnabled` 为真时返回 `expression.bend × mpeBendRangeSemitones(mpeBendRange)`，否则**恒返回 `0.0f`**。这个 0 加进 `pitchScale` 的指数里是精确加零，所以关闭 MPE 时的音高与 0.25.5 逐字节相同。

它同时叠在两处：
1. `updateVoiceControl()` 的 `pitchScale = exp2 ((smoothBend[channel] + voiceBendSemitones (v) + mod[5] * 12) / 12)`。
2. 频谱声源的 `semitones` 计算——频谱重合成不读 `pitchScale`，只读 `semitones`，漏掉这处会让频谱模式听不出弯音。

`48` 半音 = 四个八度，是 MPE 规范的默认值；`12`／`24`／`96` 留给窄范围控制器或刻意夸张的用法。**范围是控制器侧的约定**：插件只负责按你给的数字换算，并不会和硬件商量。

## 4. 抢音与复用声部

`initialiseVoice()` 的头一行执行 `v = Voice {}`，`MpeNoteExpression expression` 是 `Voice` 的成员，因此**抢来或复用的声部在按下瞬间表达值一定归零**。这不是额外加的清理分支，而是「声部 = 一次按键」这条既有合同的自然结果。

因此不存在「上一轮那位演奏者的弯音残留在新音符上」这种可能：新音符按下时 `bend = slide = pressure = 0`，除非控制器在按下之后立刻又发了新值。

`releaseVoice()` **不清** `expression`：松键后的 Release 尾巴仍用按下时的弯音，这是有意的——用弯音做的滑音不该在松键瞬间跳回去。尾部结束、声部回到空闲，下一次抢用时才归零。

## 5. 关闭 MPE 时必须是普通 MIDI 1.0

关闭后：

- `0xE0` 回到全局 `pitchbend[channel]`，走 15 ms 平滑与既有 ±2 半音换算；
- `0xD0` **被完全忽略**（0.25.5 及更早就没有 aftertouch 分支）；
- CC 74 回到既有的「不认」状态，CC 1 仍是 Mod Wheel。

`0xD0` 与 CC 74 在关闭时是**真正的零影响**：不是「值很小」，而是逐样本 `audioDifference == 0.0`。引擎测试用同一段 MIDI 在 MPE 开／关两种设置下渲染 zone 之外的通道（ch 10），要求两份音频**逐字节相等**。

## 6. 踩过的两个坑

1. **通道号差一（真实缺陷，0.26.0 内修）**。`midi()` 里的 `channel` 来自 `data[0] & 15`，是 0-based 的内部声部通道；`MpeZones::isMember()` 收的是 1…16 的 MIDI 通道号。第一版直接 `isMember (channel)`，于是 ch2 被当成 ch3、ch16 被当成 ch1 之外——**所有 member 通道都被判成普通通道，MPE 表达完全失效**，而且没有报警：声音照常，只是弯音全走了全局路径。现在用一个 `memberChannel` 布尔统一换算 `channel + 1`，三处分支（`0xE0`／`0xD0`／CC 74）共用。
2. **函数名与事实不符**。`isUpperMember` 的上界是 `15`，**通道 16 是 upper master，不是 member**。写测试时先断言「3 个 upper member 包含通道 16」会失败；正确的是 `13／14／15`。

## 7. 已知限制

1. **没有 MPE 配置文件的导入导出**。Zone 与弯音范围是工程参数，跟着 `.anyvoc` 走；不存在「读一份 MPE 控制器描述」的路径。
2. **真实控制器未实测**。本版的 MPE 证据全部来自合成 MIDI（`Tests/EngineTests.cpp` 的三段和弦逐样本比对与 `Tests/ProcessorTests.cpp` 的弯音实测）。物理 MPE 键盘与 DAW 中的手感验收记在待补项里。
3. **主通道弯音范围不可配**。要求里的「主通道弯音范围」在实现中等同于全局 `0xE0` 的既有 ±2 半音，没有单独的 master 范围参数。
4. **Slide 只有 CC 74**。没有实现 MPE 规范里可选的 CC 74 之外的滑音映射。
5. **Pressure 只有 Channel Aftertouch**。不做 poly aftertouch 到 MPE pressure 的折算。
6. **Zone 计数不能重叠**。`lowerMembers + upperMembers ≤ 15`；想要「上区更宽」，必须先把下区缩小。
7. **弯音是每音符常量**，不参与调制平滑，也没有「弯音曲线」参数。
8. **MPE 不改变声部数与抢音策略**。voice count 仍是 16，抢音规则与关闭 MPE 时完全一致；MPE 只决定表达值写去哪。
9. **三种表达只在矩阵里可见**，没有为它们单独做 UI 面板（面板只画通道条与三个路由名）。

## 8. 相关文件

- [MpeExpression.h](../Source/MpeExpression.h)：`MpeZones`／`MpeNoteExpression`／`sanitiseMpeZones`／`mpeBendFromFourteenBit`／`mpeUnitFromSevenBit`，纯头文件，无分配、无时钟。
- [ModulationRoute.h](../Source/ModulationRoute.h)：三个新源常量与 `isNaturalBipolarSource`。
- [SynthEngine.cpp](../Source/SynthEngine.cpp)：`midi()` 的三条分支、`voiceBendSemitones()`、`memberVoice()`、`sources[mpe*Source]` 接线。
- [PluginProcessor.cpp](../Source/PluginProcessor.cpp)：四个参数、`isMpeParameter`、`readSettings` 夹取。
- [PluginEditor.cpp](../Source/PluginEditor.cpp)：`MpePanel`、源面板三个 chip、`modulationSourceName`／`Colour`。
