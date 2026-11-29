<div align="center">
  <img src="docs/images/Anyvoc-banner.svg" width="100%" alt="Anyvoc · 波表、采样与颗粒合成器">

  <p><strong>从第一个音符，到自己的声音。</strong><br>面向 Windows 的原创混合合成器，提供独立程序与 VST3 乐器插件。</p>

  <p>
    <a href="https://github.com/Bad0RANG3/Anyvoc/actions/workflows/windows.yml"><img src="https://github.com/Bad0RANG3/Anyvoc/actions/workflows/windows.yml/badge.svg?branch=main" alt="Windows build and tests"></a>
    <a href="docs/VALIDATION-0.23.0.md"><img src="https://img.shields.io/badge/version-0.23.0-5ad8a6?style=flat-square&labelColor=1b2130" alt="源码版本 0.23.0"></a>
    <img src="https://img.shields.io/badge/platform-Windows_x64-75baff?style=flat-square&labelColor=1b2130" alt="Windows x64">
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-b59bff?style=flat-square&labelColor=1b2130" alt="AGPL-3.0 license"></a>
  </p>

  <p><a href="docs/快速开始.txt"><strong>新手开始</strong></a> · <a href="docs/USER_GUIDE.md">使用手册</a> · <a href="docs/STATUS.md">项目进度</a> · <a href="docs/ROADMAP.md">开发路线</a> · <a href="docs/TESTING.md">测试与验收</a></p>

  <p><strong>3</strong> 个振荡器 · <strong>10</strong> 个 LFO · <strong>32</strong> 条调制路由 · <strong>68</strong> 个调制目标 · <strong>8</strong> 个宏 · <strong>28</strong> 个工厂音色 · <strong>逐振荡器高质量插值</strong></p>
</div>

![Anyvoc PLAY 页面：音色选择、音色塑形、空间效果和屏幕键盘](docs/images/Play.png)

<p align="center"><sub>PLAY 页面预览 · 图来自 0.20 文档快照，当前版本的实际验收范围见版本记录。</sub></p>
## 🎹 先弹起来

**选一个音色，按下琴键，再慢慢调出自己的声音。**

1. 运行独立版 `Anyvoc.exe`，默认进入 **PLAY**。
2. 点 **CHOOSE A SOUND → 选音色 → LOAD SOUND**。
3. 按住底部钢琴键，用 **TONE / NOTE SHAPE / SPACE** 调整明暗、起音和空间感。
4. 点 **SAVE** 保存为 `.anyvoc`，用 **UNDO / REDO** 撤销或恢复修改。

**当前源码版本为 0.23.0（Stage 3A 音质与波表编辑升级）。** 本版给每个振荡器加了可选的 **高质量插值读**（四点 Catmull-Rom，单一 **HQ** 开关，默认关时音频与 0.22.0 逐字节相同），把同一段 24 kHz 素材的中频纯音带外能量压低 **16.45 dB**；波表编辑器新增**公式生成器**（变量 `t`、19 个函数、递归下降带深度与长度上限）与三个帧工具（**相位对齐**、**谱域低通**、**帧交叉淡化**），处理按钮由 4 个增至 7 个；导入失败现在会给出具体原因并报告是否被重采样到 48 kHz。宿主参数由 1,320 增至 **1,323**，状态 schema 升至 **16**，前 1,320 个参数与全部历史目标保持不变。本机发行目录位于 **`dist/Anyvoc-0.23.0-Windows/Anyvoc.exe`**，收到 ZIP 请完整解压。详见 [0.23.0 验证报告](docs/VALIDATION-0.23.0.md) 与 [插值质量说明](docs/AUDIO_QUALITY.md)。历史 `dist/Anyvoc-0.22.0-Windows`、`0.21.0`、`0.20.4`、`0.20.3` 与 `0.20.2` 保持只读归档。

> **关于下载**：GitHub 仓库目前提供源码、文档与验证记录，尚未上传可直接运行的 Release 附件。“Download ZIP” 下载的是源码。自行构建见[构建指南](docs/BUILDING.md)。

## ✨ 把声音设计展开

PLAY 集中常用控制，深入时再进入 **SYNTH / FILTER / MOD / FX**。所有页面编辑同一个音色，切页不会重置声音。

| 声音设计 | 已有能力 |
| :--- | :--- |
| **声源与质感** | 三个波表／采样／颗粒振荡器，Sub、Noise，16 复音与 1–7 路 Unison。 |
| **波表与变形** | 波形、谐波和相位编辑；双层 Warp；跨声源 FM / PM / AM / RM。 |
| **运动与调制** | 四条包络、十个 LFO、Custom／Chaos 曲线、32 行矩阵、八个可受调制的宏。 |
| **滤波与空间** | 双滤波器、串并联及声源路由；Drive、Chorus、Delay、Reverb。 |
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

**当前源码版本为 0.23.0：默认音色不变，新增可选的高质量读与波表公式工具。** 本版在保持前 1,320 个参数、全部历史调制目标与逐字节浮点输出不变的条件下，加了逐振荡器的四点插值开关、公式生成器与三个帧处理工具，并把状态 schema 升到 16。[插值质量说明](docs/AUDIO_QUALITY.md)、[混叠量化报告](docs/aliasing-report-0.23.0.json)与[本版验证](docs/VALIDATION-0.23.0.md)分别说明规则与证据。

| 验证项目 | 当前结果 |
| :--- | :--- |
| 逐字节音频回归 | 4 份核心 24-bit 演示 WAV 与 27 份同时长 raw float32 缓存回归音频和冻结 `0.20.4` **100% 逐字节相同**（`3,250,368` 字节，`audio_bytes_exact: true`）。HQ 关闭时高质量函数根本不会被调用。 |
| 参数与状态兼容 | **1,323 个宿主参数 · schema 16 · 28 个工厂音色**；前 1,320 个参数下标、36 个历史目标、68 个调制目标与 25 个调制源零重排，schema 15 旧预设自动补齐 3 个新参数。 |
| 正式构建与测试 | 无插桩 Release、**236 组（79／139／12／6）全部通过**；pluginval strictness 5 及 92 张界面预览图通过。 |
| 混叠量化 | 14 个 case：门禁行（24 kHz 源 6 kHz 纯音 ×1.498）带外能量 **−26.39 → −42.84 dB（改善 16.45 dB）**；其余 13 个 case 改善在 ±0.03 dB 内，原因逐条说明。 |
| CPU 代价 | `--benchmark-interpolation`：采样 **+4.0～4.3%**、颗粒 **+41.1%**、16 声部波表 unison **+54.1%**；最重一档占 5.333 ms 块预算约 32%。默认关闭时路径与 0.22.0 完全一致。 |
| 波表编辑 | 公式解析器覆盖 19 个被拒表达式、2 个溢出、19 个被接受表达式的精确值与 undo 逐字节还原；三个新帧工具均有数值与撤销测试。 |
| 发行包 | 候选包完整性校验 **PASS**；最终结果以包外 `dist/Anyvoc-0.23.0-PackageVerification.json` 为准。云端 CI 已在 `main` = `f4ebac1` 上全绿（运行 `46310022758`：236 组 79／139／12／6 与工具 20／12／7／27 项），见 [0.23.0 云端 CI](docs/GITHUB-CI-0.23.0.md)。 |
| 人工与硬件边界 | **仍未验收**：独立版里手工走 `Remove all`／拖放／外环／Undo-Redo／SAVE→退出→重启→LOAD，以及真人听音、外接 MIDI／MPE 硬件、FL Studio 工程操作与 ASIO 独占，均未由自动化、离屏快照或静音探针冒充。 |

**还在路上：**多采样／SFZ、频谱声源、效果总线、锁相 ARP、Clip、MPE 和其他平台。FL Studio 等 DAW、外接 MIDI、真人听音及高负载下的长期稳定性仍待分别验收。完整缺口和完成条件见[项目现状](docs/STATUS.md)与[路线图](docs/ROADMAP.md)。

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
| [0.23.0 验证报告](docs/VALIDATION-0.23.0.md) | 本版高质量插值、公式生成器、帧工具与导入报告的合同、门禁结果与证据边界；[插值质量说明](docs/AUDIO_QUALITY.md) 解释两种度量与为何多数 case 增益为零；[云端 CI](docs/GITHUB-CI-0.23.0.md) 归档 `f4ebac1` 的 236 组运行与 7 份原始证据。 |
| [历史记录](docs/VALIDATION.md) | 各版本本机验证、指定提交 CI 与原生操作证据。 |

---

<p align="center"><strong>Anyvoc</strong> · 原创声音设计工具 · <a href="LICENSE">AGPL-3.0</a><br><sub>依赖与分发要求见 <a href="THIRD_PARTY_NOTICES.md">第三方声明</a>。本项目独立于 Xfer Records；以 Serum 2 的功能与操作体验为长期参考，目前未达到完整等价，不支持 Serum 预设，也不包含 Xfer 的代码、素材或品牌界面。</sub></p>
