# Anyvoc 0.24.0 实机实时回调报告（频谱声源 · 16 复音）

记录日期：2026-11-30。本报告是 Stage 3C 的**声卡回调**证据：不是离线渲染，也不是静音探针的推算，而是一次真实的 Windows Audio（共享模式）输出流采集。

## 一、被测负载

`AnyvocRealtimeProbe.exe --case spectral`（源码 [Tests/RealtimeProbe.cpp](../Tests/RealtimeProbe.cpp)）。

- **16 复音**同时发声，MIDI note 48…63，起始间隔 17 样本。
- **三个振荡器全部为频谱模式**，每个都挂一段 3 秒单声道 PCM24 WAV，公式
  `.25·sin(2π·220t) + .12·sin(2π·663t) + .06·sin(2π·1180t)`（48 kHz），SHA-256 `6063ae45b101e4867782d400ea44fa53b212b336d2a708ec6e3ec9e4d40e6dd4`。
- 三个振荡器分别用 **SPEED = 1.0 / 0.25 / 2.0**、**FORMANT = 0 / +7 / −5 半音**、**TILT = 0 / −0.6 / +0.7**。
  这样每一块都同时跑到：重叠相加、帧复制分支（0.25×）、帧插值分支（2×）、共振峰分支与倾斜分支。
- **Unison 固定为 1**。频谱只读 unison 索引 0，写大 unison 只会增加初始化成本、让成绩虚高。
- 所有效果器干湿比置零，滤波器关，排除无关开销。

## 二、设备与设置

| 项 | 值 |
| :--- | :--- |
| 设备类型 | Windows Audio（共享模式 WASAPI） |
| 设备 | `扬声器 (NICEHCK HiFi Audio)` |
| 采样率 | 48,000 Hz |
| 缓冲区 | 256 帧 |
| 输出声道 | 2（输入 0） |
| 输出延迟（设备报告） | 256 样本 |
| 预热 | 3.0 秒（不计入统计） |
| 采集时长 | 60.0 秒 |
| 计入统计的回调 | **11,250** 次（另有 563 次在预热与收尾期，共 11,813 次进入回调） |
| 实际渲染帧数 | **2,880,000**（60.0 秒音频） |

**回调节拍预算 = 256 / 48000 = 5.333 ms。**超过它的回调意味着这一块必须在驱动下一次要数据前落后，属于真实的调度或计算超支。

## 三、结果

### 3.1 处理耗时（`process` = 仅 `processBlock`）

| 指标 | 毫秒 | 占预算 |
| :--- | :--- | :--- |
| 均值 | **1.3959** | 26.2% |
| p50 | 1.1395 | 21.4% |
| p95 | 2.4285 | 45.5% |
| p99 | **3.0434** | **57.1%** |
| 最大 | 5.8284 | 109.3% |
| 超预算回调 | **6 / 11,250** | 0.053% |

### 3.2 整体回调主体（`body` = 处理 + 硬件清零 + MIDI 生成 + 输出检查）

| 指标 | 毫秒 |
| :--- | :--- |
| 均值 | 1.3971 |
| p50 | 1.1430 |
| p95 | 2.4297 |
| p99 | 3.0456 |
| 最大 | 5.8321 |
| 超预算回调 | 6 |

`body - process` 的均值只有 **0.0012 ms**，说明探针自身的开销（MIDI 生成、输出检查、硬件清零）在频谱负载下可以忽略。

### 3.3 调度间隔（`interval` = 回调入口到下一次回调入口）

| 指标 | 毫秒 |
| :--- | :--- |
| 均值 | 5.3334 |
| p50 | 7.5853 |
| p95 | 9.9958 |
| p99 | 10.0089 |
| 最大 | 10.0909 |

均值与 5.333 ms 的理论节拍吻合，说明这 60 秒里**没有系统性的时钟漂移**。p50/p95 高于均值是共享模式 WASAPI 的典型特征：驱动成对抛块，间隔在 5 ms 与 10 ms 之间交替。

### 3.4 输出与设备

| 项 | 值 |
| :--- | :--- |
| 有限样本 | 5,760,000 |
| 非有限样本 | **0** |
| 非零样本 | 5,760,000（全程有声，不是静音跑分） |
| RMS | 0.00532 |
| 峰值 | 0.02337 |
| 硬件清零后残留非零 | **0** |
| 管理器估计的 overrun | 6（与超预算回调数一致） |
| 原生 xrun 计数 | **不支持**——Windows Audio 共享模式没有 xrun 上报，故 `native_supported: false`、`native_delta: null` |

## 四、怎么读这组数

1. **p99 用掉约 57% 的预算**。这不是「很轻松」，也不是「快撑不住」。频谱重合成是三个振荡器 × 16 声部 × 每样本 1025 bin 级的相位运算，在共享模式 256 帧下留出约 43% 余量，属于可用的实时性能。
2. **6 次超预算不等于 6 次听得见的爆音**。共享模式 WASAPI 有驱动侧缓冲，短时超支会被吸收；`hardware_nonzero_after_clear = 0` 说明硬件缓冲没有被残留样本污染。本报告**不**主张「零爆音」——探针不放声、不录音，没有做听感或丢块检测。
3. **最大值 5.83 ms 略超预算**。这是单次离群，与 p99 的 3.04 ms 相差近一倍，形态上是典型的一次线程调度抖动，而不是负载本身需要的算力。
4. **Unison = 1 是这条数据的边界**。把 Unison 推高不会让频谱更贵（它只读索引 0），但**会让初始化更贵**，因此本报告的余量不能外推到「高 Unison + 三个频谱振荡器」的组合。

## 五、证据文件

| 文件 | 内容 |
| :--- | :--- |
| `build/realtime-0.24.0/spectral-60s.json` | 完整报告（schema 含 `summary`、`parameters` 1,338 项快照、`workload`、`device_xruns`、`limitations`）。 |
| `build/realtime-0.24.0/spectral-60s.csv` | 逐回调的 `process`／`body`／`interval` 明细（11,813 行）。 |

`parameters` 数组完整录下了 1,338 个参数在采集时刻的归一化值与 plain 值，其中尾部 12 项为 `osc{1,2,3}Spectral`／`SpectralSpeed`／`SpectralFormant`／`SpectralTilt`，可用于复现这一组设置。

## 六、`limitations`（探针自己写下的原话）

> No sound played or recorded; no native output-only WASAPI xrun support expected; no allocation/lock-freedom or audible-dropout claim. Final finite output does not inspect values before engine sanitisation. Warmup excluded; output-buffer validation and recording add probe overhead. Manager estimates include warmup, outer manager work and a short post-capture detach margin.

译：不放声、不录音；不期待 Windows Audio 共享模式有原生 xrun 上报；**不**主张「无分配／无锁」或「无可听丢块」；输出在引擎消毒之前不检查数值；预热已排除；输出缓冲校验与记录本身带探针开销；管理器的 overrun 估计包含预热、外层管理器工作与采集结束后短暂分离的余量。

## 七、与历史版本的关系

| 版本 | 报告 | 说明 |
| :--- | :--- | :--- |
| 0.20.2 | [REALTIME-0.20.2.md](REALTIME-0.20.2.md) | 8 场景 × 60 秒 × 3 轮，默认路径。 |
| 0.20.4 | [REALTIME-0.20.4.md](REALTIME-0.20.4.md) | 同上，版本更新。 |
| 0.21.0 | [REALTIME-0.21.0.md](REALTIME-0.21.0.md) | 同上。 |
| 0.22.0 | [REALTIME-0.22.0.md](REALTIME-0.22.0.md) | 同上；0.23.0 与 0.23.5 沿用（多采样与默认路径共用读取路径，默认工程不含 `.sfz`）。 |
| **0.24.0** | **本报告** | **新增 `spectral` 用例**。0.23.x 的默认路径结论仍然有效，但频谱模式是**新路径**，必须单独测量——所以这一版没有沿用旧数据。 |
