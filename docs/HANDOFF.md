# 开发交接（2026-11-30）

日期：**2026-11-30 05:10（Asia/Shanghai）**。本轮按 [分阶段开发计划](DEVELOPMENT_PLAN.md) 从 0.22.0 继续推进。**Stage 0、Stage 1（`0.21.0`）、Stage 2（`0.22.0` / schema 15）、Stage 3A（`0.23.0` / schema 16）均已完成、通过全部门禁并已打包。** 上一份交接（0.20.4 暂停）保存在 Git 历史 `af1ebdd`；Stage 2 的完成版交接保存在 `cf2bcc8`。

> [!IMPORTANT]
> 1. `main` 当前等于 `origin/main` = `f4ebac1`（Stage 3A 合入提交）。Stage 3A 在 `feat/stage3a-audio-quality` 分支上完成并经 `--no-ff` 合入，已推送。
> 2. 0.23.0 的 7 个 PE 产物、92 张预览、混叠报告、发行包全部落在 `build/`、`dist/` 下，这两个目录被 Git 忽略；**可回溯的部分是 `docs/aliasing-report-0.23.0.json`（混叠量化）与 `docs/images/`（92 张界面图）**，其余只能在本机复现。
> 3. 0.23.0 **已推送并完成云端复核**：`main` = `f4ebac1`，Actions 运行 `46310022758` success，见 [GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)。后续新提交仍须按各自 HEAD SHA 另行核对。

## 一、仓库与环境

| 项目 | 当前状态 |
| --- | --- |
| 分支 | `feat/stage3a-audio-quality`（从 `main@cf2bcc8` 分出），已合入 `main` = `f4ebac1` |
| 版本 | `0.23.0` · schema **16** · 宿主参数 **1,323** · 调制目标 **68** · 每行路由 **21** 字段 |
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

### Stage 2：0.22.0 扩展调制目标（提交 `3c4ecf1`，合并 `7f6d8da`，文档修正 `cf2bcc8`）

| 项目 | 结果 |
| --- | --- |
| 参数与状态 | 目标 **36 → 68**，参数 **1,256 → 1,320**（每行尾部追加 `modNExtEnabled`/`modNExtTarget`，version hint 15），`storedRouteFieldCount` **19 → 21**，`publishedRouteFields` 608 → **672**，schema **14 → 15**。前 1,256 个参数与 0–35 号目标、0–24 号调制源零重排 |
| 目标优先级 | `Ext > Macro > LfoPhase > Warp > DestBank > Dest`；启用 Ext 时原子清空其余五层，旧工程路由不被抢占 |
| DSP | 每声部：三振荡器 Level/Pan/Detune/Fine、颗粒 Size/Density/Spray、Sub、Noise、双滤波 Key Track；全局 FX 61–67 按发声声部取平均 + 15 ms 平滑，仅在存在 FX 路由时切 16 样本子块 |
| 全量测试 | **230/230（78 / 136 / 10 / 6）**，0 FAIL，207.82 秒 |
| 逐字节回归 | 4 份演示 SHA-256 与冻结 0.20.4 **完全一致**；27 份 raw float32 `audio_bytes_exact: true`；Chaos／Macro 独立分析均 `PASS` |
| pluginval | strictness 5 `SUCCESS`，seed `0x53014f5`，日志 [pluginval-0.22.0.txt](pluginval-0.22.0.txt) |
| 实机回调 | 8 场景 × 60 秒 × 3 轮 = 24 次采集、270,000 块全部 `valid`；新增 `matrix-extended` 与 `matrix-fx` **各 0 超预算** |
| 云端 CI | `main` = `7f6d8da`，运行 `46295228019` success（16 分 31 秒），7 成员附件逐字节归档为 `docs/github-ci-0.22.0-*`，见 [GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md) |
| 发行包 | `dist/Anyvoc-0.22.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |

### Stage 3A：0.23.0 音质与波表编辑升级（本轮完成）

| 项目 | 结果 |
| --- | --- |
| 插值内核 | 新增四点 Catmull-Rom 读法（`cubicBlend`/`periodicCubic`/`readTableHigh`/`readAudioHigh`），覆盖波表级内相位、样本位置、颗粒 grain 三条读取路径；warped/cross-warped 读取也一并分派 |
| 质量开关 | `OscSettings::highQuality` → 宿主参数 `osc1..3HighQuality`（`AudioParameterBool`，version hint **16**），参数 **1,320 → 1,323**、schema **15 → 16**；前 1,320 个参数与全部路由字段零重排 |
| 逐字节保真 | 默认关。四份演示 SHA-256 与冻结 0.20.4 **完全一致**，27 份缓存回归 `audio_bytes_exact: true` |
| 波表编辑器 | 公式生成器（`Source/WavetableFormula.h/.cpp`，变量 `t`、常量 `pi/tau/e`、`+ - * / % ^`、19 个函数、长度 512／深度 32 上限）+ 三个新帧工具 `ALIGN PHASE`、`SMOOTH SPECTRUM`（保留 1–8 次谐波）、`CROSSFADE`（与下一帧 50% 混合）；Lab 里共 7 个处理按钮 + 公式框 + `GENERATE` |
| 导入健壮性 | `ImportReport` 回报源采样率／位深／整型或浮点／是否重采样／失败原因；采样 16/24/32-bit int 与 32-bit float 全部覆盖测试 |
| 混叠量化 | `AnyvocEngineTests --aliasing-report`（Hann 16384 点 FFT + 5-bin notch + 单音最小二乘拟合），14 个用例，归档 [aliasing-report-0.23.0.json](aliasing-report-0.23.0.json)；24 kHz 源 6 kHz 纯音在 ×1.498 变调下 **−26.39 → −42.84 dB（+16.45 dB）** |
| CPU 代价 | `AnyvocEngineTests --benchmark-interpolation`：采样 +4.31%／+4.01%，颗粒 **+41.06%**，16 声部波表 unison **+54.10%** |
| 全量测试 | **236/236（79 / 139 / 12 / 6）**，0 FAIL，204.78 秒 |
| pluginval | strictness 5 `SUCCESS`，seed **`0x50173ef`**，日志 [pluginval-0.23.0.txt](pluginval-0.23.0.txt) |
| 预览图 | 92 张全量重生成；84 张与上一版逐字节相同，8 张（LFO 曲线／Chaos 动态页）因实时轨迹噪声不同而重写；已替换 `docs/images/` |
| 文档 | [VALIDATION-0.23.0.md](VALIDATION-0.23.0.md)、[AUDIO_QUALITY.md](AUDIO_QUALITY.md)、[GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)；STATUS／README／BUILDING／TESTING／ROADMAP／USER_GUIDE／DEVELOPMENT_PLAN／VALIDATION 全部改为 0.23.0 口径 |
| 发行包 | `dist/Anyvoc-0.23.0-Windows-x64.zip`、`-Source.zip`、`-PackageVerification.json` 校验通过 |
| 云端 CI | `main` = `f4ebac1`，运行 `46310022758` success（16 分 32 秒）：236 组（79／139／12／6，JUnit 232.153 秒）+ 20／12／7／27 项工具自检；7 成员附件 12,492 字节逐字节归档为 `docs/github-ci-0.23.0-*` |

**与计划完成标准的差距，需如实保留：**

- 「完整资源快照」只做到**逐帧撤销**（`WavetableDocument` 的 undo 历史，上限 20 步），**没有做整个资源（多帧 + 相位 + 谐波批量）的一次性快照与恢复**。Stage 3A 的 Exit Gate 已按此打勾并注明未完成项。
- 插值升级只做到 **4 点 Catmull-Rom**，**没有做带限 Sinc 重采样**。混叠报告已量化说明：多 partial 与 Warp 场景的带外能量由 mip 带限与 Warp 自身谐波决定，换更宽的核收益接近 0；真正的带限重采样留给后续阶段。
- 0.23.0 **没有重跑 60 秒实机回调采集**，实时数据沿用 0.22.0 的 `build/realtime-probe-0.22.0`（EXE 哈希不同，不能直接引用为 0.23.0 结论）。HQ 开启后的实时表现只有离线 `wall/audio` 数字。
- 0.23.0 **已推送，云端 CI 已成功**：`main` = `f4ebac1`，运行 `46310022758`，236 组（79／139／12／6）+ 20／12／7／27 项工具自检全绿，7 成员附件（12,492 字节）逐字节归档为 `docs/github-ci-0.23.0-*` 并记入 [GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)。云端仍未开音频设备，也未跑 pluginval、混叠报告或插值基准。
- 真人听音、外接 MIDI/MPE、ASIO 独占、DAW（FL Studio）工程验收、独立版退出重启手工流程，全部仍未做。
- 96 kHz 实测仍不可做：设备在共享模式下只开放 48 kHz。

## 三、本轮踩到的坑与修正（供后续参考）

1. **`Tests/ProcessorTests.cpp` 里所有「从参数表尾部倒数」的断言**必须先减去新增参数数：本轮新增 `constexpr int highQualityParameterCount = 3;`，并把 `all.size() - extendedDestinationParameterCount - N` 之类全部改成再减 3，聚合断言改成再加 3。漏掉任一处都会报「新参数被插进旧宿主自动化顺序」「did not append exactly … host controls」「A schema 10 parameter moved」这类误导性错误。
2. **`edit` 工具写文件会丢 UTF-8 BOM**：`docs/快速开始.txt` 改完必须用 `[System.IO.File]::ReadAllBytes/WriteAllBytes` 把 `EF BB BF` 补回去；用 Python 改写时用 `io.open(..., encoding='utf-8-sig', newline='')` 同时保住 BOM 与 CRLF。
3. **pluginval 是 GUI 子系统程序**：`pluginval.exe … > file 2>&1` 得到 0 字节文件和空 `$LASTEXITCODE`。必须用 `Start-Process -Wait -PassThru -NoNewWindow -RedirectStandardOutput … -RedirectStandardError …`。
4. **`ctest` 不在 PATH 时** PowerShell 会打印 CommandNotFoundException 但退出码仍为 0；要么用绝对路径 `…\CMake\bin\ctest.exe`，要么查 `$LASTEXITCODE`。
5. **FFT 长度必须 ≤ 渲染长度**：`--aliasing-report` 首版用 65536 点 FFT 配 12000 帧渲染，直接触发 `Not enough steady audio for an aliasing spectrum`。
6. **采样用例要开 `sampleLoop`**：单次触发在 0.5 秒后结束，后段全零会让混叠统计报 `The aliasing fixture was silent`。
7. **整数八度测不出插值差异**：24 kHz 源在 48 kHz 输出、根音 60 下按 note 84/96/108 演奏时步进正好是整数，根本不需要插值，增益恒为 0 dB。必须用非整数倍率（note 67/73/77）。
8. **混叠要用「带外能量」和「正弦拟合残差」两种度量**：带外能量在 mip 带限的波表与自生谐波的 Warp 上恒为 0 dB；只有低采样率源上的单音才能用拟合残差看出 16 dB 级的差别。
9. **`(Get-Content -Raw) -replace … | Set-Content -Encoding utf8` 会写坏中文 Markdown**（变 GBK 乱码）。一律用 `edit`/`write`。
10. **新增测试函数写在文件末尾容易漏命名空间闭合**，编译器报 `error C1075: “{”: 未找到匹配令牌` 时先数花括号。

## 四、后续阶段（未开始）

Stage 3 剩余部分需拆成 **3B（更多波表/采样编辑与带限重采样）** 与 **3C（导入流程与预设资源打包）**；再往后是 Stage 4–7：声源/SFZ/频谱、FX 总线/锁相 ARP/Clip/MPE、滤波与过采样、DAW 集成、本地化与 1.0。范围与完成标准见 [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md)。

以下几类验证都需要人工参与，不能用自动化替代：真人听音、外接 MIDI/MPE 硬件、FL Studio 中的交互验收、独立版退出重启流程。

## 五、操作注意

- `AnyvocRealtimeProbe --output` 必须使用**绝对路径**，且每次使用新的目录名，不会覆盖已有输出。
- `run_realtime_probe.py` 会在每次采集前后校验探针 EXE 的哈希。采集期间不要重新构建，也不要运行高 CPU 负载任务；也不要改 `Tests/RealtimeProbe.cpp`。
- 每次版本号变更，都必须在 `scripts/verify-release.py` 的 `FEATURE_POLICIES` 中加入对应条目。0.23.0 的条目已在 `:118-141` 附近。
- 不要覆盖 `dist/Anyvoc-0.20.4-*`、`dist/Anyvoc-0.21.0-*`、`dist/Anyvoc-0.22.0-*`、`dist/Anyvoc-0.23.0-*`、`build/frozen-0.20.4-*`、`build/realtime-probe-0.20.4`、`build/realtime-probe-0.21.0*`、`build/realtime-probe-0.22.0`。
- 正常构建必须保持 `ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`，不要分发带插桩的诊断二进制。
- PowerShell 5 中，Python 子进程把内容写到 stderr 时，`Tee-Object` 会被当作错误；用 `> file 2>&1` 重定向即可。
- 需要推送和查看云端 CI 时，先征得用户同意再 `git push`，然后按完整 HEAD SHA 核对 Actions 运行。
- `git worktree` 用完要 `git worktree remove <path> --force`；`build/` 在 worktree 里不存在时，`third_party/JUCE` 需要 `robocopy` 手动补齐才能构建。
- 混叠报告与 CPU 基准都要重新生成时：`AnyvocEngineTests.exe --aliasing-report <绝对 json>`、`AnyvocEngineTests.exe --benchmark-interpolation`，输出不要落到 `build/frozen-*` 或已有冻结目录里。
