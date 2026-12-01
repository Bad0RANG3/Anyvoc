# Anyvoc 0.27.0 验证报告（Stage 5：音质精炼与多采样率稳定性）

记录日期：2026-12-01。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 5（`0.27.x`）**：把滤波器从单一 SVF 扩成 **7 种模型**（新增 Zero-Delay Feedback Ladder、Notch、Peak、Allpass、Formant、Comb），加入 **`Draft／Normal／High` 三档质量**（含实时与离线独立档、Drive 级 4× 过采样），并把采样率相关的三个时间窗做成**显式开关**而不是偷偷改基线。参数从 **1,379 扩到 1,384**、状态 schema 从 **21 升到 23**，而 `filterModel = 0` 与 `qualityTier = Normal` 下前 1,379 个宿主参数、四份核心演示与 27 份 48 kHz 缓存 fixture 的**逐字节浮点音频零漂移**。

合同文本在 [FILTERS.md](FILTERS.md) 与 [QUALITY.md](QUALITY.md)：那是本版唯一权威的行为与限制说明，本报告只记录**证据**。定量报告全部在 [reports/](reports/) 目录。

## 一、核心改动范围

1. **5A. 滤波模型（[ModulationRoute.h](../Source/ModulationRoute.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - `enum FilterModel { filterModelSvf = 0, filterModelLadder, filterModelNotch, filterModelPeak, filterModelAllpass, filterModelFormant, filterModelComb, filterModelCount };`——**model 0 逐字保留 0.26.0 的 SVF**，所以默认设置不产生任何音频差异。
   - `StateVariableFilter` 新增 `ladder[]`／`ladderGain`／`ladderFeedback`／`bandA1~A3`／`bandGain`／`bandRatio`，并把处理拆成 `processLegacy`／`processLadder`／`processBands`。
   - Ladder 是**零延迟反馈**结构：四极逐极 `tanh` 限幅，反馈路径取自第四极，`ladderFeedback` 在 1 附近以上限夹取以避免极点出界。
   - Band 类模型共享一个三带谐振器组：Formant 用 `{2.4, 3.9, 5.6}`、Comb 用 `{2.0, 3.0, 4.0}`，各自带宽与增益由 `bandRatio`／`bandGain` 控制。
   - **`filterModelPeak` 返回 `x + damping * band`**，不是 `band`——漏掉直通项会让峰值模型在高增益下丢低频。
   - `FilterTopology` 增加 `std::array<int, 2> model`；**切换 model 必须重置积分器**，否则上一个模型的残留在新结构里会自激。
   - 两个尾部参数 `filterModel`／`filter2Model`（`AudioParameterChoice`，7 项），version hint **22**。

2. **5B. 质量档位与过采样（[Quality.h](../Source/Quality.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)、[FxChain.h](../Source/FxChain.h)）**
   - `enum QualityTier { qualityDraft = 0, qualityNormal, qualityHigh, qualityTierCount };`；`SynthSettings::qualityTier = qualityNormal`、`renderQualityTier = -1`（`-1` 即 `Follow`）、`bool sampleRateInvariance = false`。
   - `Impl::controlInterval()`：Draft **32**、Normal **16**、High **8** 样本；`draftTables()` 在 Draft 下降低查表分辨率；`fadeLength()` = **64** 样本。
   - `driveOversamplingFactor()`：**High → 4**，其余 1；`applyQualityToChains()` 在设置变化时重配效果链；`FxChain::configureDriveOversampling` 用 `juce::dsp::Oversampling<float>`（`filterHalfBandPolyphaseIIR`，整数延迟）。
   - `SynthEngine::setOfflineRendering(bool)`、`getControlInterval()`、`getFadeLength()`；`processBlock` 每块调用 `engine.setOfflineRendering (isNonRealtime());`，离线渲染可独立用 High。
   - 三个 hint **23** 尾部参数 `qualityTier`／`renderQualityTier`／`sampleRateInvariance`；schema 22→**23**；参数总数 **1,384**。

3. **5C. 采样率时序（[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - 三个时间窗（包络、LFO 步进、Chaos 步进）原本按**定点样本数**写死，导致 96 kHz 下比 48 kHz 快一倍。
   - 本版**不重设冻结参考**：`sampleRateInvariance` 默认 **false**，行为与 0.20.4 逐字节相同；开启后三个窗按 `sampleRate / 48000` 缩放，44.1／48／88.2／96 kHz 走同一速度。
   - 这是刻意的保守选择：27 份冻结缓存回归只有 48 kHz 能逐字节通过，偷偷改默认会让全部历史证据作废。

4. **5D. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - FILTER 页新增两个 `MODEL` 选择器（`filterModelChoice`／`filter2ModelChoice`），频响曲线预览改为**模型感知**（对数频率轴 + dB 亮度）。
   - SYNTH 页右上角显示当前模型后缀；FX 页新增 `QUALITY` 覆盖层（`setComponentID("qualityPanel")`），含实时档、离线档与 `RATE INVARIANCE` 开关。
   - 覆盖层直接写明「固定样本数是 0.20.4–0.26.0 的既有行为」，不把默认值伪装成新特性。

## 二、G1–G7 验收

| 判据 | 结果 | 证据 |
| --- | --- | --- |
| G1 功能完整 | 通过 | 7 种滤波模型、3 档质量、实时／离线独立档、4× 过采样、采样率开关；`Processor validation: 161 cases`／`Engine validation: 90 cases` |
| G2 音频质量 | 通过 | 四份核心演示与 27 份 48 kHz 缓存 fixture 逐字节零漂移（第三节）；非 Drive 素材在 High 下收益 ≈ 0 dB 已在报告里写明 |
| G3 演示一致性 | 通过 | `Legacy 3140A289`／`Motion 29A826A0`／`Chaos 4885D2A3`／`Macro 1D5E9AA5`，与冻结 `0.20.4` 逐字节相同 |
| G4 无爆音 | 通过 | 全部渲染测试带 `peak <= 1.001` 边界断言；满共振自激、高速 Audio-Rate 调制、突发极大值输入均无 NaN／Inf |
| G5 状态兼容 | 通过 | 前 1,379 个参数位置与 version hint 未动；schema 23 向后读 22…1；旧工程无 `filter*Model`／`qualityTier` 即取默认（SVF／Normal） |
| G6 实时安全 | 通过 | `Quality.h` 纯枚举与 `constexpr`；档位只在设置变化时重配，音频线程不分配 |
| G7 文档同步 | 通过 | 新增 [FILTERS.md](FILTERS.md)、[QUALITY.md](QUALITY.md)；本报告与 [TESTING.md](TESTING.md)／[STATUS.md](STATUS.md) 同步 |

### 本版专项

| 验收项 | 结果 | 证据 |
| --- | --- | --- |
| 七种模型的频响定量 | 通过 | [filter-response-0.27.0.json](reports/filter-response-0.27.0.json)：**56 个 case**（7 模型 × 2 级 × 4 采样率），最大截止点误差 **0.000355054**、最差通带平坦度 **1.09262 dB**、最差阻带斜率比 **0.002563** |
| 模型 0 逐字节不变 | 通过 | `filterModel = 0` 时四份核心演示与 27 份缓存 fixture 与冻结 `0.20.4` 完全相同 |
| 默认档位逐字节不变 | 通过 | `qualityTier = Normal` 时同一批音频零漂移；`Draft` 与 `Normal` 在 12 个混叠 case 中**逐位相同** |
| 混叠定量对比 | 通过 | [quality-aliasing-0.27.0.json](reports/quality-aliasing-0.27.0.json)：**12 个 case**；High 的收益集中在 drive 级 **+12.07 dB**（44.1 kHz），其余 fixture ±0.035 dB 以内 |
| CPU 代价 | 通过 | [quality-cost-0.27.0.json](reports/quality-cost-0.27.0.json)：Draft **0.945×**、High **1.152×** 渲染耗时（相对 Normal） |
| 采样率稳定性 | 通过 | 高速 Audio-Rate 滤波调制、满共振自激、突发极大值输入下 `decoded_nonfinite_samples == 0`、无发散 |
| 多采样率矩阵 | **部分** | [quality-matrix-0.27.0.json](reports/quality-matrix-0.27.0.json)：16 个组合中**实测 2 个**、被设备拒绝 14 个（本机 WASAPI 共享端点只协商 48 kHz） |
| 参数往返与迁移 | 通过 | 五个新参数写入 → `save()` → 新实例 → 全等；schema-22 降级读回后五参数为默认值；`processor.getParameters().size() == 1384 && schemaVersion == 23` 断言在用例内 |
| 分块一致性 | 通过 | 128／256／511 分块全部保持全绿（六套件 **290 组** 0 失败） |

### 定量报告索引

| 报告 | case 数 | 结论 |
| --- | --- | --- |
| [filter-response-0.27.0.json](reports/filter-response-0.27.0.json) | 56 | 七模型在 44.1／48／96 kHz 下截止点、平坦度、阻带斜率全部在容限内 |
| [quality-aliasing-0.27.0.json](reports/quality-aliasing-0.27.0.json) | 12 | Draft == Normal；High 只对 drive 级有感（+12.07 dB） |
| [quality-cost-0.27.0.json](reports/quality-cost-0.27.0.json) | 3 档 | High 1.152×、Draft 0.945× |
| [quality-matrix-0.27.0.json](reports/quality-matrix-0.27.0.json) | 16 组合 | 2 实测 / 14 设备拒绝 |
| [chaos-analysis-0.27.0.json](reports/chaos-analysis-0.27.0.json) | 2 段 | `PASS`；legacy 逐字节不变 |
| [macro-analysis-0.27.0.json](reports/macro-analysis-0.27.0.json) | 4 段 | `PASS`；legacy 逐字节不变 |
| [cache-audio-comparison-0.27.0.json](reports/cache-audio-comparison-0.27.0.json) | 27 文件 | `audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []` |

## 三、正式构建产物身份

| 文件 | 字节 | SHA-256 |
| --- | --- | --- |
| `Anyvoc.exe`（Standalone） | 9,477,632 | `485314b27c61019a1fa6885f7ead7420928db5a4f31729db70aad5170980c250` |
| `Anyvoc.vst3` | 10,007,552 | `1621272a0f8ab45cf5fd27710ac73d379329d8022dec52cb0e7e69ae34129b23` |
| `AnyvocEngineTests.exe` | 9,057,280 | `42e2ae9288a69008347d18c650e64f25213796227bb0a87a4fc027501b9ff4c2` |
| `AnyvocProcessorTests.exe` | 11,055,104 | `95b703f5bbdc04739a51673b2bb1d5210115964cadadcf7afb276eccd9a10a43` |
| `AnyvocWavetableTests.exe` | 8,040,448 | `21ad8aef9b5f4a00b777c46453b7bf4476c891c6d350a7a3f8b24cd0df25675a` |
| `AnyvocSfzTests.exe` | 7,956,480 | `4720a4674991560e482e7a8986346aa0ca204f3c41b5faed1e0e9c1d64f59ccf` |
| `AnyvocPresetLibraryTests.exe` | 1,155,584 | `d25c6f26a57e87658aabf5ac863273fae97526384ac4fc17de83812f3931642e` |
| `AnyvocSpectralTests.exe` | 7,964,160 | `dabf0806848d08349ee48003c444fabc79813eb76719b92b380a0e367c7c3813` |
| `AnyvocRealtimeProbe.exe` | 9,599,488 | `2844b75f3b02039c63c3db1c04bddcb469b2c8fa7b972924b9900c04fca38ce9` |

上表来自**一次完整重建后**的 `build/` 产物（`cmake --build build --config Release` 全绿），四份演示随后用同一批二进制重新渲染并与冻结 `0.20.4` 逐字节比对通过。`Anyvoc.exe` 与 `Anyvoc.vst3` 内含 `0.27.0` 版本字符串 11 处；残留的 `0.26.0` 字面量只出现在 `QualityPanel` 的说明文案「the released 0.20.4-0.26.0 behaviour」里，那是**历史事实的引用**，不是版本号遗漏。

发行包由 `powershell -File scripts/package.ps1`（`dist/Anyvoc-0.27.0-Windows` 与 `-Windows-x64.zip`）与 `python scripts/package-source.py`（`-Source.zip`）生成，再由 `python scripts/verify-release.py` 校验。**两份 ZIP 的字节数与 SHA-256 不写在这里**：它们随包内文档改动而变，任何一处文档修订都会让写死的数字立刻失真。权威结果只取包外的 `dist/Anyvoc-0.27.0-PackageVerification.json`（`archives` 两项的 `bytes`／`sha256`／`entries`）。

pluginval 记录在 [pluginval-0.27.0.txt](pluginval-0.27.0.txt)：`--strictness-level 10 --random-seed 0x1cb5a5 --validate-in-process` **SUCCESS**，151 行、0 处 `FAILED`。

## 四、诚实披露

1. **Warp／FM／Fold 没有过采样**。它们是逐样本查表，没有可过采样的差分方程；计划原文写「覆盖振荡器 Warp/FM」，本版只覆盖了 Drive 与非线性滤波级。混叠实测反而证实这样做是对的（非 Drive fixture 的 High 收益 ≈ 0 dB），但与原文口径有差距。
2. **44.1／88.2／96 kHz 没有逐字节一致性证据**。渲染在三个采样率上都正确（音高、包络、稳定性测试全绿），但 27 份冻结缓存只有 48 kHz 的 9/9 逐字节一致，44.1 与 96 kHz 均为 **0/9**（时序窗口缩放导致）。开关默认关闭是刻意的保守选择，不是遗漏。
3. **真机声卡矩阵只测到 48 kHz × 256/512**。本机 WASAPI 共享端点只协商 **48000 Hz**，44.1／88.2／96 kHz 的 12 个组合与 64／128 帧的 2 个组合全部被设备明文拒绝，报告里逐个记录为拒绝而非「未测」。
4. **只有 4× 一档过采样**，没有 2× 可选。
5. **Draft 档几乎没有质量差异**。12 个混叠 case 里 Draft 与 Normal 逐位相同——差异只在控制周期（32 vs 16 样本）上，稳态音色不变；它省的是 CPU，不是音质。
6. **High 不是「无损」**。它换 1.152× 渲染耗时，收益集中在 drive／非线性级；软 pad 上听不出差别，界面文案与 [QUALITY.md](QUALITY.md) 均不虚标。
7. **模型切换会重置积分器**，因此**运行中切模型会有一次可闻的瞬态**；这是防止自激的必要代价，不是 bug。
8. **Formant 与 Comb 没有单一 −3 dB 穿越点**，频响报告对它们只记通带平坦度与斜率，不做截止点断言。
9. **只有一轮 60 秒／一台设备／一个缓冲的实时数据**（沿用 `0.25.0` 的 `rack-fx` 采集，本版未新增声卡采集）。
10. **真人听音仍是缺口**。全部结论来自合成信号与解耦分析，没有主观听感验收。

## 五、云端 CI

Stage 5 的 head `e367ae8d` 已在云端成功完成（运行 [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188)，run number 36，`success`，21 分 16 秒，290 组测试 + 20／12／7／27 项无设备自检，归档见 [GITHUB-CI-0.27.0.md](GITHUB-CI-0.27.0.md)）。此前的对照是 0.26.0 的 head `43175e057d67`（[运行 `46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`，281 组 + 20／12／7／27 项自检）。云端**不跑** pluginval、预览图、演示 WAV 比对与声卡采集，因此本报告第三节的本机产物身份与之无关；Stage 5 的这次运行已按同样方式归档为 [GITHUB-CI-0.27.0.md](GITHUB-CI-0.27.0.md)。
