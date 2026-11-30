# Anyvoc 0.24.0 验证报告（Stage 3C：频谱声源）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 3C（`0.24.0`）**：加入一套**离线 STFT 分析 + 相位声码器重合成**的第五种声源形态、**真实频谱图**，以及 3B 遗留的 **`ampeg_*` 逐区域生效**。参数从 **1,326 扩到 1,338**、状态 schema 从 **17 升到 18**，而前 1,326 个宿主参数、四份核心演示与 27 份缓存 fixture 的逐字节浮点音频上**零漂移**。

## 一、核心改动范围

1. **3C-1. 分析缓存（[SpectralAnalysis.h](../Source/SpectralAnalysis.h)、[SpectralAnalysis.cpp](../Source/SpectralAnalysis.cpp)）**
   - 固定几何：2048 点周期 Hann、512 跳步、1025 bin。**几何不随会话采样率改变**，因此同一份录音在 44.1 kHz 与 96 kHz 上得到同一张分析图。
   - 每 bin 只存 **4 字节**：幅度 16 位 dB（−120…0 dB，0.0018 dB 步进）、相位 16 位弧度（1e-4 rad）。20 秒单声道实占 **15 MB**。
   - **分音真实频率不存储**，由相邻帧相位差在合成时精确恢复（`trueFrequency`），因此缓存字节只取决于音频，可安全缓存与跨会话复用。
   - 归一化用 **Σw²**（Hann 四倍重叠恒为 1.5 → `steadyScale = 2/3`）。前 1536 样本覆盖帧不足四个，`onsetScale[]` 逐样本存好倒数，**重建从第 0 个样本就是满幅**。
   - `SpectralAnalyzer::analyse` 拒绝 `sampleRate < 8000 || > 192000`、短于一窗、超过 20 秒、`frameCount > 8192`；多声道先平均成单声道。
   - **绝不在音频线程做分析**：导入在一次工作线程里完成，最长 20 秒音频约 0.1–0.3 秒。

2. **3C-2. 重合成引擎（[SpectralAnalysis.h](../Source/SpectralAnalysis.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)）**
   - 标准相位声码器 + **Laroche–Dolson 同相锁定**：每帧两趟爬山把每个 bin 归属到能量最大的邻域峰，**相位累加每区域只做一次**。
     - 这一条是实现阶段最大的坑：若每个 bin 各自累加，一个覆盖 10 bin 的区域会把相位推进速度放大 10 倍，输出立刻变噪声。
   - **独立变速**：`head = origin + synthesised × speed`，逐帧推导；`speed = 0` 冻结。扫描头放在声部而非合成器，改 `SPEED` 不会回溯缩放已走的路程。
   - **独立变调**：`pitchRatio = 2^(semitones/12)`。下移时对覆盖区内**全部源 bin 求和幅度且不乘 ratio**（半速时输出 bin 10 读源 20、bin 11 读源 22，中间分音两边都漏不了）；上移时线性插值 + `sqrt(ratio)` 补增益（500 Hz 升八度实测低 3.8 dB 的标定）。
   - **零额外延迟**：`SpectralVoice::latencySamples = 0`。帧 f 写进重叠环的 `f × hop` 处、环在输出样本 t 处被读，覆盖 t 的所有帧在 t 被读出前都已写入，因此不需要 `setLatencySamples`。
   - `SynthEngine.h` 的 `OscSettings` 只加 3 个字段（`spectralSpeed`／`spectralFormant`／`spectralTilt`，全 double）。**刻意不加** `spectralPosition`／`spectralPitch`：前者复用既有的 `position` 旋钮与既有调制目的地 `mod[o+2]`，后者复用 `semitone`／`fine` 与 `mod[5]`。
   - **Unison 只作用于第一个声部**：频谱重合成是 1025 bin × 8192 帧的重活，7×unison×3 振荡器×36 KB 放不下，`spectralOscillator` 只读 unison 索引 0。

3. **3C-3. 处理器与状态（[PluginProcessor.h](../Source/PluginProcessor.h)、[PluginProcessor.cpp](../Source/PluginProcessor.cpp)）**
   - 每个振荡器 4 个新参数，version hint **18**，追加在参数表尾部：`osc{N}Spectral`（Bool）、`osc{N}SpectralSpeed`（0…4，步进 0.001，默认 1）、`osc{N}SpectralFormant`（−24…+24，步进 0.01）、`osc{N}SpectralTilt`（−1…+1，步进 0.001）。总数 **1,326 → 1,338**。
   - **`oscNMode` 仍是三项**。第五态由布尔开关承载，与 3B 的 Multisample 同构——把第 5 项塞进同一个 choice 会让旧工程的归一化值映射到别的模式。代价写明在 [SPECTRAL.md](SPECTRAL.md) 第三节。
   - **频谱不落盘 STFT**：20 秒要 15 MB，而工程音频预算只有 40 MB。状态里只存 `<SPECTRAL osc frames rate>` marker；恢复时先恢复 `<SAMPLE>` 音频，再**重新分析**得到逐项相同的缓存。只有 marker 没有音频 → `restoreState` 返回 `false`（原子拒绝）。
   - schema `17 → 18`；`restoreState` 拒绝 `version > 18`；schema 17 的旧状态缺这 4 个参数时按默认补齐，故旧工程加载后第五态**不会**自己亮起来。
   - 资产生命周期：`userSpectra`／`activeSpectra`（`std::array<std::shared_ptr<const SpectralFrameCache>, 3>`）+ `retiredSpectra` 回收；导入、撤销、程序切换、工厂重置都清缓存并递增 `spectralRevisions`（否则缓存会看起来比音频更新）。

4. **3C-4. 真实频谱图与界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**
   - `WaveDisplay::ensureSpectrogram` 按 `(revision, 控件尺寸)` 三重判据缓存，不重绘时零开销；画的是**真实分析数据**，不是动画。
   - **纵向是对数频率轴**（40 Hz 到 `min(采样率/2, 20 kHz)`），**亮度是 −60 dB 动态范围**的 dB 映射。
     - **这两条都是被预览图逼出来的**：早期实现用线性频率轴 + 线性幅度，音乐内容全压进 90 像素图的最底一行，一段钟声读起来像一块空矩形。
   - SYNTH 页振荡器下拉变成**五项**；Source Lab 第五态显示 `SPECTRUM n frames`、`POSITION`／`SPEED`／`FORMANT`／`TILT`，外加一段说明「上面的图是你的录音的分析结果，不是画出来的」。
   - **又修掉两处真实缺陷**：①grains 与 spectra 两组旋钮同排同摆位，原用 `setAlpha(0.3f)` 幽灵化，两套标签叠着不可读 → 改 `setVisible`；②`:5731` 的 position 说明三元只有 WAVE／START／CENTRE 三支，Multisample 与 Spectral 都落到 CENTRE → 补上 `ZONE`／`POSITION`，并改用 `effectiveMode`。

5. **3C-5. 3B 遗留项①闭合：`ampeg_*` 逐区域生效**
   - 3B 时 `ampeg_*` 被读取、被校验、被拒绝越界值，**但从未进入引擎**——放大包络是声部级单例。
   - 现在 `SampleZone` 与 `SfzRegion` 各带 `hasAmpEnvelope` 标记与四个值；`Voice` 新增 `zoneAmp[3]`／`zoneAmpSettings[3]`／`zoneAmpRates[3]`／`zoneAttackStep[3]`／`zoneDecayStep[3]`／`zoneEnvActive[3]`。
   - **只有文件真正写过 `ampeg_*` 才置标记**。这是保证旧渲染逐字节不变的关键：没有标记的区域继续用全局 AMP ENVELOPE，`G3` 四演示因此完全没变。
   - `<ZONE>` 序列化新增 `ampeg`／`ampegAttack`／`ampegDecay`／`ampegSustain`／`ampegRelease`，恢复时做 `std::isfinite` 四值校验。

6. **3C-6. 门禁工具**
   - 新增 `Tests/SpectralTests.cpp`（**13 组**）。
   - `Tests/RealtimeProbe.cpp` 新增 `spectral` 用例，`--help` 与 case 集合同步。
   - `Tests/ProcessorTests.cpp` 新增 4 组（3 组频谱 + 1 组 `ampeg`）。
   - `scripts/analyze_realtime_probe.py` 参数量常量 1,326 → **1,338**；`scripts/verify-preset-roundtrip.py` 支持 schema 14／15／16／17／**18** 五口径（1,256／1,320／1,323／1,326／1,338）。
   - **`CMakeLists.txt:155` 的资源依赖循环补上 `AnyvocSfzTests`**：这个 target 从 0.23.0 起 PE 版本号就没更新过，一直停在 `0.23.0`（增量构建不重跑 JUCE 的 Info.txt 资源生成）。
   - `Tests/ProcessorTests.cpp` 的 `runMultisampleScale` 临时目录改为 `"scale-" + JucePlugin_VersionString`，不再写死 `scale-0.23.5`。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数 **1,338 个 · schema 18 · 69 目标 · 28 工厂音色**；`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **269 / 269 组全部通过（81 / 149 / 12 / 8 / 6 / 13），0 FAIL，总耗时 213.01 秒**（Engine、Processor、Wavetable、SFZ、PresetLibrary、Spectral 六套）。Processor 由 145 增至 149（新增 3 组频谱用例 + 1 组 `ampeg` 逐区域用例），并新增 Spectral 13 组。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）与冻结 `0.20.4` 基线 **SHA-256 完全一致**（在 `ampeg` 改动**之后**重新渲染）；27 份 raw float32 缓存回归（9 组 fixture × 3 采样率 × 3 缓冲，`3,250,368` 字节）`audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []`。证据在 `build/g3-0.24.0/`。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate-in-process --skip-gui-tests` 退出码 0，末尾 `SUCCESS`，random seed `0x1cb5a5`；日志 [pluginval-0.24.0.txt](pluginval-0.24.0.txt)（836,758 字节）。 |
| **G5. UI 静态布局回归** | **PASS** | 重新生成全部 **95 张** PNG（`9,573,873` 字节）并替换 `docs/images/`；1120×760、1008×684、1568×1064 三种尺寸无裁切或重叠，底栏版本号显示 `ANYVOC / 0.24.0`；SYNTH 页三个五项模式下拉、Spectral 频谱图与 `POSITION/SPEED/FORMANT/TILT` 四个控件、Source Lab 第五态说明均完整可见。**首轮预览图暴露了四类真实缺陷**（线性频率轴、线性幅度、旋钮重叠、caption 三元缺分支），全部修复后重新出图。 |
| **G6. 工具自检与 CI 说明** | **PASS** | `analyze_realtime_probe.py --self-test`（参数量口径 1,338）PASS；`compare-cache-regression.py --self-test` PASS；`verify-release.py --self-test-paths` 与 `Tests/RealtimeRunnerTests.py` 7 项、`Tests/MidiAllocationComparatorTests.py` 27 项沿用 0.23.5 结论。云端 Actions 已在 `38204c43` 重新登记：运行 `46375884843` success，269 组 + 20／12／7／27 项工具自检全绿（见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md) 与第四节第 6 条）。 |
| **G7. 发行包校验** | 待打包 | 见第五节。 |
| **频谱参考信号（Stage 3C 专项）** | **PASS** | `Tests/SpectralTests.cpp` 13 组：纯正弦 1:1 原速下第 0 个样本起同幅同相；双音两个分音都保住；脉冲串谱平坦（5 个谐波在解析值 `2A/period` 的 ×0.7…×1.35 内、谐波间 `< 0.35×`）、升 12 半音后整族移动且间隙仍为空；扫频源在不同扫描位置听到不同时刻的频率；变调与变速互相独立；共振峰移动后基频不变；倾斜改变高低频能量比；静音与超短输入安全拒绝；16 复音有界。 |
| **延迟上限（Stage 3C 专项）** | **PASS** | `SpectralVoice::latencySamples = 0` 写入 [SPECTRAL.md](SPECTRAL.md) 第二节第 6 小节，并由 `testPureToneRoundTrip` 直接守护（第 0 个样本即对齐）；不给宿主上报延迟，`setLatencySamples` 未被调用。 |
| **16 复音实时性能（Stage 3C 专项）** | **PASS** | 离线：`SpectralTests` 16 复音 2 振荡器 1.0 秒音频 `wall 0.0525 s`。声卡回调：[REALTIME-0.24.0.md](REALTIME-0.24.0.md)，Windows Audio 共享模式 48 kHz / 256 帧 / 60 秒，**11,250 次回调**，`process` 均值 **1.3959 ms**、p99 **3.0434 ms**、最大 5.8284 ms，预算 5.333 ms，超预算 **6** 次（0.053%）；非有限样本 0，RMS 0.00532。 |
| **保存重开（Stage 3C 专项）** | **PASS** | `Spectral state roundtrip rebuilds the analysis`：状态往返后帧数与时长一致、`<SPECTRAL>` marker 存在、`WAVETABLE`／`SAMPLE`／`SAMPLEMAP` 子树逐节点等价。 |
| **坏状态拒绝（Stage 3C 专项）** | **PASS** | `Spectral state rejections`：缺 SAMPLE 的 marker、`frames=999999`、`rate=4000`、重复 marker 全部原子拒绝；schema 17 迁移把 `osc1Spectral` 回落到 0。 |
| **`ampeg_*` 逐区域（3B 遗留项①）** | **PASS** | `SFZ region amp envelope applies per region`：`ampeg_attack=0.5` 的 `rms < 0.001` 组的 0.6 倍；无 `ampeg_*` 的区域回落到全局包络（与显式区域包络数值不同）；`ampeg_sustain=0` 在尾部窗口内降到对照的 1% 以下；项目往返后 `<ZONE ampeg="1" ampegSustain="0.4">` 保留。 |
| **编辑器四态→五态与撤销（Stage 3C 专项）** | **PASS** | `Source mode editor and history`：选择器 5 项；导入 `spectral.wav`（0.5 秒）后 `getSpectralFrameCount(0) == 0`（导入线程不分析）→ 切第五态后帧数 > 0、时长 ≈ 0.5 秒、`osc1Mode < .5 && osc1Spectral > .5`、`osc1SourceDisplay` 存在、占一步撤销。 |
| **多采样规模实测** | 沿用 0.23.5 | `build/scale-0.24.0` 由 `--multisample-scale` 重新生成；指标与 0.23.5 相同（导入 1.20 s、保存 0.10 s、恢复 0.09 s、16 复音 `wall/audio = 0.0718`）。 |

## 三、正式构建产物身份

| 产物 | SHA-256 | 版本 |
| --- | --- | --- |
| `Standalone/Anyvoc.exe` | `b54b2b56e944d49707cc3447f0aa75aed639bea8965249c6c1c8c769226f1743` | 0.24.0 |
| `VST3/.../Anyvoc.vst3` | `d3344b76507222ad0f44bc09e09c522ec4eb21e86f0f3bcade18dbba1c1f75ce` | 0.24.0 |
| `AnyvocProcessorTests.exe` | `44c1051d68ad40be46f3d70c7079ac15a3e67f4b1aa765dcb72ee6e619548d3b` | 0.24.0 |
| `AnyvocEngineTests.exe` | `5c1557131201fbcd1625f3046eddfd491fe7167f554f33ca28b61d6c70c2c2df` | 0.24.0 |
| `AnyvocWavetableTests.exe` | `bc6e36a20f6c326d0efd551c8f56b733959c492b1c1266b83b2b832e45cfeab0` | 0.24.0 |
| `AnyvocSfzTests.exe` | 打包时以 `dist/Anyvoc-0.24.0-PackageVerification.json` 为准 | 0.24.0 |
| `AnyvocPresetLibraryTests.exe` | `50be8bab897111f763b09bebe8117669fff797e4a9ba4c5e1131e6b7a20e7b6a` | 0.24.0 |
| `AnyvocSpectralTests.exe` | `5b46c7159f2ba6e636f8d01d850cc285481540fc3f0e9c31bd13664c9303f154` | 0.24.0 |
| `AnyvocRealtimeProbe.exe` | `fcc1c3d2cca5179864d66f778f562291db0aa945e69630c12722a4863f13dd0c` | 0.24.0 |

包内二进制的权威哈希以 `dist/Anyvoc-0.24.0-PackageVerification.json` 为准。

## 四、诚实披露与证据边界

1. **变调不守恒单分音电平**。上移时部分分音落在输出 bin 之间，两侧按不同分析相位相加只部分相长。实测 500 Hz 脉冲串升 12 半音后，3 的倍数谐波达解析值 0.97 倍、其余约 0.52 倍。音乐性质（整族移动、保持有序、间隙为空、无残留）是对的，但「升八度后响度一致」的期待会落空。这是相位声码器的固有性质，**不是**可以靠调参修掉的缺陷。
2. **Unison 对频谱振荡器无效**。`spectralOscillator` 只读 unison 索引 0。理由写在 [SPECTRAL.md](SPECTRAL.md) 第六节第 4 条：7×unison×3 振荡器×36 KB 的谱状态放不下。界面没有为此加提示——这是**界面诚实度上的已知缺口**。
3. **20 秒、单声道**。多声道源在分析前被平均成单声道，立体声信息不进频谱图。96 kHz 会话下 20 kHz 以上没有分析内容（几何固定）。
4. **`oscNMode` 仍是三项**，第五态靠额外开关。这是为了不改变 0.19–0.23.x 工程的归一化映射而付的明确代价，与 3B 的 Multisample 同构。
5. **实机回调只测了一条路径**。[REALTIME-0.24.0.md](REALTIME-0.24.0.md) 是共享模式 WASAPI、48 kHz / 256 帧、Unison 1、三个振荡器全频谱、16 复音、60 秒**单次**采集。没有三轮重复、没有 ASIO 独占、没有「高 Unison + 三频谱」的组合，也没有放声或录音来检测可听丢块。探针自己写明 `no allocation/lock-freedom or audible-dropout claim`。
6. **云端 CI 已在 `38204c43` 重新登记**。`main` = `38204c43`（`Merge Stage 3C: the spectral source`）的运行 [`46375884843`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46375884843) success，20 分 4 秒，269 组（81／149／12／8／6／13）+ 20／12／7／27 项工具自检，7 成员附件 13,805 字节归档为 `docs/github-ci-0.24.0-*`，详见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md)。云端**不运行** pluginval、不生成预览图、不比较演示 WAV、不接触声卡，因此它无论如何都不会改变本报告里其它任何结论。
7. **`ampeg_*` 的边界**：只有文件真正写过 `ampeg_*` 的区域才有自己的包络；未写过的区域继续用全局 AMP ENVELOPE。因此「每个区域一条独立包络」这句话的准确形式是「写过 `ampeg_*` 的区域各有一条」。逐区域包络**不**参与滤波器包络、也不参与任何调制目的地。
8. **合成器层面未验证的形态**：频谱源在 Mono／Legato／Glide 下的行为没有专门的用例；`ampeg_*` 与 Unison 的交互没有专门用例（Unison 对频谱本就无效）。
9. **未替代的人工与外部硬件边界**：真人耳朵主观听音、物理外接 MIDI／MPE 控制器、ASIO 独占低延迟、主流 DAW 工程操作、macOS／AU／AAX 仍属独立证据类别。独立版里手工走「导入 WAV → 切第五态 → 拖 POSITION → SAVE → 退出 → 重启 → LOAD」的原生验收仍未完成。
10. **逐字节回归的覆盖范围**：四份演示与 27 份缓存 fixture 证明这些固定信号未被改动；它们**不**包含频谱内容，因此不构成「任意频谱音色未变」的证据——频谱是**新增路径**，本来就没有历史基线可比。
