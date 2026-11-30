# Anyvoc 当前状态

核对日期：2026-11-30。**当前版本为 0.25.0（Stage 4A 可重排效果机架与效果总线；自动化门禁全部通过、原生实机手工验收待补）：把原来写死的 Drive→Chorus→Delay→Reverb 顺序升级成八个可重排槽位，新增三段参数 EQ、压缩器与 Phaser，加入 Main／Bus 1／Bus 2 三条效果总线（每个声源与滤波输出可选路由、各自电平与机架发送量、可串可并），槽位改序走 5 ms 交叉淡化因而不需要延迟补偿。参数从 1,338 扩到 1,371、schema 从 18 升到 19，而前 1,338 个宿主参数、默认槽位顺序、28 个工厂音色和四份核心演示的逐字节浮点音频全部零漂移。正式 Release、274 组 CTest、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示逐字节回归、27 份缓存回归逐字节对比、96 张界面预览与发行包校验均已通过；真实声卡 60 秒满载机架回调采集也已入档。** 详见 [0.25.0 验证报告](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md) 与 [实机回调](REALTIME-0.25.0.md)。

本机当前发行版入口为 **`dist/Anyvoc-0.25.0-Windows/Anyvoc.exe`**，最终包校验以包外 `dist/Anyvoc-0.25.0-PackageVerification.json` 为准。此前交付的 `0.24.0`（含 [0.24.0 验证](VALIDATION-0.24.0.md) 与 [频谱声源](SPECTRAL.md)）、`0.23.5`（含 [0.23.5 验证](VALIDATION-0.23.5.md) 与 [SFZ 子集](SFZ_SUBSET.md)）、`0.23.0`（含 [0.23.0 验证](VALIDATION-0.23.0.md) 与 [混叠量化报告](aliasing-report-0.23.0.json)）、`0.22.0`（含 [0.22.0 验证](VALIDATION-0.22.0.md) 与 [8 场景实机回调](REALTIME-0.22.0.md)）、`0.21.0`、冻结的 `0.20.4`（含 [云端 CI 归档](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)）、`0.20.3` 与 `0.20.2` 发行包及档案保持只读。

Anyvoc 已有独立演奏、调音和音色保存能力，当前优先完善独立版体验。它是原创合成器，**尚未达到完整 Serum 2 功能或声音等价，不支持 Serum 预设**。FL Studio 和其他 DAW 仍须分别实测。

## 这次改善了什么

0.25.0 做的是「让效果链的**顺序**成为可编辑的乐句，而不是编译期常量」。

八槽机架：原来的 Drive／Chorus／Delay／Reverb 四个固定级升成 **8 个槽位**，每个槽位可选 Off、Drive、Chorus、Delay、Reverb、EQ、Compressor、Phaser；槽位 1 先跑、槽位 8 最后，空槽直接跳过。新增的三段参数 EQ（低频搁架／中频峰值／高频搁架，0 dB 时塌成逐位直通）、立体声联动的压缩器（阈值／比率／起振／释放／补偿）与近似 Phaser 都是独立可放入任意槽位的级，算法与常数写在 [效果机架合同](FX_RACK.md)。

改序不爆音但也不需要延迟补偿：拖动槽位时引擎把新旧两条链各跑一份，在 **5 ms**（48 kHz 下 240 样本）内线性交叉淡化，因此 `setLatencySamples` 仍是 **0**；`getTailLengthSeconds()` 改为按当前槽位里实际存在的 Delay／Reverb 计算，全部槽位 Off 时只报包络释放。

三条效果总线：每个声源（Osc A／B／C、Sub、Noise）和滤波输出可以选 Main、Bus 1 或 Bus 2，每条总线有自己的电平（0…2）与「过机架」发送量（0…1）。发送量 1 表示该总线全串行过机架，0 表示全并行绕过——因此可以全串行、全并行或任意混合，机架之后、master 软限幅之前汇合。每条总线持有独立的滤波器状态，把输入拆到不同总线不等于把输出线性相加。

向下兼容：默认槽位仍是 `{Drive, Chorus, Delay, Reverb, Off, Off, Off, Off}`，所以新实例、旧工程与 28 个工厂音色开箱即旧顺序；Drive 的应用点从 `synthSample` 搬到机架（算术逐字保留），声部输出仍然只累加一次，否则多声部叠加会在 1 ULP 级别发散——这是本版花最久才定位的一处真实缺陷。

## Stage 4A 验收到哪一步

| 项目 | 当前结论 |
| --- | --- |
| 参数与状态兼容 | 前 1,338 个宿主参数 ID／顺序／范围／默认值／version hint 全部未动，新增 33 个参数（8 个 `fxSlotN` 槽位、4 个 EQ、5 个压缩器、5 个 Phaser、5 个 `bus*` 路由、3 个 `busNLevel`、3 个 `busNSend`，version hint 19）只在尾部；`oscNMode` 仍是三项；schema 17／18 旧状态按默认值补齐，默认槽位即旧串联顺序。 |
| 逐字节声音回归 | Legacy、LFO Motion、Chaos、Macro 四份演示与冻结 0.20.4 基线 **SHA-256 完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）；27 份 raw float32 缓存回归逐字节一致，`audio_bytes_exact: true`。 |
| 顺序与旁通证明 | 新增 `FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder`：空槽是真旁通（全 Off 与空机架逐位相同）、`Drive→Delay` 与 `Delay→Drive` 最大绝对差 > 1e-3、EQ 0 dB 与空机架逐位相同、220 Hz ±12 dB 的 RMS 比值落在 1.35／0.75 之外、压缩器 10:1 相对 1:1 压低 1.4 倍以上、Phaser 不是直通、48000 样本中途改序相邻样本最大跳变 < 0.35。 |
| 总线与延迟上报 | `Rack order, slot bypass, signal buses and declared latency` 断言：五个声源分别路由到 Bus 1 后该总线独有内容、静音总线不串音、Bus 1 与 Bus 2 互相独立、`getLatencySamples() == 0`、状态往返后槽位与总线映射不变。 |
| 实时性能 | 真实声卡 60 秒采集 PASS：`扬声器 (NICEHCK HiFi Audio)`、48 kHz／256 样本、八槽满载（Drive／Chorus／Delay／Reverb／EQ／压缩器／Phaser／EQ）+ 三总线，11,250 次计入回调（总 11,813）／2,880,000 帧；`process` 均值 **0.5574 ms**、p99 **0.9077 ms**、max 1.5895 ms，预算 5.333 ms，超预算 **0** 次，非有限样本 0 个。见 [REALTIME-0.25.0.md](REALTIME-0.25.0.md)。 |
| 正式构建与测试 | 无插桩 Release 成功；**274／274（82／153／12／8／6／13）**，总 221.68 秒。九个 PE 版本均为 0.25.0，`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`。 |
| 插件与界面 | pluginval strictness 5 PASS，seed `0x1cb5a5`；**96 张**预览全量重生成并替换 `docs/images/`（新增 `FX-Stages.png`）。 |
| 机架界面 | FX 页新增 `EFFECT RACK` 卡（8 个槽位下拉 + 每张 legacy 卡的 `SLOT n` 摘要）与 `STAGES & BUSES` 覆盖层（EQ／压缩器／Phaser／总线四分区，空槽旋钮灰化）。列出的操作是下拉框而非拖拽手柄，这一点写在合同里。 |
| 出图暴露的缺陷 | **两处**：机架副标题被槽位下拉压住、Delay 卡的槽位摘要与 MIX 旋钮重叠——都是预览图才看见的，已改坐标。 |
| 1 ULP 发散 | **最难的一处真缺陷**：把 Drive 搬到机架后 27 份缓存回归出现 18/21168 个样本差 1 ULP，首个差异样本全在 3564–3672。根因是声部输出被拆成两次浮点累加（总线贡献 + retrigger tail），不满足结合律；改回一次累加后逐字节复原。 |
| 原生与外部边界 | 仍**未验收**：独立版里手工拖动槽位→SAVE→退出→重启→LOAD；外接 MIDI／MPE 控制器、真人听音、ASIO 独占、DAW 宿主工程、macOS／AU／AAX。本轮不据自动测试、离屏快照或静音探针宣布这些通过。 |

## 冻结的 0.24.0 / 0.23.5 / 0.23.0 / 0.22.0 / 0.21.0 / 0.20.4 证据

[0.24.0 验证记录](VALIDATION-0.24.0.md)保留 269 组、离线 STFT 分析缓存、相位声码器重合成（变速不改音高、变调不改时长、零额外块延迟）、真实频谱图与 SFZ `ampeg_*` 逐区域生效、`0x1cb5a5` pluginval 与云端运行 `46375884843`；[频谱声源](SPECTRAL.md)冻结算法与已知限制；[声卡回调](REALTIME-0.24.0.md)保留 16 复音三振荡器全频谱 60 秒采集；[云端 CI 归档](GITHUB-CI-0.24.0.md)对应 `38204c43`。

[0.23.5 验证记录](VALIDATION-0.23.5.md)保留 252 组、受约束 SFZ 读取器（4 header／22 opcode／30 忽略项／14 条硬性拒绝）、键区与力度层多采样引擎、工程自包含、四态声源与 pluginval seed `0x1cb5a5`；[SFZ 子集](SFZ_SUBSET.md)冻结支持范围；[云端 CI 归档](GITHUB-CI-0.23.5.md)对应 `85edf363`／`68cbd723`／`606b7c6`／`b586b81` 四次运行。

[0.23.0 验证记录](VALIDATION-0.23.0.md)保留 236 组、逐振荡器高质量插值、公式生成器、七种帧工具、14 个混叠量化 case（门禁行改善 16.45 dB）与 pluginval seed `0x50173ef`；[混叠量化报告](aliasing-report-0.23.0.json)与 [AUDIO_QUALITY.md](AUDIO_QUALITY.md) 保留两种度量与逐 case 解释；[云端 CI 归档](GITHUB-CI-0.23.0.md)对应提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a` 的运行 `46310022758`。

[0.22.0 验证记录](VALIDATION-0.22.0.md)保留 230 组、68 个调制目标、schema 15、672 个路由槽位、四演示逐字节与 pluginval seed `0x53014f5`；[0.22.0 实时记录](REALTIME-0.22.0.md)保留 8 场景 × 60 秒 × 3 轮（270,000 块），其中新增的 `matrix-extended` 与 `matrix-fx` 均 0 次超预算；[云端 CI 归档](GITHUB-CI-0.22.0.md)对应提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa` 的运行 `46295228019`。`matrix` 场景的超预算计数在同机 A/B 中由 15 漂到 54 次、均值仅差 0.2%，因此该计数不构成跨版本性能结论。

[0.21.0 验证记录](VALIDATION-0.21.0.md)保留 224 组、四演示逐字节、27 例缓存对比与 pluginval seed `0x63446cc`；[0.21.0 实时记录](REALTIME-0.21.0.md)保留六负载 60 秒三轮（202,500 块）与 144 帧低缓冲、UI 打开并发测量。[0.20.4 候选验证](VALIDATION-0.20.4.md)保留 ARP 私有缓冲改造前后的分配计数（43→0、4,096→0 字节）、12 份 raw float32 回归与 220 组测试；交付时的云端 CI 见 [GITHUB-CI-0.20.4.md](GITHUB-CI-0.20.4.md)。

## 冻结的 0.20.3 / 0.20.2 / 0.20.1 / 0.20 历史验收

[0.20.3 缓存优化记录](VALIDATION-0.20.3.md)保留完整 220 组、27 例精确音频、最终 pluginval、四演示和候选包校验，以及离线部分场景变慢和原生设备失败；[a956 指定 CI](GITHUB-CI-0.20.3.md) SUCCESS。0.20.2 的多通道／重复按键 ARP 修复见[历史验证](VALIDATION-0.20.2.md)与[云端运行](GITHUB-CI-0.20.2.md)（220 PASS）；[0.20.2 实际设备测量](REALTIME-0.20.2.md)保留六种负载各 60 秒三轮的原始证据（矩阵／Lorenz／Rössler／颗粒 27／40／58／81 次超预算，最大回调体 9.4735 ms）。0.20.1 为 **213／213（75／122／10／6）**、pluginval seed `0x3e22679`，见[历史版本记录](VALIDATION-0.20.1.md)与[云端结果](GITHUB-CI-0.20.1.md)。0.20 为 **210 组（75／119／10／6）**，附 PLAY／COPY 原生操作记录与真实退出重启验证，见[0.20 验证记录](VALIDATION-0.20.md)、[云端 210 组](GITHUB-CI-0.20.md)与[重启验证](NATIVE_RESTART-0.20.md)。旧记录与旧 ZIP 不改写。

## 已有能力与主要缺口

下表概括当前实现范围，交付结论仅限上述实际检查。

| 范围 | 已有能力 | 主要边界 |
| --- | --- | --- |
| 声源 | 三个波表／采样／颗粒／多采样／**频谱**振荡器、Sub、Noise；16 复音、1–7 路 Unison；**逐振荡器高质量插值开关**；**SFZ 键区／力度层多采样**（音频嵌入工程）；**相位声码器频谱重合成**（零额外块延迟） | 频谱源上限 20 秒且强制单声道、96 kHz 源在 24 kHz 以上为空；改音高时单分音电平不守恒（相位声码器固有性质）；频谱模式只读 Unison 索引 0，推 Unison 不加厚；`loop_start/loop_end` 不随重采样缩放；单份乐器编码后上限 16 MB、整工程 32 MB；只提供两档读内核，没有按变调比自动切换的带限重采样。 |
| 波表与 Warp | 每帧 2,048 点、最多 32 帧；绘制、谐波幅相、渐变、导出；**公式生成器**；**七种帧处理（含相位对齐、谱域低通、帧交叉淡化）**；双层 Warp 与 FM/PM/AM/RM | 没有图像／音频转波表、没有帧间频谱插值编辑、没有完整过采样抗混叠。 |
| 滤波与效果 | 双滤波器、低／高／带通、12／24 dB、串并联和声源路由；**8 槽可重排效果机架**（Drive、Chorus、Delay、Reverb、三段参数 EQ、压缩器、Phaser，槽位改序 5 ms 交叉淡化）；**Main／Bus 1／Bus 2 三条效果总线**，各自电平与机架发送量 | 槽位界面是下拉框而非拖拽手柄；EQ 只有三段、无动态频段；压缩器无膝、无侧链，OTT 未实现；Phaser 是近似全通链而非经典陷波，Flanger 未单独实现；总线固定三条；重排期间的峰值 CPU 与持续发声中反复重排的长期行为尚未测量。 |
| 四条包络 | Delay/Attack/Hold/Decay/Sustain/Release、曲率、BPM、Legato 重触发；可拖节点；**SFZ `ampeg_*` 逐区域生效** | Amp 决定声部寿命，其余包络不延长已经结束的声部；区域包络只在文件真正写过 `ampeg_*` 时启用。 |
| 十个 LFO | 基础波形、Random、33 点 Custom、Lorenz/Rössler；Free/Trigger/Envelope、Swing、20–1,000 Hz Audio Rate | Random 与 Chaos 不使用 Phase/Direction；高速不等于全面抗混叠。 |
| 曲线工具 | 网格、吸附、选区、翻转、位移缩放、数值 SET、复制粘贴和 `.anycurve` | 仍为 33 点、参数精度 0.01；工具查看状态不写入音色。系统剪贴板尚无原生验收。 |
| 调制与宏 | **68 个调制目标**：32 行主来源/AUX、极性、曲率、旁通、移动、COPY、批量删除；八个宏既是来源也是目标，含实时 EV | 目标优先级固定为 Ext > Macro > LfoPhase > Warp > DestBank > Dest；全局效果目标按发声声部平均后再平滑，不提供逐声部独立效果。 |
| 演奏与音色管理 | Poly/Mono/Legato、Glide、轮控、独立通道踏板、计数式琶音器；28 音色、搜索收藏、`.anyvoc` 保存、撤销 | MPE、Clip、完整元数据管理未实现；琶音器尚无宿主小节／seek／loop 锁相，同通道同音高采用最新力度及配对计数。 |
| 界面与平台 | 可缩放界面、PLAY 和完整编辑页；Windows 独立版、VST3 | 完整中文化、无障碍、macOS/AU/AAX 未完成；DAW 工作流待实测。 |

## 下一步待办

1. **Stage 4B**：演奏工作流（宿主锁相琶音器与内置 Clip／音序器、统一音符所有权状态机）；Stage 4A 的效果机架与总线已交付，合同见[效果机架](FX_RACK.md)。阶段与完成条件见[路线图](ROADMAP.md)与[分阶段开发计划](DEVELOPMENT_PLAN.md)。
2. 外接 MIDI／MPE 控制器、真人听音、ASIO 独占与 FL Studio 等 DAW 工程验收仍未有结论；用户需要 DAW 时先验证 FL Studio。
3. 原生实机手工验收（独立版里走导入音频与 `.sfz`／拖动效果槽位／拖放／Undo-Redo／SAVE→退出→重启→LOAD）是 0.22.0 以来各版共同的缺口，0.25.0 也不例外。
4. 多采样规模实测只覆盖一条路径：`--multisample-scale` 给出 64 键区／58.6 MB 源库的离线数据（见验证表），但**没有** ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合；0.25.0 的声卡采集覆盖的是**八槽满载机架**负载，不是多采样负载，也不是两者叠加。
5. 0.25.0 的门禁全部通过，**云端 CI 已在 `cf3bb4c6` 重新登记**：运行 [`46417383741`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46417383741) success（274 组 = 82／153／12／8／6／13 + 20／12／7／27 项工具自检，见 [GITHUB-CI-0.25.0.md](GITHUB-CI-0.25.0.md)）。云端只证明该 head 能构建并跑通测试，不替代 pluginval、预览图、字节回归与声卡测量。

目前没有外接 MIDI、真人听音或跨 DAW 的验收结论。逐字节回归只覆盖固定的四份演示与 27 份缓存 fixture，不代表任意音色或任意素材；离线平均性能与静音探针不保证实时无掉音。

## 已交付版本归档

| 版本 | 交付范围与独立证据 |
| --- | --- |
| 0.25.0 | 可重排效果机架与效果总线（八槽位 + 三段 EQ／压缩器／Phaser、5 ms 交叉淡化、Main／Bus 1／Bus 2、按槽位计算的尾巴；1,338→1,371 参数、schema 18→19）；[本机验证](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md)、[声卡 60 秒回调](REALTIME-0.25.0.md)、[pluginval](pluginval-0.25.0.txt)、[云端 CI](GITHUB-CI-0.25.0.md)。 |
| 0.24.0 | 频谱声源（STFT 分析缓存、相位声码器重合成、零额外块延迟、真实频谱图）+ `ampeg_*` 逐区域生效（1,326→1,338 参数、schema 17→18）；[本机验证](VALIDATION-0.24.0.md)、[频谱声源](SPECTRAL.md)、[声卡 60 秒回调](REALTIME-0.24.0.md)、[pluginval](pluginval-0.24.0.txt)、[云端 CI](GITHUB-CI-0.24.0.md)。 |
| 0.23.5 | 多采样与 SFZ 键区（受约束 SFZ 读取器、键区／力度层引擎、工程自包含、四态声源；1,323→1,326 参数、schema 16→17）；[本机验证](VALIDATION-0.23.5.md)、[SFZ 子集](SFZ_SUBSET.md)、[pluginval](pluginval-0.23.5.txt)、[云端 CI](GITHUB-CI-0.23.5.md)。 |
| 0.23.0 | 音质与波表编辑升级（逐振荡器高质量插值、公式生成器、三种新帧工具、导入报告；1,320→1,323 参数、schema 15→16）；[本机验证](VALIDATION-0.23.0.md)、[插值质量说明](AUDIO_QUALITY.md)、[混叠量化报告](aliasing-report-0.23.0.json)、[pluginval](pluginval-0.23.0.txt)、[云端 CI](GITHUB-CI-0.23.0.md)。 |
| 0.22.0 | 扩展调制目标（36→68 目标、1,256→1,320 参数、schema 14→15、19→21 字段）；[本机验证](VALIDATION-0.22.0.md)、[8 场景实机回调记录](REALTIME-0.22.0.md)、[目标合同](MODULATION_TARGETS_V2.md)、[云端 CI](GITHUB-CI-0.22.0.md)。 |
| 0.21.0 | 实时性能攻坚与可靠性闭环（Chaos／颗粒／共享控制／矩阵热路径）；[本机验证](VALIDATION-0.21.0.md)、[254 块低缓冲与并发实时记录](REALTIME-0.21.0.md)。原发行包保持冻结。 |
| 0.20.4 | ARP 私有 MIDI 缓冲，消除前五 fixture 的 43 次 HeapBlock 分配；[本机验证](VALIDATION-0.20.4.md)、[云端 CI](GITHUB-CI-0.20.4.md)、[实机基线](REALTIME-0.20.4.md)。 |
| 0.20.2 | ARP 通道与计数式按键所有权；[本机验证](VALIDATION-0.20.2.md)、[指定提交的 220 组云端测试](GITHUB-CI-0.20.2.md)。原发行包保持冻结。 |
| 0.20.1 | CC121 踏板复位；[本机验证](VALIDATION-0.20.1.md)、[213 组云端测试](GITHUB-CI-0.20.1.md)。 |
| 0.20 | PLAY、完整路由发布与 COPY；[本机验证](VALIDATION-0.20.md)、[210 组云端测试](GITHUB-CI-0.20.md)、[发布后重启验证](NATIVE_RESTART-0.20.md)。原 ZIP 保留交付时快照。 |
| 0.19 | 宏目标、EV 与示例音色；[本机验证](VALIDATION-0.19.md)、[201 组云端测试](GITHUB_CI-0.19.md)。原 ZIP 与包内文档保留交付时快照。 |
| 0.18 | LFO 绘图和 `.anycurve`；[本机验证](VALIDATION-0.18.md)、[云端记录](GITHUB_CI-0.18.md)。 |
| 0.17 | Lorenz/Rössler Chaos；[本机验证](VALIDATION-0.17.md)、[云端记录](GITHUB_CI-0.17.md)。 |
| 0.16 | LFO 运动扩展与可复现源码基线；[本机验证](VALIDATION-0.16.md)、[GitHub 交接](GITHUB_HANDOFF.md)。 |

新手操作见[快速开始](快速开始.txt)；构建与验收方法见[BUILDING](BUILDING.md)和[TESTING](TESTING.md)。历史证据只适用于对应版本和记录范围。
