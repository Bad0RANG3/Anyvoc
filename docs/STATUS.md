# Anyvoc 当前状态

核对日期：2026-11-30。**当前版本为 0.24.0（Stage 3C 频谱声源；自动化门禁全部通过、原生实机手工验收待补）：为每个振荡器加入第五个声源状态 Spectral，导入任意录音后离线做完 STFT 分析并重合成——不改音高就能在录音里前后移动，改音高也不会改变时长，FORMANT 与 TILT 单独重塑音色。参数从 1,326 扩到 1,338、schema 从 17 升到 18，而前 1,326 个宿主参数、28 个工厂音色和四份核心演示的逐字节浮点音频全部零漂移；本版同时把 3B 遗留的 `ampeg_*` 做成逐区域生效。正式 Release、269 组 CTest、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示逐字节回归、27 份缓存回归逐字节对比、95 张界面预览与发行包校验均已通过；真实声卡 60 秒频谱回调采集也已入档。** 详见 [0.24.0 验证报告](VALIDATION-0.24.0.md)、[频谱声源](SPECTRAL.md)、[实机回调](REALTIME-0.24.0.md) 与 [SFZ 子集](SFZ_SUBSET.md)。

本机当前发行版入口为 **`dist/Anyvoc-0.24.0-Windows/Anyvoc.exe`**，最终包校验以包外 `dist/Anyvoc-0.24.0-PackageVerification.json` 为准。此前交付的 `0.23.5`（含 [0.23.5 验证](VALIDATION-0.23.5.md) 与 [SFZ 子集](SFZ_SUBSET.md)）、`0.23.0`（含 [0.23.0 验证](VALIDATION-0.23.0.md) 与 [混叠量化报告](aliasing-report-0.23.0.json)）、`0.22.0`（含 [0.22.0 验证](VALIDATION-0.22.0.md) 与 [8 场景实机回调](REALTIME-0.22.0.md)）、`0.21.0`、冻结的 `0.20.4`（含 [云端 CI 归档](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)）、`0.20.3` 与 `0.20.2` 发行包及档案保持只读。

Anyvoc 已有独立演奏、调音和音色保存能力，当前优先完善独立版体验。它是原创合成器，**尚未达到完整 Serum 2 功能或声音等价，不支持 Serum 预设**。FL Studio 和其他 DAW 仍须分别实测。

## 这次改善了什么

0.24.0 做的是「让 Anyvoc 能把一段录音变成可演奏的乐器，而不只是把它放慢放快」。

频谱声源：新增第五个声源状态 **Spectral**。导入一段音频（最长 20 秒、转成单声道）后，插件用 2,048 点窗／512 点跳距做 STFT，把幅度与相位量化后存进不可变缓存——分析在工作线程完成，音频线程只读。重合成是相位声码器：按扫描位置取帧、按 SPEED 推进、按 SEMITONE／FINE 与调制搬移整族分音、按 FORMANT 移动共振峰、按 TILT 改变亮度。**变速不改音高、变调不改时长**，两条轴互不牵连。

零额外延迟：`SpectralVoice::latencySamples` 是 **0**。扫描头从当前位置直接起播，不等待下一帧对齐，因此重合成信号的第 0 个样本就对应源的第 0 个样本——纯正弦用例以「同幅同相、没有前导静音」锁定这一点，`setLatencySamples` 也不需要为非零值上报。

可视化：SYNTH 页与 Source Lab 里的频谱图是**真实分析结果**，不是假动画。频率轴是对数的（40 Hz 到 `min(采样率/2, 20 kHz)`），亮度是 −60 dB 起的 dB 映射——第一版用线性轴与线性幅度，音乐内容全压在底部一行，读作空矩形，这是出图时才发现的真缺陷。

结清 3B 遗留：`ampeg_*` 现在**逐区域生效**。`SampleZone` 与 `SfzRegion` 带 `hasAmpEnvelope` 标记，声部为每个振荡器持独立的三组包络与 `EnvelopeRates`；只有文件里真正写过 `ampeg_*` 的区域才启用，因此旧渲染逐字节不变。

## Stage 3C 验收到哪一步

| 项目 | 当前结论 |
| --- | --- |
| 参数与状态兼容 | 前 1,326 个宿主参数 ID／顺序／范围／默认值／version hint 全部未动，新增 12 个 `oscN{Spectral,SpectralSpeed,SpectralFormant,SpectralTilt}`（version hint 18）只在尾部；`oscNMode` 仍是三项；schema 17 旧状态按默认值补齐，schema 18 遇到坏 `<SPECTRAL>` 原子拒绝。 |
| 逐字节声音回归 | Legacy、LFO Motion、Chaos、Macro 四份演示与冻结 0.20.4 基线 **SHA-256 完全一致**（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）；27 份 raw float32 缓存回归逐字节一致，`audio_bytes_exact: true`。频谱走独立路径，默认工程不含频谱源。 |
| 参考信号验证 | 13 组用例：纯正弦 1:1 同幅同相、双音分音分辨、脉冲串谱平坦且升 12 半音后整族移动、扫频跟随扫描头、变速 0.25x／2x／冻结的实际时长、变调不改变时长、共振峰移动不改基频、倾斜改亮度、静音与超短拒绝、16 复音有界、坏几何拒绝。 |
| 延迟上限 | 文档写明 **0 额外块延迟**，由 `latencySamples == 0` 与「第 0 个样本起同幅同相」双向锁定，两处证据都在 [SPECTRAL.md](SPECTRAL.md) 与 `Tests/SpectralTests.cpp`。 |
| 实时性能 | 真实声卡 60 秒采集 PASS：`扬声器 (NICEHCK HiFi Audio)`、48 kHz／256 样本、16 复音三振荡器全频谱，11,250 次计入回调（总 11,813）／2,880,000 帧；`process` 均值 **1.3959 ms**、p99 **3.0434 ms**、max 5.8284 ms，预算 5.333 ms，超预算 6 次。见 [REALTIME-0.24.0.md](REALTIME-0.24.0.md)。 |
| 正式构建与测试 | 无插桩 Release 成功；**269／269（81／149／12／8／6／13）**，总 213.01 秒。九个 PE 版本均为 0.24.0，`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`。 |
| 插件与界面 | pluginval strictness 5 PASS，seed `0x1cb5a5`；**95 张**预览全量重生成并替换 `docs/images/`。85 张沿用旧布局，10 张因新增第五态而重绘。 |
| 频率轴与亮度 | **出图暴露的两处真缺陷**：频谱图初版用线性频率轴（内容压在底部一行）与线性幅度（除最强分音外全黑），改为对数轴 40 Hz–20 kHz 与 −60 dB 映射后才有可读层次。 |
| 旋钮重叠 | **出图暴露的第三处真缺陷**：`OscillatorDetail` 的颗粒旋钮与频谱旋钮同排同位，初版用 `setAlpha(0.3f)` 幽灵化导致两套标签叠字不可读，改为按模式 `setVisible` 全隐藏。 |
| SYNTH 页 caption | **第四处真缺陷**：`POSITION` 旋钮的 caption 三元只有 WAVE／START／CENTRE，频谱与多采样都落到 CENTRE；已补 ZONE／POSITION 并用 `effectiveMode` 取值。 |
| 原生与外部边界 | 仍**未验收**：独立版里手工走导入音频→扫描→SAVE→退出→重启→LOAD；外接 MIDI／MPE 控制器、真人听音、ASIO 独占、DAW 宿主工程、macOS／AU／AAX。本轮不据自动测试、离屏快照或静音探针宣布这些通过。 |

## 冻结的 0.23.5 / 0.23.0 / 0.22.0 / 0.21.0 / 0.20.4 证据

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
| 滤波与效果 | 双滤波器、低／高／带通、12／24 dB、串并联和声源路由；Drive、Chorus、Delay、Reverb | 更多滤波模型、效果种类和效果总线未完成。 |
| 四条包络 | Delay/Attack/Hold/Decay/Sustain/Release、曲率、BPM、Legato 重触发；可拖节点；**SFZ `ampeg_*` 逐区域生效** | Amp 决定声部寿命，其余包络不延长已经结束的声部；区域包络只在文件真正写过 `ampeg_*` 时启用。 |
| 十个 LFO | 基础波形、Random、33 点 Custom、Lorenz/Rössler；Free/Trigger/Envelope、Swing、20–1,000 Hz Audio Rate | Random 与 Chaos 不使用 Phase/Direction；高速不等于全面抗混叠。 |
| 曲线工具 | 网格、吸附、选区、翻转、位移缩放、数值 SET、复制粘贴和 `.anycurve` | 仍为 33 点、参数精度 0.01；工具查看状态不写入音色。系统剪贴板尚无原生验收。 |
| 调制与宏 | **68 个调制目标**：32 行主来源/AUX、极性、曲率、旁通、移动、COPY、批量删除；八个宏既是来源也是目标，含实时 EV | 目标优先级固定为 Ext > Macro > LfoPhase > Warp > DestBank > Dest；全局效果目标按发声声部平均后再平滑，不提供逐声部独立效果。 |
| 演奏与音色管理 | Poly/Mono/Legato、Glide、轮控、独立通道踏板、计数式琶音器；28 音色、搜索收藏、`.anyvoc` 保存、撤销 | MPE、Clip、完整元数据管理未实现；琶音器尚无宿主小节／seek／loop 锁相，同通道同音高采用最新力度及配对计数。 |
| 界面与平台 | 可缩放界面、PLAY 和完整编辑页；Windows 独立版、VST3 | 完整中文化、无障碍、macOS/AU/AAX 未完成；DAW 工作流待实测。 |

## 下一步待办

1. **Stage 4**：效果架构与演奏工作流（可重排效果链与效果总线、宿主锁相琶音器与内置 Clip／音序器、统一音符所有权状态机）。阶段与完成条件见[路线图](ROADMAP.md)与[分阶段开发计划](DEVELOPMENT_PLAN.md)。
2. 外接 MIDI／MPE 控制器、真人听音、ASIO 独占与 FL Studio 等 DAW 工程验收仍未有结论；用户需要 DAW 时先验证 FL Studio。
3. 原生实机手工验收（独立版里走导入音频与 `.sfz`／拖放／Undo-Redo／SAVE→退出→重启→LOAD）是 0.22.0、0.23.0、0.23.5 与 0.24.0 共同的缺口。
4. 多采样规模实测只覆盖一条路径：`--multisample-scale` 给出 64 键区／58.6 MB 源库的离线数据（见验证表），但**没有** ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合；0.24.0 的声卡采集覆盖的是频谱负载，不是多采样负载。
5. 0.24.0 的门禁全部在本地完成，**云端 CI 本轮未重新登记**。0.23.5 的四次运行仍 success：`85edf363` 的 [运行 46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413)（18 分 41 秒）、归档提交 `68cbd723` 的 [运行 46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965)（14 分 45 秒）、打包修复提交 `606b7c6` 的 [运行 46337469804](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46337469804)（19 分 39 秒）与音频预算修复提交 `b586b81` 的 [运行 46345075854](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46345075854)（17 分 55 秒），前三次各 251 组（81／144／12／8／6）、第四次 **252 组（81／145／12／8／6）**，均含 20／12／7／27 项工具自检且全绿；见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)。它只证明这些 head 能构建并跑通测试，不替代 pluginval、预览图、字节回归与声卡测量；0.24.0 的提交仍须按各自 HEAD SHA 另核。

目前没有外接 MIDI、真人听音或跨 DAW 的验收结论。逐字节回归只覆盖固定的四份演示与 27 份缓存 fixture，不代表任意音色或任意素材；离线平均性能与静音探针不保证实时无掉音。

## 已交付版本归档

| 版本 | 交付范围与独立证据 |
| --- | --- |
| 0.24.0 | 频谱声源（STFT 分析缓存、相位声码器重合成、零额外块延迟、真实频谱图）+ `ampeg_*` 逐区域生效（1,326→1,338 参数、schema 17→18）；[本机验证](VALIDATION-0.24.0.md)、[频谱声源](SPECTRAL.md)、[声卡 60 秒回调](REALTIME-0.24.0.md)、[pluginval](pluginval-0.24.0.txt)。 |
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
