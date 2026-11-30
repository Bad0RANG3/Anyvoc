# 效果机架与信号总线（0.25.0 合同）

本文件冻结 Anyvoc **可重排效果机架**与 **Main／Bus 1／Bus 2 三总线**的算法、参数、状态格式与**已知限制**。它是 `0.25.0`（Stage 4A）的合同文本：任何一条被改动，都必须同时改动 `Tests/EngineTests.cpp` 与 `Tests/ProcessorTests.cpp` 里对应的守护用例，否则 CTest 会失败。

守护用例：

| 用例 | 位置 | 守的是什么 |
| --- | --- | --- |
| `FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder` | `Tests/EngineTests.cpp` | 槽位顺序真的改变声音、空槽真的是旁通、EQ／压缩／Phaser 各自生效、实时重排无阶跃 |
| `Rack order, slot bypass, signal buses and declared latency` | `Tests/ProcessorTests.cpp` | 槽位顺序、单槽位旁通、总线路由与电平、串并联、延迟上报 0 |
| `Rack order, new stages and bus map roundtrip with instance isolation` | `Tests/ProcessorTests.cpp` | 拖拽排序 → 撤销 → 保存 `.anyvoc` → 重开；双实例互不串扰；schema 19 |
| `Reported tail describes the rack that is actually built` | `Tests/ProcessorTests.cpp` | `getTailLengthSeconds()` 只看当前链里真正会响的效果 |
| `The FX page exposes the new stages and the bus map` | `Tests/ProcessorTests.cpp` | 面板打开／关闭、空槽灰化、总线选择器读回 |

---

## 一、为什么要机架

`0.24.0` 及更早的 FX 是**写死的固定串联**：Drive 在 `synthSample` 里逐样本做、Chorus→Delay→Reverb 在 `renderRange` 里按硬编码顺序调用。这个顺序无法改变，也无法旁通单个效果，更无法把某个声源送到另一条处理链上。

`0.25.0` 把它改成**八个槽位的机架**：每个槽位持有一个效果类型（或为空），按槽位序号 1→8 依次处理。默认情况下槽位 1–4 分别是 Drive／Chorus／Delay／Reverb，因此**旧工程与新实例开箱就是历史顺序**（第四节）。

槽位类型：

| 值 | 类型 | 参数前缀 | 算法 |
| --- | --- | --- | --- |
| −1 | 空 | — | 完全跳过，不读任何参数 |
| 0 | Drive | `drive` | `tanh(x · g) · c`，`g = 1 + 9·d`、`c = 1 / (1 + 2·d)` |
| 1 | Chorus | `chorusMix` | `juce::dsp::Chorus<float>`，rate 0.32 Hz／depth 0.32／centre delay 12 ms／feedback 0.08，mix = `chorusMix · 0.65` |
| 2 | Delay | `delayMix`／`delayTime`／`delayFeedback` | 环形缓冲 + `tanh` 反馈 + 0.35 一阶低通，**左右交叉**写回 |
| 3 | Reverb | `reverbMix`／`reverbSize` | `juce::Reverb`，room `reverbSize`、damping 0.5、width 1.0、wet `reverb · 0.38`、dry `0.5 − reverb · 0.09` |
| 4 | EQ | `eqLow`／`eqMid`／`eqHigh`／`eqMidFreq` | 低架 120 Hz、中峰 `eqMidFreq`、高架 6500 Hz，Q = 0.9，双声道 DF-II 转置 |
| 5 | Compressor | `compThreshold`／`compRatio`／`compAttack`／`compRelease`／`compMakeup` | 立体声联动检测 + dB 域软膝（无膝）压缩 |
| 6 | Phaser | `phaserRate`／`phaserDepth`／`phaserCentre`／`phaserFeedback`／`phaserStages` | 一阶级联全通 + 反馈，输出 `0.5·(dry + wet)` |

一个类型**可以出现在多个槽位**：想串两个 Drive 就把两个槽都设成 Drive。类型值就是保存形式，**新效果只能追加到枚举末尾，不能插到中间**（否则旧工程里存下的整数会被解释成别的效果）。

---

## 二、逐级算法的实现约定

### 1. `RackBiquad`（EQ 的每一段）

RBJ cookbook 系数，Q = 0.9：`setLowShelf(gainDb, 120 Hz)`、`setMidPeak(gainDb, eqMidFreq)`、`setHighShelf(gainDb, 6500 Hz)`。

**`|gainDb| < 1e-4` 时整个滤波器塌成直通**（`b0 = 1`，其余系数与状态全 0）。这条不是为了省 CPU，而是为了**逐字节兼容**：0 dB 的 EQ 槽位必须一个比特都不改。

这和 Drive／Chorus／Reverb 的空闲路径是同一条原则：**「没让你做的事，一个浮点运算都不要做」**。

### 2. `RackCompressor`

- 检测器是立体声联动：`detector = max(|L|, |R|)`。
- 包络：`envelope += coeff · (detector − envelope)`，`coeff = 1 − exp(−1 / (time · sampleRate))`，起音与释放各一条。
- 增益：`reductionDb = db − (thresholdDb + (db − thresholdDb) / ratio)`，`gain = 10^((makeup − reductionDb) / 20)`。
- **`ratio <= 1.0001 && |makeup| < 1e-4` 时直接 return**。空闲压缩器不因浮点舍入给信号染色——这条与 EQ 的 0 dB 直通是同一个理由。

### 3. `RackPhaser`

`lfo = 0.5 + 0.5·sin(phase·2π)`、`hz = clamp(centre · 2^(depth·(2·lfo − 1)·2), 60, 0.45·sr)`，串 `phaserStages` 级一阶全通（`a = (t−1)/(t+1)`），反馈 `phaserFeedback` 夹在 0…0.9，输出 `0.5·(dry + wet)`。

**这是近似，不是经典 phaser 的陷波结构**：它给的是「相位旋转 + 半干半湿」的音色厚度，不是可数的移动陷波。写成合同是因为听感目标如此，而不是为了省实现；若将来改成级联陷波，必须同时改本节与守护用例。

---

## 三、八槽机架与实时重排

### 1. 两条链 + 5 ms 交叉淡化

`Impl` 持 `std::array<FxChain, 2> chains`、`activeChain`／`previousChain`、`appliedOrder`／`previousOrder`、`fxFadeRemaining`／`fxFadeLength`。

`updateRackLayout()`：

```cpp
if (target.fxSlots == appliedOrder) return;
previousOrder = appliedOrder;
appliedOrder  = target.fxSlots;
std::swap (activeChain, previousChain);
chains[activeChain].reset();          // 新链从干净状态起跑
fxFadeRemaining = fxFadeLength;       // 5 ms @ 当前采样率
```

`fxFadeLength = jmax(1, lround(sampleRate · 0.005))`，48 kHz 下 240 样本。

`renderRange` 在淡化窗口内把同一段**干信号**分别跑两条链，再按 `t = fxFadeRemaining / fxFadeLength` 线性混合：

```
out = outOfPreviousChain · t + outOfActiveChain · (1 − t)
```

**为什么是重新起跑而不是热切换状态**：延迟环、全通链与双二阶积分器的状态与新拓扑没有对应关系，硬搬过去只会得到无意义的瞬态。5 ms 的短暂衰减在任何素材上都听不出来，而状态错位会听出来。

**代价（诚实写明）**：淡化窗口内两条链各跑一遍，CPU 临时翻倍。8 个满载效果在 256 帧缓冲下仍只有约 0.56 ms 的均值（第五节），因此这个峰值不构成实时风险。

### 2. 交叉淡化必须能被测到

`FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder` 的第八段在 48,000 样本处实时把 `{Drive,Chorus,Delay,Reverb}` 换成 `{Delay,Reverb,Chorus,Drive}`，断言整段 `rms > 0.001` 且**相邻样本最大跳变 < 0.35**。没有交叉淡化时这个跳变会接近满幅。

---

## 四、向下兼容

这是整个 4A 里最容易做错、也最容易被忽略的一条。

1. **槽位默认值就是历史顺序**。`makeParameters()` 给槽位 1–8 的默认索引是 `{1, 2, 3, 4, 0, 0, 0, 0}`（`AudioParameterChoice` 的索引 1–4 恰好等于 `fxDrive = 0 … fxReverb = 3` 加一）。**不是**全 0——全 0 会让新实例和所有旧工程开箱就没有任何效果。
2. **Drive 的应用点从 `synthSample` 搬到了机架**。搬的时候把系数计算留在 `synthSample` 末尾（写进 `driveGainValue`／`driveCompensationValue`），只把「乘上去」这一步挪进 `processStage`。算术逐字不变：旧版 `left = tanh(left · driveGain) · driveCompensation`，新版同一句。
3. **每个声部的输出累加顺序没变**。旧版每个声部只向输出加一次合成值；新版仍然只加一次（总线贡献先合并到 `voiceBus[]`，再与 tail 一起累加）。**拆成两次独立累加会让四份演示与 27 份缓存回归在 1 ULP 级别发散**——这是本次实现里唯一一处真正花了几小时才定位的缺陷，见第六节。
4. **`busesIdle` 分支与 0.24.0 逐字相同**：五个声源全部路由到 Main 时，代码走的是原来那几行，不经过任何分组。

结果：`Anyvoc-v0.25.0-{Legacy,Motion,Chaos,Macro}.wav` 的四份 SHA-256 与冻结 `0.20.4` 基线**完全一致**（`3140a289…`／`29a826a0…`／`4885d2a3…`／`1d5e9aa5…`），27 份 raw float32 缓存回归 `audio_bytes_exact: true`。

---

## 五、三总线（Main／Bus 1／Bus 2）

### 1. 参数

| 参数 | 范围 | 说明 |
| --- | --- | --- |
| `busA`／`busB`／`busC`／`busSub`／`busNoise` | Main／Bus 1／Bus 2 | 五个声源各自的目标总线 |
| `busMainLevel`／`bus1Level`／`bus2Level` | 0…2 | 总线电平 |
| `busMainSend`／`bus1Send`／`bus2Send` | 0…1 | 该总线有多少比例**串行进机架** |

**`busN` 的三项都不含"3"**：参数 id 用 `busA`/`busB`/`busC`/`busSub`/`busNoise` 命名声源本身，而不是从 1 数到 5，这样即使将来增加声源也不会重排已有的 id。

### 2. 路由实现

**滤波器是线性的**，因此「把五个声源拆成三组、每组各跑一次 `FilterNetwork`，再把结果相加」在数学上等价于「一起跑一次再相加」——只要三组各持**独立的状态**。`Voice` 因此持：

```cpp
std::array<FilterNetwork, 2> filterBanks;                 // Main
std::array<std::array<FilterNetwork, 2>, 2> busFilterBanks; // Bus 1, Bus 2
```

`updateFilterTopology()` 与 `updateVoiceControl()` 对这三对一视同仁地迁移与设置系数。

**走过的错路（保留在这里，因为它是真的会再犯的错）**：第一版让三条总线共用 `v.filterBanks`，只把输入拆开。输出确实会「差不多对」，因为积分器状态被三组输入依次推动；但组合顺序变了，结果与直通路径不再逐字节相同，而且第二次改动 Speed 时瞬态会互相污染。**必须每总线一份状态。**

### 3. 串行 / 并行混合

`renderRange` 逐样本把每条总线拆成两份：

```cpp
const float send = juce::jlimit (0.0f, 1.0f, smooth.busRackSend[bus]);
left[i]    += buses[bus].left  * send;        // 进机架
dryLeft[i] += buses[bus].left  * (1.0f − send); // 绕过机架
```

机架跑完之后、master 软限幅之前再汇入干路：

```cpp
left[i]  += dryLeft[i];
right[i] += dryRight[i];
```

因此 `send = 1` 是纯串行、`send = 0` 是纯并行、中间值按比例混合。**一条总线可以并行、另一条串行**，这正是「串并联混合」的意思。

`send` 在**机架之前**拆分、在**机架之后**汇合，所以并行那份不会被 Drive／EQ 染色。这条由 `Rack order, slot bypass, signal buses and declared latency` 的第六段守护（`bus2Send = 0` + `drive = 0.9` 时，Bus 2 的内容必须与 `drive = 0` 时逐样本相同）。

### 4. 电平与增益级联

每个声部按 `busLevel` 累加进三条总线，同时累加进声部输出：

```cpp
voiceBus[bus] = { filteredByBus[bus].left · gain · level,
                  filteredByBus[bus].right · gain · level };
```

`busLevel` 夹在 0…2。master 软限幅 `tanh(x · masterGain)` 仍在最后一级，因此**任何总线组合都不会把输出推出 ±1**——`inspect()` 的 `peak <= 1.001` 断言在每个引擎用例上都会检查这一点。

---

## 六、尾巴时长（`getTailLengthSeconds`）

尾巴**按当前机架槽位算**，不是按参数算：

```
rackTail = 0
for slot in 1..8:
    Delay 在槽里 且 delayMix > 1e-4 → rackTail = max(rackTail, delayTime · max(1, log(1e-4) / log(max(0.001, feedback))))
    Reverb 在槽里 且 reverb   > 1e-4 → rackTail = max(rackTail, 15.0)
return envelopeStageSeconds(ampEnvelope, 4, tempo) + rackTail + .1
```

**Chorus／EQ／Compressor／Phaser 一条都不加**：它们的输入停止后输出立即停止（12 ms 的中心延迟不是可闻尾音），上报它们只会让宿主的冻结／离线渲染多跑一截。

**为什么必须按槽位而不是按参数**：把 Reverb 从槽位里拿走之后，`reverbMix` 仍然可以是 0.8，但已经没有东西响应它——继续上报 15 s 就是撒谎。`Reported tail describes the rack that is actually built` 用四段断言把两个方向都锁住（移动 Reverb 进／出槽位、Delay 干／湿）。

---

## 七、延迟上报（PDC）

`prepareToPlay` 显式调用 `setLatencySamples (0)`：

> 机架里没有任何一级延迟信号：每个效果都只在它收到的那一块上就地处理，跨块的状态只是延迟环与积分器，不是延迟。重排是 5 ms 淡入，不是延迟。

**这是结论，不是占位**。若将来引入真正的带延迟效果（例如线性相位 EQ 或 lookahead limiter），必须：

1. 在 `setLatencySamples` 里给出**所有槽位取最大值**的动态值；
2. 在槽位变化时重新上报（而不是只在 `prepareToPlay`）；
3. 更新本节与 `Rack order, slot bypass, signal buses and declared latency` 的延迟断言。

---

## 八、状态格式（schema 19）

槽位、EQ、压缩器、Phaser 与总线全部是**普通宿主参数**，因此不需要额外 XML 节点：状态里就是 `<PARAM>`，schema 号升到 **19**。

- `restoreState` 拒绝 `version > 19`；
- schema < 19 的旧状态缺这 22 + 11 个参数时按默认值补齐，**槽位补的是 1／2／3／4／0／0／0／0**（即历史串联），EQ 补 0 dB、压缩器补「不压缩」、Phaser 补默认值、总线补 Main／电平 1／send 1；
- 这 33 个参数属于 `isRackParameter()`，由 backfill 链的 `|| (version < 19 && isRackParameter (param->paramID))` 统一接管。

**总线选择器与机架槽位在同一个 schema 步骤里**（都是 19），因为它们属于同一次发布。

### 参数总数

| 版本 | schema | 参数总数 | 增量 |
| --- | --- | --- | --- |
| 0.24.0 | 18 | 1,338 | +12（频谱） |
| **0.25.0** | **19** | **1,371** | **+33**（8 槽 + 4 EQ + 5 压缩 + 5 Phaser + 5 路由 + 6 电平／发送） |

---

## 九、界面

FX 页顶部新增 **EFFECT RACK** 卡（`{24, 117, 1076, 112}`）：副标题 `Slot 1 runs first. An empty slot is skipped.`，下面八个 `SLOT 1…8` 选择器。四张历史效果卡下移，右上角显示 `SLOT n`（被多个槽位使用的显示成 `SLOT 1 + 3`，不在链里显示 `Not in the chain`）。

FX 页右下角 **STAGES & BUSES** 按钮打开 `RackPanel` 覆盖层（`componentID` `rackPanel`）：

- `PARAMETRIC EQ`：LOW／MID／HIGH／MID FREQ；
- `COMPRESSOR`：THRESHOLD／RATIO／ATTACK／RELEASE／MAKEUP；
- `PHASER`：RATE／DEPTH／CENTRE／FEEDBACK／STAGES；
- `SIGNAL BUSES`：五个声源各一个 Main／Bus 1／Bus 2 选择器，加 BUS 1／BUS 2 的电平与机架发送。

**空槽的旋钮是灰的**（`setEnabled(false)` + `setAlpha(0.4)`）：槽位里没有 EQ 时，EQ 旋钮不该看起来能用。底栏同时给出说明 `Stages: a slot must hold EQ, Compressor or Phaser before those controls do anything.`

`The FX page exposes the new stages and the bus map` 断言：面板初始关闭 → 按钮打开 → 空槽时 `eqLow`／`compRatio`／`phaserRate` 均 `isEnabled() == false` → 放一个 EQ 进槽位 5 → EQ 组变可用而压缩／Phaser 仍灰 → 总线选择器读回参数 → DONE 关闭 → 再次打开后切页必须收起。

**布局是被预览图逼出来的**：第一版把机架卡的选择器与副标题放在同一行，副标题被压住；`SLOT n` 摘要原本画在卡片下部，与 Delay 的 MIX 旋钮（`{625, 470}`）重叠。

---

## 十、已知限制

1. **重排会重置该链的状态**。淡化期间新链从零起跑，因此高反馈延迟的尾音在重排瞬间会被切断 5 ms 之外的旧内容。这是有意的取舍（第三节第 1 小节）。
2. **淡化期间 CPU 短暂翻倍**。八个满载效果 + 三总线在 48 kHz／256 帧实测 `process` 均值 0.5574 ms、p99 0.9077 ms、最大 1.5895 ms，预算 5.333 ms，超预算 0 次（[REALTIME-0.25.0.md](REALTIME-0.25.0.md)）。**这次采集没有在持续发声中反复重排**，所以「淡化峰值下的最坏情况」仍是未测项。
3. **EQ 只有三段**（低架／中峰／高架），没有可调 Q、没有高通／低通、没有动态 EQ。
4. **压缩器没有膝（knee）、没有独立的 RMS／峰值检测选择、没有侧链**。`OTT` 风格的多段压缩没有实现——计划里写的是「Compressor/OTT 风格压缩」，本版交付的是单段压缩器。
5. **Phaser 是近似**（第二节第 3 小节）。Flanger 没有单独实现；把 Delay 的 `delayTime` 设到最小并用高反馈可以得到接近的效果，但不是同一回事。
6. **总线是三个固定目标**，不是任意数量的发送。没有每总线的独立 EQ／压缩，也没有总线到总线的再路由。
7. **`busLevel` 上限是 2（+6 dB）**，没有 +12 dB 的增益级联余量。master 仍是 `tanh` 软限幅，因此推高总线只会更早进入饱和，不会削出硬失真——但也不会更响。
8. **界面没有拖拽重排**。计划里写的是「可拖拽重排槽位」，交付的是**八个下拉选择器**。功能上等价（顺序由槽位序号决定，任何排列都可达），但交互形式与计划文本不同。这条必须在验收时明确写出，不能含糊。
9. **`getTailLengthSeconds` 的 15 s 是 Reverb 的上限常量**，不是从当前 impulse response 实测出来的（`juce::Reverb` 不提供尾巴查询）。
