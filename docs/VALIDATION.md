# Anyvoc 验证记录入口

当前源码为 **0.25.0（Stage 4A 可重排效果机架与效果总线）**。[本版验证](VALIDATION-0.25.0.md)记录八槽可重排机架（Drive／Chorus／Delay／Reverb／三段参数 EQ／压缩器／Phaser）、空槽真旁通、5 ms 交叉淡化、Main／Bus 1／Bus 2 三条效果总线、按槽位计算的尾巴与零延迟上报，参数 1,338→1,371、schema 18→19：正式无插桩 Release、**274 组（82／153／12／8／6／13，221.68 秒）**、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示对冻结 0.20.4 的逐字节回归、27 份 raw float32 缓存回归（`3,250,368` 字节、`audio_bytes_exact: true`）、96 张界面预览、真实声卡 60 秒满载机架回调与包完整性校验全部通过。`oscNMode` 仍是三项，新参数全部在尾部且默认槽位就是旧串联顺序；延迟上限 **0 额外块延迟**写入 [效果机架合同](FX_RACK.md) 并与 `setLatencySamples(0)` 双向吻合，已知限制（下拉而非拖拽、无 OTT／膝／侧链、Phaser 是近似、总线固定三条、重排峰值未测）逐条写在报告第四节。

原生演奏、真人听音、外接 MIDI／MPE、ASIO 独占与 DAW 工程仍未验收。**本版新做了一次实机探针**：`--case rack-fx` 在 `扬声器 (NICEHCK HiFi Audio)` 上以 48 kHz／256 样本采集 60 秒八槽满载（Drive／Chorus／Delay／Reverb／EQ／压缩器／Phaser／EQ）+ 三总线负载，11,250 次计入回调、`process` 均值 0.5574 ms、p99 0.9077 ms、预算 5.333 ms、**超预算 0 次**、非有限样本 0，见[实机记录](REALTIME-0.25.0.md)。这是一条路径一条设备的数据，不等于其他缓冲、设备或并发 UI 条件下也准时。多采样规模沿用 0.23.5 的离线实测（--multisample-scale：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718），声卡回调下的多采样 60 秒采集仍没有，多采样与满载机架叠加也没有。离线平均性能与静音探针不保证实时无掉音。

- [0.25.0 可重排效果机架与效果总线](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md)、[实机回调](REALTIME-0.25.0.md)、[pluginval 日志](pluginval-0.25.0.txt)。
- [0.24.0 频谱声源](VALIDATION-0.24.0.md)、[频谱声源说明](SPECTRAL.md)、[实机回调](REALTIME-0.24.0.md)、[pluginval 日志](pluginval-0.24.0.txt)、[云端 CI](GITHUB-CI-0.24.0.md)。
- [0.23.5 多采样与 SFZ 键区](VALIDATION-0.23.5.md)、[SFZ 子集](SFZ_SUBSET.md)、[pluginval 日志](pluginval-0.23.5.txt)、[云端 CI](GITHUB-CI-0.23.5.md)。
- [0.23.0 音质与波表编辑升级](VALIDATION-0.23.0.md)、[插值质量说明](AUDIO_QUALITY.md)、[混叠量化报告](aliasing-report-0.23.0.json)、[pluginval 日志](pluginval-0.23.0.txt)、[云端 CI](GITHUB-CI-0.23.0.md)。
- [0.22.0 扩展调制目标](VALIDATION-0.22.0.md)、[实时记录](REALTIME-0.22.0.md)、[云端 CI](GITHUB-CI-0.22.0.md)、[pluginval 日志](pluginval-0.22.0.txt)、[目标合同](MODULATION_TARGETS_V2.md)。
- [0.21.0 实时性能与可靠性](VALIDATION-0.21.0.md)：DSP 热路径优化、四演示与 27 例缓存逐字节不变、224 组；[实时记录](REALTIME-0.21.0.md)。
- [0.20.4 候选记录](VALIDATION-0.20.4.md)：ARP 私有 MIDI 缓冲修复，五类有界私有调用 43→0，12 个音频文件及 manifest 逐字节一致；[云端 CI](GITHUB-CI-0.20.4.md) 与 [实机基线](REALTIME-0.20.4.md)。
- [0.20.3 冻结候选记录](VALIDATION-0.20.3.md)：精确曲率缓存、完整本机 220 组与 27 例 raw 回归、候选包校验及原生设备受阻。
- [0.20.3 指定 a956 云端验证](GITHUB-CI-0.20.3.md)：SUCCESS，220 组及独立工具 20／12／7 项通过，不覆盖后续修改。
- [0.20.2 已交付版本](VALIDATION-0.20.2.md)：ARP 通道及重复按键所有权；冻结本机目录和 ZIP 保留。
- [0.20.2 发布后真实设备回调测量](REALTIME-0.20.2.md)：六种固定负载各 60 秒、三轮，18 次数据有效；正式块中有 206 次超预算。不改称 0.20.3 的测量，也不宣称实时无掉音。
- [0.20.2 指定提交 `2acc71db` 云端验证](GITHUB-CI-0.20.2.md)：220 PASS、0 FAIL，约 179.53 秒；仅适用于该 head。
- [`63a8192` 探针工具提交的云端失败](GITHUB-CI-REALTIME-0.20.2.md)：220 组 CTest 和 20 项分析器通过，运行器 6/7，整场 failure。其原始失败证据不因后续本地 fixture 修复而改写。


- [0.20.1 本机验收](VALIDATION-0.20.1.md)及[指定提交云端验证](GITHUB-CI-0.20.1.md)：CC121 踏板重置修复，213 组自动回归。

- [0.20 本机验收](VALIDATION-0.20.md)：PLAY、COPY 与完整路由发布。
- [0.20 指定提交云端验证](GITHUB-CI-0.20.md)：完整日志 210 PASS、0 FAIL。
- [0.20 发布后原生退出／重启／采样恢复](NATIVE_RESTART-0.20.md)：真实进程与独立存储数据核验。
- [0.19 验收](VALIDATION-0.19.md)及[云端记录](GITHUB_CI-0.19.md)。
- [0.18 验收](VALIDATION-0.18.md)及[云端记录](GITHUB_CI-0.18.md)。

历史记录只适用于各自的版本、提交、二进制和步骤。复现命令及通过标准见[测试指南](TESTING.md)，当前能力与后续缺口见[项目状态](STATUS.md)和[路线图](ROADMAP.md)。
