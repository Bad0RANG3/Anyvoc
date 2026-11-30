# Anyvoc 当前状态

核对日期：2026-11-30。**当前版本为 0.23.5（Stage 3B 多采样与 SFZ 键区；自动化门禁全部通过、原生实机手工验收待补）：为每个振荡器加入第四个声源状态 Multisample，导入一份受约束的 `.sfz` 即可按键区／力度层／根音／循环点演奏，采样音频重采样到 48 kHz 后嵌入工程，删掉源目录仍能完整还原。参数从 1,323 扩到 1,326、schema 从 16 升到 17，而前 1,323 个宿主参数、28 个工厂音色和四份核心演示的逐字节浮点音频全部零漂移。正式 Release、252 组 CTest、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示逐字节回归、27 份缓存回归逐字节对比、92 张界面预览与发行包校验均已通过。** 详见 [0.23.5 验证报告](VALIDATION-0.23.5.md)、[SFZ 子集](SFZ_SUBSET.md) 与 [0.23.0 插值质量说明](AUDIO_QUALITY.md)。

本机当前发行版入口为 **`dist/Anyvoc-0.23.5-Windows/Anyvoc.exe`**，最终包校验以包外 `dist/Anyvoc-0.23.5-PackageVerification.json` 为准。此前交付的 `0.23.0`（含 [0.23.0 验证](VALIDATION-0.23.0.md) 与 [混叠量化报告](aliasing-report-0.23.0.json)）、`0.22.0`（含 [0.22.0 验证](VALIDATION-0.22.0.md) 与 [8 场景实机回调](REALTIME-0.22.0.md)）、`0.21.0`、冻结的 `0.20.4`（含 [云端 CI 归档](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)）、`0.20.3` 与 `0.20.2` 发行包及档案保持只读。

Anyvoc 已有独立演奏、调音和音色保存能力，当前优先完善独立版体验。它是原创合成器，**尚未达到完整 Serum 2 功能或声音等价，不支持 Serum 预设**。FL Studio 和其他 DAW 仍须分别实测。

## 这次改善了什么

0.23.5 做的是「让 Anyvoc 能弹真实的多采样乐器，并且把音频带在工程里」。

多采样：新增第四个声源状态 **Multisample**。导入一份 `.sfz`，读取器按 `<region>` 的键区、力度层、`pitch_keycenter`、`tune`、`volume`、`pan` 与循环点构建区域表，每个区域指向一份共享的只读 `SampleData`；音频线程零分配，循环沿用既有的 5 ms 无缝交叉淡化。所有采样在导入时重采样到 48 kHz 并编码成 24-bit WAV 嵌入状态，因此**删掉原始采样目录后工程仍能完整还原**。

边界：SFZ 支持范围冻结在 [SFZ 子集](SFZ_SUBSET.md)——4 个 header、22 个 opcode、30 个显式忽略项、14 条硬性拒绝。未知 opcode 只警告不中断；`../`、盘符与绝对路径在读取任何音频**之前**就被拒绝；单份乐器编码后超过 **16 MB**、三个振荡器合计超过 **32 MB**、区域超过 512 或采样文件超过 64 MB 都直接报错而不是降级；导入判据与恢复判据是同一个数，所以不会出现「存得下、读不回」。

撤销与兼容：一次 SFZ 导入是一步可撤销操作，资产槽从 6 个扩到 9 个。**`oscNMode` 仍是三项**，第四态由新增的 `oscNMultisample` 布尔参数承载，由 `setSourceMode` 在一个撤销步骤里同时写两个参数——这样旧工程保存的归一化值不会被映射到别的模式。

## Stage 3B 验收到哪一步

| 项目 | 当前结论 |
| --- | --- |
| 参数与状态兼容 | 前 1,323 个宿主参数 ID／顺序／范围／默认值／version hint 全部未动，新增 3 个 `oscNMultisample`（bool，version hint 17）只在尾部；`oscNMode` 仍是三项；schema 16 旧状态按默认值补齐，schema 17 遇到坏 `<SAMPLEMAP>` 原子拒绝。 |
| 逐字节声音回归 | Legacy、LFO Motion、Chaos、Macro 四份演示与冻结 0.20.4 基线 **SHA-256 完全一致**；27 份 raw float32 缓存回归逐字节一致，`audio_bytes_exact: true`。多采样走独立路径，默认工程不含 `.sfz`。 |
| SFZ 支持范围 | 4 header／22 opcode／30 忽略项／14 条硬性拒绝，由 [SFZ_SUBSET.md](SFZ_SUBSET.md) 冻结，`Tests/SfzTests.cpp` 的 `testDocumentedOpcodeListMatchesTheReader` 守护文档与读取器不漂移。 |
| 桥接与拒绝 | 四区域乐器（双力度层 + 循环层 + 兜底）可发声、可辨别力度层；17 条拒绝路径（含 `../`、盘符、缺失 WAV、600 region、坏 WAV）全部安全拒绝且不改音色、不产生撤销步骤。 |
| 工程自包含 | 状态往返后 1,326 个参数在 2e-5 内一致、三类资产子树逐节点等价；**删掉采样目录**后重开仍有 3 个区域并正常发声；`.anyvoc` 保存→新实例载入同样通过。11 个坏状态全部原子拒绝。 |
| 四个声源状态 | 编辑器 `oscNSourceMode` 四项、初始 Wavetable；选 Sample 写入 `oscNMode≈1` 而开关保持 0，一步撤销；导入 SFZ 后自动切到 Multisample；撤销两次分别回退开关与导入，重做恢复。 |
| 正式构建与测试 | 无插桩 Release 成功；**252／252（81／145／12／8／6）**，总 216.29 秒。八个 PE 版本均为 0.23.5，`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`。 |
| 插件与界面 | pluginval strictness 5 PASS，seed `0x1cb5a5`；92 张预览全量重生成并替换 `docs/images/`。**首轮预览图暴露真实缺陷**：`SourceModeChoice` 缺 `resized()`，模式下拉一直是 0×0 不可见——已修复并重新出图。 |
| 多采样规模实测 | **PASS（离线）**。64 键区／力度层、58.6 MB 源库：导入 1.20 秒、保存 0.10 秒、恢复 0.09 秒，存储后音频 14.6 MB、状态块 14.7 MB，峰值工作集增量 27.8 MB，16 复音 wall/audio = 0.0718。这是离线渲染而非声卡回调；≥50 MB 存储后音频与 64 个力度层同时覆盖仍未实测。 |
| 实机回调 | **本版本没有重跑实机探针**。多采样与 Sample 共用 `sampleOscillator` 读取路径，默认工程不含 `.sfz`，故沿用 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 的 8 场景 × 60 秒 × 3 轮 24 次采集；多采样开启后的 60 秒三轮数据没有。 |
| 原生与外部边界 | 仍**未验收**：独立版里手工走导入 `.sfz`／拖放／Undo-Redo／SAVE→退出→重启→LOAD；外接 MIDI／MPE 控制器、真人听音、ASIO 独占、DAW 宿主工程、macOS／AU／AAX。本轮不据自动测试、离屏快照或静音探针宣布这些通过。 |

## 冻结的 0.23.0 / 0.22.0 / 0.21.0 / 0.20.4 证据

[0.23.0 验证记录](VALIDATION-0.23.0.md)保留 236 组、逐振荡器高质量插值、公式生成器、七种帧工具、14 个混叠量化 case（门禁行改善 16.45 dB）与 pluginval seed `0x50173ef`；[混叠量化报告](aliasing-report-0.23.0.json)与 [AUDIO_QUALITY.md](AUDIO_QUALITY.md) 保留两种度量与逐 case 解释；[云端 CI 归档](GITHUB-CI-0.23.0.md)对应提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a` 的运行 `46310022758`。

[0.22.0 验证记录](VALIDATION-0.22.0.md)保留 230 组、68 个调制目标、schema 15、672 个路由槽位、四演示逐字节与 pluginval seed `0x53014f5`；[0.22.0 实时记录](REALTIME-0.22.0.md)保留 8 场景 × 60 秒 × 3 轮（270,000 块），其中新增的 `matrix-extended` 与 `matrix-fx` 均 0 次超预算；[云端 CI 归档](GITHUB-CI-0.22.0.md)对应提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa` 的运行 `46295228019`。`matrix` 场景的超预算计数在同机 A/B 中由 15 漂到 54 次、均值仅差 0.2%，因此该计数不构成跨版本性能结论。

[0.21.0 验证记录](VALIDATION-0.21.0.md)保留 224 组、四演示逐字节、27 例缓存对比与 pluginval seed `0x63446cc`；[0.21.0 实时记录](REALTIME-0.21.0.md)保留六负载 60 秒三轮（202,500 块）与 144 帧低缓冲、UI 打开并发测量。[0.20.4 候选验证](VALIDATION-0.20.4.md)保留 ARP 私有缓冲改造前后的分配计数（43→0、4,096→0 字节）、12 份 raw float32 回归与 220 组测试；交付时的云端 CI 见 [GITHUB-CI-0.20.4.md](GITHUB-CI-0.20.4.md)。

## 冻结的 0.20.3 / 0.20.2 / 0.20.1 / 0.20 历史验收

[0.20.3 缓存优化记录](VALIDATION-0.20.3.md)保留完整 220 组、27 例精确音频、最终 pluginval、四演示和候选包校验，以及离线部分场景变慢和原生设备失败；[a956 指定 CI](GITHUB-CI-0.20.3.md) SUCCESS。0.20.2 的多通道／重复按键 ARP 修复见[历史验证](VALIDATION-0.20.2.md)与[云端运行](GITHUB-CI-0.20.2.md)（220 PASS）；[0.20.2 实际设备测量](REALTIME-0.20.2.md)保留六种负载各 60 秒三轮的原始证据（矩阵／Lorenz／Rössler／颗粒 27／40／58／81 次超预算，最大回调体 9.4735 ms）。0.20.1 为 **213／213（75／122／10／6）**、pluginval seed `0x3e22679`，见[历史版本记录](VALIDATION-0.20.1.md)与[云端结果](GITHUB-CI-0.20.1.md)。0.20 为 **210 组（75／119／10／6）**，附 PLAY／COPY 原生操作记录与真实退出重启验证，见[0.20 验证记录](VALIDATION-0.20.md)、[云端 210 组](GITHUB-CI-0.20.md)与[重启验证](NATIVE_RESTART-0.20.md)。旧记录与旧 ZIP 不改写。

## 已有能力与主要缺口

下表概括当前实现范围，交付结论仅限上述实际检查。

| 范围 | 已有能力 | 主要边界 |
| --- | --- | --- |
| 声源 | 三个波表／采样／颗粒振荡器、Sub、Noise；16 复音、1–7 路 Unison；**逐振荡器高质量插值开关**；**SFZ 键区／力度层多采样**（音频嵌入工程） | `ampeg_*` 只读取校验、未逐区域生效（放大包络是声部级单例，属 Stage 3C）；`loop_start/loop_end` 不随重采样缩放；没有频谱振荡器；单份乐器编码后上限 16 MB、整工程 32 MB；只提供两档读内核，没有按变调比自动切换的带限重采样。 |
| 波表与 Warp | 每帧 2,048 点、最多 32 帧；绘制、谐波幅相、渐变、导出；**公式生成器**；**七种帧处理（含相位对齐、谱域低通、帧交叉淡化）**；双层 Warp 与 FM/PM/AM/RM | 没有图像／音频转波表、没有帧间频谱插值编辑、没有完整过采样抗混叠。 |
| 滤波与效果 | 双滤波器、低／高／带通、12／24 dB、串并联和声源路由；Drive、Chorus、Delay、Reverb | 更多滤波模型、效果种类和效果总线未完成。 |
| 四条包络 | Delay/Attack/Hold/Decay/Sustain/Release、曲率、BPM、Legato 重触发；可拖节点 | Amp 决定声部寿命，其余包络不延长已经结束的声部。 |
| 十个 LFO | 基础波形、Random、33 点 Custom、Lorenz/Rössler；Free/Trigger/Envelope、Swing、20–1,000 Hz Audio Rate | Random 与 Chaos 不使用 Phase/Direction；高速不等于全面抗混叠。 |
| 曲线工具 | 网格、吸附、选区、翻转、位移缩放、数值 SET、复制粘贴和 `.anycurve` | 仍为 33 点、参数精度 0.01；工具查看状态不写入音色。系统剪贴板尚无原生验收。 |
| 调制与宏 | **68 个调制目标**：32 行主来源/AUX、极性、曲率、旁通、移动、COPY、批量删除；八个宏既是来源也是目标，含实时 EV | 目标优先级固定为 Ext > Macro > LfoPhase > Warp > DestBank > Dest；全局效果目标按发声声部平均后再平滑，不提供逐声部独立效果。EV 是最新活动声部的有效值，不是全局平均值。 |
| 演奏与音色管理 | Poly/Mono/Legato、Glide、轮控、独立通道踏板、计数式琶音器；28 音色、搜索收藏、`.anyvoc` 保存、撤销 | MPE、Clip、完整元数据管理未实现；琶音器尚无宿主小节／seek／loop 锁相，同通道同音高采用最新力度及配对计数。 |
| 界面与平台 | 可缩放界面、PLAY 和完整编辑页；Windows 独立版、VST3 | 完整中文化、无障碍、macOS/AU/AAX 未完成；DAW 工作流待实测。 |

## 下一步待办

1. **Stage 3C**：效果总线、完整元数据管理，以及把 `ampeg_*` 做成逐区域包络。**Stage 3D**：频谱声源。阶段与完成条件见[路线图](ROADMAP.md)与[分阶段开发计划](DEVELOPMENT_PLAN.md)。
2. 外接 MIDI／MPE 控制器、真人听音、ASIO 独占与 FL Studio 等 DAW 工程验收仍未有结论；用户需要 DAW 时先验证 FL Studio。
3. 原生实机手工验收（独立版里走导入 `.sfz`／拖放／Undo-Redo／SAVE→退出→重启→LOAD）是 0.22.0、0.23.0 与 0.23.5 共同的缺口。
4. 多采样规模实测只覆盖一条路径：--multisample-scale 给出 64 键区／58.6 MB 源库的离线数据（见验证表），但**没有**声卡回调下的 60 秒采集，也**没有** ≥50 MB 存储后音频或 64 个力度层同时覆盖的极端组合。
5. 0.23.5 的四次云端运行都 success：`85edf363` 的 [运行 46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413)（18 分 41 秒）、归档提交 `68cbd723` 的 [运行 46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965)（14 分 45 秒）、打包修复提交 `606b7c6` 的 [运行 46337469804](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46337469804)（19 分 39 秒）与音频预算修复提交 `b586b81` 的 [运行 46345075854](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46345075854)（17 分 55 秒），前三次各 251 组（81／144／12／8／6）、第四次 **252 组（81／145／12／8／6）**，均含 20／12／7／27 项工具自检且全绿；前三次的用例名集合逐行相同，第四次多出 Multisample audio budgets；32 个成员已逐字节归档为 docs/github-ci-0.23.5-*／-run2-*／-run3-*／-run4-*，见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)。它只证明这些 head 能构建并跑通测试，不替代 pluginval、预览图、字节回归与声卡测量；后续新提交仍须按各自 HEAD SHA 另核。

目前没有外接 MIDI、真人听音或跨 DAW 的验收结论。逐字节回归只覆盖固定的四份演示与 27 份缓存 fixture，不代表任意音色或任意素材；离线平均性能与静音探针不保证实时无掉音。

## 已交付版本归档

| 版本 | 交付范围与独立证据 |
| --- | --- |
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
