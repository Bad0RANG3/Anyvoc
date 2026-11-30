# Anyvoc 验证记录入口

当前源码为 **0.23.5（Stage 3B 多采样与 SFZ 键区）**。[本版验证](VALIDATION-0.23.5.md)记录受约束的 SFZ 读取器（4 header／22 opcode／30 显式忽略／14 条硬性拒绝，见 [SFZ 子集](SFZ_SUBSET.md)）、键区与力度层多采样引擎、工程自包含（采样重采样到 48 kHz 后嵌入状态，删掉源目录仍能还原）、四态声源与一步撤销，参数 1,323→1,326、schema 16→17：正式无插桩 Release、**252 组（81／145／12／8／6，216.29 秒）**、pluginval strictness 5（seed `0x1cb5a5`）、四份核心演示对冻结 0.20.4 的逐字节回归、27 份 raw float32 缓存回归（`3,250,368` 字节、`audio_bytes_exact: true`）、92 张界面预览与包完整性校验全部通过。`oscNMode` 仍是三项，第四态由新增的 `oscNMultisample` 开关承载，避免改变旧工程的归一化映射；`ampeg_*` 只读取校验、未逐区域生效，原因与缺口逐条写在验证报告第四节。候选入口为 `dist/Anyvoc-0.23.5-Windows/Anyvoc.exe`，最终结果以包外 `dist/Anyvoc-0.23.5-PackageVerification.json` 为准。**0.23.5 已推送，四次云端运行都 success**：`main` = `85edf363`（运行 `46332312413`）、归档提交 `68cbd723`（运行 `46334896965`）、打包修复提交 `606b7c6`（运行 `46337469804`）各 251 组 81／144／12／8／6，音频预算修复提交 `b586b81`（运行 `46345075854`）为 252 组 81／145／12／8／6；四次均含 20／12／7／27 项工具自检，见 [GITHUB-CI-0.23.5.md](GITHUB-CI-0.23.5.md)；[0.23.0 的云端 CI](GITHUB-CI-0.23.0.md) 对应 `f4ebac1`（运行 `46310022758`，236 组 79／139／12／6），[0.22.0](GITHUB-CI-0.22.0.md) 对应 `7f6d8da`，各版结论互不替代。质量规则与两种度量见[插值质量说明](AUDIO_QUALITY.md)。

原生演奏、真人听音、外接 MIDI／MPE、ASIO 独占与 DAW 工程仍未验收。**本版没有重跑实机探针**：多采样与 Sample 模式共用同一条 `sampleOscillator` 读取路径，默认工程不含 `.sfz`，实机数据沿用[0.22.0 实时记录](REALTIME-0.22.0.md)；多采样开启后的 60 秒三轮数据没有。多采样规模另有离线实测（--multisample-scale：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718），但没有声卡回调下的 60 秒采集。离线平均性能与静音探针不保证实时无掉音。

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
