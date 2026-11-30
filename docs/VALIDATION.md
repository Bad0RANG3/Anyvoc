# Anyvoc 验证记录入口

当前源码为 **0.24.0（Stage 3C 频谱声源）**。[本版验证](VALIDATION-0.24.0.md)记录离线 STFT 分析缓存、相位声码器重合成（变速不改音高、变调不改时长、零额外块延迟）、真实频谱图与 `ampeg_*` 逐区域生效，参数 1,326→1,338、schema 17→18：正式无插桩 Release、**269 组（81／149／12／8／6／13，213.01 秒）**、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示对冻结 0.20.4 的逐字节回归、27 份 raw float32 缓存回归（`3,250,368` 字节、`audio_bytes_exact: true`）、95 张界面预览、真实声卡 60 秒频谱回调与包完整性校验全部通过。`oscNMode` 仍是三项，第四态由 `oscNMultisample`、第五态由新增的 `oscNSpectral` 开关承载，避免改变旧工程的归一化映射；延迟上限 **0 额外块延迟**写入 [频谱声源](SPECTRAL.md) 并与 `SpectralVoice::latencySamples == 0` 双向吻合，已知限制（20 秒单声道上限、变调不守恒单分音电平、Unison 只读索引 0）逐条写在报告第四节。候选入口为 `dist/Anyvoc-0.24.0-Windows/Anyvoc.exe`，最终结果以包外 `dist/Anyvoc-0.24.0-PackageVerification.json` 为准。**云端 CI 已在本版 head `38204c43` 重新登记**（运行 `46375884843` success，269 组 + 20／12／7／27 项自检，见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md)）。此前的 0.23.5 四次 success 仍保留：`main` = `85edf363`（运行 `46332312413`）、归档提交 `68cbd723`（运行 `46334896965`）、打包修复提交 `606b7c6`（运行 `46337469804`）各 251 组 81／144／12／8／6，音频预算修复提交 `b586b81`（运行 `46345075854`）为 252 组 81／145／12／8／6；四次均含 20／12／7／27 项工具自检，见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)；[0.23.0 的云端 CI](GITHUB-CI-0.23.0.md) 对应 `f4ebac1`（运行 `46310022758`，236 组 79／139／12／6），[0.22.0](GITHUB-CI-0.22.0.md) 对应 `7f6d8da`，各版结论互不替代。质量规则与两种度量见[插值质量说明](AUDIO_QUALITY.md)。

原生演奏、真人听音、外接 MIDI／MPE、ASIO 独占与 DAW 工程仍未验收。**本版新做了一次实机探针**：`--case spectral` 在 `扬声器 (NICEHCK HiFi Audio)` 上以 48 kHz／256 样本采集 60 秒 16 复音三振荡器全频谱负载，11,250 次计入回调、`process` 均值 1.3959 ms、p99 3.0434 ms、预算 5.333 ms、超预算 6 次，见[实机记录](REALTIME-0.24.0.md)。这是一条路径一条设备的数据，不等于其他缓冲、设备或并发 UI 条件下也准时。多采样规模沿用 0.23.5 的离线实测（--multisample-scale：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718），声卡回调下的多采样 60 秒采集仍没有。离线平均性能与静音探针不保证实时无掉音。

- [0.24.0 频谱声源](VALIDATION-0.24.0.md)、[频谱声源说明](SPECTRAL.md)、[实机回调](REALTIME-0.24.0.md)、[pluginval 日志](pluginval-0.24.0.txt)。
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
