# Anyvoc 验证记录入口

当前源码为 **0.23.0（Stage 3A 音质与波表编辑升级）**。[本版验证](VALIDATION-0.23.0.md)记录逐振荡器高质量插值开关（`oscNHighQuality`，schema 16）、波表公式生成器与三个新帧工具、导入报告与 6 种位深覆盖、参数 1,320→1,323：正式无插桩 Release、**236 组（79／139／12／6，204.78 秒）**、pluginval strictness 5（seed `0x50173ef`）、四份核心演示对冻结 0.20.4 的逐字节回归、27 份 raw float32 缓存回归（`3,250,368` 字节、`audio_bytes_exact: true`）、92 张界面预览、14 个混叠量化 case 与候选包完整性校验全部通过。门禁行（24 kHz 源 6 kHz 纯音 ×1.498）带外能量 **−26.39 → −42.84 dB（改善 16.45 dB）**；HQ 打开状态的代价由 `--benchmark-interpolation` 记录（采样 +4.0～4.3%、颗粒 +41.1%、波表 16 声部 unison +54.1%）。候选入口为 `dist/Anyvoc-0.23.0-Windows/Anyvoc.exe`，最终结果以包外 `dist/Anyvoc-0.23.0-PackageVerification.json` 为准。**0.23.0 的云端 CI 已在 `main` = `f4ebac1` 上跑通**（运行 `46310022758`，236 组 79／139／12／6 + 20／12／7／27 项工具自检），见 [0.23.0 云端 CI](GITHUB-CI-0.23.0.md)；[0.22.0 的云端 CI](GITHUB-CI-0.22.0.md) 对应 `7f6d8da`，两版结论互不替代。质量规则与两种度量见[插值质量说明](AUDIO_QUALITY.md)。

原生演奏、真人听音、外接 MIDI／MPE、ASIO 独占与 DAW 工程仍未验收。**本版没有重跑实机探针**：HQ 默认关闭时 DSP 指令流与 0.22.0 相同，实机数据沿用[0.22.0 实时记录](REALTIME-0.22.0.md)；HQ 打开状态没有实机数据。离线平均性能与静音探针不保证实时无掉音。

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
