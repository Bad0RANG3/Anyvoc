# 质量档位与过采样合同（0.27.0）

Stage 5 的第二项交付。**本文的每一条数字都来自 `docs/reports/` 里的实测报告**，报告可以由 `AnyvocEngineTests` 重新生成：

| 报告 | 生成命令 | 内容 |
| --- | --- | --- |
| `filter-response-0.27.0.json` | `--filter-report OUT` | 4 采样率 × 7 模型 × 2 斜率，56 case |
| `quality-aliasing-0.27.0.json` | `--quality-report OUT` | 2 采样率 × 6 fixture × 3 档位，12 case |
| `quality-cost-0.27.0.json` | `--quality-cost OUT` | 3 档位的渲染耗时 |
| `quality-matrix-0.27.0.json` | `python scripts/run_quality_matrix.py --output DIR` | 真机声卡 16 组合 |

## 1. 三个档位做了什么

| 档位 | 控制网格 | 读表内核 | Drive 级过采样 | 实测代价（相对 Normal） |
| --- | --- | --- | --- | --- |
| `Draft` | 32 样本（48 kHz 下 1.5 kHz） | 强制线性 | 无 | **0.945×** |
| `Normal` | 16 样本（3 kHz） | 由 `osc.highQuality` 决定 | 无 | 1.000× |
| `High` | 8 样本（6 kHz） | 由 `osc.highQuality` 决定 | **4×**（`filterHalfBandPolyphaseIIR`，整数延迟） | **1.152×** |

**只有 Drive 级有真实过采样器**。这不是偷懒，是实测结论：`quality-aliasing-0.27.0.json` 里，High 对所有非 Drive fixture 的收益都在 **±0.035 dB** 以内（等于零），对 Drive 在 44.1 kHz 下是 **+12.07 dB**。给没有折叠的级联硬塞过采样只会增加开销。

## 2. 混叠实测

`--quality-report` 在 44.1 与 96 kHz 各跑六个 fixture（24 点 Hann 分析，五 bin notch 围绕每个 partial，截止 20 kHz）：

| fixture | 44.1 kHz Draft | Normal | High | High 相对 Normal |
| --- | --- | --- | --- | --- |
| `drive 0.9 C5`（drive 90%） | −41.55 dB | −41.55 dB | **−53.61 dB** | **+12.07 dB** |
| `saw C6 HQ` | −53.70 dB | −53.70 dB | −53.70 dB | ≈ 0 |
| `fm 2.5 C5`（warpMode 3） | −36.29 dB | −36.29 dB | −36.30 dB | ≈ 0 |
| `fold 0.85 C6`（warpMode 6） | −27.21 dB | −27.21 dB | −27.21 dB | ≈ 0 |
| `sync 0.85 C6`（warpMode 4） | −31.63 dB | −31.63 dB | −31.62 dB | ≈ 0 |
| `sweep C4`（滤波包络扫频，控制率 fixture） | −57.06 dB | −57.06 dB | −57.05 dB | ≈ 0 |

96 kHz 下 Drive 的三档位都是 −54.39 dB——那里折叠已经落在 20 kHz 之上，过采样无事可做。这正是 Exit Gate 要求"明确标示适用场景"的意思。

## 3. Draft 为什么不改变混叠

**Draft 对所有 fixture 与 Normal 逐位相同。** 它的两个作用都是时序/内核性质的：

1. 控制网格从 16 样本放宽到 32：只影响**控制率驱动**的参数（滤波器包络扫频、LFO 深度），对静态音色的频谱没有影响；
2. 强制线性读表内核：只在 `osc.highQuality = true` 时才存在差异，而默认是关闭的。

所以"混合所有 fixture 一起比"会得出 Draft 无用的结论——这是**正确的测量**，报告里也已如实写明。要观察 Draft，必须开 HQ 并看控制率 fixture，`quality-aliasing-0.27.0.json` 的 `note` 字段就是这么写的。

## 4. 代价（`quality-cost-0.27.0.json`）

同一台机器、同一进程，16 声部 × 3 振荡器 × unison 3、drive 80%，48 kHz / 256 帧，1 秒音频，三次取最好：

| 档位 | 每秒音频的渲染耗时 | 相对 Normal |
| --- | --- | --- |
| Draft | 103.3 ms | 0.945× |
| Normal | 109.4 ms | 1.000× |
| High | 126.0 ms | **1.152×** |

**High 的代价是 +15.2%，买到的只有 Drive 级那 12 dB。** 不开 Drive 时 High 纯亏 15%——这正是要把档位做成可选的原因。

## 5. 实时档位 vs 离线渲染档位

`qualityTier` 是实时档；`renderQualityTier`（`Follow` / `Draft` / `Normal` / `High`）只在 `AudioProcessor::isNonRealtime()` 为真时生效。`processBlock` 每块调用 `engine.setOfflineRendering (isNonRealtime())`。

- `Follow`（默认）：离线渲染用与实时相同的档位，导出与监听一致；
- 显式指定：离线渲染用另一档，实时保持设置；
- **开关只决定读哪个档，不改用户保存的内容**——`qualityTier` 与 `renderQualityTier` 都存在工程里。

## 6. 采样率时序开关（`sampleRateInvariance`，默认关闭）

这是 Stage 5C 的产物，也是本阶段最需要解释的一条。控制网格与交叉淡化窗口原本是**固定样本数**，于是 96 kHz 下每秒的控制更新次数只有 48 kHz 的一半。修复是把这三个窗口按 `sampleRate / 48000` 缩放。

**但缩放会改变 44.1 / 96 kHz 的渲染结果**，而 27 份冻结缓存回归（`build/frozen-0.20.4-cache-regression`）是逐字节比对：48 kHz 的 9/9 文件一致，44.1 与 96 kHz 的 0/9 一致。所以：

- `sampleRateInvariance = false`（默认）→ 走 0.20.4 的定点样本数，**缓存回归保持 PASS**；
- `sampleRateInvariance = true` → 时序随速率缩放，`getControlInterval() / sampleRate` 在所有采样率上相等。

`testSampleRateInvarianceMatchesAcrossRates` 用"每秒控制更新次数"做判据（44.1 与 96 kHz 上必须落在 48 kHz 的同一值 ±1 个样本的量化误差内），而不是用 rms——开关对 rms 的影响只有 1e-5 相对量级，**无法作为判据**。

## 7. 真机声卡压测（`quality-matrix-0.27.0.json`）

本机声卡（WASAPI 共享，输出独占，流保持静音）只协商 **48000 Hz**。请求 44.1 / 88.2 / 96 kHz 的 12 个组合全部被设备明文拒绝（`Device did not honour requested rate/buffer (actual 48000 Hz / 480 frames)`），64 / 128 帧也被拒（设备最小 144 帧）。**这些是拒绝，不是"已测量"**，报告里逐个记录。

真正测到的 2 个组合（48 kHz）：

| 缓冲 | 档位 | 回调均值 | p99 | 最坏块 | 超预算 |
| --- | --- | --- | --- | --- | --- |
| 256 | Draft | 0.822 ms | 1.392 ms | 2.222 ms | **0** |
| 256 | Normal | 0.862 ms | 1.440 ms | 2.316 ms | **0** |
| 256 | High | 0.959 ms | 1.423 ms | 2.580 ms | **0** |
| 512 | Draft | 1.630 ms | 2.461 ms | — | **0** |
| 512 | Normal | 1.717 ms | 2.782 ms | — | **0** |
| 512 | High | 1.985 ms | 3.319 ms | — | **0** |

**`Normal` 在 48 kHz / 256 帧下零超预算**（Exit Gate 的要求），`High` 同样零超预算但更贵。真机上的档位排序（Draft < Normal < High）与离线报告一致，这是两份独立测量互相印证。

## 8. 已知限制（不虚标）

- **Warp/FM/Fold 没有过采样**：它们是逐样本查表，没有可供过采样的差分方程。文档里 `DEVELOPMENT_PLAN.md` 的原文提到"覆盖振荡器 Warp/FM"，本版**没有做到**，只有 Drive 与非线性滤波级被覆盖。
- **只有 4× 一档**：`High` 固定 4×，没有 2×。
- **`High` 不是"无损零开销"**：+15.2% 的渲染时间，且只在开 Drive 时有收益。
- **44.1 / 88.2 / 96 kHz 的时序影射在未来**：渲染本身在三个采样率上都正确（音高、包络、稳定性都过测试），但**冻结缓存只覆盖 48 kHz 的逐字节一致**。开关默认关闭是刻意的保守选择。
- **声卡矩阵只有 48 kHz**：本机端点不支持其他采样率，其余组合是设备拒绝，不能算作"已验证"。
