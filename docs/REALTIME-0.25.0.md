# Anyvoc 0.25.0 实机实时回调报告（满载效果机架 与 三总线 · 16 声部）

记录日期：2026-11-30。本报告是 Stage 4A 的**声卡回调**证据：不是离线渲染，也不是静音探针的推算，而是一次真实的 Windows Audio（共享模式）输出流采集。

## 一、被测负载

`AnyvocRealtimeProbe.exe --case rack-fx`（源码 [Tests/RealtimeProbe.cpp](../Tests/RealtimeProbe.cpp)）。

- **16 复音**同时发声，MIDI note 48…63，起始间隔 17 样本。
- **八个机架槽位全部占满**，顺序为：

  | 槽位 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
  | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
  | 效果 | Drive | Chorus | Delay | Reverb | EQ | Compressor | Phaser | EQ |

  这是固定串联从未允许过的形态：**一次回调里跑八级效果**，其中 EQ 出现两次、压缩器与 Phaser 各自一次。
- **三总线同时路由**：`Osc A` 留 Main，`Osc B` 与 `Sub` 去 Bus 2，`Osc C` 与 `Noise` 去 Bus 1；`bus2Level = 1.2`、**`bus2Send = 0.6`**（Bus 2 有 40% 走并行干路），其余总线全串行。
- 参数：`drive .55`、`chorus .45`、`delayMix .40`／`delayTime .28 s`／`feedback .45`、`reverb .40`／size `.70`、EQ `−4 / +5 / −3 dB`／中频 `1800 Hz`、压缩 `−18 dB / 6:1 / 8 ms / 250 ms / +3 dB`、Phaser `1.1 Hz / .70 / 1200 Hz / .45 / 6 级`。
- 三个振荡器各 `.22`，`Sub .12`，`Noise .10`——**都是为了把十六个声部撑起来，而不是为了把参数推到极端**。测试的是「满载机架在正常音乐设置下的成本」，不是「所有旋钮拧到头」。
- 所有振荡器为默认波形模式（非频谱、非多采样），滤波器关，排除无关开销。

## 二、设备与设置

| 项 | 值 |
| :--- | :--- |
| 设备类型 | Windows Audio（共享模式 WASAPI） |
| 设备 | `扬声器 (NICEHCK HiFi Audio)` |
| 采样率 | 48,000 Hz |
| 缓冲区 | 256 帧 |
| 输出声道 | 2（输入 0） |
| 输出延迟（设备上报） | 256 样本 |
| 预热 | 3.0 秒（不计入统计） |
| 采集时长 | 60.0 秒 |
| 计入统计的回调 | **11,250** 次（另有 563 次在预热与收尾期，共 11,813 次进入回调） |
| 实际渲染帧数 | **2,880,000**（60.0 秒音频） |

**回调节拍预算 = 256 / 48000 = 5.333 ms。**超过它的回调意味着这一块必须在驱动下一次要数据前落后，属于真实的调度或计算超支。

## 三、结果

### 3.1 处理耗时（`process` = 仅 `processBlock`）

| 指标 | 毫秒 | 占预算 |
| :--- | :--- | :--- |
| 均值 | **0.5574** | 10.5% |
| p50 | 0.5326 | 10.0% |
| p95 | 0.6899 | 12.9% |
| p99 | **0.9077** | **17.0%** |
| 最大 | 1.5895 | 29.8% |
| 超预算回调 | **0 / 11,250** | 0% |

### 3.2 整体回调主体（`body` = 处理 + 硬件清零 + MIDI 生成 + 输出检查）

| 指标 | 毫秒 |
| :--- | :--- |
| 均值 | 0.5586 |
| p50 | 0.5338 |
| p95 | 0.6916 |
| p99 | 0.9097 |
| 最大 | 1.5938 |
| 超预算回调 | **0** |

`body − process` 的均值只有 **0.0012 ms**，说明探针自身的开销（MIDI 生成、输出检查、硬件清零）在满载机架下可以忽略。

### 3.3 调度间隔（`interval` = 回调入口到下一次回调入口）

| 指标 | 毫秒 |
| :--- | :--- |
| 均值 | 5.3334 |
| p50 | 9.3275 |
| p95 | 9.9942 |
| p99 | 10.0139 |
| 最大 | 10.1519 |

均值与 5.333 ms 的理论节拍吻合，说明这 60 秒里**没有系统性的时钟漂移**。p50/p95 高于均值是共享模式 WASAPI 的典型特征：驱动成对抛块，间隔在 5 ms 与 10 ms 之间交替。**有符号抖动（signed jitter）**：均值 `+0.0000979 ms`、最小 `−4.8069 ms`、最大 `+4.8186 ms`——正负几乎对称，是成对抛块的直接后果，不是漂移。

### 3.4 输出与设备

| 项 | 值 |
| :--- | :--- |
| 有限样本 | 5,760,000 |
| 非有限样本 | **0** |
| 非零样本 | 5,760,000（全程有声，不是静音跑分） |
| RMS | 0.06218 |
| 峰值 | 0.26734 |
| 硬件清零后残留非零 | **0** |
| 管理器估计的 overrun | **0** |
| 原生 xrun 计数 | **不支持**——Windows Audio 共享模式没有 xrun 上报，故 `native_supported: false`、`native_delta: null` |

## 四、怎么读这组数

1. **八级效果 + 三总线在 256 帧下只用掉预算的 10.5%（均值）、17%（p99）**。这是本版最想要的数字：机架不是「省着用才有余量」的形态，满载、双 EQ、压缩器 + Phaser、加上被拆成三份的滤波器状态与 `bus2Send = 0.6` 的串并混合，仍然留出八成余量。
2. **0 次超预算，而 0.24.0 的频谱负载是 6 次**。这不是「本版更快」——两者负载完全不同（那一次是三个振荡器全频谱模式 × 16 声部，这一次是默认波形 × 16 声部 + 八级效果）。**不要把这两组数横着比**。能横着比的是 p99 占预算的比例，而本版这一条明显更宽。
3. **最大值 1.5895 ms 仍只有预算的 29.8%**。0.24.0 的离群值曾略超预算（5.83 ms / 109%），这一版没有出现接近预算的离群——同样不能外推成「机架比重合成都轻」。
4. **重排的 5 ms 交叉淡化没有被这一组数据覆盖**。采集过程中**槽位顺序一次都没变**，所以这里是最坏情况里的「满载稳态」，不是「满载且持续重排」。淡化窗口内两条链各跑一遍，理论上会把 `process` 推到约两倍；以 p99 `0.9077 ms` 计的粗算仍在预算之内，但**这是推算，不是测量**。已写入 [FX_RACK.md](FX_RACK.md) 第十节第 2 条与 [VALIDATION-0.25.0.md](VALIDATION-0.25.0.md) 第四节第 5 条。
5. **`bus2Send = 0.6` 让 Bus 2 在机架里走 60%、在机架后直接汇入 40%**。这是唯一被专门测到的非纯串行路径；`send = 0`（纯并行）与 `send = 1`（纯串行）的差别由处理器用例覆盖，不靠这一组数据。

## 五、证据文件

| 文件 | 内容 |
| :--- | :--- |
| `build/realtime-0.25.0/rack-fx-60s.json` | 完整报告（schema 含 `summary`、`parameters` 1,371 项快照、`workload`、`device_xruns`、`limitations`），138,592 字节，SHA-256 `a90119cd962f379de0389167b6c57d4d62c1380115ff725159095d82e633fb40`。 |
| `build/realtime-0.25.0/rack-fx-60s.csv` | 逐回调的 `process`／`body`／`interval` 明细（11,813 行），1,709,090 字节，SHA-256 `eafbddf70f1e70f25f3206f7a40e60d278811522a5db81a06f11ef6951edb660`。 |
| `build/realtime-0.25.0/rack-fx-analysis.json` | `analyze_realtime_probe.py` 的一致性校验结果：`status: PASS`、`measurementValid: true`、`failures: []`、`observedPerformance.process.over_budget_callbacks: 0`。 |
| `build/realtime-0.25.0/analyzer-self-test.json` | 分析脚本自检（参数量口径 1,371）。 |

`parameters` 数组完整录下了 1,371 个参数在采集时刻的归一化值与 plain 值，其中包含全部 8 个 `fxSlot`、四个 EQ、五个压缩器、五个 Phaser 与全部 11 个总线参数，可用于复现这一组设置。

## 六、`limitations`（探针自己写下的原话）

> No sound played or recorded; no native output-only WASAPI xrun support expected; no allocation/lock-freedom or audible-dropout claim. Final finite output does not inspect values before engine sanitisation. Warmup excluded; output-buffer validation and recording add probe overhead. Manager estimates include warmup, outer manager work and a short post-capture detach margin.

分析脚本另附六条：

> Checks consistency of supplied records; hashes bind these inputs but do not independently attest the binary or physical device. / Body timing ends before final record publication and excludes device/driver work outside the probe callback. / Interval jitter is callback-entry spacing, not a hardware clock or proof of audio dropouts. / Native xrun -1 means unsupported; manager estimates and elapsed-time budgets are different observations. / Pre-clear finite/nonzero checks inspect processor output, not all internal DSP values; production output already sanitises non-finite values. / Output was intentionally silenced; no listening, playback PCM capture, DAW validation or zero-allocation claim is made.

译：不放声、不录音；不期待 Windows Audio 共享模式有原生 xrun 上报；**不**主张「无分配／无锁」或「无可听丢块」；输出在引擎消毒之前不检查数值；预热已排除；输出缓冲校验与记录本身带探针开销；管理器的 overrun 估计包含预热、外层管理器工作与采集结束后短暂分离的余量。分析脚本只校验所给记录的内部一致性，哈希绑定输入但不独立证明二进制或物理设备；间隔抖动是回调入口间距，不是硬件时钟，也不构成爆音证据。

## 七、与历史版本的关系

| 版本 | 报告 | 说明 |
| :--- | :--- | :--- |
| 0.20.2 | [REALTIME-0.20.2.md](REALTIME-0.20.2.md) | 8 场景 × 60 秒 × 3 轮，默认路径。 |
| 0.20.4 | [REALTIME-0.20.4.md](REALTIME-0.20.4.md) | 同上，版本更新。 |
| 0.21.0 | [REALTIME-0.21.0.md](REALTIME-0.21.0.md) | 同上。 |
| 0.22.0 | [REALTIME-0.22.0.md](REALTIME-0.22.0.md) | 同上；0.23.0 与 0.23.5 沿用（多采样与默认路径共用读取路径，默认工程不含 `.sfz`）。 |
| 0.24.0 | [REALTIME-0.24.0.md](REALTIME-0.24.0.md) | 新增 `spectral` 用例（三振荡器全频谱 × 16 声部）。 |
| **0.25.0** | **本报告** | **新增 `rack-fx` 用例**（八槽满载 + 三总线）。0.24.0 的频谱结论仍然有效，但**机架与总线是另一条路径**，成本结构完全不同——所以这一版没有沿用旧数据，也没有把两组数横着比。 |
