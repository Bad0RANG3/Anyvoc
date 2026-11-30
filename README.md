<div align="center">
  <img src="docs/images/Anyvoc-banner.svg" width="100%" alt="Anyvoc · 波表、采样与颗粒合成器">

  <p><strong>从第一个音符，到自己的声音。</strong><br>面向 Windows 的原创混合合成器，提供独立程序与 VST3 乐器插件。</p>

  <p>
    <a href="https://github.com/Bad0RANG3/Anyvoc/actions/workflows/windows.yml"><img src="https://github.com/Bad0RANG3/Anyvoc/actions/workflows/windows.yml/badge.svg?branch=main" alt="Windows build and tests"></a>
    <a href="docs/VALIDATION-0.26.0.md"><img src="https://img.shields.io/badge/version-0.26.0-5ad8a6?style=flat-square&labelColor=1b2130" alt="源码版本 0.26.0"></a>
    <img src="https://img.shields.io/badge/platform-Windows_x64-75baff?style=flat-square&labelColor=1b2130" alt="Windows x64">
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-b59bff?style=flat-square&labelColor=1b2130" alt="AGPL-3.0 license"></a>
  </p>

  <p><a href="docs/快速开始.txt"><strong>新手开始</strong></a> · <a href="docs/USER_GUIDE.md">使用手册</a> · <a href="docs/STATUS.md">项目进度</a> · <a href="docs/ROADMAP.md">开发路线</a> · <a href="docs/TESTING.md">测试与验收</a></p>

  <p><strong>3</strong> 个振荡器 · <strong>10</strong> 个 LFO · <strong>32</strong> 条调制路由 · <strong>68</strong> 个调制目标 · <strong>8</strong> 个宏 · <strong>8</strong> 个可重排效果槽位 · <strong>3</strong> 条效果总线 · <strong>28</strong> 个工厂音色 · <strong>SFZ 键区多采样</strong></p>
</div>

![Anyvoc PLAY 页面：音色选择、音色塑形、空间效果和屏幕键盘](docs/images/Play.png)

<p align="center"><sub>PLAY 页面预览 · 图来自 0.20 文档快照，当前版本的实际验收范围见版本记录。</sub></p>
## 🎹 先弹起来

**选一个音色，按下琴键，再慢慢调出自己的声音。**

1. 运行独立版 `Anyvoc.exe`，默认进入 **PLAY**。
2. 点 **CHOOSE A SOUND → 选音色 → LOAD SOUND**。
3. 按住底部钢琴键，用 **TONE / NOTE SHAPE / SPACE** 调整明暗、起音和空间感。
4. 点 **SAVE** 保存为 `.anyvoc`，用 **UNDO / REDO** 撤销或恢复修改。

**当前源码版本为 0.26.0（Stage 4C 完整 MPE）。** 本版把 **MPE（MIDI Polyphonic Expression）** 接进来：通道 1 与 16 是 Master、2–15 是 Member，Lower／Upper Zone 各自可分配 member 数，每音符弯音范围可选 **12／24／48／96** 半音（默认 ±48）；**Per-Note Pitch Bend**、**Slide／CC 74** 与 **Pressure／Channel Aftertouch** 三个每音符表达维度成为调制源，可以路由到全部 68 个目标。抢来或复用的声部在按下瞬间表达值归零，松键后的 Release 尾巴保持原弯音；关掉 MPE 时 `0xE0` 回到全局 ±2 半音、`0xD0` 与 CC 74 逐样本零影响——普通 MIDI 1.0 行为与 0.25.5 逐字节相同。

> **关于下载**：GitHub 仓库目前提供源码、文档与验证记录，尚未上传可直接运行的 Release 附件。“Download ZIP” 下载的是源码。自行构建见[构建指南](docs/BUILDING.md)。

## ✨ 把声音设计展开

PLAY 集中常用控制，深入时再进入 **SYNTH / FILTER / MOD / FX**。所有页面编辑同一个音色，切页不会重置声音。

| 声音设计 | 已有能力 |
| :--- | :--- |
| **声源与质感** | 三个波表／采样／颗粒／**SFZ 键区多采样**振荡器，Sub、Noise，16 复音与 1–7 路 Unison。 |
| **波表与变形** | 波形、谐波和相位编辑；双层 Warp；跨声源 FM / PM / AM / RM。 |
| **运动与调制** | 四条包络、十个 LFO、Custom／Chaos 曲线、32 行矩阵、八个可受调制的宏。 |
| **滤波与空间** | 双滤波器、串并联及声源路由；**8 槽可重排效果机架**（Drive、Chorus、Delay、Reverb、三段 EQ、压缩器、Phaser）；Main／Bus 1／Bus 2 三条效果总线，各自电平与机架发送量。 |
| **演奏与保存** | Poly / Mono / Legato、Glide、轮控、踏板、琶音器；音色浏览、收藏、保存与撤销。 |
| **更顺手的接线** | 拖拽分配调制、独立 COPY、按目标批量清空、完整路由图发布。 |
| **可调制的深度** | 68 个目标：历史 36 个之外，新增三个振荡器的 Level／Pan／Detune／Fine／粒度和、Sub／Noise 电平、双滤波 Key Track 与七个全局效果参数。 |

<details>
<summary><strong>查看波表编辑与调制矩阵预览</strong></summary>

| 波表编辑 | 调制路由 |
| :---: | :---: |
| [![Anyvoc Wavetable Lab](docs/images/Wavetable-Lab.png)](docs/images/Wavetable-Lab.png) | [![Anyvoc 调制路由详情](docs/images/Matrix-detail.png)](docs/images/Matrix-detail.png) |
| 绘制波形，编辑谐波与相位。 | 设置主来源、AUX、曲率和调制深度。 |

以上为 0.20 的界面文档快照，点击图片可查看原图。完整操作见[使用手册](docs/USER_GUIDE.md)。

</details>

## 🧪 当前进度

**当前源码版本为 0.26.0：每个音符自带表达，默认声音与默认顺序都不变。** 本版在保持前 1,375 个参数、全部历史调制目标与逐字节浮点输出不变的条件下，加入 MPE Zone、四档弯音范围与三个每音符调制源，状态 schema 升到 21。旧工程与 28 个工厂音色开箱 `mpeEnabled` 仍是关闭状态，弯音、aftertouch 与 CC 74 的行为与 0.25.5 完全一致。

| 验证项目 | 当前结果 |
| :--- | :--- |
| 逐字节音频回归 | 4 份核心 24-bit 演示 WAV 与 27 份同时长 raw float32 缓存回归音频和冻结 `0.20.4` **100% 逐字节相同**（`3,250,368` 字节，`audio_bytes_exact: true`）。多采样走独立路径，默认工程不含 `.sfz`。 |
| 参数与状态兼容 | **1,379 个宿主参数 · schema 21 · 28 个工厂音色**；前 1,375 个参数下标、36 个历史目标、68 个调制目标与**前 25 个调制源**零重排，`oscNMode` 仍为三项；28 个调制源里新增的 3 个（`MPE Bend`／`MPE Slide`／`MPE Pressure`）追加在末尾；schema 17／18／19／20 旧预设按默认值补齐新增参数；新增的 4 个 MPE 参数（`mpeEnabled`／`mpeBendRange`／`mpeLowerMembers`／`mpeUpperMembers`）只在尾部。 |
| 正式构建与测试 | 无插桩 Release、**281 组（83／159／12／8／6／13）全部通过**（230.31 秒）；pluginval strictness 5（`--random-seed 0x1cb5a5`）及 **98 张**界面预览图通过；四份核心演示与 27 份缓存 fixture 对冻结 0.20.4 逐字节一致。 |
| 多采样与 SFZ | 22 个 opcode、4 个 header 与 30 个显式忽略项冻结在 [SFZ 子集](docs/SFZ_SUBSET.md)；17 条拒绝路径（含 `../`、盘符、600 region、16 MB 单乐器与 32 MB 整工程预算）全部安全拒绝且不污染音色；删掉采样目录后工程仍能还原并发声；64 键区／58.6 MB 源库的离线规模测试为导入 1.20 秒、16 复音 `wall/audio = 0.0718`。 |
| 发行包 | 包完整性校验 **PASS**；最终结果以包外 `dist/Anyvoc-0.26.0-PackageVerification.json` 为准。 |
| 人工与硬件边界 | **仍未验收**：独立版里手工走导入 `.sfz`／拖放／Undo-Redo／SAVE→退出→重启→LOAD，以及**物理 MPE 控制器的弹奏手感**、真人听音、外接 MIDI 硬件、FL Studio 工程操作与 ASIO 独占，均未由自动化、离屏快照或静音探针冒充。本版 MPE 证据全部来自合成 MIDI。 |

**还在路上：**真实 MPE 控制器与 DAW 手感验收、把外部 MIDI 与屏幕键盘纳入音符所有权表、Clip 的图形化编辑，以及其他平台。FL Studio 等 DAW、外接 MIDI、真人听音及高负载下的长期稳定性仍待分别验收。完整缺口和完成条件见[项目现状](docs/STATUS.md)与[路线图](docs/ROADMAP.md)。

## 🛠 构建与参与

准备 **Visual Studio 2022 C++ Build Tools、Windows SDK、CMake ≥ 3.22 和 Git**，在 PowerShell 中执行：

```powershell
git clone --recurse-submodules https://github.com/Bad0RANG3/Anyvoc.git
cd Anyvoc
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1
```

| 构建产物 | 输出路径 |
| :--- | :--- |
| 独立程序 | `build/Anyvoc_artefacts/Release/Standalone/Anyvoc.exe` |
| VST3 插件 | `build/Anyvoc_artefacts/Release/VST3/Anyvoc.vst3`，安装时保留整个文件夹。 |

版本以检出提交的 `CMakeLists.txt` 为准，JUCE 固定为 **8.0.12**。打包与分析另需 Python 3。开发时请保留旧参数 ID、顺序和状态兼容，为行为变化留下可复现的测试与验证记录。

| 文档入口 | 内容 |
| :--- | :--- |
| [构建指南](docs/BUILDING.md) | 环境、编译、演示渲染与打包。 |
| [测试与验收](docs/TESTING.md) | 操作步骤、通过标准、自动测试与人工验收边界。 |
| [0.26.0 验证报告](docs/VALIDATION-0.26.0.md) | 本版 MPE Zone、四档弯音范围、三个每音符调制源、抢音清理与关闭 MPE 全兼容的合同、门禁结果与十条诚实披露；[MPE 合同](docs/MPE.md) 说明通道划分、表达值与关闭时的逐字节行为；[Clip 与所有权](docs/CLIP.md) 与 [琶音器约定](docs/ARPEGGIATOR.md) 记录 4B 的既有合同。 |
| [0.25.5 验证报告](docs/VALIDATION-0.25.5.md) | 上一版宿主锁相琶音器、五种取音模式、Swing、内置 Clip 与 ARP／Clip 所有权表的合同、门禁结果与八条诚实披露。 |
| [0.25.0 验证报告](docs/VALIDATION-0.25.0.md) | 上一版八槽可重排机架、5 ms 交叉淡化、三条效果总线、按槽位计算的尾巴与零延迟上报；[效果机架](docs/FX_RACK.md) 说明槽位语义与九条已知限制。 |
| [0.24.0 验证报告](docs/VALIDATION-0.24.0.md) | 0.24.0 的频谱分析缓存、相位声码器重合成、零延迟设计、`ampeg_*` 逐区域包络；[频谱声源](docs/SPECTRAL.md)；[云端 CI](docs/GITHUB-CI-0.24.0.md) 对应 `38204c43` 的运行 `46375884843`（269 组）。 |
| [0.23.5 验证报告](docs/VALIDATION-0.23.5.md) | 0.23.5 的 SFZ 读取器、键区多采样、工程自包含与撤销的合同、门禁结果与证据边界；[SFZ 子集](docs/SFZ_SUBSET.md) 冻结支持范围。 |
| [历史记录](docs/VALIDATION.md) | 各版本本机验证、指定提交 CI 与原生操作证据。 |

---

<p align="center"><strong>Anyvoc</strong> · 原创声音设计工具 · <a href="LICENSE">AGPL-3.0</a><br><sub>依赖与分发要求见 <a href="THIRD_PARTY_NOTICES.md">第三方声明</a>。本项目独立于 Xfer Records；以 Serum 2 的功能与操作体验为长期参考，目前未达到完整等价，不支持 Serum 预设，也不包含 Xfer 的代码、素材或品牌界面。</sub></p>
