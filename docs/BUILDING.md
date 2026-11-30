# 构建、仓库结构与贡献

适用版本：**Anyvoc 0.24.0，Windows x64**。本版为每个振荡器加入第五个声源状态 **Spectral**（导入最长 20 秒的音频，离线 STFT 分析后用相位声码器重合成：变速不改音高、变调不改时长、零额外块延迟），并把 `ampeg_*` 做成逐区域生效。宿主参数由 1,326 增至 **1,338**、状态 schema 升至 **18**，前 1,326 个参数与 28 个工厂音色保持冻结，`oscNMode` 仍是三项。算法与已知限制见 [频谱声源](SPECTRAL.md)，验证见 [0.24.0 记录](VALIDATION-0.24.0.md)。

[真实隔离诊断](MIDI_ALLOCATION_PROFILING.md) before／after 已通过：五个有界 fixture 私有 HeapBlock 调用 43→0、请求字节 4,096→0，12 个原始音频文件及 fixture manifest 逐字节一致。两侧诊断 CMake 都是 0.20.3，不能充当正式 0.20.4 的构建或发布验收。0.24.0 的正式无插桩 Release、完整 **269 组**（含新增 Spectral 13 组与 `ampeg` 逐区域 1 组）、pluginval strictness 5（seed `0x1cb5a5`）、四演示与 27 份缓存回归字节对比、**95 张**界面预览均已通过；本版另有真实声卡 60 秒频谱回调采集（11,250 次回调、`process` p99 3.0434 ms／预算 5.333 ms，见[实机记录](REALTIME-0.24.0.md)），多采样规模沿用 0.23.5 的离线实测（--multisample-scale：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718），权威包校验结果为包外 `dist/Anyvoc-0.24.0-PackageVerification.json`，云端 CI 已在 `38204c43` 重新登记（269 组 + 20／12／7／27 项自检，见 [GITHUB-CI-0.24.0.md](GITHUB-CI-0.24.0.md)），详见[0.24.0 记录](VALIDATION-0.24.0.md)。

0.21.0 与更早版本的正式回调结论保留在各自记录中：0.21.0 在 `48 kHz / 256` 下 202,500 块共 15 次超预算（`matrix` 场景），详见 [0.21.0 实时记录](REALTIME-0.21.0.md)。上一版 [0.20.3 候选](VALIDATION-0.20.3.md)及 [a956 CI](GITHUB-CI-0.20.3.md)、已交付 0.20.2 与更早 ZIP 保持冻结；旧 EXE、WAV 和发行 ZIP 不随 Git 克隆提供。测试标准见 [TESTING.md](TESTING.md)。

## 1. 准备开发环境

0.20.2 冻结后加入的开发工具提供默认关闭的真实设备回调探针。构建、静音测量和独立复算见[性能测量指南](REALTIME_PROFILING.md)；该工具不在原 0.20.2 ZIP 中，也不作为第五套自动回归或 DAW 通过证明。

- Git，且可以访问 GitHub。
- Visual Studio 2022 或 Build Tools 2022，安装“使用 C++ 的桌面开发”、MSVC v143 和 Windows SDK。
- CMake 3.22 或更新版本，加入 PATH。已验证本机组合是 CMake 4.4.4、MSVC 19.44、Windows SDK 10.0.26100.0；其他组合需自行构建测试。
- PowerShell。Python 3 用于源码打包、WAV 分析和发行包校验；这些脚本仅使用 Python 标准库，校验 PE 文件版本时还会调用 Windows PowerShell。

不需要安装 Serum。JUCE 作为 Git 子模块固定到 8.0.12 的 `29396c22c93392d6738e021b83196283d6e4d850`，不要自行切换到最新分支后声称结果等同于本版。

```powershell
git clone --branch main --recurse-submodules https://github.com/Bad0RANG3/Anyvoc.git
cd Anyvoc
git submodule status
# 确认源码版本，避免误用本地旧提交或未来版本。
if (!(Select-String -LiteralPath CMakeLists.txt -Pattern '^project\(Anyvoc VERSION 0\.20\.4 ' -Quiet)) {
    throw 'Check out the intended 0.20.4 commit before building.'
}
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1
```

上面从 `main` 获取源码，分支会随提交变化；请检出实际包含 0.20.4 修复的提交，再保留版本检查；未推送的工作不会随克隆出现。失败时核对提交，不要只改版本号。[旧 a956 CI](GITHUB-CI-0.20.3.md)不覆盖本轮修改。用 `git rev-parse HEAD` 与未提交差异记录实际输入，验收及打包始终使用同一份源码。

如果已经克隆但忘记子模块，运行 `git submodule update --init --recursive`。切换提交后也应重新同步子模块。完整对应源码 ZIP 已包含 JUCE 文件，不需要 Git 元数据；GitHub 自动生成的普通源码 ZIP **不包含子模块内容**，新手优先用上述克隆命令。

脚本依次配置、构建和测试，任何步骤失败都会停止。下面列出等价的显式命令，并额外确认诊断选项关闭：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

若内存不足，可将 `--parallel 4` 改成 `--parallel 2`，无需改源码或测试。找不到 VS/SDK 时应补装工具链；不能通过关闭测试来认定构建完成。

## 2. 运行产物

| 内容 | 仓库内相对路径 |
| --- | --- |
| 独立程序 | `build/Anyvoc_artefacts/Release/Standalone/Anyvoc.exe` |
| 完整 VST3 插件目录 | `build/Anyvoc_artefacts/Release/VST3/Anyvoc.vst3` |
| VST3 二进制模块 | `build/Anyvoc_artefacts/Release/VST3/Anyvoc.vst3/Contents/x86_64-win/Anyvoc.vst3` |
| Processor 测试和离线渲染工具 | `build/AnyvocProcessorTests_artefacts/Release/AnyvocProcessorTests.exe` |
| 测试详细日志 | `build/Testing/Temporary/LastTest.log` |

独立版可直接双击，不需要管理员权限。第一次启动使用 Options / Audio settings 选择本机输出设备，再按底部琴键。需要 VST3 时复制**整个目录**；安装和 FL Studio 扫描说明见[使用手册](USER_GUIDE.md)。目前用户选择先用独立版，不能把此选择记录成 FL Studio 测试通过。

## 3. 生成试听、预览与发布包

下面是复现 0.20.4 音频、预览及打包的流程。重新构建时仍需先完成该份源码的完整测试，每个命令退出后核对退出码；失败时保留报告，不能以已有版本的发布结果代替当前输入的验证。

### 3.1 生成当前版本的音频与预览

```powershell
$ErrorActionPreference = 'Stop'
$renderDir = Join-Path (Get-Location) ('build/acceptance/0.20.4-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $renderDir | Out-Null
$processorTests = Resolve-Path build/AnyvocProcessorTests_artefacts/Release/AnyvocProcessorTests.exe
Get-FileHash -LiteralPath $processorTests -Algorithm SHA256 |
    Format-List | Out-File -Encoding utf8 (Join-Path $renderDir 'current-renderer-sha256.txt')
& $processorTests --demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Legacy.wav')
if ($LASTEXITCODE -ne 0) { throw 'Legacy demo render failed' }
& $processorTests --lfo-motion-demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Motion.wav')
if ($LASTEXITCODE -ne 0) { throw 'LFO motion demo render failed' }
& $processorTests --chaos-demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Chaos.wav')
if ($LASTEXITCODE -ne 0) { throw 'Chaos demo render failed' }
& $processorTests --macro-demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Macro.wav')
if ($LASTEXITCODE -ne 0) { throw 'Macro demo render failed' }
& $processorTests --preview (Join-Path $renderDir 'images')
if ($LASTEXITCODE -ne 0) { throw 'Preview render failed' }
```

本次输入应来自当前 **0.20.4** 测试程序，并用明确的版本文件名保存。`--demo` 为原有 15 秒示例；Motion、Chaos、Macro 各为 **20 秒、48 kHz、24-bit、双声道 PCM**。Chaos 前 10 秒为 Lorenz、后 10 秒为 Rossler，两段使用相同音符、速度和增益。本轮四份正式重渲染、与冻结 0.20.3 ZIP 的字节对比及宏独立分析已通过，实际结论见[本版记录](VALIDATION-0.20.4.md)。不能复用旧 WAV 冒充本轮渲染。

`--macro-demo` 基于 Prism Handle，四段各 5 秒，使用相同 C4 音符、基础声源与固定增益：

| 时间 | 接线 |
| --- | --- |
| 0–5 秒 | Macro 1 基础值 0.4，通过三条出路控制截止、波表位置和 Warp |
| 5–10 秒 | 添加 LFO 1 → Macro 1，Trigger Triangle、0.4 Hz、Unipolar、Amount 0.4 |
| 10–15 秒 | 继续添加 LFO 2 → Pan，1.2 Hz、Amount 0.65，AUX 为有效 Macro 1 |
| 15–20 秒 | 追加 Macro 1 → Macro 8（base 0.1、Amount 0.5）及 Macro 8 → Macro 1（0.2），Pan AUX 改为 Macro 8 |

只有前两段是单条入路差异；后两段为明确列出的组合接线变化。不要将分段差异描述为每次只改一个参数，也不要据此推断主观音质或 Serum 等价。

0.20 历史[生成 92 张预览](preview-0.20-initial.txt)，实际查看六张：`Play.png`、`Play-small.png`、`Synth.png`、`Matrix-detail-small.png`、`Matrix-expanded-small.png`、`Matrix-last-page-small.png`，未观察到裁切；其余 86 张没有声称逐张人工检查。0.20.4 预期仍生成 92 张，须单独核对实际输出，再检查 PLAY、矩阵 COPY／详情、两个宏组、Curve Tools、Chaos 和各 Lab 的正常／最小尺寸；记录具体文件名，截图不替代交互测试。

### 3.2 从冻结 0.20.3 包取得参照并分析

本轮固定演示的旧参照采用已校验并冻结的候选包 `Anyvoc-0.20.3-Windows-x64.zip`。先核对 ZIP 与原包外报告的 SHA，再只读提取四个已知成员到本次验收目录；这是冻结包原文件，不是本轮旧程序新渲染。首次克隆不带旧 ZIP／报告，缺少可追溯参照时将本项记为未测。

```powershell
$baselineZip = 'dist/Anyvoc-0.20.3-Windows-x64.zip'
$baselineReport = 'dist/Anyvoc-0.20.3-PackageVerification.json'
if (!(Test-Path -LiteralPath $baselineZip) -or !(Test-Path -LiteralPath $baselineReport)) {
    throw 'Supply the frozen 0.20.3 Windows ZIP and its original verification report.'
}
$baselineMetadata = Get-Content -LiteralPath $baselineReport -Raw | ConvertFrom-Json
$expectedZip = @($baselineMetadata.archives | Where-Object {
    (Split-Path -Leaf $_.path) -eq 'Anyvoc-0.20.3-Windows-x64.zip'
})
$zipHash = (Get-FileHash -LiteralPath $baselineZip -Algorithm SHA256).Hash
if ($expectedZip.Count -ne 1 -or $zipHash -ne $expectedZip[0].sha256) {
    throw 'Frozen baseline ZIP does not match its original report.'
}
$zipHash | Set-Content (Join-Path $renderDir 'baseline-0.20.3-zip-sha256.txt')
$referenceDir = Join-Path $renderDir 'reference-0.20.3'
New-Item -ItemType Directory -Force -Path $referenceDir | Out-Null
$demoPairs = [ordered]@{
    'Anyvoc-Demo.wav' = 'Anyvoc-v0.20.4-Legacy.wav'
    'Anyvoc-v0.16-Lfo-Motion-Demo.wav' = 'Anyvoc-v0.20.4-Motion.wav'
    'Anyvoc-v0.17-Chaos-Demo.wav' = 'Anyvoc-v0.20.4-Chaos.wav'
    'Anyvoc-v0.19-Macro-Demo.wav' = 'Anyvoc-v0.20.4-Macro.wav'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$baselineArchive = [System.IO.Compression.ZipFile]::OpenRead((Resolve-Path $baselineZip).Path)
try {
    foreach ($name in $demoPairs.Keys) {
        $member = $baselineArchive.GetEntry($name)
        if ($null -eq $member) { throw ('Missing frozen demo: ' + $name) }
        [System.IO.Compression.ZipFileExtensions]::ExtractToFile($member, (Join-Path $referenceDir $name), $true)
    }
} finally { $baselineArchive.Dispose() }
foreach ($pair in $demoPairs.GetEnumerator()) {
    python -c "from pathlib import Path; import sys; assert Path(sys.argv[1]).read_bytes() == Path(sys.argv[2]).read_bytes(), 'Audio bytes differ'; print('PASS', sys.argv[2])" (Join-Path $referenceDir $pair.Key) (Join-Path $renderDir $pair.Value)
    if ($LASTEXITCODE -ne 0) { throw 'Frozen 0.20.3 demo comparison failed; retain both files' }
}
python scripts/analyze-macro-demo.py `
    --version 0.20.4 --baseline-version 0.20.3 `
    --demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Macro.wav') `
    --legacy-before (Join-Path $referenceDir 'Anyvoc-Demo.wav') `
    --legacy-after (Join-Path $renderDir 'Anyvoc-v0.20.4-Legacy.wav') `
    --output (Join-Path $renderDir 'audio-analysis-0.20.4.json')
if ($LASTEXITCODE -ne 0) { throw 'Macro audio or legacy comparison failed; retain the report' }
```

`analyze-macro-demo.py` 只使用 Python 标准库，复用通用 PCM 数值辅助函数，不调用合成器生成或修正音频。必须显式传入 `--version 0.20.4 --baseline-version 0.20.3`；标签本身不证明来源，仍须保留当前渲染器与冻结 ZIP 的哈希及来源。四文件逐字节对比与宏分段数值分析是不同检查，不能互相替代。

可另运行 Chaos 独立分析，避免沿用脚本的历史默认版本：

```powershell
python scripts/analyze-chaos-demo.py `
    --version 0.20.4 `
    --demo (Join-Path $renderDir 'Anyvoc-v0.20.4-Chaos.wav') `
    --legacy-before (Join-Path $referenceDir 'Anyvoc-Demo.wav') `
    --legacy-after (Join-Path $renderDir 'Anyvoc-v0.20.4-Legacy.wav') `
    --output (Join-Path $renderDir 'chaos-audio-analysis-0.20.4.json')
if ($LASTEXITCODE -ne 0) { throw 'Chaos audio or legacy comparison failed; retain the report' }
```

比较不一致时保留报告并解释差异，不能更新旧包掩盖失败。整数 PCM 不含 NaN/Inf，不能证明编码前浮点缓冲有限；没有满幅样本也不证明上游从未限幅。听音和实时负载另行验证。

缓存专项另有在未修改生产源码上构建的真实旧 EngineTests，与最终版使用同一冻结 exporter；它不是 Processor 演示渲染器。双 checkout 复现、27 例 raw float32 对比与各自身份记录见[缓存合同](MODULATION_CACHE.md)。不要将两种工具改名互用，也不要假设新克隆含本地旧 EXE。

### 3.3 打包并校验最终输入

完整测试、音频和文档冻结后，可生成明确标为候选的包；必须同时披露尚未通过的原生／设备项，不能将包校验当整体验收。将本次审阅过的音频放入 `dist` 根级暂存位置。打包脚本沿用 Motion 0.16、Chaos 0.17、Macro 0.19 的资产名称；下列映射明确把 **0.20.4 新渲染**复制到这些包内名字，不改变渲染来源，也不写入冻结的 0.20.3 候选或 0.20.2 及更早发行目录／ZIP：

```powershell
New-Item -ItemType Directory -Force -Path dist | Out-Null
$releaseAudio = [ordered]@{
    'Anyvoc-v0.20.4-Legacy.wav' = 'Anyvoc-Demo.wav'
    'Anyvoc-v0.20.4-Motion.wav' = 'Anyvoc-v0.16-Lfo-Motion-Demo.wav'
    'Anyvoc-v0.20.4-Chaos.wav' = 'Anyvoc-v0.17-Chaos-Demo.wav'
    'Anyvoc-v0.20.4-Macro.wav' = 'Anyvoc-v0.19-Macro-Demo.wav'
}
foreach ($entry in $releaseAudio.GetEnumerator()) {
    Copy-Item -LiteralPath (Join-Path $renderDir $entry.Key) -Destination (Join-Path 'dist' $entry.Value) -Force
}
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/package.ps1
if ($LASTEXITCODE -ne 0) { throw 'Windows package failed' }
python scripts/package-source.py
if ($LASTEXITCODE -ne 0) { throw 'Source package failed' }
python scripts/verify-release.py
if ($LASTEXITCODE -ne 0) { throw 'Release verification failed' }
```

按顺序等待 Windows 包、源码包、校验各自完成，不能让校验与仍在写 ZIP 的打包并行运行。`package.ps1` 读取 CMake 版本，并要求 EXE／VST3 文件版本一致；0.20.4 必须提供 Motion、Chaos、Macro **三份**完整 20 秒试听。更早示例只在已有时复制，首次克隆不要求找回全部历史 WAV。

0.20.4 Windows／完整源码候选包已生成并通过完整性校验，候选独立版入口为 `dist/Anyvoc-0.20.4-Windows/Anyvoc.exe`，使用 ZIP 时须完整解压。以下为本机产物路径，最终结果与 ZIP 哈希以包外报告为准。包由正式、未插桩 0.20.4 EXE／VST3 生成，诊断 EXE 不进入发行包；不据此宣布原生／实时整体验收通过：

- `dist/Anyvoc-0.20.4-Windows/`
- `dist/Anyvoc-0.20.4-Windows-x64.zip`
- `dist/Anyvoc-0.20.4-Source.zip`
- 外部权威校验报告 `dist/Anyvoc-0.20.4-PackageVerification.json`

源码 ZIP 包含固定 JUCE、许可、配置、`ChaosLfoModel.h`、`LfoCurveDocument.h/.cpp`、宏路由／引擎／测试及公开分析脚本，不含 Git 元数据或构建缓存。`verify-release.py` 核对 ZIP CRC、安全且不重复的路径、精确文件集合、每文件与最终输入的一致性、构建与包内二进制的版本／哈希、必需模型文件和三份试听的 PCM 格式／完整长度。报告放在 ZIP 外避免自引用；`python scripts/verify-release.py --self-test-paths` 只检查路径校验器，不等于校验发行包。

包校验不重新构建或运行 DSP／DAW 测试，也不检查声音是否好听。校验后若改变源码、文档、截图或试听，须重新打包和校验；不能仅凭 ZIP 完整就发布测试未通过的修改。

**同版本打包会覆盖同名 ZIP，并更新同名目录。** 重打同名 0.20.4 产物前先归档，确认没有过期残留文件；冻结的 0.20.3 候选、0.20.2 及更早目录、ZIP 和历史报告不覆盖。本轮只使用独立 0.20.4 路径，历史哈希不能套用到新包。

Git 默认忽略 `build/`、`dist/`、`tools/`。分发二进制时应提供对应源码、许可和校验值，不把大型 EXE／WAV／ZIP 提交到源代码历史。

## 4. 代码在哪里

| 路径 | 职责 |
| --- | --- |
| `Source/SynthEngine.*` | 音频合成、复音、振荡器、滤波、效果、调制与 MIDI 行为 |
| `Source/PluginProcessor.*` | JUCE 插件接口、宿主参数、音色/工程状态、迁移、全局撤销 |
| `Source/PluginEditor.*` | 界面、曲线编辑、拖放、参数交互和运行显示 |
| `Source/EnvelopeModel.h`、`Source/LfoModel.h` | 包络及周期 LFO 的共享数学定义 |
| `Source/ChaosLfoModel.h` | Lorenz / Rossler 状态、积分、演化速度及归一化读数 |
| `Source/LfoCurveDocument.*` | 离线 LFO 网格/选区变换、严格 `.anycurve` 编解码与文件替换 |
| `Source/ModulationRoute.h`、`ModulationView.h` | 调制路由定义和显示计算 |
| `Source/WavetableDocument.*` | 波表文档及编辑/导出 |
| `Source/PresetLibrary.*` | 工厂/用户音色浏览和收藏 |
| `Tests/` | Engine、Processor、Wavetable、PresetLibrary 四套测试 |
| `docs/` | 现状、路线、验收、使用说明与历史原始证据 |
| `scripts/` | 构建、打包、安装，以及 `analyze-macro-demo.py` / `analyze-chaos-demo.py` / `verify-release.py` 可复现校验工具 |
| `third_party/JUCE` | 固定版本的外部依赖（子模块） |

## 5. 修改与提交约定

1. 从明确的提交开始，创建功能分支。一次变更同时描述用户可见行为、状态兼容影响和验证结果。
2. 当前版本宿主参数共 **1,338 个、状态 schema 18**。前 **1,326 个**参数（下标 `0..1325`）的定义、ID、顺序、范围、选项、默认值和版本提示自 0.23.5 起零变动；0.24.0 只在尾部追加 12 个 `VersionHint 18` 参数（`osc1..3Spectral` bool 默认 `false`、`SpectralSpeed` 0–4 默认 1、`SpectralFormant` ±24 半音默认 0、`SpectralTilt` ±1 默认 0）。再往前，0.23.5 在 1,323 之后追加 3 个 `VersionHint 17` 参数（`osc1Multisample`／`osc2Multisample`／`osc3Multisample`，bool，默认 `false`）。再往前，0.23.0 在 1,320 之后追加 3 个 `VersionHint 16` 参数（`oscNHighQuality`），0.22.0 在 1,256 之后追加 64 个 `VersionHint 15` 参数（每条路由的 `modNExtEnabled` 与 `modNExtTarget`），0.19 的前 1,192 个参数仍对应 0.18。**`oscNMode` 保持三项**：第四态 Multisample 由 `oscNMultisample`、第五态 Spectral 由 `oscNSpectral` 开关承载，加 choice 项会改变旧工程的归一化映射。旧 schema 1–17 缺字段补默认；当前 schema 缺字段、重复或非法数据必须原子拒绝（含坏 `<SAMPLEMAP>` 与坏 `<SPECTRAL>`）。历史目标 0–35 不重排，Macro 1–8 为 28–35，LFO Phase 为 18–27，扩展目标 36–67 见[目标合同](MODULATION_TARGETS_V2.md)。曲线工具仍为 33 点、0.01 步长。
3. 工厂预设 **28 个**，0.20.4 不增加、删除或重排 0.20.3 的预设。已修复错误不必恢复错误音频，但必须解释差异并留下可复现前后证据。
4. 音频回调中不要做文件 IO、界面操作、阻塞锁或临时堆分配。新增声音算法应有独立参考、边界测试及资源开销记录。
5. UI 改动需检查正常/最小尺寸、隐藏控件、撤销粒度、宿主自动化回调重入、编辑器关闭后回调安全。曲线 Paste/Load 是整条资产替换，须选 Custom；已 Custom 且参数量化后同值才是无历史的重复导入。Flip/SET/APPLY 身份操作不改形状。测试平台服务只模拟系统剪贴板和原生选择器，真实按钮、事务、codec、磁盘 IO 仍执行；它不代表原生平台交互已验证。详见[专项合同](LFO_CURVE_TOOLS.md)。
6. 提交前运行相关测试；合并/发布前四套全量测试必须通过。新增能力另按验收表检查，不能只报总数。
7. 使用 `git diff --check` 和 `git status` 检查提交范围，不加入用户音频、个人预设、凭据、缓存或运行时设置。子模块升级必须单独说明及重验。
8. PR/提交说明写清楚“改了什么、为什么、怎么测、还没测什么”。未完成工作留在功能分支，主分支保持可构建。

宏实时显示只读引擎的八值一致快照及活动声部标志，基础旋钮和 APVTS 不能被 EV 反写；语义见 [MACRO_TARGETS.md](MACRO_TARGETS.md)。0.20 对明确处理器 helper 的组合路由编辑、Undo／Redo、工厂设置和验证后恢复使用完整图发布；音频每块只尝试一次读取，遇发布中途保留上次完整图。COPY 与按目标 Remove-all 均纳入该范围。它不把整个音色或宿主分开的自动化事件变成原子事务，也不把鼠标按下到松开的连续手势锁成一次音频更新。完整规则、19 字段空槽判定及宿主重入取消语义见 [ROUTE_PUBLICATION.md](ROUTE_PUBLICATION.md)。

## 6. GitHub 自动检查的边界

[Windows workflow](../.github/workflows/windows.yml)检出固定 JUCE，构建 Release、四套 CTest 和可选探针，执行探针 `--help`、分析器、缓存比较器及无设备运行器检查；它不打开声卡，不运行 pluginval、原生演奏或 DAW，也不自动执行新的隔离 MIDI 分配比较。

0.24.0 本地验收已通过（269 组 = 81／149／12／8／6／13，pluginval seed `0x1cb5a5`，95 张预览，真实声卡 60 秒采集）。**本轮云端 CI 未重新登记**；GitHub Actions 的最新证据仍是 0.23.5 的四次运行：[云端 CI](GITHUB-CI-0.23.5.md) 中 `main` = `85edf363`（运行 `46332312413`，251 组 + 20／12／7／27 项工具自检，18 分 41 秒）、归档提交 `68cbd723`（运行 `46334896965`，14 分 45 秒）、打包修复提交 `606b7c6`（运行 `46337469804`，19 分 39 秒）与音频预算修复提交 `b586b81`（运行 `46345075854`，**252 组**，17 分 55 秒）。[0.23.0 的云端 CI](GITHUB-CI-0.23.0.md) 对应 `f4ebac1`（运行 `46310022758`，236 组 79／139／12／6），[0.22.0](GITHUB-CI-0.22.0.md) 对应 `7f6d8da`（运行 `46295228019`，230 组 78／136／10／6）。[更早的 a956 运行](GITHUB-CI-0.20.3.md)的 220 组和工具 20／12／7 项成功只适用于该 head；[更早 63a8192 失败](GITHUB-CI-REALTIME-0.20.2.md)仍保留。诊断比较器的 27 项自检不并入生产组数（0.24.0 为 **269** 组），真实 before／after 的输入、EXE 和原件须另外归档。GitHub 尚未上传二进制 Release 附件。

## 7. 报告问题时提供什么

提供提交 SHA/版本、Windows 版本、独立版或 DAW 名称/版本、采样率/缓冲、从 Init 或指定工厂预设开始的最短步骤、预期和实际结果、对应日志。涉及工程时先使用可公开的最小复现工程；不要上传不属于你的录音、商业音源或密码。

功能需求可引用[路线图](ROADMAP.md)的阶段 ID；测试失败可引用[验收指南](TESTING.md)的用例。未测标为“未测”，有明确失败标为“失败”，不以计划代替证据。
