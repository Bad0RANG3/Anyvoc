# 冻结的 SFZ 子集（0.23.5 起；`ampeg_*` 自 0.24.0 起逐区域生效）

Anyvoc 的 SFZ 读取器是**有意收窄**的：它只认下面这份清单，清单之外的 opcode 一律忽略并给出一次警告，而不是猜。这份文件冻结读取器的口径，`Tests/SfzTests.cpp` 的 `testDocumentedOpcodeListMatchesTheReader` 会逐条比对本文与 `SfzParser::supportedOpcodes()` / `supportedHeaders()` / `declaredUnsupportedOpcodes()`，所以本文不会和代码漂移。

清单以外的名字也不是错误：外来音色库通常带几十个 Anyvoc 不实现的 opcode，直接拒绝会让这些库完全不可用。选择是「加载并告知丢了什么」，绝不静默。

## 一、认识的 header（4 个）

| header | 作用 |
| --- | --- |
| `<control>` | 只有 `default_path` 在这里生效，是全文件的相对路径根 |
| `<global>` | 所有 region 继承的默认值 |
| `<group>` | 介于 global 与 region 之间的一层默认值 |
| `<region>` | 一个键/力度区 |

继承顺序是 `control` → `global` → `group` → `region`，后写的覆盖先写的。没有 header 就直接写 `sample=` 也能用：每个新的 `sample=` 开一个隐式 region，和 SFZ v1 的习惯一致。

## 二、认识的 opcode（22 个）

### 采样与路径

| opcode | 取值 | 说明 |
| --- | --- | --- |
| `sample` | 相对或绝对路径 | 必填。相对路径先按 `default_path`、再按 SFZ 文件所在目录解析 |
| `default_path` | 相对目录 | 只能在 `<control>` 里给 |

### 键与力度

| opcode | 取值 | 说明 |
| --- | --- | --- |
| `lokey` / `hikey` | 0–127 或音名 | 键区下/上界，缺省 0 / 127 |
| `key` | 0–127 或音名 | 同时设定 `lokey` 与 `hikey` |
| `lovel` / `hivel` | 0–127 | 力度层下/上界，缺省 0 / 127 |
| `vel` | 0–127 | 同时设定 `lovel` 与 `hivel` |

音名支持 MIDI 数字与 `C2` / `A#3` / `Bb-1` 两种写法，八度按「中央 C = C3 = 60」换算。

### 音高与增益

| opcode | 取值 | 说明 |
| --- | --- | --- |
| `pitch_keycenter` / `keycenter` | 0–127 或音名 | 该区在哪个键上按原速播放，缺省 60 |
| `tune` | 音分 | 叠加到 keycenter 之上 |
| `tune_up` | 音分 | 同上，正方向 |
| `tune_down` | 音分 | 同上，负方向 |
| `volume` | −96…24 dB | 转成线性增益 |
| `pan` | −100…100 | 除以 100 得到 −1…1，叠加到振荡器 pan |

`tune` / `tune_up` / `tune_down` 是累加的，三者都给就相加。

### 循环

| opcode | 取值 | 说明 |
| --- | --- | --- |
| `loop_mode` | `no_loop` / `one_shot` / `loop_continuous` / `loop_sustain` | 只有后两个开循环；其它值是错误 |
| `loop_start` | 采样帧 | 循环起点，必须在样本内 |
| `loop_end` | 采样帧 | 循环终点，必须大于 `loop_start` |

### 音量包络

| opcode | 取值 | 说明 |
| --- | --- | --- |
| `ampeg_attack` | 0.0005–20 s | 该 zone 自己的放大包络起音（0.24.0 起逐区域生效） |
| `ampeg_decay` | 0.001–20 s | 衰减 |
| `ampeg_sustain` | 0–100 | 除以 100 得到 0–1 |
| `ampeg_release` | 0.002–30 s | 释放 |

`ampeg_*` 在同一个键上重叠时按「文件里靠前的 region 优先」决定谁生效，与 SFZ 的分层直觉一致。

**逐区域生效（0.24.0 起）**：region 只要在文件里真正写过任意一个 `ampeg_*`，该区域就会用自己的 ADSR 包络，而不是跟随 SYNTH 页的全局 AMP ENVELOPE。声部为每个振荡器各持一组独立的三组 `Envelope` 与 `EnvelopeRates`，参数在 note-on 时按当前 BPM 现算，因此每个同时发声的 zone 互不牵连。**没有写过 `ampeg_*` 的区域仍走全局包络**——这一条由 `SampleZone::hasAmpEnvelope` / `SfzRegion::hasAmpEnvelope` 标记保证（不是靠四个默认值猜），所以 0.23.5 及更早的渲染逐字节不变。守护用例：`SFZ region amp envelope applies per region`（`Tests/ProcessorTests.cpp`）。

## 三、显式忽略的 opcode（30 个）

下面这些名字读取器**认识但不实现**，遇到时忽略并记一条警告。它们出现在清单里是为了让「我知道你写了，但我没做」这件事有据可查，而不是被当成拼写错误。

```
sample_quality  ampeg_curve   ampeg_veltrack  ampeg_hold   ampeg_delay
fil_type        cutoff        resonance       loop_crossfade  seq_length
seq_position    group         off_by          off_mode     trigger
sw_last         sw_label      lfo01_freq      eg01_attack  pitcheg_attack
amp_veltrack    effect1       effect2         output       gain
width           position      start           end          offset
```

其中最容易被误以为「应该能用」的几个，理由写清楚：

- `cutoff` / `resonance` / `fil_type`：Anyvoc 的双滤波器是每个振荡器共用的，SFZ 的 per-region 滤波无法映射到现有多采样区域结构上，硬套会让不同 region 抢同一个滤波器。
- `loop_crossfade`：Anyvoc 用的是固定 5 ms 的循环点交叉淡化，SFZ 的 per-region 交叉淡化长度尚未实现。
- `offset` / `start` / `end`：区域起止裁剪未实现，样本会从头播放到尾部或循环点。
- `gain` / `width` / `position` / `output`：按 region 的输出路由（SFZ 的 `output` 通道路由）不在本引擎的总线模型内。

清单之外的任何名字同样忽略，只是警告文本不同（`"Ignored opcode <x>."`），所以一个带 `<effect>` 之类未知 header 的库也能加载。

## 四、硬性拒绝规则

下面这些情况**整份 SFZ 被拒绝**，`SfzInstrument::error` 给出原因，绝不「尽力加载一半」：

| 情况 | 拒绝原因文本（片段） |
| --- | --- |
| 文件不存在 / 超过 2 MB | `does not exist` / `larger than` |
| 没有任何 region | `no region` |
| region 超过 512 个 | `512` |
| region 没有 `sample` | `no sample was given` |
| 路径含 `..`、盘符或绝对根 | `not a relative path` |
| `default_path` 自身不安全 | `not a relative path` |
| 解析后的路径逃出 SFZ 所在目录 | `outside` |
| 样本文件不存在 | `does not exist` |
| 样本读不出音频 | `read as audio` |
| 样本长度不在 2 帧…20 秒 | `between 2 frames and 20 seconds` |
| 声道数不在 1–2 | `one or two channels` |
| 采样率不在 8–192 kHz | `sample rate` |
| `lokey > hikey` / `lovel > hivel` | `lower` / `higher` |
| `loop_end <= loop_start` 或越界 | `loop` |
| `loop_mode` 值不认识 | `loop_mode` |
| 数值越界（`pan`、`volume`、`ampeg_*`） | 各字段自己的范围文本 |

**路径安全是硬性的**：`../escape.wav`、`C:\Windows\win.wav`、`/etc/passwd`、`back\..\down.wav` 全部被拒。判定分两步——先拒绝一切含 `..`、盘符或以 `/` `\` 开头的相对路径，再把解析后的绝对路径规范化并确认它仍在 SFZ 文件所在目录之下。这一步在**读取任何音频之前**完成，所以一个恶意 SFZ 不会让引擎去打开系统文件。

## 五、尚未支持但计划中的

- 区域级滤波（`cutoff` / `resonance` / `fil_type`）
- 区域级输出路由与 `gain`
- `loop_crossfade` 长度
- `offset` / `start` / `end` 裁剪
- `sw_last` / `sw_label` 键切换与 `seq_*` 轮替
- `ampeg_hold` / `ampeg_delay` / `ampeg_curve` / `ampeg_veltrack`

这些都在忽略清单里，写进 SFZ 不会报错，但也不会生效。要判断某个库能不能用，看 `ImportReport::message` 与 `SfzInstrument::warnings`——它们会逐条列出被忽略的名字。
