# 开发交接（2026-11-30）

日期：**2026-11-30 02:20（Asia/Shanghai）**。本轮按 [分阶段开发计划](DEVELOPMENT_PLAN.md) 从 0.21.0 继续推进。**Stage 0、Stage 1（`0.21.0`）、Stage 2（`0.22.0` / schema 15）均已完成、通过全部门禁并已打包。** 上一份交接（0.20.4 暂停）保存在 Git 历史 `af1ebdd`，Stage 2 进行中的中间态交接保存在 `98847da` 之后的工作区历史。

> [!IMPORTANT]
> 1. 本地 `main` 原本比 `origin/main` **领先 2 个提交**（`dd07a4b`、`98847da`），现已在此基础上追加 Stage 2 的提交。
> 2. 0.22.0 的 5 个 PE 产物、22 份界面／演示／探针证据与发行包全部落在 `build/`、`dist/` 下，这两个目录被 Git 忽略；**可回溯的部分已归档进 `docs/github-ci-0.22.0-*`（7 份云端原件）**，其余只能在本机复现。
> 3. 0.22.0 已推送并完成云端复核：`main` = `7f6d8da`，Actions 运行 `46295228019` success，见 [GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md)。后续新提交仍须按各自 HEAD SHA 另行核对。

## 一、仓库与环境

| 项目 | 当前状态 |
| --- | --- |
| 分支 | `feat/stage2-mod-targets`（从 `main@98847da` 分出），完成后合入 `main` |
| 版本 | `0.22.0` · schema **15** · 宿主参数 **1,320** · 调制目标 **68** · 每行路由 **21** 字段 |
| Git 作者 | 已在仓库本地配置 `Bad0RANG3 <110911829+Bad0RANG3@users.noreply.github.com>` |
| JUCE | 子模块固定 `29396c22c93392d6738e021b83196283d6e4d850`（8.0.12），未改动 |
| CMake | 不在默认 PATH。每条构建命令前先执行：`$env:PATH = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;$env:PATH"` |
| 工具链 | VS 2022 BuildTools，MSVC 19.44.35228，Windows SDK 10.0.26100，CMake 3.31.6 |
| pluginval | `tools/pluginval/pluginval.exe`（v1.0.4，目录被 Git 忽略） |
| 声卡 | `扬声器 (NICEHCK HiFi Audio)`，WASAPI 共享，仅 48000 Hz，缓冲 144–2048 帧 |
| 本机 DAW | `C:\Program Files\Image-Line\FL Studio 2025`（尚未用于任何验收） |

## 二、已完成的阶段

### Stage 0：0.20.4 收口（提交 `72c631a`）

| 项目 | 结果 |
| --- | --- |
| 云端 CI | Actions 运行 `44302253865`，对应 `af1ebdd`，success；220 组 CTest 与 20/12/7/27 项工具自检通过。见 [GITHUB-CI-0.20.4.md](GITHUB-CI-0.20.4.md) |
| 本地回归 | 220/220 CTest，pluginval strictness 5 通过，生成 92 张预览图 |
| 冻结基线 | `build/frozen-0.20.4-baseline/`（4 份演示 WAV）；`build/frozen-0.20.4-cache-regression/`（27 份 raw float32 + manifest） |
| 实机回调基线 | 6 种负载 × 60 秒 × 3 轮，共 202,500 块，超预算 **214** 次，见 [REALTIME-0.20.4.md](REALTIME-0.20.4.md) |
| 发行包 | `dist/Anyvoc-0.20.4-*`，`verify-release.py` 通过，**已冻结** |

**未完成：** 计划 Stage 0 中的独立版 S01–S12 **真人听音验收没有做**；只做了窗口启动和正常关闭的冒烟检查。这一项至今仍未做。

### Stage 1：0.21.0 实时性能与可靠性（提交 `dd07a4b`，合并 `98847da`）

| 项目 | 结果 |
| --- | --- |
| DSP 优化 | Chaos LFO 的 `pointX()` 与多步 RK4、未路由 LFO 惰性求值、跨声部共享振荡器控制缓存、颗粒内循环、`ANYVOC_NOINLINE` 隔离热点函数 |
| 逐字节等价 | 4 份演示 WAV 与 27 份缓存回归音频**和 0.20.4 逐字节相同** |
| 新增测试 | 4 组：多素材重启恢复、损坏素材容错、ARP/踏板/抢音压力、MIDI 缓冲容量；CTest **224/224** |
| 实机回调 | 202,500 块中超预算 **214 → 15**；`matrix` 剩 15 次 |
| 文档 | [VALIDATION-0.21.0.md](VALIDATION-0.21.0.md)、[REALTIME-0.21.0.md](REALTIME-0.21.0.md) |
| 发行包 | `dist/Anyvoc-0.21.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |

### Stage 2：0.22.0 扩展调制目标（本轮完成）

| 项目 | 结果 |
| --- | --- |
| 参数与状态 | 目标 **36 → 68**，参数 **1,256 → 1,320**（每行尾部追加 `modNExtEnabled`/`modNExtTarget`，version hint 15），`storedRouteFieldCount` **19 → 21**，`publishedRouteFields` 608 → **672**，schema **14 → 15**。前 1,256 个参数与 0–35 号目标、0–24 号调制源零重排 |
| 目标优先级 | `Ext > Macro > LfoPhase > Warp > DestBank > Dest`；启用 Ext 时原子清空其余五层，旧工程路由不被抢占 |
| DSP | 每声部：三振荡器 Level/Pan/Detune/Fine、颗粒 Size/Density/Spray、Sub、Noise、双滤波 Key Track；全局 FX 61–67 按发声声部取平均 + 15 ms 平滑，仅在存在 FX 路由时切 16 样本子块 |
| 全量测试 | **230/230（78 / 136 / 10 / 6）**，0 FAIL，207.82 秒 |
| 逐字节回归 | 4 份演示 SHA-256 与冻结 0.20.4 **完全一致**；27 份 raw float32 `audio_bytes_exact: true`；Chaos／Macro 独立分析均 `PASS` |
| pluginval | strictness 5 `SUCCESS`，seed `0x53014f5`，日志 [pluginval-0.22.0.txt](pluginval-0.22.0.txt) |
| 预览图 | 92 张全量重生成并已替换 `docs/images/`；1120×760、1008×684、1568×1064 无裁切，矩阵下拉 68 项 |
| 离线基准 | 与 0.21.0 同机 `git worktree` 交替 A/B 各 3 轮；两侧 `CHECKSUM` 一致（matrix `0.204156`、macros `0.039300`），矩阵 ±0.41%、宏三快一略慢 +1.10% |
| 实机回调 | 8 场景 × 60 秒 × 3 轮 = 24 次采集、270,000 块全部 `valid`；新增 `matrix-extended`（32 路扩展目标 + 400 Hz audio-rate LFO）与 `matrix-fx`（32 路全局 FX 目标）**各 0 超预算**，最大单块 4.658 / 3.636 ms（预算 5.333 ms） |
| 文档 | [VALIDATION-0.22.0.md](VALIDATION-0.22.0.md)、[REALTIME-0.22.0.md](REALTIME-0.22.0.md)、[MODULATION_TARGETS_V2.md](MODULATION_TARGETS_V2.md)、[GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md)；STATUS／README／BUILDING／TESTING／ROADMAP／ROUTE_PUBLICATION／USER_GUIDE／DEVELOPMENT_PLAN 全部改为 0.22.0 口径 |
| 发行包 | `dist/Anyvoc-0.22.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |
| 云端 CI | `main` = `7f6d8da`，运行 `46295228019` success（16 分 31 秒）：230 组（78/136/10/6，JUnit 225.176 秒）+ 20／12／7／27 项工具自检；7 成员附件 12,067 字节逐字节归档为 `docs/github-ci-0.22.0-*` |

**与计划完成标准的差距，需如实保留：**

- `matrix` 场景本轮有 **32** 次超预算（历史上 0.21.0 记录 15 次）。同机交替 A/B 显示 **0.21.0 自己的同一 EXE** 也漂到 54 次、均值只差 0.2%（2.705 vs 2.699 ms）、p99 区间完全重叠，因此判定为 Windows 11 WASAPI 共享模式下的调度抖动，**不是本版回归**；但该结论仍属推断，**没有内核/ETW 级别的抢占证据**。若要严格收口，仍需继续降低 32 路曲率矩阵的每采样 `std::pow` 成本，或补 ETW/xperf 证据。
- 计划要求做一次真实的「独立版退出 → 移走素材 → 重启 → LOAD」验收，**仍未做原生操作**，只有自动化测试覆盖。
- 96 kHz 实测无法完成：设备在共享模式下只开放 48 kHz。
- G6 已在推送后补齐云端证据：`main` = `7f6d8da`，运行 `46295228019`，230 组（78/136/10/6）+ 20／12／7／27 项工具自检全绿，7 成员附件逐字节归档为 `docs/github-ci-0.22.0-*` 并记入 `docs/GITHUB-CI-0.22.0.md`。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW（FL Studio）工程验收全部未做。

## 三、本轮踩到的坑与修正（供后续参考）

1. **旧测试把 36 当作非法目标**：Stage 2 让 36（Osc A Level）合法后，`testAdditionalModulationDestinations`、`testModulationAssignment`、`testHistoryCompoundEdits`、`testRemoveDestinationRoutesAtomicAudioAndGuards` 里的「非法值 36」全部失效。已统一改为 `modulationDestinationCount`（68）而不是硬编码数字——跟随常量后未来再加目标不会重现同类假失败。
2. **`renderDuringRouteNotification` 的两个回调写反**：签名是 `(processor, parameterId, boundary, operation, audioCheck)`，`operation` 在 message thread 跑、`audioCheck` 在 worker 线程跑。写反后 `entered.wait(5000)` 超时，报 *Writer did not reach the requested concurrent route boundary*。
3. **离屏编辑器没有 native peer**：`Component::isShowing()` 在未 attach 的编辑器上恒为 `false`。测试要么先 `editor->setVisible(true)`，要么用 `modulationControlVisible()` 沿祖先链查 `isVisible()`。
4. **扩展层首版实现让矩阵场景慢 1.5–4%**：根因不是清零，而是 `mod` 数组从 36 项扩到 68 项后的栈帧与寄存器压力。最终方案：扩展半段不参与逐次清零、FX 累加器提升为成员、扩展读取全部由控制率标志短路，回退归零。
5. **`matrix-extended` 首版目标分配漏目标**：用 `(r*7+3)%25` 取模只覆盖 26 个不同目标、漏掉 57 号 Sub Level。改为 `route r → 目标 36+r` 后 32 个目标全覆盖。
6. **`AnyvocRealtimeProbe --output` 有 `.capture-lock` 空目录占位**：重跑同一目录会报 INVALID，必须同时删 json/csv 与 `.capture-lock`。
7. **`AnyvocEngineTests --render-cache-regression` 要求目录不存在**，先 `Remove-Item -Recurse -Force`。
8. **`analyze_realtime_probe.py` 的 `PARAMETER_COUNT` 硬编码 1256**，0.22.0 下会让 18 份记录全部 FAIL；已改为 1320。
9. **`run_realtime_probe.py` 输出是平铺文件名**（`round-<r>-<case>.json`），不是子目录。
10. **不要用 PowerShell 的 `Set-Content` 改仓库里的中文 Markdown**：会把 UTF-8 写成 GBK 乱码。改用 `edit` 工具（保留原编码与行尾）。

## 四、后续阶段（未开始）

Stage 3–7 的范围与完成标准见 [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md)：声源/SFZ/频谱、FX 总线/锁相 ARP/Clip/MPE、滤波与过采样、DAW 集成、本地化与 1.0。Stage 3 需拆成 3A／3B／3C 三个独立可交付里程碑，禁止大爆炸式合并。

以下几类验证都需要人工参与，不能用自动化替代：真人听音、外接 MIDI/MPE 硬件、FL Studio 中的交互验收。

## 五、操作注意

- `AnyvocRealtimeProbe --output` 必须使用**绝对路径**，且每次使用新的目录名，不会覆盖已有输出。
- `run_realtime_probe.py` 会在每次采集前后校验探针 EXE 的哈希。采集期间不要重新构建，也不要运行高 CPU 负载任务；也不要改 `Tests/RealtimeProbe.cpp`。
- 每次版本号变更，都必须在 `scripts/verify-release.py` 的 `FEATURE_POLICIES` 中加入对应条目。
- 不要覆盖 `dist/Anyvoc-0.20.4-*`、`dist/Anyvoc-0.21.0-*`、`dist/Anyvoc-0.22.0-*`、`build/frozen-0.20.4-*`、`build/realtime-probe-0.20.4`、`build/realtime-probe-0.21.0*`、`build/realtime-probe-0.22.0`。
- 正常构建必须保持 `ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`，不要分发带插桩的诊断二进制。
- PowerShell 5 中，Python 子进程把内容写到 stderr 时，`Tee-Object` 会被当作错误；用 `> file 2>&1` 重定向即可。
- 需要推送和查看云端 CI 时，先征得用户同意再 `git push`，然后按完整 HEAD SHA 核对 Actions 运行。
- `git worktree` 用完要 `git worktree remove <path> --force`；`build/` 在 worktree 里不存在时，`third_party/JUCE` 需要 `robocopy` 手动补齐才能构建。
