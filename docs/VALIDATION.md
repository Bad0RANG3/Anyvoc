# Anyvoc 验证记录入口

当前源码为 **0.27.0（Stage 5 音质精炼与多采样率稳定性）**。[本版验证](VALIDATION-0.27.0.md)记录滤波器从单一 SVF 扩成 **7 种模型**（`SVF` 仍是默认值 0 且逐字未改）、渲染成本拆成 **Draft／Normal／High 三档**（High 在 Drive 级引入 4× 过采样）、时间窗改为可选按采样率缩放（`sampleRateInvariance` 默认关），参数 1,379→**1,384**、schema 21→22→**23**：正式无插桩 Release、**290 组（90／161／12／8／6／13）**、pluginval **strictness 10**（`--random-seed 0x1cb5a5 --validate-in-process`）、四份核心演示对冻结 0.20.4 的逐字节回归、27 份 raw float32 缓存回归（`audio_bytes_exact: true`）、98 张界面预览、四份定量报告（56 频响 case／12 混叠 case／三档代价／16 组合矩阵）均已通过。**本版未做真机多采样率验收（矩阵 2 measured / 14 refused），也未做真人听音。**

原生演奏、真人听音、外接 MIDI／MPE、ASIO 独占与 DAW 工程仍未验收。**本版未新增实机探针**：沿用 0.25.0 在 `扬声器 (NICEHCK HiFi Audio)` 上以 48 kHz／256 样本采集 60 秒的八槽满载 + 三总线负载，11,250 次计入回调、`process` 均值 0.5574 ms、p99 0.9077 ms、预算 5.333 ms、**超预算 0 次**、非有限样本 0，见[实机记录](REALTIME-0.25.0.md)。这是一条路径一条设备的数据，不等于其他缓冲、设备或并发 UI 条件下也准时；**High 档没有 60 秒回调采集**（`1.152×` 是离线渲染耗时比，不是预算证据）；`quality-matrix-0.27.0.json` 里本机 WASAPI 只协商到 48 kHz，16 个组合中 **2 个实测、14 个被设备拒绝**。多采样规模沿用 0.23.5 的离线实测（--multisample-scale：64 键区／58.6 MB 源库），不等于真实演奏极限。

- [0.27.0 音质精炼与多采样率稳定性](VALIDATION-0.27.0.md)、[滤波模型合同](FILTERS.md)、[质量档位合同](QUALITY.md)、[pluginval 日志](pluginval-0.27.0.txt)、[云端 CI 运行 46552977188](GITHUB-CI-0.27.0.md)。
- [0.26.0 完整 MPE](VALIDATION-0.26.0.md)、[MPE 合同](MPE.md)、[pluginval 日志](pluginval-0.26.0.txt)、[云端 CI（head `43175e057d67`，281 组）](GITHUB-CI-0.26.0.md)。
- [0.25.5 宿主锁相琶音器与内置 Clip](VALIDATION-0.25.5.md)
- [0.25.0 可重排效果机架与效果总线](VALIDATION-0.25.0.md)、[效果机架合同](FX_RACK.md)、[实机回调](REALTIME-0.25.0.md)、[pluginval 日志](pluginval-0.25.0.txt)。
- [0.25.5 验证报告](VALIDATION-0.25.5.md) 与[云端 CI（head `ec12251370d0`）](GITHUB-CI-0.25.5.md)。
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
