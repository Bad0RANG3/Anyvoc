# 频谱声源（Spectral Oscillator）

本文件冻结 Anyvoc 频谱声源的算法、参数、延迟、状态格式与**已知限制**。它是 `0.24.0`（Stage 3C）的合同文本：任何一条被改动，都必须同时改动 `Tests/SpectralTests.cpp` 里对应的守护用例，否则 CTest 会失败。

对应源码：[SpectralAnalysis.h](../Source/SpectralAnalysis.h)（缓存、分析器、重合成声部）、[SpectralAnalysis.cpp](../Source/SpectralAnalysis.cpp)、[SynthEngine.cpp](../Source/SynthEngine.cpp) 的 `spectralOscillator`、[PluginProcessor.cpp](../Source/PluginProcessor.cpp) 的频谱参数与状态、[PluginEditor.cpp](../Source/PluginEditor.cpp) 的频谱图。

## 一、它做什么

导入一段录音（WAV，最长 20 秒），Anyvoc 把它变成一张**时间 × 频率的幅度／相位图**，然后让你用键盘去**扫描**这张图：

- **扫描位置决定音色随时间怎么走**，而音高完全由键盘决定。原录音里的一段上升音阶，在你按住 C3 并缓慢推进 `POSITION` 时会变成 C3 上的音色变形，而不是一段 C3 的音阶录音。
- **SPEED** 控制扫描快慢（`0` 冻结在当前位置、`1×` 原速、`4×` 四倍速）。
- **FORMANT** 把频谱的共振峰结构上下移动，**不移动分音栅格**——所以琴键的音高不变、元音／共鸣位置变。
- **TILT** 在 ±1 之间倾斜高频与低频的相对能量，做「变亮／变暗」。

这与 Granular 的根本区别：颗粒是**时域**切片的重排，频谱是**频域**表示的重建。颗粒变调会连同时长一起改；频谱的变调与变速是**两个独立维度**。

## 二、算法

### 2.1 固定几何

| 常量 | 值 | 为什么固定 |
| :--- | :--- | :--- |
| `spectralFftSize` | 2048 | 48 kHz 下 42.7 ms 窗、23.4 Hz 分辨率。 |
| `spectralHopSize` | 512 | 四倍重叠，Hann 的平方和在稳态段恒为常数。 |
| `spectralBinCount` | 1025 | `fftSize / 2 + 1`。 |
| `spectralOnsetSamples` | 1536 | `fftSize - hopSize`。前 32 ms 覆盖它的帧不足四个，需要单独的归一化。 |
| `spectralMaximumFrames` | 8192 | 48 kHz 下 20 秒是 1877 帧、96 kHz 下 3754 帧；按**秒**限长，这个数是绝对上限。 |
| `spectralMaximumSeconds` | 20.0 | 见上。 |

几何**不随会话采样率改变**。这是刻意的：同一份录音在 44.1 kHz 与 96 kHz 的设备上得到**同一张**分析图，扫描的时间语义也相同。代价是 96 kHz 下分析图的上半部分（20 kHz 以上）没有内容。

### 2.2 存储量化

每个 bin 存 **4 字节**：

- 幅度：16 位，表示 `-120…0 dB`（相对满幅正弦的峰值 bin），步进 **0.0018 dB**。
- 相位：16 位，表示一整圈 **1e-4 rad**。

两者都远低于任何分音能显露的差别，而 20 秒单声道文件只花 **15 MB**，不是 30 MB。

**分音的真实频率不存储**。它由相邻两帧的相位差在合成时精确恢复（见 2.4）。这样做的另一个好处是：分析图的字节内容只取决于音频，不取决于任何合成设置，所以它是可以缓存的。

### 2.3 归一化用 Σw²，不是 Σw

Hann 窗以 512 跳步的四倍重叠，其**平方和**恒为 1.5，故稳态缩放是 **2/3**。这一点容易搞错：如果用窗和（Σw = 2.0）归一化，输出会整整高 1.5 倍。`Tests/SpectralTests.cpp` 的 `testPureToneRoundTrip` 用 1:1 原速直接锁住这个电平。

前 1536 个样本（`spectralOnsetSamples`）覆盖它的帧不足四个，`onsetScale[]` 逐样本存好这一段的倒数，所以**重建从第 0 个样本就是满幅**，不会淡入。

### 2.4 相位声码器与同相锁定

标准相位声码器在变调时会让同一分音的各个 bin 各自旋转，结果分音被打散成「相位噪声」。Anyvoc 用 **Laroche–Dolson 同相锁定**：

1. 每帧先找出所有局部峰值（`magnitude[i] > magnitude[i-1] && magnitude[i] >= magnitude[i+1]`）。
2. 两趟爬山把每个 bin 归属到能量最大的邻域峰，得到 `owner[bin]`。
3. **相位累加每区域只做一次**：只有 `owner[bin] == bin` 的 bin 推进相位累加器，其余 bin 从所属峰的相位**推导**自己的相位。

第 3 步是关键。若每个 bin 各自累加，一个覆盖 10 个 bin 的区域就会把相位推进速度放大 10 倍，输出立刻变成噪声。这是实现阶段真实踩过的坑。

### 2.5 独立变速与独立变调

- **变速**：`head = origin + synthesised × speed`，逐帧推导。`speed = 0` 时头不动，输出是冻结的那一帧的持续音。
- **变调**：`pitchRatio = 2^(semitones/12)`，把区域按**源** bin 划分后整体搬到输出 bin。

`pitchRatio < 1`（下移）时，输出 bin 会**比源 bin 密**：一个输出 bin 落不到任何源 bin 上，会被漏掉。实现里让 `width = max(1, round(1/ratio))`，对覆盖区内的**全部源 bin 求和幅度**，且**不乘 ratio**——半速时输出 bin 10 读源 20、输出 bin 11 读源 22，中间那个分音两边都漏不了。

`pitchRatio > 1`（上移）时用线性插值，并按 `sqrt(ratio)` 补增益（这是 500 Hz 升八度实测低 3.8 dB 的标定结果）。

**变调不守恒单分音电平，这是算法固有性质。** 上移时部分分音落在输出 bin 之间，两侧按不同的分析相位相加只部分相长。实测 500 Hz 脉冲串升 12 半音后，3 的倍数谐波达到解析值的 0.97 倍、其余谐波全部约 0.52 倍。音乐上这是对的（整族移动、保持有序、间隙为空、无残留），但它**不是**「电平不变」，任何断言电平守恒的测试都是错的。

### 2.6 零额外延迟

`SpectralVoice::latencySamples = 0`。

帧 f 被写进重叠环的 `f × hop` 处，环在输出样本 t 处被读，**覆盖 t 的所有帧在 t 被读出之前都已写入**。所以没有任何块延迟，也不需要 `setLatencySamples`。起始处的下凹由 `onsetScale` 消除。

这一点由 `Tests/SpectralTests.cpp` 的 `testPureToneRoundTrip` 直接守护：1:1 原速下第 0 个样本就与输入对齐在相位与幅度上。

## 三、参数

每个振荡器新增 4 个宿主参数，version hint **18**，追加在参数表尾部（前 1,326 个参数的下标与归一化映射零重排）。总数 **1,326 → 1,338**。

| 参数 ID | 类型 | 范围 | 默认 | 说明 |
| :--- | :--- | :--- | :--- | :--- |
| `oscN"Spectral"` | Bool | — | `false` | 声源开关。与 `oscNMode` 组合出第五态；`Spectral` **优先于** `Multisample`。 |
| `oscNSpectralSpeed` | Float | 0 … 4，步进 0.001 | 1.0 | 0 = 冻结，1 = 原速，4 = 四倍速。乘数，显示为 `1×`／`0.25×`。 |
| `oscNSpectralFormant` | Float | −24 … +24，步进 0.01 | 0 | 半音。移动共振峰结构，不移动分音栅格。 |
| `oscNSpectralTilt` | Float | −1 … +1，步进 0.001 | 0 | 负值压高频，正值提亮。 |

**`oscNMode` 仍是三项**。第五态由新增的布尔开关承载，与 3B 的 Multisample 完全同构：把第 5 项塞进同一个 choice 会让旧工程保存的归一化值映射到别的模式，属于「悄然改变旧宿主自动化映射」。代价是宿主里单独自动化 `oscNMode` 无法选到 Spectral——必须同时把开关推上去。

**扫描位置不是单独参数**：它复用既有的 `position` 旋钮，因此也能被既有的调制目的地 `mod[o+2]` 调制。**音高不是单独参数**：它复用 `semitone`／`fine` 与 `mod[5]`，因为它们本来就是「移动分音栅格、不改时长」。

## 四、状态格式（schema 18）

频谱**不落盘 STFT**。20 秒单声道要 15 MB，而工程音频预算只有 40 MB；分析图是 `sampleAssets[osc]` 的**确定函数**，存了也是冗余。

状态里只存一个 marker：

```xml
<SPECTRAL osc="0" frames="184" rate="48000"/>
```

恢复时：

1. 先按普通 `<SAMPLE>` 恢复音频。
2. `frames`／`rate` 只用来做边界检查（`frames` 在 2…8192、`rate` 在 8000…192000 且有限），不参与重建。
3. 用恢复出来的音频**重新分析**，得到与前一次逐项相同的缓存。
4. 若只有 marker、没有对应音频，`restoreState` 返回 `false`（**原子拒绝**，不污染当前音色）。

`schemaVersion 17` 的旧状态缺这四个参数时按默认补齐（`Spectral=false`、`Speed=1`、`Formant=0`、`Tilt=0`），因此旧工程加载后第五态不会自己亮起来。

## 五、编辑器

SYNTH 页每个振荡器的模式下拉变成**五项**（Wavetable／Sample／Granular／Multisample／Spectral）。波形显示区在第五态下显示**真实分析得到的频谱图**，不是假动画：

- 横向 = 时间（覆盖整张缓存），纵向 = **对数频率轴**（40 Hz 到 `min(采样率/2, 20 kHz)`）。
- 亮度 = 该帧该 bin 的幅度，按 **−60 dB 动态范围**映射到 0…1。
- 缓存按 `(revision, 控件尺寸)` 三重判据缓存，不重绘时零开销。

**线性频率轴是错的**：早期实现按 `bin/binCount` 线性映射，音乐内容全部压进 90 像素高的图的最底下一行，一段钟声读起来像一块空矩形。对数轴 + dB 亮度是经过预览图检查后修正的结果。

Source Lab 里第五态显示 `SPECTRUM n frames`、`POSITION`／`SPEED`／`FORMANT`／`TILT` 四个控件，以及一段说明「上面的图是你的录音的分析结果，不是画出来的」。

## 六、已知限制（诚实的部分）

1. **最多 20 秒、单声道分析**。多声道源在分析前被平均成单声道；立体声信息不会进入频谱图。
2. **96 kHz 会话下高频无内容**。几何固定在 2048/512，20 kHz 以上的分析图部分为空白。
3. **变调不守恒单分音电平**（见 2.5）。这是相位声码器的性质，不是缺陷，但会让「升八度后响度一致」的期待落空。
4. **Unison 只作用于第一个声部**。频谱重合成是 1025 bin × 8192 帧的重活，7 路 unison × 3 振荡器 × 36 KB 的谱状态放不下，所以 `spectralOscillator` 只读 unison 索引 0。调高 Unison 对这个振荡器没有听感变化。
5. **冻结（SPEED = 0）不保留瞬态**。冻结的是某一帧的稳态谱，敲击类音色的「咔」不会留下。
6. **分析在导入线程完成**，不在音频线程。导入一段 20 秒音频会让界面停顿约 0.1–0.3 秒（依机器而定），这是刻意的取舍：音频线程永远不做分析。
7. **改变扫描速度不会回溯已走的位置**。扫描头由声部逐样本积分，改 `SPEED` 只改变**之后**的快慢；已经走过的路程不会被重新缩放。这是为了让旋钮自动化听起来连续，代价是「先加速再减速」不会回到原位。

## 七、守护用例

`Tests/SpectralTests.cpp` 共 **13 组**，全部通过：

| 用例 | 锁住什么 |
| :--- | :--- |
| `Pure tone round trip` | 1:1 原速下第 0 个样本起就与输入同幅同相（Σw² 归一化 + 零延迟 + onset 修正）。 |
| `Dual tone keeps both partials` | 两个分音的相对幅度与频率都保住了。 |
| `Pulse train keeps its harmonics` | 脉冲串谱的平坦性（5 个谐波在解析值 ±35% 内、谐波间隙 < 35%）、升 12 半音后整族移动且间隙仍为空。 |
| `Sweep tracks the head position` | 扫频源在不同扫描位置上听到的是不同时刻的频率（冻结以 2048 样本周期重复，故用相对比较）。 |
| `Independent pitch and speed` | 变调与变速确实是两个独立维度。 |
| `Frame rate and duration` | 帧数、时长与 2048/512 几何一致。 |
| `Formant shift keeps the pitch` | 共振峰移动后基频不变。 |
| `Tilt changes brightness` | 倾斜确实改变高低频能量比。 |
| `Silent and short input` | 静音与超短输入安全拒绝，不崩溃。 |
| `Sixteen voices stay bounded` | 16 复音输出有界，不爆。 |
| `Cache rejects invalid geometry` | 非法采样率／过短／过长输入被拒绝。 |

处理器侧另有 3 组：`Spectral mode analyses and plays`、`Spectral state roundtrip rebuilds the analysis`、`Spectral state rejections`。

## 八、性能

`Tests/SpectralTests.cpp` 的 16 复音用例实测：2 个振荡器同时频谱重合成 1.0 秒音频，**wall 0.0525 秒**。

真实声卡回调实测（`扬声器 (NICEHCK HiFi Audio)`，48000 Hz / 256 帧，60 秒预热 3 秒，见 [REALTIME-0.24.0.md](REALTIME-0.24.0.md)）：`process` 均值 **1.3959 ms**、p99 **3.0434 ms**、最大 5.8284 ms；预算 256/48000 = **5.333 ms**，p99 用掉约 57%。`over_budget_callbacks` 6 次（共 11250 次计入窗口）。
