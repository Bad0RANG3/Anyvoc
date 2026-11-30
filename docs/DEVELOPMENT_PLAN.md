# Anyvoc 分阶段开发与验收文档

> **文档定位**：本文档基于仓库当前基线（**`0.27.0` / Windows x64**）编写，定义从当前进度到 **1.0 正式版**的完整分阶段开发计划。  
> 每一阶段均明确规定 **做什么（交付范围）**、**怎么验收（可复现命令、用例与证据）**、**到什么程度算完成（量化准出标准 DoD）**，以及**明确不能算完成的边界**。
>
> **状态说明**：**Stage 0、Stage 1（`0.21.0`）、Stage 2（`0.22.0`）、Stage 3A（`0.23.0`）、Stage 3B（`0.23.5`）、Stage 3C（`0.24.0`）、Stage 4A（`0.25.0`）、Stage 4B（`0.25.5`）、Stage 4C（`0.26.0`）与 Stage 5（`0.27.0`）已交付；其中 Stage 4B 的「统一音符所有权状态机」只覆盖 ARP 与 Clip，外部 MIDI 与屏幕键盘尚未记账，记为部分达成；其中 Stage 4C 的 MPE 证据全部来自合成 MIDI，未做真实 MPE 硬件验收，记为「仅完成合成 MIDI 与工程验收」；其中 Stage 5 的过采样只做到 Drive 级、只有 4× 一档，且 44.1／88.2／96 kHz 无逐字节证据、真机矩阵只测到 48 kHz，记为「自动化完成、多采样率与原生待补」；其中 Stage 2 与 Stage 3A 的自动化门禁全部通过，但「原生实机手工验收」一项未完成，因此记为「自动化完成、原生待补」**（逐条见 [VALIDATION-0.27.0.md](VALIDATION-0.27.0.md)、[VALIDATION-0.23.0.md](VALIDATION-0.23.0.md)、[VALIDATION-0.22.0.md](VALIDATION-0.22.0.md) 与本文件各阶段 Exit Gate）。本文档为后续阶段的规划与执行基准，不改写任何已冻结版本的历史验收结论。当前进度摘要见 [STATUS.md](STATUS.md)，交接点见 [HANDOFF.md](HANDOFF.md)。

---

## 一、项目当前基线与架构约束

### 1.1 代码库与技术栈全景

| 维度 | 当前基线（0.27.0） |
| --- | --- | --- |
| **定位与协议** | 原创混合合成器（Windows x64 独立版 + VST3），AGPL-3.0；长期以 Serum 2 体验为参考，**不声称等价，不支持 Serum 预设** | [README.md](../README.md)、[LICENSE](../LICENSE) |
| **构建与依赖** | C++17、CMake ≥ 3.22、VS 2022 MSVC v143 `/MT`、固定 **JUCE 8.0.12**（`29396c22c93392d6738e021b83196283d6e4d850`） | [CMakeLists.txt](../CMakeLists.txt)、[scripts/build.ps1](../scripts/build.ps1) |
| **DSP 引擎** | 16 复音；3 振荡器（Wavetable / Sample / Granular / Multisample / Spectral，1–7 Unison，双层 Warp 与 FM/PM/AM/RM；频谱用相位声码器重合成，零额外块延迟）；Sub + Noise；双滤波（12/24 dB、串并联、分源路由，**7 种模型**：SVF / Ladder / Notch / Peak / Allpass / Formant / Comb）；4 包络；10 LFO（含 33 点 Custom、Lorenz/Rössler Chaos、Swing、20–1000 Hz Audio Rate）；32 行矩阵（**28 源** / **68 目标**，含 MPE Bend／Slide／Pressure）；8 宏（含单采样反馈与 EV 快照）；两层精确曲率缓存（+12 KiB）；八槽可重排效果机架（Drive / Chorus / Delay / Reverb / 三段参数 EQ / Compressor / Phaser，5 ms 交叉淡化重排）与 Main / Bus 1 / Bus 2 三条效果总线；**MPE Zone 划分与每音符表达**（12／24／48／96 半音弯音、Slide、Pressure）；**Draft / Normal / High 三档渲染成本**（控制网格 32／16／8 样本，High 在 Drive 级 4× 过采样；时间窗可选按 `sampleRate/48000` 缩放） | [SynthEngine.h](../Source/SynthEngine.h)、[SynthEngine.cpp](../Source/SynthEngine.cpp)、[ModulationRoute.h](../Source/ModulationRoute.h)、[MpeExpression.h](../Source/MpeExpression.h)、[ChaosLfoModel.h](../Source/ChaosLfoModel.h)、[FILTERS.md](FILTERS.md)、[QUALITY.md](QUALITY.md) |
| **处理器与状态** | **1,384 个宿主参数**、**状态 schema 23**、**28 个工厂音色**；SoundHistory 撤销/重做（含 Clip 编辑）；**672** 字段无锁原子路由镜像（`RoutePublicationScope`）；16 通道 × 128 音高计数式 ARP（宿主 PPQ 网格锁相、五种取音模式、Swing）与内置 Clip（512 音符上限、`<CLIP>` 持久化）、ARP／Clip 音符所有权引用计数表；4 个 MPE 参数（`mpeEnabled`／`mpeBendRange`／`mpeLowerMembers`／`mpeUpperMembers`）；2 个滤波模型参数（`filterModel`／`filter2Model`）与 3 个质量参数（`qualityTier`／`renderQualityTier`／`sampleRateInvariance`），共 5 个尾部追加、下标 `1379..1383` | [PluginProcessor.h](../Source/PluginProcessor.h)、[PluginProcessor.cpp](../Source/PluginProcessor.cpp)、[ClipTimeline.h](../Source/ClipTimeline.h) |
| **界面与离线模型** | PLAY 入门页 + SYNTH / FILTER / MOD / FX 深度页、Wavetable Lab、LFO Lab（曲线工具 + Chaos 轨迹）、Preset Browser、**QUALITY 面板**（三档与模型感知频响曲线）；默认 `1120×760`、最小 `1008×684` | [PluginEditor.cpp](../Source/PluginEditor.cpp)、[WavetableDocument.cpp](../Source/WavetableDocument.cpp)、[LfoCurveDocument.cpp](../Source/LfoCurveDocument.cpp)、[PresetLibrary.cpp](../Source/PresetLibrary.cpp) |
| **自动化验证** | 6 套 CTest 共 **290 组**（Engine 90 / Processor 161 / Wavetable 12 / SFZ 8 / PresetLibrary 6 / Spectral 13）；98 张 UI 静态预览；4 份核心 WAV 演示回归 + 27 份 raw float32 缓存回归（逐字节一致只覆盖 48 kHz）；`--aliasing-report`（14 个 case）与 `--benchmark-interpolation` 两个离线报告入口，外加 0.27.0 的 `--filter-report`（56 个 case，`scripts/run_quality_matrix.py` 重建矩阵）、`--quality-report`（12 个混叠 case）、`--quality-cost`（三档渲染耗时比）；`pluginval` strictness 10 | [docs/TESTING.md](TESTING.md)、[scripts](../scripts) |

### 1.2 不可突破的工程红线（全局约束）

以下规则贯穿所有后续阶段，违反任意一条即视为阶段验收不通过：

1. **宿主参数与状态向后兼容**：
   - 已发布的 **1,256 个宿主参数**（ID、顺序、范围、选项、默认值、版本提示）与 **0–35 号历史调制目标编号**、**0–24 号调制源编号**永久冻结，**禁止重排、改名或删除**；0.22.0 在尾部追加的 64 个 schema-15 参数与 36–67 号扩展目标的绑定关系一经发布同样冻结；0.23.0 追加的 3 个 schema-16 `oscNHighQuality` 参数与 `OscSettings::highQuality` 的绑定同理。
   - 新增参数只能**尾部追加**，并同步递增 `schema` 版本号；旧 `schema 1..N-1` 缺省字段按明确默认值迁移；当前 `schema` 遇缺字段、重复字段或非法值必须**原子拒绝**（不破坏当前声音与历史）。
   - 已有 **28 个工厂音色**的名称、顺序与预期听感不得无故破坏；若因 Bug 修复导致旧音频变化，必须保留前后可复现对比并书面解释。
2. **音频线程安全红线**：
   - `processBlock()` / `SynthEngine::render()` 内严禁文件 IO、UI 操作、阻塞互斥锁或无界临时堆分配。
   - 任何涉及 `MidiBuffer`、路由发布、素材指针切换的修改，必须明确并验证其无锁/固定容量/单次尝试边界。
3. **证据分离与诚实披露原则**：
   - **自动测试、隔离诊断、离线基准、`pluginval`、原生 UI 操作、真人听音、真实声卡回调测量、DAW 工程验收**属于八类独立证据，**绝不互相替代**。
   - 任何未实际执行的项必须标为“未测”，受阻项标为“受阻”，失败日志必须完整保留（禁止通过删用例、降 strictness、改写旧冻结包来“变绿”）。
   - 禁止分发带有 `ANYVOC_MIDI_ALLOCATION_DIAGNOSTIC=1` 插桩的二进制；冻结的 `0.20.2` / `0.20.3` 发行包与历史档案永久只读。

---

## 二、通用交付门禁（所有阶段共享的 Global DoD）

每个阶段除了满足各自的专属验收标准外，在宣布“阶段完成”前，必须全部通过以下 **7 项通用门禁**：

| 门禁项 | 验收方法 | 达标标准 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DANYVOC_BUILD_TESTS=ON -DANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF` + Release 构建 | 退出码 0；Standalone / VST3 / 测试可执行文件的 PE `FileVersion` 一致；无诊断宏与强制包含；固定 JUCE 提交未被私自改动。 |
| **G2. 全量 CTest 回归** | `ctest --test-dir build -C Release --output-on-failure --output-junit ...` | 四套目标全部通过，0 FAIL；总组数只允许随有评审的新增测试单调增加（0.23.0 基线 **236 组**）。 |
| **G3. 音频与独立分析回归** | 运行 `AnyvocProcessorTests.exe` 生成 4 份核心 WAV（Legacy / Motion / Chaos / Macro），对比冻结基线 + 执行 `analyze-macro-demo.py` & `analyze-chaos-demo.py` | 48 kHz / 24-bit / 双声道帧长精确匹配；无 NaN/Inf、无意外静音或满幅削波；未改算法的旧演示逐字节一致（若有意改动则附差异归因报告）；分析脚本 `status == PASS`。 |
| **G4. VST3 规范校验** | `Start-Process pluginval.exe --strictness-level 5 --validate Anyvoc.vst3 -Wait -PassThru` | 进程正常退出码 0；日志完整输出目标版本、模块路径、随机 seed 与末尾 `SUCCESS`。 |
| **G5. UI 静态布局回归** | `AnyvocProcessorTests.exe --preview <dir>` | 退出码 0；生成全部预期 PNG（基线 ≥96 张）；人工抽检本次变动页及 `Play` / 矩阵 / 最小窗口 `1008×684`，无文字裁切、重叠或控件串页，记录具体抽检文件名。 |
| **G6. 工具自检与 CI 闭环** | 推送最终提交至 GitHub，按完整 `HEAD SHA` 核对 Actions `windows.yml` | 本地与云端 236 CTest、探针 `--help`、分析器（20）/ 缓存比较器（12）/ 运行器（7）/ MIDI 比较器（27）全部 PASS；CI 结果绑定最终提交 SHA。 |
| **G7. 发行包与文档同步** | `scripts/package.ps1` → `scripts/package-source.py` → `scripts/verify-release.py` | Windows ZIP 与完整源码 ZIP 通过 CRC、路径安全、精确文件集合、内容与哈希校验；包外 `PackageVerification.json` 为 PASS；`STATUS.md` / `VALIDATION-x.y.z.md` / `TESTING.md` 与实际二进制一致。 |

---

## 三、全周期阶段路线总览

```mermaid
flowchart TD
    S0["Stage 0: 0.20.4 候选转正与实机基线闭环"]
    S1["Stage 1: 实时性能攻坚与可靠性闭环 (0.21.x)"]
    S2["Stage 2: 调制目标生态补全 (P1C / 0.22.x)"]
    S3["Stage 3: 声源与编辑器扩展 (P2 / 0.23.x-0.24.x)"]
    S4["Stage 4: 效果总线、锁相琶音/Clip 与 MPE (P3 / 0.25.x-0.26.x)"]
    S5["Stage 5: 音质精炼与多采样率稳定性 (P4 / 0.27.x)"]
    S6["Stage 6: 主流 DAW 实测与跨平台分发 (P5 / 0.28.x-0.29.x)"]
    S7["Stage 7: 新手体验、本地化、无障碍与 1.0 正式发布 (P6 / 1.0.0)"]

    S0 --> S1
    S1 --> S2
    S1 --> S6
    S2 --> S3
    S3 --> S4
    S4 --> S5
    S5 --> S6
    S6 --> S7
```

| 阶段 | 目标版本 | 核心主题 | 对应 ROADMAP | 关键里程碑标志 |
| --- | --- | --- | --- | --- |
| **Stage 0** | `0.20.4`（正式转正） | 解除声卡阻塞、补齐 CI/原生/实机实时证据 | 暂停交接前置 | 0.20.4 从“候选版”升级为“已验证交付版”，建立优化后真实设备基线 |
| **Stage 1** | `0.21.x` | 实时性能攻坚（消除 206 次超预算基线热点）+ 素材恢复 + 演奏零卡音 | 可靠性证据 | 48 kHz / 256 样本六大高负载实测超预算归零或达到明确收敛门槛 |
| **Stage 2** | `0.22.x` | 扩展声源/滤波/效果调制目标（Schema 15） | P1C 后续 | 覆盖主流音色设计核心目标，矩阵/外环/拖放/撤销全一致 |
| **Stage 3** | `0.23.x–0.24.x` | 波表/采样质量升级 + 多采样/SFZ + 频谱声源 | P2 | 支持标准 SFZ 子集与独立时间/音高重合成频谱振荡器 |
| **Stage 4** | `0.25.x–0.26.x` | 可重排 FX 总线 + 宿主锁相琶音/Clip + MPE | P3 | 多效果可拖拽重排、宿主 seek/loop 零脱拍、MPE 多音符独立表达 |
| **Stage 5** | `0.27.x` | 扩展滤波模型、过采样抗混叠与质量档位 | P4 | 完整频响/脉冲/抗混叠基准，44.1/48/96 kHz 全矩阵稳定 |
| **Stage 6** | `0.28.x–0.29.x` | Windows 主流 DAW（FL Studio 优先）实测 + macOS/AU | P5 | FL Studio/REAPER/Live D01–D09 全绿，macOS 签名公证可安装 |
| **Stage 7** | `1.0.0` | 完整中文/英文、引导教程、预设元数据、无障碍、正式发行 | P6 | 新手 5 分钟闭环 + 标准化 GitHub Release 公开交付 |

---

## 四、各阶段详细开发、验收与完成标准

---

### Stage 0：0.20.4 候选转正与实机基线闭环

> **前置准入**：用户明确下达恢复开发指令，且本机音频输出设备已由占用程序释放。

#### 1. 本阶段完成什么
本阶段**不修改生产 DSP 逻辑**，专注补齐 `0.20.4` 候选版暂停时遗留的 4 项空白证据，将 `0.20.4` 从候选状态正式收口：
1. **云端 CI 核验**：核对仓库最新 `main` head SHA 在 GitHub Actions `windows.yml` 的完整运行结果与 7 成员 artifact，并归档为 `docs/GITHUB-CI-0.20.4.md`。
2. **原生独立版人工与听音验收**：使用 `dist/Anyvoc-0.20.4-Windows/Anyvoc.exe` 执行独立版核心操作与真人听音（覆盖 S01–S12、P01–P04、R01–R05 的实机采样验证）。
3. **0.20.4 真实声卡实时基线测量**：在未修改 `Source/` 的前提下，启用 `ANYVOC_BUILD_REALTIME_PROBE=ON` 运行 6 场景 × 60 秒 × 3 轮静音回调测量，评估 `0.20.3` 矩阵缓存与 `0.20.4` ARP 存储修复在真实设备上的实际效果，归档为 `docs/REALTIME-0.20.4.md`。
4. **文档状态转正**：更新 `README.md`、`docs/STATUS.md`、`docs/VALIDATION-0.20.4.md`，移除“暂停/候选未验”提示（若实机暴露新缺陷，则冻结 0.20.4 为候选并直接立项 `0.20.5` 修复）。

#### 2. 怎么验收
- **CI 核对**：在 GitHub Actions 检索 `git rev-parse HEAD` 对应运行，下载并核对 `windows-test-evidence` 中 JUnit XML（220 PASS）与 4 份工具自检报告。
- **独立版实机检查**：按 [TESTING.md](TESTING.md) 第 5 节执行 S01–S12（重点记录驱动类型、采样率/缓冲、28 个工厂预设真人听音、PLAY/COPY/Undo/Save/重启加载）。
- **实时探针批处理与独立复算**：
  ```powershell
  cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DANYVOC_BUILD_REALTIME_PROBE=ON
  cmake --build build --config Release --target AnyvocRealtimeProbe --parallel 4
  $probe = "build/AnyvocRealtimeProbe_artefacts/Release/AnyvocRealtimeProbe.exe"
  & $probe --list
  # 先做 3 秒短测确认实际采样率与缓冲，再执行正式 6×60s×3 轮（示例为 48000 / 256）
  python scripts/run_realtime_probe.py --exe $probe --output build/realtime-0.20.4 --sample-rate 48000 --buffer-size 256 --seconds 60 --warmup 3 --rounds 3
  # 逐份执行 analyze_realtime_probe.py 独立重算
  ```

#### 3. 到什么程度算完成（Exit Gate）
- [x] 最新 `main` head 的 GitHub CI 全绿并已归档至 `docs/GITHUB-CI-0.20.4.md`（运行 `44302253865`，提交 `af1ebdd`）。
- [ ] ~~声卡独占已释放；独立版 `S01–S12` 全部获得实机 PASS 结论，记录真人听音设备与结果~~ —— **未完成**。只做了窗口启动与正常关闭的冒烟检查，28 个工厂音色的真人听音至今没有记录。该项保留为待办。
- [x] `AnyvocRealtimeProbe` 18 次采集全部退出码 0、数据有效，`analyze_realtime_probe.py` 18 份独立复算全部通过，并与 `0.20.2` 基线（206 次超预算）形成对照表，见 [REALTIME-0.20.4.md](REALTIME-0.20.4.md)。
- [x] **反例（不算完成）**：仅通过离线 220 组测试或 `pluginval`，但声卡未打开、探针采集失败或 CI 仍停留在旧 SHA `a956c5e3`，均**不得**宣布 Stage 0 完成。（本条为判定规则，保留。）

---

### Stage 1：实时性能攻坚与可靠性闭环（`0.21.x`）

> **前置准入**：Stage 0 完成，已掌握 `0.20.4` 在真实声卡上的最新热点数据（参考 `0.20.2` 基线：48 kHz / 256 样本下预算 `5.333 ms`，Matrix 27 / Lorenz 40 / Rössler 58 / Granular 81 次超预算，最坏块 `9.474 ms`）。

#### 1. 本阶段完成什么
按“先打通最慢热点、再加固存储恢复、最后验证真实演奏”拆为三个子迭代：
- **1A. 实时回调热点优化（核心 DSP 降耗时）**：
  1. **声部控制共享优化（`SynthEngine.cpp::updateVoiceControl`）**：评估并实施同采样/同块内振荡器 tuning、detune 与 unison 系数共享（保持运算类型与顺序或提供明确误差边界）。
  2. **Chaos LFO（Lorenz / Rössler）热路径优化**：优化 16 声部 × 10 LFO 在 1000 Hz 高速下的 RK4 / Hermite 步进与未路由 LFO 的惰性跳过策略（确保 Free 模式连续性及 Trigger/Envelope 语义与快照完全不变）。
  3. **Granular 颗粒池热路径优化**：优化三振荡器高密度颗粒（最高 48 颗粒/声部）的窗函数计算、插值寻址与声道混音循环。
  4. **矩阵与回调分配/锁审计**：在 `0.20.4` ARP 修复基础上，排查音频回调内剩余潜在堆分配与锁竞争（如参数切换、音色资源切换、屏幕键盘缓冲预留策略）。
- **1B. 多素材组合重启恢复与容错加固**：
  - 将 `0.20` 单采样重启恢复扩展至多场景：三振荡器同时混用**自定义波表 + 外部采样 + 颗粒素材 + Custom LFO 曲线 + 32 路调制**；覆盖损坏 WAV、超 20 秒文件、不支持采样率、原文件移走/删除后的重启加载与二次保存。
- **1C. 演奏可靠性与长时间无卡音验证**：
  - 针对历史记录中“间歇性琶音/踏板持音”问题，建立长时间自动化压力用例（高频重复键、16 通道交叉 CC64/CC121/CC120/CC123、高频模式切换 Poly/Mono/Legato、抢音风暴）。
  - 若具备物理/虚拟 MIDI 端口，补充真实 MIDI 输入下的 S03 与 A01–A04 实机验证。

#### 2. 怎么验收
1. **旧/新精确音频回归（每一项性能优化单独跑）**：
   - 采用双独立 checkout（优化前冻结基线 vs 优化后候选），使用同一测试导出器运行 raw float32 对比（沿用 `scripts/compare-cache-regression.py` 范式，扩展覆盖 Chaos 与 Granular 场景）。
   - 若为纯重构优化，要求 raw float32 **逐字节一致**；若引入受控数值近似（如查表/重排序），须先书面给出最大样本误差阈值（如峰值差 < `-120 dBFS`）并保留误差统计。
2. **真实声卡 6 场景 × 60 秒 × 3 轮对比**：
   - 在**同一台机器、同一声卡、同一电源方案、同一采样率与缓冲（48 kHz / 256 样本）**下运行 `run_realtime_probe.py`，与 Stage 0 基线逐场景对比均值、p99、最大值与超预算块数。
   - 追加 **UI 窗口打开状态** 与 **低缓冲（128 样本）/ 高采样率（96 kHz）** 补充实测，单独记录结果。
3. **多素材恢复与压力测试**：
   - 新增自动化测试覆盖多素材混合工程 `getStateInformation` / `setStateInformation`、`.anyvoc` 存读、损坏文件原子拒绝；另执行至少 1 次真实独立版退出→移走原素材→重启→INIT→LOAD→发音完整录证（参照 `NATIVE_RESTART-0.20.md`）。
   - 新增 60 秒级高频 MIDI/ARP/踏板/抢音压力测试进入 `ProcessorTests`，验证结束释放后残余电平在合理 Release 后严格归零。

#### 3. 到什么程度算完成（Exit Gate）
- [x] **通用门禁 G1–G7 全部通过**，CTest 组数随新压力/恢复用例增加且 0 FAIL（220 → **224 组**，见 [VALIDATION-0.21.0.md](VALIDATION-0.21.0.md)）。
- [ ] **实机实时性能达标（48 kHz / 256 样本，预算 `5.333 ms`）**：
  - [ ] ~~6 场景 × 3 轮（共 202,500 块）中，**处理器耗时 p99 全部 < `3.5 ms`**~~ —— **未达成**。五场景 p99 落在 0.483–2.603 ms，但 `matrix` 三轮 p99 为 `3.617 / 3.213 / 3.239 ms`，其中一轮越线。0.22.0 复测该场景 p99 为 `4.157 / 3.993 / 3.896 ms`，同机 A/B 显示 0.21.0 自身也会漂移。该项保留为待办。
  - [ ] ~~全部 6 场景的处理器超预算块数较 0.20.2 基线（206 块）显著下降至 0 块~~ —— **部分达成**。202,500 块从 214 → **15 块**，仅剩 `matrix`；同机交替 A/B 已证明该计数受 WASAPI 共享模式调度影响（0.21.0 自己的同一 EXE 也会漂到 54 块），但**没有 ETW/xperf 级别的抢占证据**，因此不勾选为 0 块达成，保留为待办。
- [x] 全部优化项均附有真实 before/after 音频等价报告，无回退项被掩盖（变慢场景如实记录，见 [VALIDATION-0.21.0.md](VALIDATION-0.21.0.md)）。
- [x] 多振荡器混合素材（波表+采样+颗粒）真实进程重启恢复 PASS，且损坏/超限导入不破坏当前音色（由 `Tests/ProcessorTests.cpp` 的自动化用例覆盖；**独立版手工重启仍未做**，见 Stage 2 Exit Gate 的对应条目）。
- [x] 长时间 ARP/踏板/多通道压力测试 0 卡音、0 NaN/Inf。
- [x] **反例（不算完成）**：仅离线 `--benchmark-chaos` / `--benchmark-macros` 加速但未在真实声卡跑满 6×60s×3 轮；或仅消除某一场景但另一场景超预算恶化。（本条为判定规则，保留。）

---

### Stage 2：调制目标生态补全（P1C 后续 · `0.22.x`）

> **前置准入**：Stage 1 完成（实时性能余量充足，不会因新增调制目标导致 32 路矩阵重新大面积超时）。

#### 1. 本阶段完成什么
按声音设计刚需扩充调制目标（现有目标 `0–35` 冻结不动，新目标从 `36` 起顺序追加），使 Anyvoc 具备完整的现代波表/颗粒调制能力：
1. **新增调制目标清单（规划目标编号 `36–55`，具体以设计评审定稿为准）**：
   - **振荡器 A/B/C 级**：Level（3）、Pan（3）、Detune（3）、Fine Pitch（3）、Granular Position/Size/Density/Spray（重点补齐颗粒调制）。
   - **Sub / Noise 级**：Sub Level、Noise Level。
   - **滤波与饱和级**：Filter A/B Drive、Filter KeyTrack（按需）。
   - **效果级**：Drive Amount、Chorus Mix、Delay Mix / Delay Time / Feedback、Reverb Mix / Size（全局/每块平滑，明确多复音汇总语义）。
2. **参数与 Schema 升级（Schema 14 → 15）**：
   - 保持前 **1,256 个宿主参数**零变动；在尾部追加新目标选择器参数（沿用 0.19 宏目标扩展模式），确保旧工程映射零漂移。
   - 更新 `ModulationRoute.h`、`ModulationView.h`、完整路由发布镜像（同步更新 `storedRouteFieldCount` 与 `publishedRouteFields` 大小，保持无锁单次读取）。
3. **统一交互体验**：
   - 新目标全部接入：矩阵下拉菜单、旋钮右键菜单、从 `MOD SOURCES` 拖放到对应旋钮、旋钮调制外环显示、独立 `COPY`、按目标 `Remove all`、单步 Undo/Redo。
4. **明确 DSP 合同文档（`docs/MODULATION_TARGETS_V2.md`）**：
   - 逐一定义每个新目标的**物理单位、有效范围、更新频率（逐样 vs 控制率）、平滑时间、越界钳位规则、复音聚合规则（针对全局 FX 目标）**。

#### 2. 怎么验收
1. **逐目标独立数值/音频参考测试（`EngineTests` + `ProcessorTests`）**：
   - 每个新增目标必须编写独立单元测试：验证“无调制 vs 正向调制 vs 负向调制 vs AUX 门控 vs 旁通”产生的**实际音频或 DSP 输出变化**，并与独立数学参考值比对（禁止仅测菜单选中或参数写入）。
   - 针对全局 FX 目标，验证复音下多声部源与 Free LFO/Macro 源的聚合一致性及无拉链噪声（zipper noise）。
2. **Schema 迁移与向后兼容测试**：
   - 加载冻结的 Schema 1–14 旧预设与 `.anyvoc` 文件，验证 1,256 旧参数与 28 工厂音色音频逐字节不变；加载损坏的 Schema 15 数据验证原子拒绝。
3. **并发发布与 UI 交互测试**：
   - 复用 `ROUTE_PUBLICATION.md` 的并发边界用例：在 `COPY` / `move` / `Remove all` 中途调用音频回调，确认新目标扩展后的完整镜像不撕裂。
   - 检查 1120×760 与 1008×684 下所有新增外环、下拉菜单、PLAY 页联动无裁切。
4. **性能回归复测**：
   - 更新 32 行矩阵压测场景纳入新增目标（含高速 LFO 调制 FX/Granular），运行离线基准与真实声卡 60 秒验证。

#### 3. 到什么程度算完成（Exit Gate）

> 以下五项已于 **2026-11-30** 按 [0.22.0 验证报告](VALIDATION-0.22.0.md) 与 [0.22.0 实时记录](REALTIME-0.22.0.md) 逐条核对。其中第 4 项拆成「自动测试」与「原生实机」两条，**原生实机部分未完成，故 Stage 2 标记为「自动化门禁全通过、原生实机待补」**。

- [x] **通用门禁 G1–G7 全部通过**（G6 含本地工具自检与云端 Actions：提交 `7f6d8da` 的运行 `46295228019` 全绿，230 组 + 20／12／7／27 项工具自检，见 [GITHUB-CI-0.22.0.md](GITHUB-CI-0.22.0.md)）。
- [x] 所有计划新增目标均有独立数学/音频参考测试通过，覆盖率 100%（“菜单里有选项但声音没接通”直接判失败）。
- [x] 前 1,256 宿主参数与目标 `0–35` 兼容验证 100% PASS；旧 4 份演示 WAV 逐字节一致。
- [x] `COPY` / `Remove all` / 拖放 / 外环 / Undo-Redo / 保存重开在**自动测试**中 PASS。
- [ ] ~~原生实机同项 PASS~~ —— **未完成**。0.22.0 只做了编辑器快照与离屏交互测试，没有在独立版里手工走一遍 COPY／拖放／外环／Undo-Redo／SAVE→退出→重启→LOAD。该项保留为待办，不因自动测试通过而视为已验收。
- [x] 32 路新目标满载压测不突破 Stage 1 确立的实时回调预算门槛（`matrix-extended` 与 `matrix-fx` 各 33,750 块、**0 次超预算**）。

---

### Stage 3：声源与编辑器扩展（P2 · `0.23.x–0.24.x`）

> **前置准入**：Stage 2 完成，参数扩展机制与素材嵌入架构稳定。

本阶段体量较大，拆分为 **3A / 3B / 3C** 三个独立可交付里程碑，**每完成一个子阶段均须独立验收并发布小版本**，禁止大爆炸式合并。

#### 子阶段 3A：现有波表 / 采样 / 颗粒质量与编辑升级（`0.23.0`）
- **完成什么**：
  1. **音质升级**：改进采样与颗粒模式的变调插值（如多点 Hermite / 带限 Sinc 重采样），改善波表高音区与 Warp（尤其是 Sync / Fold / FM）的混叠控制。
  2. **波表编辑器升级**：在 `WavetableDocument` 与 Wavetable Lab 中新增公式生成器（表达式解析器，沙箱化无副作用）、更多帧处理工具（相位对齐、光谱滤波、交叉淡化），以及可撤销的完整资源快照。
  3. **导入健壮性**：导入失败严格保留当前音频与历史，扩展支持常见 WAV 位深（16/24/32-bit int & float）与自动重采样提示。
- **怎么验收**：
  - 扫频正弦/锯齿波 FFT 频谱分析：定量对比升级前后在 C5–C7 变调与 Fold/Sync Warp 下的混叠底噪（dB 改善），保留脚本与 JSON 报告。
  - 公式编辑器单元测试：覆盖合法表达式、除零/NaN/Inf、超长输入、非法语法拒绝、Undo/Redo 与 `.anyvoc` 往返。
  - 旧 28 工厂音色回归：若音质改进改变旧算法输出，需提供明确“传统/高质量”开关或记录受影响预设的听音与频谱对照。
- **到什么程度算完成**：
  - [x] G1–G7 通过；变调/Warp 混叠量化指标确有改善且 CPU 代价在可接受范围并已记录；公式解析器零崩溃、100% 通过 fuzz/边界用例；导入失败零破坏。
  - [ ] **未完成项**：可撤销的**完整资源快照**（整表/整采样级事务）尚未实现，目前撤销粒度仍是单帧与导入。按变调比自动切换的带限重采样（windowed-sinc）也未实现，本版只有两档读内核，见[插值质量](AUDIO_QUALITY.md)。
  - > 已完成部分于 **2026-11-30** 按 [0.23.0 验证报告](VALIDATION-0.23.0.md)、[插值质量说明](AUDIO_QUALITY.md) 与 [混叠量化报告](aliasing-report-0.23.0.json) 逐条核对：门禁 236 组全绿、混叠在门禁行改善 16.45 dB、CPU 代价已实测入档（采样 +4.0～4.3%、颗粒 +41.1%、波表 16 声部 unison +54.1%）、公式解析器覆盖 19 个被拒与 19 个被接受表达式且零崩溃、导入失败保留原声音并有 6 种位深覆盖。

#### 子阶段 3B：多采样（Multisample）与 SFZ 支持（`0.23.5`）
- **完成什么**：
  1. **公布并冻结支持的 SFZ Opcode 子集清单（`docs/SFZ_SUBSET.md`）**：明确支持范围（如 `<global>` / `<group>` / `<region>`、`sample`、`lokey`/`hikey`/`pitch_keycenter`、`lovel`/`hivel`、`loop_mode`/`loop_start`/`loop_end`、`tune`/`volume`/`pan`、`ampeg_*` 基础映射），明确声明不支持的 opcode 及其安全忽略策略。
  2. **键区/力度层引擎**：振荡器新增 Multisample 模式，支持多区域映射、循环点无缝交叉淡化、声部级内存复用（共享只读 `SampleData` 池，音频线程零分配）。
  3. **资源管理与工程自包含**：单音色内存上限与预警机制；外部路径解析（相对路径优先）、缺素材可视化提示与重新定位入口；明确“引用外部目录 vs 打包嵌入 `.anyvoc`”两种保存策略与体积上限。
- **怎么验收**：
  - 构建独立多采样测试集（含多键区、3 层力度、带循环点、跨八度、缺失 WAV、损坏 SFZ 文本、路径遍历攻击 `../` 负例）。
  - 自动化测试覆盖：键区边界（`lokey`/`hikey`）、力度切换、循环无缝衔接、缺失文件提示不崩溃、`.anyvoc` / 宿主状态保存重开恢复。
  - 记录加载大音色库（如 64 个区域 / ≥50 MB）时的内存峰值、加载耗时与 16 复音实时回调耗时。
- **到什么程度算完成**：
  - [ ] G1–G7 通过；`SFZ_SUBSET.md` 中声明支持的**每一条 opcode**均有对应自动化测试 PASS；路径遍历/缺文件/损坏文件全部安全拒绝；内存峰值与实时回调耗时实测入档；真实进程重启加载 PASS。
  - [x] 2026-11-30 交付部分：G1–G7 全绿（252 组、pluginval seed `0x1cb5a5`、四演示与 27 份缓存回归逐字节一致、92 张预览、包校验通过）；`SFZ_SUBSET.md` 冻结 4 header／22 opcode／30 忽略项／14 条硬性拒绝并由 `Tests/SfzTests.cpp` 守护；17 条拒绝路径全部安全拒绝；`.anyvoc` 与宿主状态往返（含删源目录）通过；规模实测已完成离线部分（`--multisample-scale`：64 键区／力度层、58.6 MB 源库、导入 1.20 秒／保存 0.10 秒／恢复 0.09 秒、存储 14.6 MB、峰值工作集增量 27.8 MB、16 复音 `wall/audio = 0.0718`）。
  - [ ] **未完成项（须保留）**：~~①`ampeg_*` 归入 3C~~ **已于 `0.24.0` 结清**（`SampleZone`/`SfzRegion` 带 `hasAmpEnvelope` 标记，`Voice` 持 `zoneAmp[3]` 与独立 `zoneAmpRates[3]`，只有文件真正写过 `ampeg_*` 的区域才启用，故旧渲染逐字节不变；由 `SFZ region amp envelope applies per region` 守护）；②规模实测只覆盖离线渲染，**没有**声卡回调下的 60 秒采集，也**没有** ≥50 MB 存储后音频与 64 个力度层同时覆盖的极端组合；③**没有**真实进程重启（用同进程新实例 + 删源目录代替）；④「外部目录 vs 嵌入」只实现了**嵌入**一种策略，外部引用与缺素材重新定位入口未做；⑤`loop_start/loop_end` 是源文件帧号，不随重采样缩放。详见 [0.23.5 验证报告](VALIDATION-0.23.5.md) 第四节。

#### 子阶段 3C：频谱声源（Spectral Oscillator · `0.24.0`）
- **完成什么**：
  1. **离线分析缓存**：导入音频后在后台/工作线程完成 STFT 频谱帧分析并生成不可变缓存结构，绝不在音频线程执行大块分析或分配。
  2. **重合成引擎**：振荡器新增 Spectral 模式，支持独立的时间扫描位置（Position/Speed，可受调制）、独立音高/共振峰偏移（Pitch / Formant Shift）、谐波滤波/变形控制，明确算法引入的延迟上限（或零额外块延迟设计）。
  3. **可视化界面**：显示真实分析得到的频谱帧数据（不以假动画冒充）。
- **怎么验收**：
  - 独立参考信号测试（纯正弦、双音、脉冲串、扫频）：验证在 1:1 原速原调下重合成信号与输入信号的频谱/包络一致性，同电平对比独立变调（±12 半音）与独立变速（0.25x / 2x / 冻结）的实际频率与时长变化。
  - 边界与压力测试：超短音频、静音音频、16 复音高密度频谱重合成，测量延迟与真实声卡 60 秒回调耗时。
- **到什么程度算完成**：
  - [x] 2026-11-30 完成：G1–G7 通过（**269 组** = 81/149/12/8/6/13；pluginval seed `0x1cb5a5`；四演示与 27 份缓存回归逐字节一致；95 张预览图；包校验见 [0.24.0 验证报告](VALIDATION-0.24.0.md)）；参考信号独立验证四类齐备（纯正弦、双音、脉冲串、扫频）由 `Tests/SpectralTests.cpp` **13 组**守护，证明真实重合成（1:1 时第 0 个样本起同幅同相）与独立变调（±12 半音）／独立变速（0.25x／2x／冻结）各自生效；**延迟上限 = 0 额外块延迟**写入 [SPECTRAL.md](SPECTRAL.md) 并由 `SpectralVoice::latencySamples == 0` 与纯正弦用例双向吻合；16 复音实时性能门槛由真实声卡 60 秒回调实测通过（[REALTIME-0.24.0.md](REALTIME-0.24.0.md)：11,250 次回调、`process` 均值 1.3959 ms、p99 3.0434 ms、超预算 6/11,250）；保存重开、坏状态拒绝与 UI 最小尺寸（1008×684）可用均有专测。
  - **本版结清的 3B 遗留项**：3B 未完成项① `ampeg_*` 逐区域生效已在 0.24.0 实现（`SFZ region amp envelope applies per region` 专测，`Tests/ProcessorTests.cpp`）。②③④⑤ 仍开放。

---

### Stage 4：效果架构与演奏工作流（P3 · `0.25.x–0.26.x`）

> **前置准入**：Stage 3 完成（所有声源形态就绪，便于统一接入效果总线与演奏控制）。

同样拆分为 **4A / 4B / 4C** 三个子里程碑：

#### 子阶段 4A：可重排效果链与效果总线（FX Bus · `0.25.0`）
- **完成什么**：
  1. **可重排效果机架**：现有 Drive / Chorus / Delay / Reverb 升级为可拖拽重排槽位，并按需补齐基础混音效果（如 3 段参数 EQ、Compressor/OTT 风格压缩、Phaser/Flanger）。
  2. **多总线路由（Main / Bus 1 / Bus 2）**：支持声源（Osc A/B/C、Sub、Noise）或滤波器输出路由至不同 FX 总线，支持串/并联混合、独立干湿比、增益级联保护与尾音时长（`getTailLengthSeconds()`）准确上报。
  3. **实时无爆音图切换与 PDC**：拖拽重排或旁通切换时采用短交叉淡化避免爆音；若引入带延迟效果，正确计算并向宿主报告 Plugin Delay Compensation（`setLatencySamples`）。
  4. **向下兼容**：旧预设加载后自动映射到与历史完全一致的固定串联顺序（Drive → Chorus → Delay → Reverb），保证旧声音回归不变。
- **怎么验收**：
  - **脉冲响应与顺序证明测试**：输入单样本脉冲或特定非线性信号，验证 `Drive → Delay` 与 `Delay → Drive` 产生数学上可区分的预期结果；验证旁通、总线路由与延迟上报值精确吻合。
  - **状态与多实例隔离测试**：拖拽排序 → Undo/Redo → 保存 `.anyvoc` → 重开恢复；双实例独立排序互不串扰。
  - **实时切换与高负载测试**：在持续发声中高频重排/开关旁通，检查无爆音尖峰（突变幅度阈值检查）、无 NaN/Inf、无锁卡顿，并记录满载 FX 实时回调耗时。
- **到什么程度算完成**：
  - [x] G1–G7 通过；脉冲与顺序测试 100% 证明真实路由生效；旧 4 份演示与 28 工厂音色向后兼容；热切换无爆音/崩溃；多实例隔离与延迟上报验证通过。
  - [x] 2026-11-30 完成：**278 组**（82/157/12/8/6/13，236.68 秒）、pluginval seed `0x1cb5a5`、四份演示与 27 份缓存回归逐字节一致、97 张预览、包校验通过，见 [0.25.5 验证报告](VALIDATION-0.25.5.md)。
    - **顺序证明**：`FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder` 断言空槽真旁通（`drive` 0.9 与 0.0 渲染完全相同）、`{Drive,Delay}` 与 `{Delay,Drive}` 音频差 > 1e-3、`Drive→EQ` 与 `EQ→Drive` 可区分、三段 EQ 0 dB 直通且 ±12 dB 时 RMS 比 1.35/0.75 通过、压缩器 10:1 时 RMS 比 1.4 通过、Phaser 非直通、5 ms 重排后最大相邻样本跳变 < 0.35。
    - **总线与延迟**：八个声源/噪声路由到 Bus 1/Bus 2 与 Main 的响度差精确可复现，静音总线不泄漏，满电平三总线等价于未分组，`setLatencySamples(0)` 与合同双向吻合（机架无引入延迟效果）。
    - **状态与隔离**：`Rack order, new stages and bus map roundtrip with instance isolation` 覆盖拖序→Undo/Redo→`.anyvoc` 往返与双实例互不串扰；`Reported tail describes the rack that is actually built` 证明尾巴按槽位里真正存在的 Delay/Reverb 计算。
    - **1 ULP 教训（已修）**：机架最初把「总线贡献」与「重触发尾音」拆成两次累加，浮点加法不满足结合律，在 18/21168 个样本上偏移 1 ULP；改为每声部合成一次 `voiceBus[3]` 后统一累加，27 份缓存回到逐字节一致。
    - **诚实差距**：界面用下拉而非拖拽；OTT、压缩器膝与侧链、经典陷波 Phaser、独立 Flanger 未实现；总线固定三条；重排瞬间两条链各跑一份但峰值 CPU 与持续发声中反复重排未测；多采样与满载机架叠加无实机数据；只有一轮 60 秒、一台设备、一个缓冲。

#### 子阶段 4B：宿主锁相琶音器与内置 Clip / 音序器（`0.25.5`）
- **完成什么**：
  1. **琶音器宿主锁相**：在 `0.20.2` 多通道计数式 ARP 基础上，接入宿主 `PPQ / Bar / Seek / Loop` 精确锁相；补齐常见演奏模式（Up / Down / Up-Down / Random / Order）、Swing 与 Gate 精细化。
  2. **内置 Clip / 片段音序器**：支持在插件内编辑和保存旋律/和弦 Clip 片段，可与宿主节拍同步播放，并随 `.anyvoc` 与宿主工程保存恢复。
  3. **统一音符所有权状态机**：ARP、Clip、外部 MIDI、屏幕键盘共享严格的通道+音高引用计数与安全释放合同，确保任何停止、跳转、切模式动作零残留 note-off。
- **怎么验收**：
  - **固定事件参考表（Oracle）测试**：手写覆盖“变速（60→180 BPM）、宿主 Loop 折返、Playhead Seek 跳转、中途 Stop、踏板踩放、ARP↔Clip 切换”的 MIDI 与 PPQ 时间轴序列，与独立参考逐样本比对，验证 **0 丢 note-off、0 错拍、0 残留卡音**。
  - **片段持久化测试**：Clip 编辑 → Undo/Redo → 保存重开 → 多分块（64/127/256/511）一致性测试。
- **到什么程度算完成**：
  - [x] 2026-11-30 完成：**278 组**（82/157/12/8/6/13，236.68 秒）、pluginval seed `0x1cb5a5`、四份演示与 27 份缓存回归逐字节一致、97 张预览、包校验通过，见 [0.25.5 验证报告](VALIDATION-0.25.5.md)。
    - **宿主锁相**：`Arp follows the host grid, tempo changes, seeks and stops` 断言 120 BPM 下每个 gate 落在网格样本 ±1、120→180 BPM 变速后门继续且单调、反向 Seek 后同时发声 ≤ 1、停播后 4096 样本静音、切回 Free 仍发声。
    - **Clip 与所有权**：`Clip scheduler fires on the grid and releases what it started`（4 个 gate 落在 `startPpq × 6000` 样本 ±1、窗口边界 `soundingCount()` 精确）、`Clip ownership keeps externally held keys alive`（`claim()`／`release()` 计数与 `releaseOwner()` 的 note-off 数）、`Clip plays, survives undo, redo and save`（跨 4 PPQ 循环、编辑→Undo/Redo、保存重开、`<CLIP>` 子节点 4 个）。
    - **未完全达成（须保留）**：计划要求「ARP、Clip、外部 MIDI、屏幕键盘共享引用计数」，本版只完成 ARP 与 Clip；外部输入靠「先转发再生成」保证不被静音，但未记账。图形化 Clip 编辑（钢琴卷帘）未实现，写入走 `setClip()` API。
    - **教训**：`maximumSample` 是窗口最后一个样本编号而非样本数；`arpEnabled==0` 时提前 `return midi` 会把 Clip 一起静音（漏转发宿主 MIDI 曾致 43 个测试同时失败）。

#### 子阶段 4C：完整 MPE 支持（`0.26.0`）
- **完成什么**：
  1. **MPE Zone 配置**：支持 Lower / Upper Zone、Master Channel 与 Member Channels 分配，可配每音符弯音范围（默认 ±48 半音，可调 12/24/48/96）与主通道弯音范围。
  2. **每音符独立表达维度**：在调制源中暴露 MPE 维度（Per-Note Pitch Bend、Slide / CC74、Pressure / Channel Aftertouch），路由至现有矩阵与目标。
  3. **抢音与连奏规则**：明确 MPE 模式下声部抢占、同通道新音清理、松键 Release 期间保持原通道表达值不串音的合同；关闭 MPE 时 100% 保持普通 MIDI 1.0 兼容。
- **怎么验收**：
  - **多音符独立性自动化测试**：同时按下 3 个不同 Member Channel 的和弦音，分别对单音施加独立 Pitch Bend / CC74 / Aftertouch，验证未受调音符的频率与滤波输出与静默对照**逐样本零串音**；释放并复用声部后验证无旧表达值残留。
  - **真实硬件/虚拟 MPE 控制器实测**：使用物理 MPE 控制器（若有）或标准 MPE MIDI 文件在独立版与 DAW 中实测，**合成 MIDI 与真实控制器证据分开记录**。
- **到什么程度算完成**：
  - [x] 2026-12-01 完成：G1–G7 通过；**281 组**（83/159/12/8/6/13，230.31 秒）、pluginval `--random-seed 0x1cb5a5`、四份演示与 27 份缓存回归逐字节一致、98 张预览、包校验通过，见 [0.26.0 验证报告](VALIDATION-0.26.0.md)。
     - **多音符独立性**：`MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility` 给**未发声**的 member 通道送满程弯音后与参照 `audioDifference == 0.0`（零串音），同一弯音改送到正在发声的 member 通道则 `> 0.01`（证明不是死代码）；弯音范围 0.5 行程分别得到 6／12／24／48 半音。
     - **抢音清理**：弯满程 → 松键 → 同通道重按，音频与全新引擎**逐样本相等**（`initialiseVoice` 的 `v = Voice {}` 即全部机制）。
     - **普通 MIDI 兼容**：`mpeEnabled = false` 时 ch 2 的 `0xE0` 仍按 ±2 半音抬音高、pressure 与 CC 74 逐样本零影响；zone 之外的 ch 10 在 MPE 开／关两套设置下渲染结果**逐字节相等**。
     - **未见真实硬件**：本版没有物理 MPE 控制器，也没有在 DAW 里做手感验收。按本判据要求明标 **“仅完成合成 MIDI 与工程验收”**；真实控制器实测转入待补项。
     - **未完全达成（须保留）**：主通道弯音范围不可单独配置（等同既有全局 ±2 半音）；没有 MPE 配置文件导入导出；Pressure 只认 Channel Aftertouch、Slide 只认 CC 74；参数选择器 `modSources`／`extendedSources` 仍为 10／16 项，MPE 三源经 Extra 银行生效（扩张会重解释旧自动化曲线）。
     - **教训**：`midi()` 的通道是 `data[0] & 15` 的 0-based 内部通道，`MpeZones::isMember()` 收 1…16 的 MIDI 通道号——第一版漏了 `+ 1`，全部 member 通道被当成普通通道，MPE 表达完全失效且**不报警**；`isUpperMember` 上界是 15，**通道 16 是 upper master 不是 member**。

---

### Stage 5：音质精炼与多采样率稳定性（P4 · `0.27.x`）

> **前置准入**：Stage 4 完成（所有声源、滤波、调制、效果功能基本定型，进入系统级音质与性能打磨）。

#### 1. 本阶段完成什么
1. **滤波模型与非线性扩展**：扩充经典与现代滤波器类型（如 Zero-Delay Feedback Ladder、Comb、Formant、Notch/Peak/Allpass 组合），改进高共振自激与频率快速调制时的稳定性（零发散、无金属失真炸裂）。
2. **质量档位与过采样（Oversampling）**：提供可切换的质量档位（如 `Draft / Normal / High (2x–4x OS)`，支持“实时档位 vs 离线渲染档位”独立设定），覆盖振荡器 Warp/FM、Drive/非线性滤波。
3. **全采样率与缓冲矩阵适配**：排查并修复 `44.1 / 48 / 88.2 / 96 kHz` 下滤波系数、包络时间、LFO/Chaos 步进、Delay/Reverb 缓冲长度与音色一致性的潜在偏差。

#### 2. 怎么验收
1. **声学与 DSP 独立基准套件（自动化脚本 + 报告）**：
   - **频响曲线（Frequency Response）**：对所有滤波器类型与斜率在 44.1/48/96 kHz 下测试实测截止点、通带平坦度与阻带衰减斜率（误差容限明确量化）。
   - **混叠测量（Aliasing Sweep）**：在 Draft / Normal / High 档位下跑高频锯齿/FM/Fold 扫频，输出谐波与混叠底噪 dB 对比表。
   - **瞬态与极端稳定性**：施加高速 Audio-Rate 滤波调制、满共振自激、突发极大值输入，确认无 NaN/Inf、无发散爆音。
2. **多配置真实声卡压测**：
   - 覆盖本机声卡支持的 `44.1 / 48 / 96 kHz` × `64 / 128 / 256 / 512` 组合，记录各质量档位的回调均值、p99、最坏块、超预算数、内存占用与延迟样本数。

#### 3. 到什么程度算完成（Exit Gate）
- [x] **通用门禁 G1–G7 全部通过**（ctest 6 目标、引擎 90 例 + 处理器 161 例 0 失败、27 份缓存回归 `audio_bytes_exact`、G3 四演示逐字节、pluginval 通过）。
- [x] 每个新增滤波模型与质量档位均有独立的频响/脉冲/混叠定量报告入库，明确说明“音质提升幅度”与“CPU/延迟代价”——`docs/reports/filter-response-0.27.0.json`（56 case）、`quality-aliasing-0.27.0.json`（12 case）、`quality-cost-0.27.0.json`、`quality-matrix-0.27.0.json`，合同见 `docs/FILTERS.md` 与 `docs/QUALITY.md`。
- [x] 44.1 / 48 / 96 kHz 下核心演示音色频率/时长一致，无采样率相关的走音或爆音——`testSampleRatePitchAndEnvelopeAgreement`、`testRatesAndBlockLengths`（扩至 88.2 kHz）全绿；**但 27 份冻结缓存的逐字节一致只覆盖 48 kHz**（44.1/96 kHz 的 0/9 一致，见下文“未完全达成”）。
- [x] `Normal` 档位下 48 kHz / 256 样本满足 Stage 1 的零超预算标准（真机实测超预算 0）；`High` 档位明确标示适用场景与实测开销，不虚标“无损零开销”——`High` 实测 1.152× 渲染耗时，收益集中在 Drive 级（44.1 kHz 下 +12.07 dB），非 Drive fixture 收益 ≈ 0 dB。

#### 4. 交付记录（0.27.0）

- **落地内容**：
  - 滤波模型 7 种：`filterModelSvf`（= 0.26.0 原实现，逐字节不变）/ Ladder（ZDF 四极 + 逐极 `tanh`）/ Notch / Peak / Allpass / Formant（三带 `{2.4, 3.9, 5.6}`）/ Comb（`{2.0, 3.0, 4.0}`）；`filterModel` 与 `filter2Model` 两个参数，schema 22 → **23**，参数总数 1,381 → **1,384**。
  - 质量档位 `Draft / Normal / High`（`qualityTier`）+ 离线独立档（`renderQualityTier`，`Follow` 为默认），High 给 Drive 级接 4× `juce::dsp::Oversampling`（`filterHalfBandPolyphaseIIR`，整数延迟）；`processBlock` 每块 `engine.setOfflineRendering (isNonRealtime())`。
  - 采样率时序修复以**显式开关** `sampleRateInvariance`（默认关闭）落地：关闭时三个时间窗保持 0.20.4 的定点样本数（缓存回归 PASS），开启时按 `sampleRate / 48000` 缩放。
  - 编辑器：FILTER 页两个 `MODEL` 选择器与模型感知的频响曲线预览（对数轴 + dB 亮度）、SYNTH 页模型后缀、FX 页 `QUALITY` 覆盖层（`qualityPanel`）。
  - 四份报告与两条新 CLI：`--filter-report`、`--quality-report`、`--quality-cost`，以及 `scripts/run_quality_matrix.py`。
- **未完全达成（须保留）**：
  - **Warp/FM/Fold 没有过采样**。它们是逐样本查表，没有可过采样的差分方程；`DEVELOPMENT_PLAN.md` 原文要求“覆盖振荡器 Warp/FM”，本版只覆盖了 Drive 与非线性滤波级。混叠实测证实这样做是对的（非 Drive fixture 的 High 收益 ≈ 0 dB），但与原文口径有差距。
  - **44.1 / 88.2 / 96 kHz 没有逐字节一致性证据**。渲染在三个采样率上都正确（音高、包络、稳定性测试全绿），但 27 份冻结缓存只有 48 kHz 的 9/9 文件逐字节一致，44.1 与 96 kHz 均为 0/9（时序窗口缩放导致）。开关默认关闭是刻意的保守选择，不是遗漏。
  - **真机声卡矩阵只测到 48 kHz × 256/512**。本机 WASAPI 共享端点只协商 48000 Hz，44.1/88.2/96 kHz 的 12 个组合与 64/128 帧的两个组合全部被设备明文拒绝，报告里逐个记录为拒绝。
  - **只有 4× 一档过采样**，没有 2× 可选。
- **教训**：
  - 判"截止点等于标称值"是错的：`resonance = 0` 时 `damping = 2.0`（Q = 0.5），−3 dB 点本就在标称截止的 0.6436 倍。正确判据是**跨采样率一致**。
  - 稳定性测试不能判"必须出声"：高通滤波器把截止扫到 20 kHz 时静音是正确行为；应判"与关闭路由时不同"。
  - 边际测试素材要区分：奈奎斯特率（±1 交替）表配 3 kHz 低通必然静音，`rms` 恒为 0，不能用作调制到达的判据。
  - `require()` 只收 `const std::string&`，不能塞 `juce::String`；`audioDifference` 定义在文件后段，早于它的测试需自带本地 lambda。
  - 把新参数插在 `makeParameters()` 中部会让 10 个 v0.12 冻结前缀测试同时失败（`A v0.12 host parameter moved at index 187`）——**新参数只能追加在尾部**。

---

### Stage 6：主流 DAW 深度适配与跨平台（P5 · `0.28.x–0.29.x`）

> **前置准入**：Stage 5 完成（Windows 独立版与 VST3 内核、音质与实时性稳定）。

拆分为 **6A（Windows DAW 矩阵）** 与 **6B（跨平台，按实际设备与用户需求推进）**：

#### 子阶段 6A：Windows 主流 DAW 实测闭环（`0.28.0`）
- **完成什么**：
  1. **优先完成 FL Studio（Windows x64）全流程适配与实测**：解决完整 `Anyvoc.vst3` 安装、插件管理器扫描识别、钢琴卷帘/滑音/通道 MIDI、参数自动化录制回放、工程保存重开、离线/实时渲染、多实例与键盘焦点冲突。
  2. **扩展验证其他 Windows VST3 宿主**：依次完成 **REAPER**、**Ableton Live**（以及有环境时的 Cubase / Studio One / Bitwig）。
  3. **安装与更新回退脚本完善**：优化 `scripts/Install-Anyvoc.ps1`，清晰区分用户级与系统级 VST3 目录权限，提供卸载与旧版本回退指引。
- **怎么验收**：
  - 每个宿主独立填写并归档 [TESTING.md](TESTING.md) 第 6 节的 **D01–D09 完整验收表**（扫描、发声、节拍同步/seek/loop、自动化不漂移、含嵌入素材工程重开、多实例隔离、实时与离线导出对照、多采样率/缓冲切换、MIDI 与键盘焦点）。
  - 精确记录操作系统版本、宿主精确版本号、插件版本、扫描路径、已知宿主特性限制及所有失败复现步骤。
  - **额外验证旧工程升级**：用早期版本（如 0.20.x）保存的 DAW 测试工程在新版本插件下打开，确认参数映射零漂移、声音可正常加载。
- **到什么程度算完成**：
  - [ ] G1–G7 通过。
  - [ ] **FL Studio**（首选宿主）与至少 **1 个其他主流 Windows DAW**（如 REAPER 或 Ableton Live）完成全部 **D01–D09** 且 **0 阻塞性 FAIL**（所有已知焦点/快捷键差异如实写入 `USER_GUIDE.md`）。
  - [ ] **反例（不算完成）**：`pluginval` 通过但未在真实 DAW 中完成扫描与工程重开，或仅凭 FL Studio 通过就宣称“全 DAW 兼容”。

#### 子阶段 6B：跨平台支持（macOS VST3 / AU 等 · `0.29.0`，可选按需）
- **完成什么**：
  1. **CMake 与代码跨平台清理**：移除或隔离 Windows 专属路径/编码/字体假设，启用 macOS Universal（arm64 + x86_64）Standalone / VST3 / AU 构建目标。
  2. **GitHub Actions 跨平台 CI**：新增 `macos.yml`，运行全套 CTest、AU `auval` 与 `pluginval`。
  3. **签名与公证流程**：配置 Apple Developer 签名、Notarization 与 `.dmg`/`.pkg` 安装包校验脚本。
- **怎么验收**：
  - macOS 真机运行 CTest、`auval -v aumu Av01 Avoc`、`pluginval --strictness-level 5`，并在 Logic Pro / REAPER macOS 执行 D01–D09。
- **到什么程度算完成**：
  - [ ] macOS CI 全绿 + 真机 `auval` / `pluginval` / 至少 1 个 macOS DAW 的 D01–D09 通过 + 签名公证可被系统正常打开无 Gatekeeper 拦截。（若暂无 macOS 真机与开发者证书，本子阶段可明确标为“延后至 1.x”，不阻塞 Windows 1.0 发布。）

---

### Stage 7：新手体验、本地化、无障碍与 1.0 正式发布（P6 · `1.0.0`）

> **前置准入**：Stage 6A 完成（核心功能、音质、实时性能与主流 Windows DAW 全部稳定，不再有破坏性架构变更）。

#### 1. 本阶段完成什么
1. **完整中英文界面与可读性打磨**：
   - 补齐 PLAY 与 SYNTH / FILTER / MOD / FX / Lab / Browser 的完整中英文切换；补齐所有参数的物理单位显示、精确数值输入与控件禁用原因提示（如 Chaos 模式下为何禁用 Phase/Direction）。
2. **预设元数据与内容生态**：
   - 升级 `PresetLibrary` 支持作者（Author）、标签（Tags）、分类（Category）、备注（Description）搜索与筛选；打磨并扩充高质量原创工厂音色库（保留原 28 个工厂音色索引与兼容性，新音色尾部追加）。
3. **新手引导与完整文档体系**：
   - 完善 `快速开始.txt`、`USER_GUIDE.md` 与内置/随包原创声音设计教程（覆盖“打开→选音色→弹奏→调音→拖拽调制→撤销→保存→重开”全链路）。
4. **原生键盘导航、快捷键与辅助技术（Accessibility）**：
   - 修复并实机验证 Windows 原生 `Ctrl+Z` / `Ctrl+Y` / `Ctrl+S` 等组合键、系统剪贴板 `.anycurve` 跨实例复制粘贴、焦点切换与屏幕阅读器/高 DPI（100% / 125% / 150% / 200%）可用性。
5. **1.0 正式发布工程**：
   - 在 GitHub Releases 正式上传经过校验的 Windows 安装包/ZIP、完整源码包（含固定 JUCE）、`SHA256SUMS` 与公开验收摘要。

#### 2. 怎么验收
1. **新手端到端实测（真实窗口，非无头模拟）**：
   - 按 `快速开始.txt` 完整走通“启动 → 选音色 → 弹奏听音 → PLAY 调音 → 进 MOD 拖放分配调制 → Undo/Redo → 保存 `.anyvoc` → 关闭重启 → LOAD 验证”。
   - 在**中文与英文**、**`1120×760` 与最小 `1008×684`**、**100% 与 150% 系统 DPI** 四种组合下逐页检查，截屏归档。
2. **原生平台交互专项实测**：
   - 实机测试键盘快捷键（S04）、系统剪贴板跨实例粘贴曲线（T07）、原生文件保存/加载对话框与取消/权限错误处理（T08）、键盘 Tab 导航与基础辅助功能读取。
3. **1.0 最终发布冻结审计**：
   - 完整执行 G1–G7 全流程，确认无“候选/暂未验证”遗留项，GitHub Release 附件下载后解压验证 SHA-256 与干净环境双击可运行。

#### 3. 到什么程度算完成（1.0 正式发布 Exit Gate）
- [ ] **通用门禁 G1–G7 全部 100% PASS**，无任何跳过或降级项。
- [ ] 中英文 × 默认/最小窗口 × 多 DPI 实机检查全部 PASS，无乱码、截断或遮挡。
- [ ] 原生快捷键、系统剪贴板（T07）、原生文件对话框（T08）与多素材重启恢复全部实机 PASS。
- [ ] Stage 1 实时性能门槛、Stage 5 音质报告、Stage 6A 主流 DAW（D01–D09）均已基于 `1.0.0` 最终候选完成回归确认。
- [ ] GitHub Release 正式发布（含二进制 ZIP、完整源码 ZIP、许可声明、SHA-256 校验清单），干净目录解压实测运行与发声通过。

---

## 五、研发执行与证据归档规范

为保证每个阶段可回溯、不返工，日常开发严格执行以下流程：

1. **分支与小步提交**：
   - 始终从已验收的 `main` 切出功能分支（如 `feat/stage1-chaos-opt`、`feat/stage2-mod-targets`）；未通过本阶段 CTest 的代码不合并至 `main`。
   - 每次提交信息包含：**改了什么、为什么改、怎么验证、尚未验证什么**。
2. **版本号与冻结规则**：
   - 开发中修改保持在候选语义，未完成全部对应门禁前**不宣告正式交付**。
   - 每次发布或候选冻结后，在 `docs/` 下独立生成 `VALIDATION-x.y.z.md`、`GITHUB-CI-x.y.z.md` 与对应原件清单；**严禁覆盖旧版本的验证报告与冻结 ZIP**。
3. **证据分级速查表（防误判）**：

| 你想证明什么 | 必须提供的证据 | 不能拿来冒充的证据 |
| --- | --- | --- |
| DSP 算法与状态机正确 | `EngineTests` / `ProcessorTests` 独立数学或手写 Oracle 对比 | 仅 UI 截图、仅“听起来差不多” |
| 性能优化未破坏声音 | 真实旧/新双 checkout 的 raw float32 逐字节（或误差界）对比 | 仅比较 RMS 或改名复用当前 EXE |
| 音频回调无某类堆分配 | 隔离源码树的 `AnyvocMidiAllocationProbe`（含正控保留） | 仅凭源码目测或 CTest 通过 |
| 真实声卡实时不掉音 | `AnyvocRealtimeProbe` 6 场景 × 60 秒 × 3 轮 + `analyze_realtime_probe.py` 独立复算 | 离线 `--benchmark-*` 平均值或 3 秒短测 |
| VST3 在某 DAW 可用 | 该宿主真实版本下的 **D01–D09** 记录 | `pluginval` PASS 或另一款 DAW 的结果 |
| 新手能听见并顺手使用 | 真人听音 + 真实独立版窗口实操（含快捷键/剪贴板/重启） | 无窗口测试、绿色电平条、静态 PNG 预览 |
