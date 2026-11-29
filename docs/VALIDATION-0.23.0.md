# Anyvoc 0.23.0 验证报告（Stage 3A：音质与波表编辑升级）

记录日期：2026-11-30。本版本完成 [分阶段开发计划](DEVELOPMENT_PLAN.md) 中的 **Stage 3A（`0.23.0`）**：为每个振荡器加入可选的**高质量插值读**，为波表编辑器加入**公式生成器**与三个新的帧处理工具（相位对齐、谱域低通、帧交叉淡化），把音频导入的错误原因与重采样事实**显式回报**给玩家，并把插值混叠**量化成可复现的数字**。参数从 **1,320 扩到 1,323**、状态 schema 从 **15 升到 16**，而在前 1,320 个宿主参数、四份核心演示与 27 份缓存 fixture 的逐字节浮点音频上**零漂移**。

## 一、核心改动范围

1. **3A-1. 高质量插值（[SynthEngine.cpp](../Source/SynthEngine.cpp)、[SynthEngine.h](../Source/SynthEngine.h)）**：
   - 新增 `cubicBlend`（Catmull-Rom）、`periodicCubic`（表内周期回绕）、`readTableHigh`（帧间仍线性、级内四点）、`readAudioHigh`（端点钳位、不回绕）。
   - `readWarpedTable`、`readCrossWarpedTable`、`readPlayback` 各加 `bool highQuality = false` 尾参并分派；`wavetableOscillator`、`sampleOscillator`、`granularOscillator` 三处读取点全部接线。
   - 开关是逐振荡器的 `OscSettings::highQuality`，默认 `false`。**为假时高质量函数根本不会被调用**，所以 0.19–0.22 的音频逐字节不变，这不是「大概率一致」而是构造上不可能不一致。
2. **3A-2. 参数与状态（[PluginProcessor.cpp](../Source/PluginProcessor.cpp)、[PluginProcessor.h](../Source/PluginProcessor.h)）**：
   - 参数尾部追加 3 个 `AudioParameterBool`：`osc1HighQuality`／`osc2HighQuality`／`osc3HighQuality`，version hint **16**，默认 `false`，label `High quality`。位置严格在 32 个 `modNExtEnabled`／`modNExtTarget` 之后，因此 `0..1319` 的全部参数 ID、顺序、范围、默认值与 version hint 与 0.22.0 完全相同。
   - `createState` 写 `schemaVersion 16`；`restoreState` 接受 `1..16`；`isHighQualityParameter` 让 schema<16 的旧工程在缺这三个参数时按默认值补齐而不是被拒绝。
3. **3A-3. 界面（[PluginEditor.cpp](../Source/PluginEditor.cpp)）**：
   - SYNTH 页每个振荡器波形下方新增 **HQ** 切换按钮（componentID `oscNHighQualityButton`），由 `SoundButtonAttachment` 双向绑定参数。
   - Wavetable Lab 的帧处理按钮由 **4 个扩到 7 个**：`NORMALIZE`／`REMOVE DC`／`INVERT`／`SMOOTH`／`ALIGN PHASE`／`SMOOTH SPECTRUM`／`CROSSFADE`。
   - 新增公式输入框（`wavetableFormula`）、`GENERATE` 按钮（`wavetableFormulaApply`）与语法帮助按钮（`?`）；回车即生成，Esc 释放焦点。
4. **3A-4. 波表文档与公式语言（[WavetableFormula.h](../Source/WavetableFormula.h)、[WavetableFormula.cpp](../Source/WavetableFormula.cpp)、[WavetableDocument.cpp](../Source/WavetableDocument.cpp)）**：
   - 新增 `FormulaExpression`：递归下降、深度上限 32、长度上限 512 字符；变量 `t`，常量 `pi`／`tau`／`e`，运算符 `+ - * / % ^`，19 个函数（`sin cos tan asin acos atan sinh cosh tanh abs sqrt exp log log2 log10 floor ceil round trunc sign fract`、`min max pow`、`clamp`）。除零、幂溢出、越界值、非法语法全部返回原因而不是产生 NaN。
   - 新增 `WavetableDocument::validateFormula`、`generateFromFormula`、`phaseAlign`（把每个 partial 旋转到正弦相位）、`spectralFilter`（保留前 N 次谐波）、`crossfadeFrames`（按比例把一帧混入另一帧）。四者都走既有 `commit()`，因此都能被 TABLE UNDO 撤销。
5. **3A-5. 导入健壮性（[PluginProcessor.cpp](../Source/PluginProcessor.cpp)、[PluginEditor.cpp](../Source/PluginEditor.cpp)）**：
   - 新增 `ImportReport` 与 `importSampleWithReport`／`importWavetableWithReport`：回报源采样率、声道数、位深、是否浮点、是否被重采样，以及二十余条具体失败原因（文件过大、无法解码、采样率不在 8–192 kHz、长度不在 2 帧–20 秒、含非有限样本、保存表必须单声道且 2048 倍数、并发写入被替换等）。
   - 新增 `sampleRevisions` 计数器（与 `wavetableRevisions` 对称），采样替换、预设切换与状态恢复都会推进它。
   - 界面导入提示由「Could not import this sample」变成「文件名 + 具体原因」或「导入到哪个振荡器 + 是否被转换到 48 kHz」。
6. **3A-6. 验证工具**：
   - `AnyvocEngineTests --aliasing-report OUTPUT_JSON`：新增离线混叠量化入口，报告归档在 [aliasing-report-0.23.0.json](aliasing-report-0.23.0.json)。
   - `AnyvocEngineTests --benchmark-interpolation`：新增两种读内核的离线耗时对比。
   - [analyze_realtime_probe.py](../scripts/analyze_realtime_probe.py) 参数量常量 1,320 → **1,323**；[verify-preset-roundtrip.py](../scripts/verify-preset-roundtrip.py) 支持 schema 14／15／16 三口径（1,256／1,320／1,323）。

## 二、通用门禁与专项验收证据（G1–G7）

| 门禁 / 验收项 | 结果 | 关键指标与证据路径 |
| --- | --- | --- |
| **G1. 正式无插桩构建** | **PASS** | x64 Release `/MT` 构建退出码 0；参数 **1,323 个 · schema 16 · 68 目标 · 28 工厂音色**；`ANYVOC_BUILD_MIDI_ALLOCATION_PROBE=OFF`；固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850` 未改动。 |
| **G2. 全量 CTest 回归** | **PASS** | **236 / 236 组全部通过（79 / 139 / 12 / 6），0 FAIL，总耗时 204.78 秒**（Engine `5.37s`、Processor `198.70s`、Wavetable `0.08s`、PresetLibrary `0.63s`）。 |
| **G3. 逐字节音频等价与独立分析** | **PASS** | 4 份核心 24-bit WAV（Legacy `3140a289...`、Motion `29a826a0...`、Chaos `4885d2a3...`、Macro `1d5e9aa5...`）与冻结 `0.20.4` 基线 **SHA-256 完全一致**；27 份 raw float32 缓存回归（9 组 fixture × 3 采样率 × 3 缓冲，`3,250,368` 字节）`audio_bytes_exact: true`、`manifest_fields_exact: true`、`failures: []`。证据在 `build/g3-0.23.0-final/`。 |
| **G4. VST3 规范校验** | **PASS** | `pluginval.exe --strictness-level 5 --validate-in-process --skip-gui-tests` 退出码 0，末尾 `SUCCESS`，random seed `0x50173ef`；日志 [pluginval-0.23.0.txt](pluginval-0.23.0.txt)。 |
| **G5. UI 静态布局回归** | **PASS** | 重新生成全部 **92 张** PNG（`9,268,006` 字节）并替换 `docs/images/`；1120×760、1008×684、1568×1064 三种尺寸无裁切或重叠，底栏版本号显示 `ANYVOC / 0.23.0`；SYNTH 页三个 **HQ** 按钮与 Wavetable Lab 的七按钮＋公式框均完整可见。 |
| **G6. 工具自检与 CI 说明** | **PASS** | 本地：`analyze_realtime_probe.py --self-test` 通过（参数量口径 1,323）；`compare-cache-regression.py --self-test` 通过；`verify-release.py --self-test-paths` 报告 `4 canonical names, 21 rejected names, case alias rejection passed`；`Tests/RealtimeRunnerTests.py` 7 项与 `Tests/MidiAllocationComparatorTests.py` 27 项全通过。云端：提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a` 的 Actions 运行 `46310022758` **success**，四套 CTest **236 组（79／139／12／6）**、分析器 20 项、缓存比较器 12 项、运行器 7 项、MIDI 分配比较器 27 项全部通过，7 成员附件逐字节归档于 [0.23.0 云端 CI](GITHUB-CI-0.23.0.md)。云端未开音频设备、未跑 pluginval、未生成混叠或插值基准，故本行不延伸为实时或宿主验收结论。 |
| **G7. 发行包校验** | **PASS** | `dist/Anyvoc-0.23.0-Windows-x64.zip` 与 `dist/Anyvoc-0.23.0-Source.zip` 通过 `scripts/verify-release.py` 的路径安全唯一、CRC、精确文件集合、逐文件内容、PE 版本与必需演示／文档校验；包外权威报告为 `dist/Anyvoc-0.23.0-PackageVerification.json`。 |
| **混叠量化（Stage 3A 专项）** | **PASS** | [aliasing-report-0.23.0.json](aliasing-report-0.23.0.json)：14 个 case。**门禁行**为 24 kHz 源中 6 kHz 纯音按 note 67（×1.4989）变调：带外能量传统 **−26.3885 dB** → 高质量 **−42.8403 dB（+16.4518 dB）**，正弦拟合残差 −24.06 → −28.6644 dB。其余 13 个 case 的改善在 ±0.03 dB 内，原因逐条写在 [AUDIO_QUALITY.md](AUDIO_QUALITY.md)：波表由 mip 带限主导、Sync/Fold 由 Warp 自生谐波主导、多 partial 采样由源自身折叠主导。 |
| **CPU 代价（Stage 3A 专项）** | **PASS** | `--benchmark-interpolation`（48 kHz / 256 帧 / 16 与 8 声部）：采样 ×1.498 **+4.31%**、采样 ×2.670 **+4.01%**、颗粒 ×1.498 **+41.06%**、波表 16 声部 unison **+54.10%**。换算到 5.333 ms 块预算，即使全开 HQ 的最重场景也只占约 **32%**（0.319 × 5.333 ms ≈ 1.70 ms）；默认关闭时路径与 0.22.0 完全一致。 |
| **公式与帧工具（Stage 3A 专项）** | **PASS** | [WavetableTests.cpp](../Tests/WavetableTests.cpp) 用例从 10 增至 **12**：新用例覆盖 19 个被拒表达式、2 个溢出、19 个被接受表达式的精确值（含 `2^3^2 = 512`、`-2^2 = -4`、`clamp(9,1,4) = 4`、`sign(-3)+fract(2.25) = -0.75`）、越界整帧拒绝与 undo 逐字节还原，以及相位对齐／谱低通／交叉淡化的数值与撤销行为。 |
| **导入健壮性（Stage 3A 专项）** | **PASS** | 6 种位深与采样率（16／24／32-bit 整型与 32-bit 浮点 @48 kHz、16-bit @44.1 kHz、24-bit @96 kHz）全部成功导入并回报正确元数据；48 kHz 四种位深的预览互相差 < 2.0e-3；缺失文件与空文件被拒并给出原因，振荡器名字与 revision 不变。 |
| **实机实时回调** | 沿用 0.22.0 | HQ 默认关闭，DSP 指令流与 0.22.0 相同，因此 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 的 8 场景 × 60 秒 × 3 轮 24 次采集仍代表默认路径；**本版本没有重跑实机探针**，也没有为 HQ 打开状态做实时采集，开销以上面的离线基准为准。 |

## 三、正式构建产物身份

| 产物 | SHA-256 | 版本 |
| --- | --- | --- |
| `Standalone/Anyvoc.exe` | `e5486dd6590ee03c85fccfc8f9d543d7b7d5070ed0728f3ad025253864e9a12b` | 0.23.0 |
| `VST3/.../Anyvoc.vst3` | `659ef2b44fbc8483df4d6406214b015be3f810446b086a2bfc5d7859ef7141e3` | 0.23.0 |
| `AnyvocProcessorTests.exe` | `f9c2f5b8a7b461cbfc9fbadb9b42140520ee9de8348255ad51f100385c8e9f31` | 0.23.0 |
| `AnyvocEngineTests.exe` | `656380ce08706c735a94d8b0c71fd7424fb8d2749655c03025527a5205f9f18d` | 0.23.0 |
| `AnyvocWavetableTests.exe` | `b5aea334587ac367b1adc104ded501fb04fca3cf021754ca18ea296afc6fa18e` | 0.23.0 |
| `AnyvocPresetLibraryTests.exe` | `b873712a94291a00c611ada3377b7fc28fbd1e638d170ba32564dda04394c317` | 0.23.0 |
| `AnyvocRealtimeProbe.exe` | `06213bdbad30c9c1c6444b3783032dbf56ac4bb9459febb330460d4c47da6121` | 0.23.0 |

`AnyvocEngineTests.exe` 在本版本加过 `--benchmark-interpolation`，上表记录的是最后那次全量构建之后的哈希；包内二进制的权威哈希以 `dist/Anyvoc-0.23.0-PackageVerification.json` 为准。

## 四、诚实披露与证据边界

1. **开发中已排除的次优尝试**：
   - 最初的混叠测量用「预滤波后线性读」当理想参考，参考自身携带误差，所有内核的差异都被压在 4–6 dB 的噪声里，**得出过「Catmull-Rom 毫无收益」的错误结论**。改用解析正弦真值 + 最小二乘拟合残差后，同一批信号立刻显出 5–21 dB 的差别。
   - 采样 case 最初用 note 84／96／108（根音 60 的整数八度），24 kHz 源在 48 kHz 输出下步进正好是整数，**根本不需要插值**，测出的增益恒为 0 dB。改用非整数倍率的 note 67／73／77 后才有意义。
   - 门禁最初取「全部单音 case 的最小改善」，220 Hz case 的 +0.007 dB 让它永远失败。改为只对显式声明 `expected_minimum_gain_db` 的 case 做门禁。
   - 公式语言最初把一元负号绑得比 `^` 紧，`-2^2` 得 4；改为与主流数学约定一致后得 −4。
   - 界面接线时把 `processButtons` 的 `setup` 实参裁掉一半，文件一度不可编译；以及把 `WavetableDocument::validateFormula` 只声明未定义，链接报 `LNK2019`。
2. **HQ 是显式的音色选择，不是无条件升级**：打开后波表与采样的读法改变，**该振荡器的输出不再逐字节等同历史版本**。默认关闭正是为了让旧工程、四份演示与 27 份缓存 fixture 保持逐字节一致。我们**没有**声称 HQ 在所有素材上都更好听——报告里 14 个 case 有 10 个改善在 ±0.03 dB，原因已逐条列出。
3. **混叠报告是数值测量，不是听音测试**：它只覆盖插值与 warped-read，不评价滤波器驱动、FX 段落与任何主观偏好；也不代表任意音色在任意宿主配置下的听感差异。可复现条件（采样率、块长、音高、素材）全部写在报告的 `method` 与 `note_hz` 字段里。
4. **没有重跑实机探针**：HQ 关闭时 DSP 指令流与 0.22.0 相同，故沿用 [REALTIME-0.22.0.md](REALTIME-0.22.0.md) 的 24 次采集；HQ 打开状态的代价只有上面的离线基准，**没有** 60 秒 × 3 轮的实机回调数据。
5. **未替代的人工与外部硬件边界**：真人耳朵主观听音、物理外接 MIDI／MPE 控制器、ASIO 独占低延迟、主流 DAW 工程操作、macOS／AU／AAX 仍属独立证据类别，未由自动化或静音探针冒充。独立版里手工走 COPY／Remove all／拖放／外环／Undo-Redo／SAVE→退出→重启→LOAD 的原生验收仍未完成。
6. **逐字节回归的覆盖范围**：四份演示与 27 份缓存 fixture 是固定的、有明确段落语义的回归装置，证明这些固定信号未被改动；它**不**代表任意音色、任意素材或任意宿主配置下的音频等价性。
7. **云端复核**：提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a`（`Merge feat/stage3a-audio-quality (0.23.0)`）的 Actions 运行 [`46310022758`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46310022758) 于 2026-11-29 21:04:08–21:20:44 UTC 完整成功（16 分 32 秒）：Release 构建、四套 CTest **236 组（79／139／12／6，JUnit 计 232.153 秒）**、分析器 20 项、缓存比较器 12 项、运行器 7 项、MIDI 分配比较器 27 项全绿，7 成员附件（12,492 字节，`b40a017d…f1a5`）已逐字节归档到 [GITHUB-CI-0.23.0.md](GITHUB-CI-0.23.0.md)。云端与本地是**两套独立证据**：本机 236 组耗时 204.78 秒、由本地 MSVC 19.44 构建；两边组数一致但不等价，且云端未开音频设备、未跑 pluginval、未生成混叠报告或插值 CPU 基准。
