# Anyvoc 测试与验收指南

本指南针对 **0.27.0 / Windows x64 / VST3 与独立版**。本版做 **音质精炼与多采样率稳定性**：滤波器从单一 SVF 扩成 7 种模型（`SVF`（= 0.26.0 原实现）／Zero-Delay Feedback `Ladder`／`Notch`／`Peak`／`Allpass`／`Formant`／`Comb`）；音质分 **`Draft / Normal / High` 三档**，实时档与离线渲染档可独立设定，`High` 给 Drive／非线性级接 **4× 过采样**；三个时间窗的采样率缩放以显式开关 `sampleRateInvariance` 落地（默认关闭＝保持 0.20.4 的定点样本数）。宿主参数 **1,384**、状态 schema **23**、28 个工厂音色与全部历史调制源／目标不变，默认 `SVF` + `Normal` 下声音与 0.26.0 逐字节相同。**正式 Release、290 组（90／161／12／8／6／13）、pluginval strictness 10、四演示与 27 份缓存回归字节对比、98 张界面预览及包完整性校验均已通过。真人听音、真实 MPE 控制器、外接 MIDI、DAW 工程操作与多采样率真机矩阵仍未验收。** 结果见[本版验证](VALIDATION-0.27.0.md)、[滤波合同](FILTERS.md) 与[音质档位合同](QUALITY.md)；4B 的 Clip 与所有权合同见 [CLIP.md](CLIP.md)，SFZ 支持范围见 [SFZ 子集](SFZ_SUBSET.md)。

自动测试、诊断分配计数、pluginval、原生输出、听音及 DAW 工程重开是不同证据，不能互相替代，也不证明 Serum 2 等价。

## 1. 当前证据与结果

| 项目 | 0.27.0 当前结果与边界 |
| --- | --- |
| 正式 Release／完整 290 组 | **PASS：90／161／12／8／6／13，共 290 组**；无诊断宏或强制包含，生产 PE 版本均为 0.27.0。四份核心演示与 27 份缓存 fixture 对冻结 `0.20.4` 的逐字节比较仍完全相同。 |
| 字节回归 | 4 份核心 24-bit 演示与 27 份 raw float32 缓存音频对冻结 0.20.4 **逐字节相同**（`3,250,368` 字节，`audio_bytes_exact: true`）。多采样走独立路径，默认工程不含 `.sfz`。**该逐字节一致只覆盖 48 kHz**：44.1 与 96 kHz 为 0/9，见验证报告第四节第 2 条。 |
| 参数与 schema | **1,384 参数 · schema 23 · 68 个调制目标 · 28 个调制源**；前 1,379 参数与目标 0–67、源 0–27 零重排；`oscNMode` 仍为三项，第四态由 `oscNMultisample`、第五态由 `oscNSpectral` 承载；尾部 22 个机架参数（hint 19）、11 个总线参数（hint 19）、4 个时间线参数（hint 20）、4 个 MPE 参数（hint 21）、2 个滤波模型参数（`filterModel`／`filter2Model`，hint 22）与 3 个质量参数（`qualityTier`／`renderQualityTier`／`sampleRateInvariance`，hint 23）；schema 17–22 旧状态按默认值补齐（SVF、Normal、采样率开关关）。 |
| 滤波模型专项 | **PASS**：7 模型 × 2 级 × 4 采样率共 **56 个频响 case**，最大截止点误差 `0.000355054`、最差通带平坦度 `1.09262 dB`、最差阻带斜率比 `0.002563`（[filter-response-0.27.0.json](reports/filter-response-0.27.0.json)）；`filterModel = 0` 的四份演示与 27 份缓存逐字节不变。Formant／Comb 没有单一 −3 dB 穿越点，报告对它们只记平坦度与斜率。 |
| 质量档位专项 | **PASS**：**12 个混叠 case**，`Draft` 与 `Normal` **逐位相同**，`High` 收益集中于 Drive 级 **+12.07 dB**（44.1 kHz）、其余 fixture 在 ±0.035 dB 内（[quality-aliasing-0.27.0.json](reports/quality-aliasing-0.27.0.json)）；CPU **Draft 0.945× / High 1.152×**（[quality-cost-0.27.0.json](reports/quality-cost-0.27.0.json)）。 |
| 采样率稳定性 | **PASS（渲染层面）**：44.1／48／88.2／96 kHz 的音高、包络与稳定性测试全绿，高速 Audio-Rate 滤波调制、满共振自激与突发极大值输入下无 NaN／Inf、无发散；`sampleRateInvariance` 开启后三个时间窗按 `sampleRate / 48000` 缩放。 |
| SFZ 与多采样 | 4 header／22 opcode／30 显式忽略项／14 条硬性拒绝，文档由 `Tests/SfzTests.cpp` 守护；17 条拒绝路径（含 `../`、盘符、600 region、坏 WAV）全部安全拒绝且不改音色、不产生撤销步骤；删掉采样目录后工程仍能还原并发声。 |
| 正式 pluginval／界面 | **PASS**：strictness **10**，`--random-seed 0x1cb5a5`，日志 [pluginval-0.27.0.txt](pluginval-0.27.0.txt)；**98 张** PNG 预览生成并替换 `docs/images/`，`1120×760` 与 `1008×684` 下 FILTER 页两个 `MODEL` 选择器、模型感知频响曲线、SYNTH 页模型后缀与 FX 页 `QUALITY` 覆盖层无裁切重叠。 |
| 多采样规模 | **PASS（离线）**。`--multisample-scale` 用 8 个 192 kHz／5 秒／立体声源文件（58.6 MB）铺成 64 个键区／力度层的乐器：导入 1.20 秒、保存 0.10 秒、恢复 0.09 秒，存储后音频 14.6 MB、状态块 14.7 MB，进程峰值工作集增量 27.8 MB；16 复音渲染 2 个音频秒耗时 0.1436 秒（`wall/audio = 0.0718`）。这是离线渲染，不是声卡回调。 |
| 实机回调 | **沿用 0.25.0 的采集，本版未新增**：`--case rack-fx` 八槽满载 + 三总线在 `扬声器 (NICEHCK HiFi Audio)` 上 48 kHz／256 样本采集 60 秒，11,250 次计入回调／2,880,000 帧，`process` 均值 0.5574 ms、p99 0.9077 ms、max 1.5895 ms，预算 5.333 ms，超预算 0 次，非有限样本 0 个；原始分位见 [REALTIME-0.25.0.md](REALTIME-0.25.0.md)。**本版的多采样率矩阵只测到 2/16 组合**：本机 WASAPI 共享端点只协商 48 kHz，其余 14 个组合被设备明文拒绝（[quality-matrix-0.27.0.json](reports/quality-matrix-0.27.0.json)）。 |
| 云端 CI | 0.27.0 的 head `e367ae8d` 运行 [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188) `success`（290 组 + 20／12／7／27 项工具自检，21 分 16 秒，见 [GITHUB-CI-0.27.0.md](GITHUB-CI-0.27.0.md)）；对照是 0.26.0 的 head `43175e057d67` 运行 [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905) `success`（281 组 + 20／12／7／27 项工具自检，见 [GITHUB-CI-0.26.0.md](GITHUB-CI-0.26.0.md)）。云端不跑 pluginval、不生成预览、不比较演示 WAV、不接触声卡，也不跑四份定量报告。 |

初次 C 强制包含失败、二次 Defs.txt 配置失败、辅助身份核验器错误和工具启动器环境失败均保留，见版本报告。后续结论需分别绑定正式输入及 EXE；离线分配计数不替代实时测量。

| 历史版本 | 独立证据 |
| --- | --- |
| 0.20.3 | [精确缓存候选记录](VALIDATION-0.20.3.md)、[a956 指定 CI](GITHUB-CI-0.20.3.md)；生产 220 组、27 例 raw 与候选包通过，原生设备受阻。其档案与 ZIP 冻结。 |
| 0.20.2 | [ARP 红绿回归、220 组及限定原生／包验收](VALIDATION-0.20.2.md)、[2acc71db CI](GITHUB-CI-0.20.2.md)、[18 次设备记录](REALTIME-0.20.2.md)。冻结目录仍可用，不表示现在设备能够打开。 |
| 0.20.1 | [CC121 修复、213 组及限定原生](VALIDATION-0.20.1.md)、[指定 CI](GITHUB-CI-0.20.1.md)。 |
| 0.20 | [PLAY／COPY、首次 fixture 失败、诊断与最终 210 组](VALIDATION-0.20.md)、[实际重启采样恢复](NATIVE_RESTART-0.20.md)、[指定 CI](GITHUB-CI-0.20.md)。 |
| 0.19／0.18／0.17／0.16 | [0.19](VALIDATION-0.19.md)、[0.18](VALIDATION-0.18.md)、[0.17](VALIDATION-0.17.md)、[0.16](VALIDATION-0.16.md)各自保留原始失败、修复、声音和原生范围。 |

冻结的 0.20.3 候选、0.20.2 及更早包不改写。下面是可复现方法及检查标准；未有当前版本证据的项目不能因为写在清单里就勾选通过。路由组合编辑仍须在操作中途运行真实音频验证完整发布，合同见 [ROUTE_PUBLICATION.md](ROUTE_PUBLICATION.md)；不能把返回后的 render 冒充并发边界测试。

## 2. 准备与构建

需要 Windows x64、Visual Studio 2022 C++ Build Tools、Windows SDK、CMake ≥ 3.22、Git；源码打包、独立音频分析和发布包校验需要 Python 3，脚本仅使用标准库。JUCE 固定为 8.0.12，提交 `29396c22c93392d6738e021b83196283d6e4d850`。发布前同时核对版本、提交和未提交改动，不要用一个工作目录的新源码解释另一个旧二进制的结果。

下列命令在**仓库根目录的 PowerShell**运行，不依赖某位开发者的磁盘路径。先关闭用于上一次验证的 Anyvoc 进程，避免 Windows 锁住正在替换的二进制；不要关闭用户尚未保存的工作。手动测试使用单独的音色库和测试工程，先备份用户设置及音色。

最快的完整构建与测试入口：

```powershell
./scripts/build.ps1
```

脚本会在缺少 JUCE 时获取固定版本，配置 Visual Studio 2022 x64，构建 Release，再执行 CTest。脚本内部会对每一步非零退出码报错。需要逐步记录时使用下面的等价命令；该方式要求 JUCE 已存在：

```powershell
$ErrorActionPreference = 'Stop'
$repoRoot = (Get-Location).Path
$runDir = Join-Path $repoRoot ('build/acceptance/0.20.4-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $runDir | Out-Null
if (!(Select-String -LiteralPath CMakeLists.txt -Pattern '^project\(Anyvoc VERSION 0\.20\.4 ' -Quiet)) {
    throw 'Check out the intended 0.20.4 commit before validation.'
}
git rev-parse HEAD | Set-Content (Join-Path $runDir 'commit.txt')
git status --short | Set-Content (Join-Path $runDir 'worktree.txt')
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 -DANYVOC_BUILD_TESTS=ON -DANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF
if ($LASTEXITCODE -ne 0) { throw 'Configure failed' }
cmake --build build --config Release --parallel 4 2>&1 |
    Tee-Object -FilePath (Join-Path $runDir 'build.txt')
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
ctest --test-dir build -C Release --output-on-failure --output-junit (Join-Path $runDir 'ctest.xml') 2>&1 |
    Tee-Object -FilePath (Join-Path $runDir 'ctest.txt')
$testExit = $LASTEXITCODE
Copy-Item -LiteralPath build/Testing/Temporary/LastTest.log -Destination (Join-Path $runDir 'test-details.txt')
if ($testExit -ne 0) { throw 'CTest failed; retain the failed log before retrying' }
```

**通过标准：**构建退出码 0；CTest 六个目标全部通过；0.27.0 的 90／161／12／8／6／13 组分别汇总零失败，共 290 组。本轮正式运行已达到此标准，实际结果见第 1 节；后续代码改动须验证对应新构建，不能沿用旧版结果。测试组数只能随有评审的测试变更调整，不能删除失败项保持绿色。保留警告，区分既有与新增警告。排查单套失败可运行 `ctest --test-dir build -C Release -R '^ProcessorTests$' --output-on-failure`，但须注明定向复测并保留初始失败日志。

## 3. 可重现预览与 WAV 演示

处理器测试程序支持以下入口。它是控制台程序，可使用 PowerShell 的调用运算符 `&`；每次检查退出码。输出放在本次验收目录，避免覆盖已发布的证据。

```powershell
$processorTests = Join-Path $repoRoot 'build/AnyvocProcessorTests_artefacts/Release/AnyvocProcessorTests.exe'
& $processorTests --preview (Join-Path $runDir 'images')
if ($LASTEXITCODE -ne 0) { throw 'Preview generation failed' }
& $processorTests --lfo-motion-demo (Join-Path $runDir 'Anyvoc-v0.20.4-Motion.wav')
if ($LASTEXITCODE -ne 0) { throw 'LFO motion render failed' }
& $processorTests --chaos-demo (Join-Path $runDir 'Anyvoc-v0.20.4-Chaos.wav')
if ($LASTEXITCODE -ne 0) { throw 'Chaos render failed' }
& $processorTests --macro-demo (Join-Path $runDir 'Anyvoc-v0.20.4-Macro.wav')
if ($LASTEXITCODE -ne 0) { throw 'Macro render failed' }
& $processorTests --demo (Join-Path $runDir 'Anyvoc-v0.20.4-Legacy.wav')
if ($LASTEXITCODE -ne 0) { throw 'Legacy render failed' }
```

其他入口同样接受一个 WAV 输出路径：

| 参数 | 长度 | 演示内容 |
|---|---:|---|
| `--demo` | 15 秒 | Pad、Sample、Granular 各 5 秒；旧音频兼容基线 |
| `--warp-demo` | 12 秒 | 原声、单槽、双槽、双槽调制 |
| `--voicing-demo` | 12 秒 | Poly、Mono、Legato、Legato + 180 ms 滑音 |
| `--crossmod-demo` | 15 秒 | 原声、FM、PM、AM、RM；B 不作为可听直达声源 |
| `--matrix-demo` | 15 秒 | LFO→Cutoff；AUX Macro 1 从 0% 至 100%，最后改变响应曲线 |
| `--sources-demo` | 16 秒 | Prism Weave Macro 5 和 Four Horizons Macro 8 的 0%/100% 对比 |
| `--envelopes-demo` | 20 秒 | Clockwork Bloom 的节拍/曲率，以及 Second Breath 的连奏重触发 |
| `--lfo-motion-demo` | 20 秒 | 0–4 秒直拍、4–8 秒 Swing 60%、8–12 秒 Swing + Reverse；12–16 秒 110 Hz、16–20 秒 220 Hz |
| `--chaos-demo` | 20 秒 | 0–10 秒 Lorenz、10–20 秒 Rossler；相同 C4、力度、Trigger、名义速度 2、声音与固定增益，仅更换算法 |
| `--macro-demo` | 20 秒 | 四段各 5 秒：固定 Macro1；增加 LFO1→Macro1；再增加 LFO2→Pan、受调 Macro1 作 AUX；最后加入 Macro1/8 互调并改用 Macro8 作 Pan AUX |

**预览通过标准：**当前版本应生成 98 张 PNG

### 3.1 Stage 5 的三条定量报告入口

这三个入口**不生成音频**，只跑离线测量并写 JSON。四份归档报告在 [reports/](reports/)，算法合同见 [FILTERS.md](FILTERS.md) 与 [QUALITY.md](QUALITY.md)。

```powershell
$engineTests = Join-Path $repoRoot 'build/AnyvocEngineTests_artefacts/Release/AnyvocEngineTests.exe'
& $engineTests --filter-report (Join-Path $runDir 'filter-response.json')      # 7 模型 × 2 级 × 4 采样率 = 56 case
if ($LASTEXITCODE -ne 0) { throw 'Filter response report failed' }
& $engineTests --quality-report (Join-Path $runDir 'quality-aliasing.json')    # Draft/Normal/High × 扫频 = 12 case
if ($LASTEXITCODE -ne 0) { throw 'Quality aliasing report failed' }
& $engineTests --quality-cost (Join-Path $runDir 'quality-cost.json')          # 三档渲染耗时比
if ($LASTEXITCODE -ne 0) { throw 'Quality cost report failed' }
```

**通过标准：**三条命令退出 0，JSON 的 `status` 为 `PASS`；`filter-response` 的最大截止点误差、通带平坦度与阻带斜率比三项都在报告自带的容限内，且**每个采样率都覆盖到**——缺一个采样率即记为未测，不能拿 48 kHz 的结果代替 44.1／96 kHz。Formant 与 Comb 没有单一 −3 dB 穿越点，报告对它们只判平坦度与斜率，不能要求截止点断言。`quality-aliasing` 必须显式记录 Draft 与 Normal 的关系（本版逐位相同）；`quality-cost` 必须同时记录变快与变慢的档位。

真机矩阵另有 `scripts/run_quality_matrix.py`，它需要独占声卡并逐组合协商采样率与缓冲。本机 WASAPI 共享端点只协商 48 kHz，16 个组合里只有 2 个能测——**被设备明文拒绝的组合必须逐个记为拒绝，不能写成「通过」或悄悄跳过**（[quality-matrix-0.27.0.json](reports/quality-matrix-0.27.0.json)）。

Motion／Chaos／Macro 沿用 `Anyvoc-v0.16-Lfo-Motion-Demo.wav`、`Anyvoc-v0.17-Chaos-Demo.wav`、`Anyvoc-v0.19-Macro-Demo.wav` 的包内名称，内容必须由 **本版正式程序重新渲染**。0.27.0 的四份重渲染与冻结 `0.20.4` 同名文件逐字节相同（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`），具体状态见第 1 节；不得覆盖 0.20.3 候选和更早证据或发行目录。

**音频通过标准：**命令退出 0，长度/声道/采样率/位深符合约定，无意外静音或 PCM 满幅样本。三个必需演示均为 960,000 帧、48 kHz、24-bit、双声道。Chaos 两段各 10 秒，第 9 秒松键；宏演示四段各 5 秒，每段第 4 秒松键；均用 20 ms 淡入、100 ms 淡出。宏四段使用同一 Prism Handle 基础、C4、力度 0.75、保存 Macro1=0.4 和 master=0.42，固定增益，不逐段归一化。第 0/1 段只增加一条 LFO1 输入路由；后两段更改了明确的路由组合，不能称为单变量对照。LFO1 为 Trigger Triangle 0.4 Hz、Unipolar、Amount 0.4；Pan 路由的 LFO2 为 1.2 Hz、Amount 0.65；末段 Macro8 base=0.1，Macro1→8 为 0.5、Macro8→1 为 0.2。

渲染测试检查编码前浮点 NaN/Inf；整数 PCM 不含 NaN/Inf，独立文件分析不能替代此项检查。无 PCM 满幅样本也不能排除上游限幅。听音记录写明设备、音量和听到的差异，不把 RMS 差异写成“音质更好”。

旧行为要求逐字节一致时，明确区分“真实旧程序新渲染”和“冻结发行包的原文件”。本轮可使用下述任一可追溯来源，但必须分别记录，不能混称；当前版本必须实际重新渲染。若声音变化是明确修复，记录差异原因与受影响预设，不能盲目更新基线消除失败。

本轮固定演示使用冻结 `dist/Anyvoc-0.20.3-Windows-x64.zip` 的四份 WAV 作参照，先核对原包外报告再只读提取。缓存专项另有真实旧 EngineTests 导出器，其角色和 27 例 raw float32 复现见[缓存合同](MODULATION_CACHE.md)；不要混同 Processor 演示程序，也不能把当前 EXE 改名冒充旧版。

先令 `$renderDir = $runDir`，执行[构建指南](BUILDING.md)第 3.2 节的 ZIP 核验、提取与四文件比较；该段会生成 `$referenceDir`，指向本次目录下的 `reference-0.20.3`。没有可追溯旧 ZIP／报告时记为未测，不能借用旧版通过记录。随后独立分析本轮文件：

```powershell
python scripts/analyze-chaos-demo.py `
    --version 0.20.4 `
    --demo (Join-Path $runDir 'Anyvoc-v0.20.4-Chaos.wav') `
    --legacy-before (Join-Path $referenceDir 'Anyvoc-Demo.wav') `
    --legacy-after (Join-Path $runDir 'Anyvoc-v0.20.4-Legacy.wav') `
    --output (Join-Path $runDir 'chaos-audio-analysis-0.20.4.json')
if ($LASTEXITCODE -ne 0) { throw 'Independent Chaos analysis failed' }
python scripts/analyze-macro-demo.py `
    --version 0.20.4 --baseline-version 0.20.3 `
    --demo (Join-Path $runDir 'Anyvoc-v0.20.4-Macro.wav') `
    --legacy-before (Join-Path $referenceDir 'Anyvoc-Demo.wav') `
    --legacy-after (Join-Path $runDir 'Anyvoc-v0.20.4-Legacy.wav') `
    --output (Join-Path $runDir 'audio-analysis-0.20.4.json')
if ($LASTEXITCODE -ne 0) { throw 'Independent macro analysis failed' }
```

上面 `--legacy-before` 是冻结 0.20.3 包成员，标签必须显式为 `--version 0.20.4 --baseline-version 0.20.3`，并保留 ZIP 来源／哈希。若另有真实旧 EXE 新渲染，则另存程序身份与报告；本轮不声称已经执行这种额外来源。

**分析通过标准：**两脚本退出 0，两个 JSON 的 `status` 为 `PASS`；格式与完整 PCM 长度正确；各段 RMS 大于 0.001、各规定对照的解码样本不完全相同、无达到 PCM 满幅的样本；旧演示逐字节及 SHA-256 一致。宏脚本只复用通用 WAV 解码、RMS 和哈希运算，不导入合成器代码或生成期望音频；它能独立说明文件中的信号和差异，不能单靠段落不同证明逐样宏反馈算法正确。算法与接线由独立 Engine/Processor 参考测试另行核验。

## 4. VST3：pluginval

pluginval 是外部工具，不属于合成器构建依赖。把它放在 `tools/pluginval/pluginval.exe`，或将下方变量改为自己的工具位置，并记录工具版本。Windows 下使用 **`Start-Process -Wait -PassThru`** 启动，不能只通过 `& pluginval.exe` 返回后的 `$LASTEXITCODE` 判定完成；还要检查验证进程产出的完整日志。

```powershell
$validator = Join-Path $repoRoot 'tools/pluginval/pluginval.exe'
$bundle = Join-Path $repoRoot 'build/Anyvoc_artefacts/Release/VST3/Anyvoc.vst3'
$validationDir = Join-Path $runDir 'pluginval'
New-Item -ItemType Directory -Force -Path $validationDir | Out-Null
$validatorArgs = '--strictness-level 10 --random-seed 0x1cb5a5 --validate "{0}"' -f $bundle
$validationProcess = Start-Process -FilePath $validator -ArgumentList $validatorArgs `
    -WindowStyle Hidden -Wait -PassThru `
    -RedirectStandardOutput (Join-Path $validationDir 'pluginval.txt') `
    -RedirectStandardError (Join-Path $validationDir 'pluginval-stderr.txt')
$validationProcess.ExitCode
Get-Content -LiteralPath (Join-Path $validationDir 'pluginval.txt')
Get-Content -LiteralPath (Join-Path $validationDir 'pluginval-stderr.txt')
```

**通过标准：**进程正常结束、退出码 0，完整验证日志明确显示预期 Anyvoc 版本、strictness 10（`--random-seed 0x1cb5a5`）、正确模块路径，最后为 `SUCCESS`，没有失败或超时；保存随机种子与日志。无日志、空日志、仅启动成功或只写出插件名称均为“未完成”，不是通过。失败时保留随机种子复现。不要通过排除失败测试或降低 strictness 消除问题。若另用 Steinberg SDK validator，应单独记工具版本和结果；未运行就不能声称通过。

## 5. 独立版人工验收

运行 `build/Anyvoc_artefacts/Release/Standalone/Anyvoc.exe`，或解压发布包后运行 `Anyvoc.exe`。以下是**执行清单**，不是对所有步骤已完成的声明。每一行记录 PASS / FAIL / 未测及证据。

| ID | 操作 | 预期 / 失败判定 |
|---|---|---|
| S01 启动与设备 | 新开测试实例，核对版本；选择实际输出设备和 48 kHz / 256 样本缓冲，记录驱动类型 | 窗口可用、设备成功打开；无崩溃、设备错误循环或永久静音 |
| S02 声音 | INIT 后点屏幕键盘 C4，松开；依次试听全部 28 个工厂预设，包含 Prism Handle / Breathing Prism；适度音量下实际听音 | 0.19 的 28 个预设及顺序保留；电平与扬声器/耳机均有输出，松键按包络结束，无卡音；仅看到电平不能勾“听音通过” |
| S03 MIDI | 选择物理/虚拟 MIDI 输入；单音、和弦、力度、弯音、CC1、延音踏板；松开全部音符和踏板 | 音高/力度/路由响应正确；弯音约 ±2 半音；无残留卡音。无 MIDI 设备则该项未测 |
| S04 调音与历史 | 改 Cutoff 一次、一次连续旋钮拖动、Undo、Redo；INIT 后 Undo | 数值与声音恢复；一个拖动是一个撤销步骤；INIT 可撤销。另测 Ctrl 快捷键并单独记录，不能由鼠标按钮通过推断 |
| S05 自绘曲线 | MOD→LFO1 EDIT→Custom，连续画一笔；选曲线预置；逐步 Undo/Redo | 整笔/整个预置分别一次撤销，33 点及类型正确恢复；切到 LFO10 不串改 LFO1 |
| S06 包络图 | 分别编辑 Amp / Filter / Env3 / Env4；拖 Attack、Decay/Sustain、曲率；开 BPM 与 Legato 重触发 | 图、数值和声音一致；Decay/Sustain 联动一次撤销；BPM 模式编辑分割并保留原秒值 |
| S07 调制路由 | 拖 LFO 至 Cutoff；改正负 Amount、旁通、AUX Macro、曲线；第 4 页编辑路由32；移动/清除后 Undo | 旁通保留配置，AUX=0 可关闭深度，移动保留整行；Undo 恢复整条配置，无越界、误覆盖 |
| S08 新 LFO 功能 | Swing Carousel 改 Swing/Direction；Phase Lantern 改 Phase、三种 Rate Mode；从 MOD SOURCES 拖到 Phase | 曲线读数/声音随设置变化；切换模式保留先前速度；Random 禁用 Phase/Direction 并保留值；Undo 能恢复 |
| S09 保存与重开 | SAVE 到新 `.anyvoc`；改音色；LOAD；关闭测试实例再启动并 LOAD | 参数、名称、波表、样本、自绘曲线、路由一致；每次保存使用测试文件，不覆盖唯一原件 |
| S10 导入与嵌入 | 导入已知 WAV 为波表和样本，编辑后另存；把测试输入 WAV 移到另一测试目录，再重新 LOAD | 保存的音色仍可恢复内嵌素材；错误/不支持文件给出错误且不损坏当前音色。当前样本限制：≤20 秒、8–192 kHz、单/双声道 |
| S11 窗口 | PLAY／SYNTH／FILTER／MOD／FX／Browser 与各 Lab；最小 1008×684、默认 1120×760，再放大；测试缩放/DPI | 所有按钮可达、标签可读，无遮挡、空白、控件串页；截图记录系统 DPI |
| S12 设备切换与重启 | 停音后切输出设备/采样率/缓冲，重新发音；退出后重开 | 无崩溃、卡音或旧设备残留占用；记录是否需要手动重选设备，不把自动恢复未实测行为写成保证 |

已知历史记录涉及原生 Ctrl 键递送以及间歇性的琶音器延音 RMS 问题；0.16 没有宣称专门修复。验收遇到类似问题应保留复现步骤，不以“以前出现过”忽略。人工检查结束后恢复原设置；如果做了字节备份，核对恢复后的哈希。

### 0.20.2 ARP 所有权专项

新七组采用手写生成 MIDI，经 **ARP 关闭的第二个处理器**渲染独立参考；不调用生产候选排序或调度 helper 生成预期。旧逻辑前五组已实际失败，后续修复结果与初始日志分别保留。自动注入覆盖行为不等于真实外接设备通过；这些是检查标准，状态仍以第 1 节为准。

| 项目 | 必须检查的行为 |
|---|---|
| 重复键／零力度／多余松键 | 同通道同音高两次有效 NoteOn 需两次匹配 NoteOff；仅占一个候选，后续步使用最新力度。零力度 NoteOn 等价 Off，多余或其他通道的 Off 不提前释放。 |
| 排序与输出身份 | 不同通道的同音高各占一个候选；按 pitch→channel 排序，八度扩展到 127 时保留力度和来源通道；生成 On/Off 均用原通道。 |
| 踏板与 CC121 | 16 路踏板互不影响；CC64 只保持候选、不延长每个生成 Gate。CC121 清本通道踏板／锁存，保留按键计数，并原样转发引擎轮控复位。 |
| 定向停止与同采样事件 | CC120／123 只清本通道键和锁存，保留踏板值；当前输出属于该通道才清其记录。其他通道时钟继续；同采样先按原顺序处理全部输入，再发 Gate-off／step-on。 |
| 普通 Gate／空池 | 普通松键移除候选但池仍非空时，当前脉冲走完原 Gate；最后候选消失则立即发送普通 NoteOff，允许有限 Release。再次入池从首步开始。 |
| 采样率／分块／生命周期 | 手写不同采样率的分数步进时刻并逐样比对；不同块大小应一致。全局 panic、prepare、ARP 开关、声音恢复／切换、transport stop 清所有运行时状态；Poly／Mono／Legato 切换保留 ARP 候选与时钟，下一步继续。 |

严格区分通道 CC120／123 与全局 PANIC；当前 CC123 沿用引擎“清本通道锁存并进入 Release”的合同，不另称其为遵循踏板的替代策略。候选数组固定容量不代表整个 `processArp` 零分配：0.20.4 已对交换导致的私有容量丢失做[限定分配诊断](MIDI_ALLOCATION_PROFILING.md)，五类有界场景 private 调用 43→0，但键盘和 SysEx 正控仍有分配。该修复也不证明所有历史间歇性卡音已经解决。

### 继承的 0.20.1 ARP 控制器复位回归

记录事件由真实硬件、虚拟 MIDI 端口还是自动测试注入；三者不能互相冒充。固定音色，关闭 Delay／Reverb 并给 Amp Release 一个有限值；先确认开启 ARP 的普通按键与踏板能正常工作。这里检查 CC121，而不是 PANIC 或 All Sound Off。

| ID | 操作 | 预期 / 失败判定 |
|---|---|---|
| A01 踏板锁存释放 | Note On C4 → CC64=127 → Note Off C4 → 在记录的时间发送 CC121=0 | 仅由踏板维持的音符进入正常 release 并结束，不无限琶音，也不硬切掉包络尾音；与同一位置 CC64=0 的参考比较。保存的音色参数不变。 |
| A02 仍按住的键 | C4 与 G4 先后按下，踩踏板、松 C4、保持 G4，再发 CC121；随后松 G4 | C4 的锁存解除，仍按住的 G4 继续演奏；之后松 G4 会释放。分别检查 Poly／Mono／Legato。 |
| A03 后续踏板周期 | 完成复位后，再次踩下踏板，按下／松开新音，最后放开踏板 | 新一轮踏板仍能保持和释放，不因复位永久关闭，也不因旧锁存状态留下卡音。 |
| A04 轮控转发 | 设置弯音及 CC1，保持琴键，发送 CC121；另用中心弯音、CC1=0、CC64=0 的显式事件序列作参考 | 引擎收到轮控复位，按住的音不被清掉；自动回归对固定序列逐样比较，实测另记录输出和事件。 |

自动回归还覆盖 44.1／48／96 kHz、127／257／512 样本块及块中非零事件位置。这三组属于 0.20.1 已有回归，已随本轮 220 组重新通过；历史结果与当前执行分别归档。该修复只针对已复现的 CC121 路径，不能据此宣布所有间歇性卡音已经解决。

### PLAY、COPY 与按目标清空回归

以下是逐项记录的操作标准；[PLAY 原生记录](ui-play-native-0.20.json)和 [COPY 原生记录](native-copy-0.20.json)仅证明 0.20 当时的限定范围，不证明当前 0.20.4 已执行表中各项。尤其全字段、满表、最后页与宿主中断不能从这两场原生操作推断通过。

| ID | 操作 | 预期／失败判定 |
|---|---|---|
| P01 入门与完整页 | 启动后查看 PLAY，逐个进入 SYNTH／FILTER／MOD／FX 再返回 | 默认 PLAY；切页不改参数或增加 Undo，全部深度编辑页仍可达；底部宏、琴键与 MASTER 保留 |
| P02 Tone 与历史 | 改 PLAY Cutoff，去 FILTER 对照，再 Undo；关闭 TONE 后尝试拖 Cutoff／Resonance，重新启用 | 使用同一 Filter A 参数和历史；旁通保留值且禁用无效编辑，不修改 Filter B 或声源路由 |
| P03 包络与来源 | PLAY NOTE SHAPE→EDIT，打开 BPM 后返回；开 MOD SOURCES 拖 LFO 到共振或宏 | 时间显示分割并禁止秒值编辑，Sustain 仍可调；有效投放关闭覆盖面板并留在 PLAY，外圈与 MOD 行一致；ADSR／Echo／Reverb 不是新增目标 |
| P04 布局与音色入口 | 默认／最小窗口按 C4，CHOOSE A SOUND 打开 Browser；另行加载测试预设 | 无裁切；单选不加载，双击／Enter／LOAD SOUND 才加载；将打开浏览器、加载、绿色电平、实际听音分别记录 |
| R01 三入口复制 | 主矩阵 COPY，详情 COPY，旋钮 Route 子菜单 Copy route and edit copy | 第一完全空行获得独立副本，全部 19 字段一致、原行不变、不移位不去重；主列表定位副本，详情／菜单打开副本详情；一次 Undo／Redo |
| R02 草稿与满表 | 为 Off／None／旁通／Amount0 行保存非默认隐藏字段，复制它；占满 32 行再复制 | 草稿可复制且不可当空槽覆盖；只有全部 19 默认的行才空；纯默认来源和满表无写入、无 Undo。存在活动手势时提示先完成 |
| R03 声音与独立性 | 复制已启用 LFO→Cutoff，改副本 Amount，再单独旁通副本 | 启用副本立即参与调制，可能加强原效果；修改不影响原行。复制不是保存到系统剪贴板，也不是尚未应用的草稿 |
| R04 取消和菜单迟到 | 打开菜单后改路由、换页或关闭 editor；宿主在复制 begin/value/end 改来源／候选空行或恢复状态 | 旧操作停止，不换槽重试、不覆盖宿主新值、无悬挂手势。中断可能已有部分写入，应提示检查当前路由，不能断言失败自动回滚 |
| R05 按目标清空 | 同一目标设两条活动源行（含旁通），另存 Source Off 草稿；菜单 Remove all，再 Undo | 活动源匹配行的全部 19 字段清默认；旁通也清，Off 草稿及其他目标保留；整次仅一步 Undo。无匹配时无历史 |
| R06 发布中途 | 用自动回归在第二／最后一行通知中处理音频，另测宿主改未匹配行 | 音频在组合发布未完成时保留旧完整图，结束后接收实际最终图；宿主变化中止后续写入，不重新扩展删除集合；原生音色听感不能代替该并发检查 |

### 宏目标专项人工用例

以下是本轮逐项记录的检查清单；历史通过不自动延续。Macro1–8 既可作源/AUX，也可作为矩阵目标；保存旋钮是 base，`EV` 是最新活动声部实际使用的有效值，UI 按刷新频率显示快照，不逐音频样本显示。复音下不同声部可以有不同值，一个 EV 标签不能代表所有声部。

| ID | 操作 | 预期 / 失败判定 |
|---|---|---|
| M01 目标与两组旋钮 | INIT 后打开 MOD／MOD SOURCES，把 LFO1 拖到 Macro1，再切 5–8 bank 拖到 Macro8；检查矩阵下拉框及外圈 | Macro1–8 目标仍排在原 28 项之后；八个宏均可接收、编辑正负深度。切 bank 只改视图，不改 base、路由或 Undo；隐藏 bank 的迟到拖动不新增路由 |
| M02 保存值与有效值 | Macro1 base=0.25，Velocity→Macro1 Amount=0.25；用满力度音符持音，再改力度；将 Macro1 路由到 Cutoff | 稳定满力度时 Macro1 EV 约 0.5、base 仍 0.25；较低力度的声部可不同。声部输入改变声音但不写回旋钮、宿主自动化或声音历史；松键进入 Release 时仍可显示活动声部 |
| M03 AUX 与截断 | 用受调 Macro1 作 LFO2→Pan 的 AUX；把入宏深度改为正/负，分别跨过 0 与 1；旁通入宏路由 | 主源和 AUX 都读取有效值；EV 始终在 0–1。旁通/Source Off 后该入路不继续反馈，所有有效入路关闭时回到平滑 base；不要把 Amount 仍在平滑中的短暂变化误判为立即失效 |
| M04 自调制与互调制 | Macro1 base=0.2，Macro1→Macro1 Amount=0.5；另测 Macro1→Macro8、Macro8→Macro1，含 AUX 和曲线 | 自调制稳定值应接近 0.4，运行有限且可通过旁通/Panic 停止；互调制按上一样本输入作用，不是矩阵行内递归。声音变化及稳定性另记，不能只凭 EV 图证明每样本算法 |
| M05 生命周期与清空 | 对比 Poly 新音、Mono 重触发、Legato 重叠/松键回退、延音踏板与尾音；Panic、换预设、重新开音频设备 | 新声部/Mono 重触发清输入历史，Legato 重叠/回退保持；Release/踏板仍按活动声部处理。Panic 或换预设立即显示当前 base/idle，不短暂冒出旧有效值；无活动声部时 `EV: idle base` |
| M06 路由历史与满表 | 在第 1/32 行设宏目标、AUX、曲线和旁通；拖行移动、清除、Undo/Redo；另将 32 行填满再尝试新增 | 整行 19 字段及隐藏的旧目标选择保持；一次动作一次撤销。满表不覆盖已有路由，旁通但占用的行不当空位；重复同源/同目标的旁通路由重新启用并保留其配置 |
| M07 实际快照与布局 | 持音比较 Prism Handle 与 Breathing Prism；两组宏来回切换，先后按两个不同力度音；在默认/最小窗口查看 EV、外圈和矩阵 | 八标签来自同一次实际引擎快照，显示最新活动声部而不是本地模拟。保存值保持，所有标签/按钮/琴键可读可达；截图与电平不等于实际听音通过 |
| M08 保存与宿主边界 | 用宏目标、互调制、AUX 和旧 Phase 目标保存 `.anyvoc` 并重开；在 DAW 再做自动化、复制实例与工程重开 | 恢复 base 与完整路由；运行时的反馈输入/声部 ID 不作为音色存档接续。旧参数映射不变，宿主相关写入不会被旧 UI 操作覆盖；按完整发布协议另测移动中的音频块，不从方法返回后的比较推断并发性 |

没有物理/虚拟 MIDI 输入时，精确力度、踏板和重叠音用例应记未测或交由明确记录的宿主 MIDI 工程完成。自动测试已覆盖全部八宏的独立常数声音参考、32 行容量、回调和可见控件路径；它不能代替上述原生、外部 MIDI、听音和 DAW 操作。

### 曲线工具专项人工用例

以下是保留的曲线工具操作标准；0.18 的有限原生记录见第 1 节历史部分，不能据此把 0.20.4 整行勾选为通过。先备份用户设置，在测试实例打开 LFO Lab→TOOLS，至少检查 LFO1 与 LFO10；使用独立临时 `.anycurve` / `.anyvoc` 文件。固定 33 点、选区与文件的完整定义见 [LFO_CURVE_TOOLS.md](LFO_CURVE_TOOLS.md)。

| ID | 操作 | 预期 / 失败判定 |
|---|---|---|
| T01 查看与独立状态 | 两个 LFO 分别改 Draw/Select、X/Y 网格、Snap 和选区；切换后再返回；暂存位移/缩放但不按 APPLY | 不改变声音参数或新增 Undo；每条 LFO 的视图设置互不串改。视图设置不属于音色存档，关闭编辑器后不保证保留 |
| T02 网格绘制 | 分别开关 X/Y 吸附，覆盖 1/2/4/8/16/32；在半格和半格两侧落笔，连续拖一笔，Undo/Redo | 各轴独立；半格取较大坐标。X 从连续鼠标位置选最近格，grid4 的点坐标 3.6→0、4→8；完整一笔一次 Undo，隐藏/切页后迟到拖动不继续写 |
| T03 点值精度 | Y16 取目标 0.125、Y32 取 0.0625；另用 SET 输入 0.12345678 | 原有声音参数步长为 **0.01**，分别实际约为 0.13、0.06、0.12；网格或精确输入不绕过宿主量化。SET 不受网格吸附影响，修改单点一次 Undo |
| T04 选区与反转 | 对非对称曲线选择 9–17 号点，分别 Flip X / Flip Y 后 Undo；再 All | 闭区间包含两端；X 反转顺序、Y 反号，不能用对称直线代替区分用例；Custom 选区外点完全不变，单次 Flip 一次 Undo |
| T05 位移与缩放 | 在 Linear/Step 中分别对选区设置 X 位移、宽度、Y 位移、高度，再 APPLY；含单点选区和越界读位 | X 单位为一个真实点，范围 −32…32；宽度 0.25…4、高度 0…4、Y −2…2。固定选区掩码，超出源范围保持端点、值限于 ±1，无循环回绕；每次 APPLY 一次 Undo |
| T06 身份与形状 | Basic Sine 先做身份 APPLY，再 Copy→Paste；Random 保存的曲线也做 Copy→Paste；已经 Custom 再重复同资产 | 身份 Flip/SET/APPLY 不改变点或插值时不改形状、不新增历史。Paste/Load 是明确资产替换，Basic/Random 即使 33 点相同也切 Custom，Undo 恢复原形状和隐藏点。已 Custom 且量化后同值不增加 Undo |
| T07 系统剪贴板 | 用真实 Copy/Paste 跨 LFO、跨实例；暂存并恢复原剪贴板内容；粘贴坏 XML | 转移完整 33 点与插值，不受当前选区限制，不转移速度/路由/其他 LFO；Copy 不改声音。无效内容有错误提示、声音和历史不变。平台模拟测试不能代替此项 |
| T08 原生曲线文件 | 用原生 SAVE/LOAD 保存到新 `.anycurve`，再加载；另试取消、损坏/超限文件和明确不可写的测试目标；导入任意 float 后重新导出 | 保存不改声音，加载整条曲线选 Custom；重新导出实际已量化的点值。文件最多 16 KiB，失败不部分写入、不损坏旧文件；取消无声音改动。只使用测试文件，不覆盖唯一原件 |
| T09 迟到回复与禁用 | 打开 LOAD 后改变音色/相关参数、切 LFO、隐藏 TOOLS 或关闭编辑器，再返回选择结果；切 Chaos 尝试操作 | 旧请求不覆盖新状态或访问已销毁界面。Chaos 禁止绘图、点编辑、替换；切回 Custom 保留点值。原生窗口模态阻止的路径记不适用，自动回调测试覆盖情况另记 |
| T10 声音、存档与布局 | 将自绘 LFO 路由到 Cutoff/Pan，执行一笔+选区变换+Undo/Redo；保存 `.anyvoc`，重开加载；默认/最小窗口检查 TOOLS | 参数与可听变化对应，音色保存恢复点、插值、形状和路由；工具设置不要求恢复。图、选区、全部按钮、错误提示及琴键可用；电平或截图不代替真人听音 |

手动步骤中若平台输入、对话框或剪贴板无法实际完成，记录“未测”及原因，不把可控测试服务的成功换算成原生通过。记录实际读回的点值；不要因 0.125→0.13 等已约定的宿主量化而悄然扩展参数范围或更新旧 schema。

### Chaos 专项人工用例

从 INIT 或指定工厂预设开始，记录 LFO 序号、算法、播放模式与速度。至少覆盖 LFO1 和 LFO10；自动测试负责全部十条源路径，但不能替代真实窗口的操作记录。

| ID | 操作 | 预期 / 失败判定 |
|---|---|---|
| C01 算法与声音 | 打开 LFO Lab，在同一持续音与同一路由上依次选 Lorenz、Rossler；试听 Motion / Butterfly Current 与 Texture / Spiral Drift | 统一 Shape 共 8 项；两算法能持续改变调制和声音，图显示实际 XYZ；不是播放固定循环波形或静态装饰图 |
| C02 Free 连续性 | Free 下保持音频处理，松键/再按键；在 DAW 中另测播放头跳转 | 演化不因 MIDI 或播放头跳转复位；松键后若音频仍处理，Free 轨迹可继续变化，不能误判为假动画 |
| C03 Trigger 与连奏 | Trigger 下释放至声部结束后重按同音；另测 Mono 重触发、Legato 重叠音与松开最新音后的回退 | 同一 LFO 新声部从确定初态开始；Mono 重触发会重置，Legato 重叠及回退保持旧轨迹。不同 LFO 的初态略不同，不要求彼此相同 |
| C04 Envelope 与切换 | Envelope、速度 2 下持续按键超过 0.5 秒，再继续保持；改算法或 Free/Trigger/Envelope 模式；全松键后再换算法 | 一个名义周期后 XYZ 与图轨迹保持；算法/模式切换重新初始化，下一次处理/发声显示新状态；不得把旧算法的闲置快照标成新算法数据 |
| C05 速度与同步 | 在同一 Chaos 路由上比较 Free Hz、Tempo、Audio Rate；改 BPM、分割、Follow Swing 与 Swing Amount，再切回 | 速度改变演化快慢；三个模式保留各自参数；Sync 优先于 Audio Rate，Follow Swing 仅 Tempo 下有效。速度不是固定重复周期，快设定也不保证实时负载足够 |
| C06 禁用与保存值 | 先在周期形状设 Phase/Direction 并画 Custom；切 Chaos，尝试拖 Phase、修改 Direction、绘图和五个曲线预置，再切回 Custom | Chaos 中上述编辑禁用、Phase 拒绝源拖放，既有 Phase 调制不影响 Chaos；保存的 Phase/Direction/33 点仍在，返回周期/Custom 后恢复可编辑 |
| C07 真实轨迹快照 | 持音截取两帧，记录 XYZ；Envelope 到达保持点后再等数秒并多次截图/缩放；确认停止音频处理时也检查 | 演化时读数和轨迹会更新；保持或音频处理确实停止后，不因重绘、缩放、等待而制造新运动。自动测试另将 UI 属性与引擎 XYZ 快照逐轴比较 |
| C08 撤销与重开 | 从已绘制 Custom 切 Lorenz、再切 Rossler，逐步 Undo/Redo；另存 `.anyvoc`，关实例重开并加载；DAW 再做 D05 | 每次算法选择一次撤销，隐藏的旧 Shape/Kind/Custom 点不丢失；加载恢复算法、速度、模式、路由及保存值。运行中的混沌积分位置不是音色存档，不要求加载后接续同一瞬间 |

出现轨迹冻结时，先确认是 Envelope 已完成、音频停止，还是持续处理的 Free/Trigger 意外冻结；将原因和实际 XYZ 一并写入记录。不能只凭两张图片“看起来不同”认定独立 ODE 数值验证通过。

## 6. DAW 验收矩阵

| 宿主 / 平台 | 当前状态 | 下一步 |
|---|---|---|
| FL Studio，Windows x64 | 未完成扫描/加载/工程重开；早期用户目录扫描未发现插件 | 安装完整 bundle 到宿主支持的 VST3 路径，重新扫描，执行 D01–D09 |
| REAPER，Windows x64 | 未验证 | 配置 VST3 扫描路径，扫描后执行 D01–D09 |
| Ableton Live，Windows x64 | 未验证 | 启用 VST3 插件扫描，执行 D01–D09 |
| Cubase / Studio One / Bitwig，Windows x64 | 未验证 | 各宿主分别记录准确版本并执行 D01–D09，不能相互代替 |
| Logic / macOS | 当前不支持 | 未提供 macOS/AU 产物；不适用 Windows VST3 测试 |
| Pro Tools / AAX | 当前不支持 | 未提供 AAX 产物 |

安装时复制**整个** `Anyvoc.vst3` 文件夹，保留 `Contents/x86_64-win`。FL Studio 的具体菜单因版本而异，可按 [用户指南的安装步骤](USER_GUIDE.md#在-fl-studio-里使用)。系统级目录可能需用户确认管理员权限。记录实际扫描路径，不把目录存在当成宿主已经识别。

| ID | 操作 | 通过标准 |
|---|---|---|
| D01 扫描 | 清楚记录安装路径、扫描结果、插件标识/版本 | 被识别为立体声乐器；无黑名单、超时或扫描崩溃 |
| D02 发声 | 新工程插入实例；钢琴卷帘写音符与和弦，播放/停止 | 能听到且有输出；无卡音，编辑器可反复开关 |
| D03 节拍 | Tempo 模式下改 BPM，暂停/启动/循环/跳转播放头 | Follow Swing 和 LFO 模式符合约定；Free 同步位置与 Trigger/Envelope 的逐音触发区别可确认；无异常重触发 |
| D04 自动化 | 录制/绘制 Cutoff、Macro base、Phase、Rate Mode、`lfoNChaos`、LFO Point，以及 `modNMacroEnabled/Target` 自动化；编辑时触发宿主写入，隐藏/显示 UI | 声音和显示跟随；0.19 全部 1256 参数映射保持；宏有效值不写回 base 自动化，宿主写入不会被过时 UI/文件回复覆盖 |
| D05 工程状态 | 使用导入素材、Custom LFO、包络和路由；保存工程，完全关闭宿主，重新打开 | 音色名称、参数、嵌入素材、自动化及声音恢复；原素材路径失效后仍可恢复已嵌入内容 |
| D06 多实例 | 至少两个不同音色，复制实例，独立修改/Undo | 实例不串音色或历史；一个实例关闭不影响另一个 |
| D07 渲染 | 同一 MIDI 工程实时与离线导出，记录尾音、随机参数设置和增益 | 无静音/漏音/截断异常；关闭随机性并设置确定触发时再做严格波形比较，有随机性不强求逐字节相同 |
| D08 配置 | 44.1/48/96 kHz 与 64/128/256/512 样本中设备支持的组合，开关旁通/换预设 | 无崩溃/非有限值/卡音；不足以实时运行的组合记实际掉音与负载，不能当通过 |
| D09 MIDI/界面 | 力度、弯音、CC1、延音、缩放、键盘焦点、关闭重开 UI | MIDI 功能与焦点可用，宿主快捷键和插件快捷键行为明确；记录冲突 |

每个宿主独立填写结果。缺工具、无许可证、无硬件或未执行记为“未测”，不要写“预计兼容”。

## 7. 性能与发布门槛

**CPU 必须测量，不能设一个未经测量的“低于 10% 就通过”。**记录 CPU 型号/核心数、电源模式、操作系统、音频设备/驱动、采样率、缓冲、宿主版本、实例数、复音、Unison、颗粒密度、Warp、调制/效果配置及 UI 是否打开。用固定 MIDI 和同一音色分别测单音、16 复音、三振荡器/高 Unison、颗粒、32 路调制、Audio Rate/相位反馈等代表性负载。

建议预热后每项持续演奏至少 60 秒、重复三次，报告平均值、峰值、掉音/underrun 次数和测量工具。宿主 DSP 百分比与任务管理器 CPU 百分比要分开记录。音频回调时间若有测量，报告最坏块；块期限为 `缓冲样本数 / 采样率`，例如 48 kHz、256 样本约 5.33 ms。平均离线渲染时间不能证明所有音频块都按时完成。

上一轮 0.20.3 与真实旧 0.20.2 探针均报告输出设备无法打开；用户确认其他程序独占声卡，未释放重测。0.20.4 本轮不重试设备，也没有新的有效回调测量；待释放后另行执行六负载各三轮，不能将启动失败 JSON 记为性能样本。

开发源码中的 [AnyvocRealtimeProbe](REALTIME_PROFILING.md)可在真实 WASAPI 共享回调中静音测量六种固定负载，并输出完整参数及逐块 CSV；默认不构建。独立 Python 分析器重算分位、峰值、完整性和超预算块数。仅输出 WASAPI 的原生 xrun 返回 -1，必须记为不支持；manager 耗时估计和入口间隔不能代替驱动掉音计数。这些额外工具不增加六套 CTest 的内部组数，也不补成 UI／DAW／真人听音验收。

缓存专项的 27 例独立声音比较、两侧源码／EXE 身份、矩阵／宏离线基准复现见[缓存合同](MODULATION_CACHE.md)。历史最终 0.20.3 数据须与修改前基线区分，并保留所有变慢场景。

Chaos 的可复现离线基准入口如下。它不属于当前 81 组 EngineTests，退出 0 只说明基准完成且测试音频未意外静音，没有内置“实时性能通过”阈值。[0.17 基准记录](benchmark-chaos-0.17.txt)仅对应当时产物，不能作为本轮新测量。

```powershell
$engineTests = Join-Path $repoRoot 'build/AnyvocEngineTests_artefacts/Release/AnyvocEngineTests.exe'
& $engineTests --benchmark-chaos 2>&1 |
    Tee-Object -FilePath (Join-Path $runDir 'benchmark-chaos.txt')
if ($LASTEXITCODE -ne 0) { throw 'Chaos benchmark failed to complete' }
```

基准固定 Release、48 kHz、256 样本、16 个错开发声的持续声部、10 个 LFO、一个波表振荡器、Unison 1、滤波/效果关闭。八种场景包括 Sine/Lorenz/Rossler 的 10 Hz Trigger、Sine 1000 Hz Trigger、Lorenz 1000 Hz Free、两种 Chaos 1000 Hz Trigger，以及无任何路由的 Rossler 1000 Hz Trigger。最后一项仍计算 160 个声部/LFO 状态，用于暴露“没有路由也有成本”的情况。每项预热后计算 2 秒音频、三轮轮换顺序，输出每轮耗时和中位数 `wall/audio`。

宏目标另有独立离线入口，同样不计入 81 组，也不以退出码 0 宣称实时负载已通过：

```powershell
& $engineTests --benchmark-macros 2>&1 |
    Tee-Object -FilePath (Join-Path $runDir 'benchmark-macros.txt')
if ($LASTEXITCODE -ne 0) { throw 'Macro benchmark failed to complete' }
```

宏基准使用 48 kHz、256 样本、16 个不同力度且错开发声的持续声部、32 行路由、单波表振荡器、Unison 1、关闭效果。四项分别为旧宏源路由、带主/AUX 曲线的宏反馈及 Phase 反馈、997 Hz LFO→宏→Pitch/Pan、997 Hz LFO→宏→双滤波；仅最后一项开启双滤波。每次计算 2 秒音频，共三轮轮换顺序，计时包含每块 `setSettings()`，不含构造与预热。保留每轮数值、中位数及 CHECKSUM；它不覆盖 UI/宿主调度、设备回调期限，也不证明并发路由编辑原子一致。

**记录标准：**保留全部场景、CHECKSUM、硬件与当时后台负载；比较同机同配置数据，不删掉最慢场景。`wall/audio < 1` 只代表整段离线吞吐快于音频时长，不能证明最坏回调准时、UI 开启时无掉音、16 声部以外负载可用，或某个 DAW 的 DSP 百分比。实际实时测试仍按上述至少 60 秒、三次和掉音计数执行。

发布前应预先声明目标硬件和可支持的工程负载，在该条件下验证无掉音、无持续爆音和无超时；若只有平均离线数据，只能发布该数据与限制，不能声称最坏实时性能已经通过。复杂音色混叠和音质仍需单独听音/频谱评价。

| 门槛 | 必须保留的证据 | 阻止相应发布声明的情况 |
|---|---|---|
| 版本一致 | 源码提交、构建日志、两个二进制 FileVersion 与 SHA-256 | 版本不符、混用旧模块、未构建的功能混入文档 |
| 回归 | 六套测试零失败（Engine／Processor／Wavetable／SFZ／PresetLibrary／Spectral）、失败后的修复与复测记录 | 未解释失败、删除断言、无依据放宽容差 |
| 参数兼容 | 0.27.0 完整保留前 **1379** 个参数的定义和顺序并在尾部追加 5 个参数（`filterModel`／`filter2Model`，hint 22；`qualityTier`／`renderQualityTier`／`sampleRateInvariance`，hint 23，共 **1384**），28 个调制源与 68 个目标零重排；0.26.0 的前 1375 个与尾部 4 个 schema-21 参数（`mpeEnabled`／`mpeBendRange`／`mpeLowerMembers`／`mpeUpperMembers`，共 **1379**），调制源 25→**28**；0.25.5 的前 1371 个与尾部 4 个 schema-20 参数（`arpMode`／`arpSync`／`arpSwing`／`clipEnabled`，共 **1375**）；0.25.0 的前 1338 个与尾部 33 个 schema-19 参数（8 个 `fxSlotN` 槽位 + `eqLow`／`eqMid`／`eqHigh`／`eqMidFreq` + 5 个 `comp*` + 5 个 `phaser*` + 5 个 `bus*` 路由 + 3 个 `busNLevel` + 3 个 `busNSend`，共 **1371**）；0.24.0 的前 1326 个与尾部 12 个 schema-18 参数（`oscNSpectral`／`SpectralSpeed`／`SpectralFormant`／`SpectralTilt`，共 1338）；0.23.5 的前 1323 个与尾部 3 个 schema-17 参数（`oscNMultisample`，共 1326）；其上各版同样零重排；`oscNMode` 全程仍为三项；旧 33 点仍为 **0.01** 步长 | 以工具精度为由改宿主范围、重排/重用 ID、给 `oscNMode` 加第四项改变旧归一化映射，或改变旧映射 |
| 状态兼容 | schema22 必需全部参数（尾部 2 个滤波模型与 3 个质量参数按默认补齐，即 SVF + Normal + 开关关，旧声音不变）；schema18 必需全部参数（尾部 12 个频谱参数按默认补齐，`oscNSpectral` 落 false 故第五态不会自己亮起）；schema17 必需全部参数（尾部 3 个多采样开关按默认补齐）；schema16 缺少它们时补 false；schema15 缺少 3 个 HQ 开关按默认补齐；schema14 缺少 64 个扩展参数时补 false/0；schema1–13 缺少宏目标尾参数时补 false/0；未来 schema24 和损坏/重复/缺失当前字段、坏 `<SAMPLEMAP>`（索引越界／键区反向／坏 loop 文本／坏 base64）、坏 `<SPECTRAL>`（缺音频／帧数越界／采样率越界／重复标记）原子拒绝；`.anyvoc`/工程保留整条 21 字段路由、素材、`<SAMPLEMAP>` 的嵌入 WAV、`<ZONE ampeg>` 逐区域包络与声音 | 损坏状态部分覆盖声音、旧内嵌素材丢失，或把 `.anycurve` 混同完整音色 |
| 工厂与默认声音 | 0.19 的 28 个工厂预设及序号不变；本轮四个 demo 需与冻结 **0.20.3 Windows 候选 ZIP** 的原始成员逐字节比较；可另用真实旧 EXE 新渲染 Legacy，保留各自来源及结果 | 静音、重排旧预设、用当前 WAV 假作旧基线或无说明更新基线 |
| ARP 所有权 | 七组独立手写 MIDI 音频参考、旧逻辑失败及修复后全套证据；跨通道踏板、重复键、局部控制器和时序／生命周期均符合[合同](ARPEGGIATOR.md) | 通道串扰、提前松键、Gate 被踏板吞掉、清错通道、取消后幽灵音或只用两个相同错误实现互相对比 |
| 宏目标与有效值 | 保留全部八宏独立声音参考、主/AUX 一致快照、生命周期、reset pending、路由与回调回归；原生与性能结果分开 | 用 UI 本地计算代替实际快照、EV 写回 base/历史、旧声部泄漏 |
| 路由发布／复制 | 19 字段默认空槽、Off/None/旁通草稿、满表、单步 Undo、来源／目的冲突、隐藏／销毁 UI；真实音频在复制／移动／批量删除／嵌套恢复的通知中运行 | 覆盖草稿、COPY 去重、半次组合编辑被音频采用、取消后继续覆盖宿主，或把仅操作结束后的 render 当并发证明 |
| PLAY | 默认进入、跨页参数与历史、Filter A 旁通、BPM 时间只读、调制投放留页、最小窗口和琴键 | 新建另一套声音状态、隐藏控件迟到写入、非目标错误接线或阻断完整页入口 |
| 曲线工具与资产 | 七组独立模型测试、六组真实控件集成测试；原生专项结果另记；Custom 替换语义、量化、一次 Undo、严格 ≤16 KiB XML 和失败保护 | 身份操作意外改声音、导入未选 Custom、迟到写入、未选点/其他 LFO 被改、解析失败部分覆盖、只用平台模拟宣称原生通过 |
| 频谱声源 | 13 组参考信号用例（纯正弦 1:1 同幅同相、双音、脉冲串谱平坦与变调后整族移动、扫频跟随扫描头、变调与变速独立、共振峰移动不改基频、倾斜改亮度、静音与超短拒绝、16 复音有界、坏几何拒绝）；零额外块延迟由 `SpectralVoice::latencySamples == 0` 与第 0 样本对齐双向锁定；真实声卡 60 秒采集入档 | 用「变调后单分音电平不变」作断言（相位声码器固有性质，不成立）；用假动画冒充频谱图；在音频线程做分析或分配；把 Unison 推高当作频谱加厚 |\n| 新版扩展 | 新参数只能追加；新 schema 明确旧版本缺省值及未来版本拒绝规则 | 用加 choice 项目的方式悄然改变旧宿主自动化映射；未经实现/测试即改 schema |
| 模块规范 | 最终模块 pluginval strictness5 SUCCESS | 只检验较早二进制，或日志空白/失败/超时 |
| 音频/UI | 演示检查、最小尺寸、真实独立版操作；DAW范围另记 | 用截图替代交互，用电平替代听音，用 pluginval 替代 DAW |
| 发布包 | ZIP CRC、无重复/越界路径、精确文件集合、逐文件字节匹配、许可证、版本/hash、必需演示 | 漏文件、旧二进制、新源码混入旧版、损坏压缩包 |

构建、演示和文档冻结后再生成 0.20.4 候选快照，并披露当前原生／设备受阻状态。候选包完整性校验 PASS；以下为恢复工作时可使用的复现流程。冻结的 0.20.3 候选不重打或覆盖：

```powershell
# 使用第 3 节已经渲染并审核的本轮文件；这里只更新 dist 根级暂存名。
New-Item -ItemType Directory -Force -Path (Join-Path $repoRoot 'dist') | Out-Null
Copy-Item -LiteralPath (Join-Path $runDir 'Anyvoc-v0.20.4-Legacy.wav') -Destination (Join-Path $repoRoot 'dist/Anyvoc-Demo.wav') -Force
Copy-Item -LiteralPath (Join-Path $runDir 'Anyvoc-v0.20.4-Motion.wav') -Destination (Join-Path $repoRoot 'dist/Anyvoc-v0.16-Lfo-Motion-Demo.wav') -Force
Copy-Item -LiteralPath (Join-Path $runDir 'Anyvoc-v0.20.4-Chaos.wav') -Destination (Join-Path $repoRoot 'dist/Anyvoc-v0.17-Chaos-Demo.wav') -Force
Copy-Item -LiteralPath (Join-Path $runDir 'Anyvoc-v0.20.4-Macro.wav') -Destination (Join-Path $repoRoot 'dist/Anyvoc-v0.19-Macro-Demo.wav') -Force
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/package.ps1
if ($LASTEXITCODE -ne 0) { throw 'Windows packaging failed' }
python ./scripts/package-source.py
if ($LASTEXITCODE -ne 0) { throw 'Source packaging failed' }
python ./scripts/verify-release.py
if ($LASTEXITCODE -ne 0) { throw 'Release package verification failed' }
```

Windows 打包脚本会检查二进制版本。0.20.4 必须包含 `Anyvoc-v0.16-Lfo-Motion-Demo.wav`、`Anyvoc-v0.17-Chaos-Demo.wav`、`Anyvoc-v0.19-Macro-Demo.wav` 三份演示；旧名字只是资产约定，内容必须来自当前正式 0.20.4 重渲染。不能用空文件满足要求，不得打包 instrumented EXE。同版本打包会覆盖同名产物，重试前先保全已有证据；**冻结的 0.20.3 候选、0.20.2 及更早目录／ZIP／报告不覆盖**。候选包完整性校验 PASS；包通过也不能代替原生和实时测量。

[发布包校验脚本](../scripts/verify-release.py) 从 CMake 读取版本，核对两个 ZIP 的 CRC、Windows 安全且唯一的路径、精确文件集合与每个文件的原始字节；同时核对解压目录、两个产物与构建目录的四个 FileVersion、二进制哈希及三个必需演示的完整 20 秒/48 kHz/24-bit/双声道 PCM。源码包必须包含 `.gitattributes`、`.gitmodules`、`.github/`、Chaos 模型、`LfoCurveDocument.h/.cpp` 及固定 JUCE 源码/许可。脚本不替代 CTest、pluginval、听音或性能测试；未知将来版本不会自动获得某个新功能已验收的结论。

**包校验通过标准：**脚本退出 0，包外 `dist/Anyvoc-0.20.4-PackageVerification.json` 的 CRC、安全唯一路径、精确集合、逐文件匹配全部通过，正式二进制版本一致，三个必需 demo 有完整格式及哈希记录。本轮已达到此标准；候选入口为 `dist/Anyvoc-0.20.4-Windows/Anyvoc.exe`，使用 ZIP 须完整解压。最终结果以包外报告为准，未宣布整体验收通过。最终 ZIP 哈希只存包外报告，避免包内自引用。`python scripts/verify-release.py --self-test-paths` 只验证路径逻辑，不是包验收。

文档修改后重新打包会改变 ZIP 哈希；重新核对对应文件及包报告。若没有改变声音/生产代码，不需要为了文档重跑所有 DSP，但不得继续引用旧包哈希作为新包的校验值。

## 8. 验收与缺陷记录模板

复制到单独的验收记录，每次执行保留独立文件；敏感目录/用户名可在公开副本中脱敏，原始记录另存。

```text
日期/时区：
测试人员：
Anyvoc 版本 / Git commit / 工作区是否干净：
Standalone / VST3 文件版本、SHA-256：
Windows / CPU / 内存 / 电源模式 / DPI：
宿主与准确版本（独立版填 Standalone）：
声卡、驱动、采样率、缓冲、MIDI 设备：
音色/素材/MIDI 工程及其 hash：

检查 ID / 套件名：
状态：PASS / FAIL / 未测 / 不适用
完整命令或逐步操作：
预期结果：
实际结果（数值、可听现象、UI行为）：
退出码 / 失败组名 / pluginval seed：
日志、截图、WAV、工程文件位置：
可复现次数 / 总尝试次数：
性能数据与测量工具：
问题链接、影响范围、是否阻止发布：
修复 commit：
复测版本、步骤、结果、证据（保留首次失败记录）：
恢复用户设置/测试文件清理情况：
```

报错时优先给最小工程、最少音符和最短操作序列；保留崩溃日志与原始文件。对偶发错误记录触发频率，不通过反复重跑直到一次成功来宣称已经修复。
