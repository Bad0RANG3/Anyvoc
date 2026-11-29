# Anyvoc 扩展调制目标 DSP 与状态合同（MODULATION_TARGETS_V2 · 0.22.0 / Schema 15）

本文档定义 Stage 2（`0.22.0`）新增的 **32 个扩展调制目标（编号 `36..67`）** 的参数编码、优先级、物理单位、更新频率、越界钳位及全局 FX 复音聚合合同。

## 一、向后兼容与宿主参数追加合同

1. **前缀永久冻结**：`0.20.x–0.21.0` 的全部 **1,256 个宿主参数**（下标 `0..1255`）、**25 个调制源（`0..24`）**、**36 个历史调制目标（`0..35`）** 与 **28 个工厂音色** 零修改、零重排。
2. **尾部追加（下标 `1256..1319`，总计 `1,320` 个宿主参数）**：
   - 为每条路由 `N = 1..32` 顺序追加两个 `VersionHint = 15` 参数：
     - `modNExtEnabled`（`AudioParameterBool`，默认 `false`）
     - `modNExtTarget`（`AudioParameterChoice`，共 32 项 `0..31` 对应目标 `36..67`，默认 `0`）
   - `storedRouteFieldCount` 由 `19` 增至 **`21`**（`publishedRouteFields` 为 `32 × 21 = 672` 个无锁原子槽位，保持 `RoutePublicationScope` 完整镜像单次尝试语义）。
3. **目标银行优先级链（高→低）**：
   `ExtEnabled (36..67)` > `MacroEnabled (28..35)` > `LfoPhaseEnabled (18..27)` > `WarpEnabled (12..17)` > `DestBank (8..11)` > `Dest (0..7)`。切换至低优先级目标时仅关闭高优先级 `Enabled` 标志，保留未激活银行记忆的 `Target` 选择值。
4. **状态 Schema 15 迁移与原子校验**：
   - 加载 `schemaVersion 1..14` 旧预设或宿主状态时，缺省的 `modNExtEnabled` / `modNExtTarget` 自动迁移为默认值 `0`，旧参数与音频输出逐字节不变。
   - 加载 `schemaVersion == 15` 状态时，任何缺失、重复或非有限的 `ExtEnabled` / `ExtTarget` 字段均触发整包原子拒绝，不破坏当前音色或撤销历史。

## 二、新增调制目标逐项 DSP 合同（`36..67`）

记单条路由经极性转换、曲率映射与 AUX 相乘后的有符号贡献为 $v_r \cdot \text{amount}_r$，目标 $d$ 的调制累加和为 $\text{mod}[d] = \sum_{r:\text{dest}=d} v_r \cdot \text{amount}_r$。

| 目标 ID | `ExtTarget` 下标 | 名称 | 绑定宿主参数 | 宿主范围 / 单位 | 偏移缩放公式 | 有效钳位范围 | 更新率与作用域 |
| ---: | ---: | --- | --- | --- | --- | --- | --- |
| 36..38 | 0..2 | `Osc A/B/C Level` | `osc1..3Level` | `0..1`（%） | `base + mod[d]` | `[0, 1]` | 每声部、逐样本；基础电平为 0 但调制后 `>= 1e-5` 时正常唤醒振荡器 |
| 39..41 | 3..5 | `Osc A/B/C Pan` | `osc1..3Pan` | `-1..1` | `base + spread*0.75 + mod[7] + mod[d]` | `[-1, 1]` 等功率声像 | 每声部、16 样本控制率（快源自动升为逐样本 `panControl`） |
| 42..44 | 6..8 | `Osc A/B/C Detune` | `osc1..3Detune` | `0..50 ct` | `base + mod[d] * 50.0` | `[0, 100] ct` | 每声部、16 样本控制率（快源升为逐样本 `pitchControl`） |
| 45..47 | 9..11 | `Osc A/B/C Fine` | `osc1..3Fine` | `-100..100 ct` | `base + mod[d] * 100.0` | `[-100, 100] ct` | 每声部、16 样本控制率（快源升为逐样本 `pitchControl`） |
| 48..50 | 12..14 | `Osc A/B/C Grain Size` | `osc1..3GrainSize` | `0.01..0.50 s` | `base + mod[d] * 0.49` | `[0.01, 0.50] s` | 每声部、逐样本（作用于新生成颗粒窗长及重叠归一化） |
| 51..53 | 15..17 | `Osc A/B/C Grain Density` | `osc1..3GrainDensity` | `2..80 Hz` | `base + mod[d] * 78.0` | `[2, 80] Hz` | 每声部、逐样本（作用于颗粒触发间隔与重叠归一化） |
| 54..56 | 18..20 | `Osc A/B/C Grain Spray` | `osc1..3GrainSpray` | `0..1`（%） | `base + mod[d]` | `[0, 1]` | 每声部、逐样本（作用于新生成颗粒随机中心散布） |
| 57 | 21 | `Sub Level` | `subLevel` | `0..1`（%） | `base + mod[57]` | `[0, 1]` | 每声部、逐样本；基础值为 0 但调制 `> 0` 时正常合成 Sub 正弦 |
| 58 | 22 | `Noise Level` | `noiseLevel` | `0..1`（%） | `base + mod[58]` | `[0, 1]` | 每声部、逐样本 |
| 59..60 | 23..24 | `Filter A/B Key Track` | `filter(2)KeyTrack` | `0..1`（%） | `base + mod[d]` | `[0, 1]` | 每声部、16 样本控制率（快源升为逐样本 `filterA/BControl`） |
| 61 | 25 | `Drive` | `drive` | `0..1`（%） | `base + smoothFx[0]` | `[0, 1]` | 全局 FX 聚合 + 一阶平滑，逐样本饱和与增益补偿 |
| 62 | 26 | `Chorus Mix` | `chorusMix` | `0..1`（%） | `base + smoothFx[1]` | `[0, 1]`（内部 `× 0.65`） | 全局 FX 聚合 + 一阶平滑，16 样本子块更新 |
| 63 | 27 | `Delay Mix` | `delayMix` | `0..1`（%） | `base + smoothFx[2]` | `[0, 1]` | 全局 FX 聚合 + 一阶平滑，逐样本干湿混合 |
| 64 | 28 | `Delay Time` | `delayTime` | `0.03..1.50 s` | `base + smoothFx[3] * 1.47` | `[0.03, 1.50] s` | 全局 FX 聚合 + 一阶平滑，逐样本双精度环形读指针插值 |
| 65 | 29 | `Delay Feedback` | `delayFeedback` | `0..0.85`（%） | `base + smoothFx[4] * 0.85` | `[0, 0.85]` | 全局 FX 聚合 + 一阶平滑，逐样本反馈环路 |
| 66 | 30 | `Reverb Mix` | `reverbMix` | `0..1`（%） | `base + smoothFx[5]` | `[0, 1]` | 全局 FX 聚合 + 一阶平滑，16 样本子块更新 |
| 67 | 31 | `Reverb Size` | `reverbSize` | `0..1`（%） | `base + smoothFx[6]` | `[0, 1]` | 全局 FX 聚合 + 一阶平滑，16 样本子块更新 |

## 三、全局 FX 目标（`61..67`）复音聚合与防拉链噪声规则

效果链位于 16 复音声部混音之后，为双声道共享总线，采用以下确定性聚合合同：

1. **有活动声部时（`activeVoices > 0`）**：对当前样本所有活动声部的 `mod[61..67]` 取**算术平均** $\bar{m}_k = \frac{1}{N_{\text{active}}} \sum_{v \in \text{active}} \text{mod}_v[61+k]$。
   - 当调制源为全局源（Free LFO、未受每声部调制的 Macro、Mod Wheel）时，单音与任意多音和弦下的 $\bar{m}_k$ 严格相等，不会因按下和弦导致效果深度倍增。
   - 当调制源为每声部源（Velocity、Trigger LFO、包络、受调宏）时，各发声声部对称参与平均值计算。
2. **无活动声部时（`activeVoices == 0`，如音符释放后的 Delay / Reverb 尾音阶段）**：使用全局空闲源向量（Free LFO 当前值、平滑基础 Macro、通道 1 Mod Wheel，声部包络与力度为 `0`）评估指向 `61..67` 的路由，确保尾音期间的全局 LFO / Macro 效果调制持续自然演化。
3. **逐样本一阶平滑**：聚合目标值输入与主参数一致的一阶低通平滑器（$\tau = 15\text{ ms}$），消除新声部加入、声部释放结束或参数跳变时的拉链噪声（zipper noise）；当未配置任何指向 `61..67` 的有效路由时，跳过聚合与子块拆分，与 `0.21.0` 保持逐字节一致。
