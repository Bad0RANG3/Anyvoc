# 滤波模型合同（0.27.0）

本文件是 Stage 5 的**滤波模型**合同：每个模型的代数形式、它在采样率之间如何保持同一响应，以及它不能做什么。质量档位与过采样的合同在 `docs/QUALITY.md`，两者的实测数据在 `docs/reports/filter-response-0.27.0.json` 与 `docs/reports/quality-aliasing-0.27.0.json`。

## 1. 为什么先有 `filterModelSvf`

0.26.0 之前的滤波器是单个状态变量滤波器（SVF），它的输出**逐字节**参与 27 份缓存回归与 G3 四演示的哈希。`filterModelSvf`（枚举值 0）就是那个实现本体，函数名 `processLegacy`，一个字都没有改。因此：

- 默认值 `filterModel = filterModelSvf`，任何旧工程、旧预设、旧自动化曲线渲染出的样本与 0.26.0 完全一致；
- 新模型只能**追加**在枚举尾部（`filterModelCount` 之前），因为枚举值是保存形式；
- 切换模型的瞬间，`FilterNetwork::transition()` 会重置积分器历史——把另一个模型的状态留给新模型是错的，会响一下。

## 2. 七个模型

| 值 | 枚举 | 传递函数要点 | 用途 |
| --- | --- | --- | --- |
| 0 | `filterModelSvf` | 双积分器 SVF，`damping = 2.0 - 1.94 * resonance` | 0.26.0 的原始音色，回归基准 |
| 1 | `filterModelLadder` | 四极零延迟反馈（ZDF）梯形，`k = 4.0 * resonance`，逐极 `tanh` 限幅 | 更陡的滚降与更"厚"的自激 |
| 2 | `filterModelNotch` | `low + high` | 单点陷波 |
| 3 | `filterModelPeak` | `x + damping * band` | 峰值提升 |
| 4 | `filterModelAllpass` | `x - 2 * damping * band` | 只改相位不改幅度 |
| 5 | `filterModelFormant` | 三带并联 SVF，中心 `cutoff * {2.4, 3.9, 5.6}`，权重 `{0.52, 0.38, 0.26, 0.17}` | 元音感共振峰 |
| 6 | `filterModelComb` | 同构，中心 `cutoff * {2.0, 3.0, 4.0}`，权重 `{0.48, 0.30, 0.20, 0.13}` | 更密的梳状染色 |

Ladder 的自激限幅是逐极 `jlimit (-12.0f, 12.0f, ...)` 加反馈路径的 `tanh`，不是事后整体硬夹。Formant/Comb 的多带中心在 `set()` 里用 `tanh` 预乘（`bandG = std::tan (pi * centre / sampleRate)`，`centre` 已被 `sampleRate * 0.45` 夹住），所以它们不会在 96 kHz 上折叠。

## 3. 实测：每个模型到底做了什么

`docs/reports/filter-response-0.27.0.json`（`AnyvocEngineTests --filter-report`，56 个 case：4 采样率 × 7 模型 × 2 斜率）。给 `resonance = 0` 时 `damping = 2.0`（即 Q = 0.5），**二极点低通的 −3 dB 点在标称截止的 0.6436 倍**，48 kHz 实测：

| 模型 | 斜率 | 实测 −3 dB | 通带平坦度（0.2×截止以下） | 每倍频衰减 |
| --- | --- | --- | --- | --- |
| State Variable | 12 dB | 319.6 Hz（标称 500） | 1.51 dB | −10.13 dB |
| State Variable | 24 dB | 217.1 Hz | 3.06 dB | −20.29 dB |
| Ladder | 12 dB | 216.9 Hz | 3.07 dB | −20.29 dB |
| Ladder | 24 dB | 149.4 Hz | 6.14 dB | −40.59 dB |
| Formant | 12 / 24 | 无单一穿越 | 31.02 / 62.18 dB | 多带，不适用 |
| Comb | 12 / 24 | 无单一穿越 | 31.23 / 62.59 dB | 多带，不适用 |
| Notch | 12 | 205.6 Hz | — | +4.8 dB（陷波两侧回升） |
| Peak / Allpass | 任意 | 无 −3 dB 穿越 | — | 不适用 |

**判据不是"截止点等于标称值"**，而是 Stage 5C 的主张：同一模型在不同采样率下必须落在同一个截止点。报告里 `worst_cutoff_error = 0.000355054`（0.036%），对 44.1 / 48 / 88.2 / 96 kHz 全部成立。

## 4. 极端条件下的稳定性

`Tests/EngineTests.cpp` 的 `testFilterModelsSurviveExtremes` 对**每个模型**施加三组敌意输入，任何一组出现 NaN/Inf 或超出 ±1.001 的输出界即失败：

1. **Audio-rate 截止调制**：LFO 2 以满深度接 `Filter A Cutoff`，截止随每个样本移动。判据是渲染结果必须与关闭该路由时**不同**（`audioDifference > 1e-4`），而不是"必须出声"——高通滤波器把截止扫到 20 kHz 时静音是正确行为，第一版判据就错在这里。
2. **满共振**：`resonance = 1.0` 自激后继续空跑 0.5 秒。
3. **敌意突发**：奈奎斯特率（+1/−1 交替）表以 `noise = 1.0` 灌入 `resonance = 0.98` 的 300 Hz 低通。

再加一组跨档位检查（Draft/Normal/High × 同样的调制）确保换档不会引入不稳定。

## 5. 已知限制（不虚标）

- **Formant/Comb 不是"真实共振峰滤波器"**：三条 SVF 并联加权重，没有元音库、没有包络跟随。它给的是固定的三段染色，改 `cutoff` 是整体平移，不是选择元音。
- **Ladder 的自激不是"模拟电路建模"**：`tanh` 限幅加 ZDF 拓扑让它不会发散，但它的谐波结构与任何具体硬件无关。
- **切模型有 5 ms 交叉淡化**：`FilterNetwork::transition` 会重建积分器，切换瞬间的过渡靠淡化遮住，不保证相位连续。
- **斜率只有 12/24 dB 两档**，18 dB 之类需要级联，本版没有做。
- **`filterModel` 不进 `isDualFilterParameter`**：加进去会打乱 v0.12 冻结前缀的索引，`A v0.12 host parameter moved at index 187` 会立刻失败。
