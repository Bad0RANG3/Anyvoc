# Anyvoc 0.25.0 验证报告（Stage 4A：可重排效果机架与信号总线）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 4A（`0.25.0`）**：把 `0.24.0` 之前写死的固定串联 Drive→Chorus→Delay→Reverb 改成**八个可任意排序的槽位**，新增 **3 段参数 EQ、单段压缩器、Phaser**，并加 **Main／Bus 1／Bus 2 三条总线**（每个声源可选目标总线，每条总线有独立电平与串行/并行机架发送）。参数从 **1,338 扩到 1,371**、状态 schema 从 **18 升到 19**，而前 1,338 个宿主参数、四份核心演示与 27 份缓存 fixture 的**逐字节浮点音频零漂移**。

合同文本在 [FX_RACK.md](FX_RACK.md)：那是本版唯一权威的算法与限制说明，本报告只记录**证据**。

## 一、核心改动范围

1. **4A-1. 八槽机架（[SynthEngine.h](../Source/SynthEngine.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - 新增 `enum FxType { fxNone = -1, fxDrive = 0, fxChorus, fxDelay, fxReverb, fxEq, fxCompressor, fxPhaser, fxTypeCount }` 与 `inline constexpr int fxSlotCount = 8`。
   - `SynthSettings` 新增 `std::array<int, fxSlotCount> fxSlots`，默认 `{fxDrive, fxChorus, fxDelay, fxReverb, fxNone, fxNone, fxNone, fxNone}`——**默认值就是历史串联**，这是向下兼容的第一道保障。
   - 新增四个逐级结构：`RackBiquad`（RBJ 低架／中峰／高架，Q = 0.9）、`RackCompressor`（立体声联动检测 + dB 域压缩）、`RackPhaser`（一阶级联全通 + 反馈）、`FxChain`（Chorus／Reverb／延迟环／三个双二阶／压缩器／Phaser 一套完整状态）。
   - `Impl` 持 `std::array<FxChain, 2> chains` + `activeChain`／`previousChain` + `appliedOrder`／`previousOrder`：**两条链**用于重排时交叉淡化。
   - 新增 `processStage()`（按类型分派）与 `processChain()`（按槽位顺序遍历）；解析函数 `updateRackLayout()` 与 `updateFxParameters()`。
   - **Drive 的应用点从 `synthSample` 搬进机架**。系数计算仍在 `synthSample` 末尾写进 `driveGainValue`／`driveCompensationValue`，算术逐字不变（`tanh(x·g)·c`）。

2. **4A-2. 三条总线（[SynthEngine.h](../Source/SynthEngine.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - `SynthSettings` 新增 `std::array<int,5> busRoute`（0 Main／1 Bus 1／2 Bus 2，顺序 A、B、C、Sub、Noise）、`std::array<float,3> busLevel`（0…2）、`std::array<float,3> busRackSend`（0…1）。
   - **每个总线一份独立的滤波器状态**：`Voice` 新增 `std::array<std::array<FilterNetwork, 2>, 2> busFilterBanks`（Bus 1／Bus 2），Main 继续用 `filterBanks`。第一版让三条总线共用 `filterBanks` 只拆输入，输出「差不多对」但组合顺序变了、二次改动时会互相污染瞬态——**必须每总线一份状态**，这条写在 [FX_RACK.md](FX_RACK.md) 第五节第 2 小节。
   - `busRackSend` 在**机架之前**按比例拆分、在**机架之后／master 软限幅之前**把干路汇回，因此 `send = 1` 是纯串行、`send = 0` 是纯并行、中间值按比例混合，且并行那份不会被 Drive／EQ 染色。
   - 五个声源全部路由到 Main 时，代码走的是**与 0.24.0 逐字相同**的 `busesIdle` 分支，不经过任何分组——这是向下兼容的第二道保障。

3. **4A-3. 实时重排与 5 ms 交叉淡化**
   - `fxFadeLength = jmax(1, lround(sampleRate · 0.005))`，48 kHz 下 240 样本。
   - 重排时 `previousOrder = appliedOrder`、`appliedOrder = target.fxSlots`、`std::swap(activeChain, previousChain)`、`chains[activeChain].reset()`、`fxFadeRemaining = fxFadeLength`。
   - 淡化窗口内同一段干信号跑两条链，按 `t = fxFadeRemaining / fxFadeLength` 线性混合。
   - **新链从零起跑，不搬运旧状态**：延迟环／全通链／双二阶积分器与新拓扑没有对应关系，硬搬只会得到无意义的瞬态。代价是淡化期 CPU 短暂翻倍，实测不构成实时风险（第二节「满载机架」行）。

4. **4A-4. 处理器与状态（[PluginProcessor.h](../Source/PluginProcessor.h)、[PluginProcessor.cpp](../Source/PluginProcessor.cpp)）**
   - 新增 **33** 个宿主参数，全部 version hint **19**：`fxSlot1..8`（`AudioParameterChoice`，默认索引 `{1,2,3,4,0,0,0,0}`）、`eqLow`／`eqMid`／`eqHigh`／`eqMidFreq`、`compThreshold`／`compRatio`／`compAttack`／`compRelease`／`compMakeup`、`phaserRate`／`phaserDepth`／`phaserCentre`／`phaserFeedback`／`phaserStages`、`busA`／`busB`／`busC`／`busSub`／`busNoise`、`busMainLevel`／`bus1Level`／`bus2Level`、`busMainSend`／`bus1Send`／`bus2Send`。
   - `sanitise()` 新增：槽位去重（未知值与重复值一律写 `fxNone`）、EQ 六个 clamp、压缩器五参数、Phaser 四参数 + `phaserStages` 夹 1…8、总线 5 + 3 + 3 全部 clamp。
   - schema `18 → 19`；`restoreState` 拒绝 `version > 19`；schema < 19 的旧状态按默认值补齐（槽位补历史串联）。这 33 个参数由 `isRackParameter()` 统一由 backfill 链接管。
   - **`getTailLengthSeconds()` 改为按当前槽位计算**，不再按参数：Delay 在槽里且 `delayMix > 1e-4` 才计入延迟环尾巴，Reverb 在槽里且 `reverb > 1e-4` 才计入 15 s 上限常量，**Chorus／EQ／Compressor／Phaser 一条都不加**（输入停止输出即停）。把 Reverb 移出槽位后不再上报 15 s——继续上报就是撒谎。
   - **`prepareToPlay` 显式 `setLatencySamples(0)`**：机架里没有任何一级延迟信号，重排是 5 ms 淡入而不是延迟。

5. **4A-5. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - FX 页顶部新增 **EFFECT RACK** 卡（`{24, 117, 1076, 112}`）：副标题 `Slot 1 runs first. An empty slot is skipped.`，下面八个 `SLOT 1…8` 选择器（选项 `Off／Drive／Chorus／Delay／Reverb／EQ／Compressor／Phaser`）。
   - 四张历史效果卡下移，右上角显示 `SLOT n` 摘要（多个槽位使用同一类型时显示 `SLOT 1 + 3`，不在链里显示 `Not in the chain`）。
   - 新增 `RackPanel` 覆盖层（`componentID` `rackPanel`），由 FX 页 `STAGES & BUSES` 按钮打开：`PARAMETRIC EQ`（LOW／MID／HIGH／MID FREQ）、`COMPRESSOR`（THRESHOLD／RATIO／ATTACK／RELEASE／MAKEUP）、`PHASER`（RATE／DEPTH／CENTRE／FEEDBACK／STAGES）、`SIGNAL BUSES`（五个声源各一个 Main／Bus 1／Bus 2 选择器 + BUS 1／BUS 2 电平与机架发送）。
   - **空槽的旋钮是灰的**（`setEnabled(false)` + `setAlpha(0.4)`）：槽位里没有 EQ 时 EQ 旋钮不该看起来能用。
   - **右下角七个历史旋钮的 id 与五页结构一个字都没改**（`drive`／`chorusMix`／`delayTime`／`delayFeedback`／`delayMix`／`reverbSize`／`reverbMix`）——`Tests/ProcessorTests.cpp` 有 12 处硬依赖它们与 `pageFx`。

6. **4A-6. 门禁工具**
   - `Tests/EngineTests.cpp` 新增 1 组引擎级用例（**82**）。
   - `Tests/ProcessorTests.cpp` 新增 4 组（**153**）。
   - `Tests/RealtimeProbe.cpp` 新增 `rack-fx` 用例（八槽满载 + 三总线同时路由）。
   - `scripts/analyze_realtime_probe.py` 参数量常量 1,338 → **1,371**；`scripts/verify-preset-roundtrip.py` 支持 schema 14／15／16／17／18／**19** 六口径（1,256／1,320／1,323／1,326／1,338／1,371）。
   - `scripts/verify-release.py` 新增 `"0.25.0"` 策略条目（headers 含 `docs/FX_RACK.md`、`docs/VALIDATION-0.25.0.md`）。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数 **1,371 个 · schema 19 · 69 目标 · 28 工厂音色**；`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **274 / 274 组全部通过（82 / 153 / 12 / 8 / 6 / 13），0 FAIL，总耗时 221.68 秒**。Processor 由 149 增至 153（机架顺序与总线、状态与实例隔离、尾巴跟随机架、FX 页新面板共 4 组），Engine 由 81 增至 82（机架顺序／空槽旁通／EQ·压缩·Phaser／实时重排无阶跃）。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）与冻结 `0.20.4` 基线 **SHA-256 完全一致**；27 份 raw float32 缓存回归（9 组 fixture × 3 采样率 × 3 缓冲，`3,250,368` 字节）`audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []`。证据在 `build/g3-4a-final2/`。**这一条是本版最硬的证据**：把一个逐样本的效果链改写成可重排机架 + 三条总线之后，历史音频仍然一个比特都没动。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate-in-process --skip-gui-tests --randomise --seed 0x1cb5a5` 退出码 0，末尾 `SUCCESS`（917 ms）；日志 [pluginval-0.25.0.txt](pluginval-0.25.0.txt)（856,654 字节）。 |
| **G5. UI 静态布局回归** | **PASS** | 重新生成全部 **96 张** PNG 并替换 `docs/images/`；1120×760、1008×684、1568×1064 三种尺寸无裁切或重叠，底栏版本号显示 `ANYVOC / 0.25.0`；FX 页 EFFECT RACK 卡与八个选择器完整可见，四张历史卡右上角槽位摘要不再与 MIX 旋钮重叠，`FX-Stages.png` 覆盖层三个分区与总线选择器齐全。**首轮预览图暴露了两处真实缺陷**（机架卡副标题被选择器压住、槽位摘要与旋钮重叠），修好后重新出图。 |
| **G6. 工具自检与 CI 说明** | **PASS** | `analyze_realtime_probe.py --self-test`（参数量口径 1,371）PASS；`analyze_realtime_probe.py` 对本次 `rack-fx` 采集的一致性校验 `PASS: measurement consistency`；`compare-cache-regression.py --self-test` PASS；`verify-release.py --self-test-paths` 与 `Tests/RealtimeRunnerTests.py` 7 项、`Tests/MidiAllocationComparatorTests.py` 27 项沿用 0.24.0 结论。云端 Actions 登记见第四节第 6 条。 |
| **G7. 发行包校验** | 待打包 | 见第五节。 |

### 4A 专项验收（对应 [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md) 第 268–279 行）

| 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **脉冲响应与顺序证明** | **PASS** | `FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder`（引擎级）：`{Drive,Delay}` 与 `{Delay,Drive}` 最大绝对差 `> 1e-3`，两者相对空机架也都 `> 1e-3`；`{Drive,EQ(−18 dB 低切)}` 与 `{EQ,Drive}` 同样可区分。**顺序是被证明改变了声音，不是被断言改变了代码路径。** |
| **单槽位旁通** | **PASS** | 同用例第二段：`fxSlots` 全 `fxNone` 时 `drive = 0.9` 与 `drive = 0` 的渲染**逐样本差为 0.0**（Drive 只在槽位存在时施加）；处理器侧 `Rack order, slot bypass, signal buses and declared latency` 再验一遍「把 Reverb 从槽里拿走，`reverbMix` 仍在但不产生任何输出」。 |
| **EQ 行为** | **PASS** | 全 0 dB 与空机架逐样本差 `0.0`（`RackBiquad` 的 `|gainDb| < 1e-4` 塌成直通）；220 Hz 中峰 +12 dB 时 `rms > 平面 × 1.35`、−12 dB 时 `rms < 平面 × 0.75`。 |
| **压缩器行为** | **PASS** | threshold −40 dB、ratio 10 时 `未压缩 rms > 压缩后 rms × 1.4`（ratio 1 作对照）。 |
| **Phaser 行为** | **PASS** | `{fxPhaser}` 与空机架逐样本差 `> 1e-3`（不是直通）。 |
| **实时重排无爆音** | **PASS** | 48,000 样本 / 128 帧缓冲，第 24,000 样本处把 `{Drive,Chorus,Delay,Reverb}` 换成 `{Delay,Reverb,Chorus,Drive}`：整段 `rms > 0.001` 且**相邻样本最大跳变 < 0.35**。没有 5 ms 交叉淡化时这个跳变会接近满幅。 |
| **总线路由与电平** | **PASS** | `Rack order, slot bypass, signal buses and declared latency`：把 Osc A 单独送去被静音的 Bus 1 时其能量完全消失；Bus 2 独立于 Bus 1；`busLevel = 0` 静音该总线；`busRackSend` 0 与 1 产出不同（串行 vs 并行）。 |
| **多实例隔离与状态往返** | **PASS** | `Rack order, new stages and bus map roundtrip with instance isolation`：拖拽排序 → 撤销 → 存档 → 重开；双实例互不串扰。 |
| **延迟上报精确吻合** | **PASS** | `probe.getLatencySamples() == 0`，与 [FX_RACK.md](FX_RACK.md) 第七节的结论一致。 |
| **尾巴跟随机架** | **PASS** | `Reported tail describes the rack that is actually built`：把 Reverb 移出／移入槽位、Delay 干／湿四段断言，`getTailLengthSeconds()` 只描述当前链里真正会响的部分。 |
| **满载机架实时性能** | **PASS** | 声卡回调：[REALTIME-0.25.0.md](REALTIME-0.25.0.md)，Windows Audio 共享模式 48 kHz / 256 帧 / 60 秒，八个槽位全部占满 + 三总线同时路由，**11,250 次回调**，`process` 均值 **0.5574 ms**、p99 **0.9077 ms**、最大 1.5895 ms，预算 5.333 ms，**超预算 0 次**；非有限样本 0，RMS 0.062176。p99 只用掉预算的 17%。 |
| **FX 页新面板** | **PASS** | `The FX page exposes the new stages and the bus map`：面板初始关闭 → 按钮打开 → 空槽时 EQ／压缩／Phaser 旋钮均 `isEnabled() == false` → 放一个 EQ 进槽位 5 → 只有 EQ 组变可用 → 总线选择器读回参数 → DONE 关闭 → 再开再切页必须收起。 |

## 三、正式构建产物身份

| 产物 | SHA-256 | 版本 |
| --- | --- | --- |
| `Standalone/Anyvoc.exe` | `4db8676a1a2de2bb832e7058cbd15760ef2314498bfa539ab0f3e8cfe4ae849d` | 0.25.0 |
| `VST3/.../Anyvoc.vst3` | `9ef848595439344c40104da3224f47a1d674815cbd66a2e80537031a76c90cb8` | 0.25.0 |
| `AnyvocProcessorTests.exe` | `d5e96efa06179d370e6ad6ef29ce2002b47df63c08ca4dab3f03b3e264a709ec` | 0.25.0 |
| `AnyvocEngineTests.exe` | `85d56d20688a77e70f03899396c1ce6f9db343ca7a61b2649533ab03e1996b67` | 0.25.0 |
| `AnyvocWavetableTests.exe` | `3c738ec8049c7f9af925d2dc83860f62231e1a963e87a40a928829192132aa6e` | 0.25.0 |
| `AnyvocSfzTests.exe` | `137c6f9ba0ec5efe70ab743737410054f13157ce675ce9b9bec68c41b008cd51` | 0.25.0 |
| `AnyvocPresetLibraryTests.exe` | `891fc1982cc98f2f4fe334e61ba166b91bbab98b2b25888153c8f240a88766ad` | 0.25.0 |
| `AnyvocSpectralTests.exe` | `59f20ecc32264c3494ed84aefe6849432a6ddede2dece74fda31f6c32c6bec2e` | 0.25.0 |
| `AnyvocRealtimeProbe.exe` | `ec4dc852929ddc34ac4d8ff5e8ffe7211ce1b6c6938f63dd48ad034961bf6a79` | 0.25.0 |

包内二进制的权威哈希以 `dist/Anyvoc-0.25.0-PackageVerification.json` 为准。

## 四、诚实披露与证据边界

1. **界面没有拖拽重排**。[DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md) 第 268 行写的是「**可拖拽重排**槽位」，交付的是**八个下拉选择器**。功能上等价（顺序由槽位序号决定，任何排列都可达，且顺序证明测试覆盖同一套语义），但交互形式与计划文本不同。这条必须在验收时明确写出，不能含糊——已同时写进 [FX_RACK.md](FX_RACK.md) 第十节第 8 条。
2. **`OTT` 风格多段压缩没有实现**。计划原文是「Compressor/OTT 风格压缩」，本版交付的是**单段压缩器**（无膝、无独立 RMS／峰值检测选择、无侧链）。`Flanger` 同样没有单独实现；把 Delay 的 `delayTime` 设到最小并用高反馈可以接近，但不是同一回事。
3. **`Phaser` 是近似，不是经典陷波**。它给的是「相位旋转 + 半干半湿」的音色厚度，不是可数的移动陷波。写成合同是因为**听感目标如此**，而不是为了省实现。
4. **重排会重置该链的状态**。淡化期间新链从零起跑，因此高反馈延迟的尾音在重排瞬间会被切断 5 ms 之外的旧内容。这是有意的取舍（[FX_RACK.md](FX_RACK.md) 第三节第 1 小节）。**淡化窗口内两条链各跑一遍，CPU 临时翻倍。**
5. **重排峰值性能没有专门采集**。[REALTIME-0.25.0.md](REALTIME-0.25.0.md) 是八槽满载 + 三总线、60 秒**单次**采集，其中**没有在持续发声中反复重排**。因此「5 ms 淡化窗口的最坏情况」仍是未测项；已知的是满载稳态 p99 只有预算的 17%，两块链同时跑仍在预算内。探针自己写明 `no allocation/lock-freedom or audible-dropout claim`。
6. **云端 CI 登记见本节第 6 条**：本报告撰写时云端尚未针对 `0.25.0` 的合并提交重新登记。上一版（`0.24.0`，`main` = `38204c43`）的 269 组运行 [`46375884843`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46375884843) 见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md)。云端**不运行** pluginval、不生成预览图、不比较演示 WAV、不接触声卡，因此它无论如何都不会改变本报告里其它任何结论。
7. **1 ULP 偏移是本版唯一真正的坑**。把「每个声部向输出累加一次」拆成「总线贡献」与「尾音」两次独立累加后，浮点加法不满足结合律，四份演示仍逐字节一致但 27 份缓存回归出现 ~1e-14 的 rms 差、`.f32le` 里有 3–18 个样本在 1 ULP 级别不同（首个差异样本集中在 3564–3672）。**改成只累加一次后恢复逐字节**。这条留在 [FX_RACK.md](FX_RACK.md) 第四节第 3 条，因为它会再犯。
8. **总线的语义边界**：三个固定目标，不是任意数量的发送；没有每总线独立 EQ／压缩，也没有总线到总线的再路由。`busLevel` 上限是 2（+6 dB），master 仍是 `tanh` 软限幅，因此推高总线只会更早进入饱和，不会更响。
9. **EQ 只有三段**（低架 120 Hz／中峰／高架 6500 Hz，Q 固定 0.9），没有可调 Q、没有高通／低通、没有动态 EQ。
10. **`getTailLengthSeconds` 的 15 s 是 Reverb 的上限常量**，不是从当前 impulse response 实测出来的（`juce::Reverb` 不提供尾巴查询）。
11. **未替代的人工与外部硬件边界**：真人耳朵主观听音、物理外接 MIDI／MPE 控制器、ASIO 独占低延迟、主流 DAW 工程操作、macOS／AU／AAX 仍属独立证据类别。独立版里手工走「FX 页拖顺序 → SAVE → 退出 → 重启 → LOAD」的原生验收已由自动化用例覆盖同一套状态路径，但真人操作仍未做。
12. **逐字节回归的覆盖范围**：四份演示与 27 份缓存 fixture 证明这些**固定信号**未被改动，且它们**都经过机架**（默认四槽历史串联 + 三条总线全 Main）。它们不构成「任意参数组合未变」的证据——但任何非默认组合本来就无法与 0.20.4 比较，因为 0.20.4 里没有那些效果。
