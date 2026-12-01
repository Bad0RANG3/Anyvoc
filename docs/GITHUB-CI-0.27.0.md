# Anyvoc 0.27.0 指定提交的 GitHub CI 验证

核对日期：2026-12-01。**Stage 5 合入 `main` 后的 head `e367ae8d` 在云端成功完成**（运行 `46552977188`，第 36 次运行）。本次完成**六套 CTest 内部共 290 组**（Engine 90／Processor 161／Wavetable 12／Sfz 8／PresetLibrary 6／Spectral 13），以及实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**、MIDI 分配比较器 **27 项**四类独立的无设备自检。后四类不并入 CTest 组数。

结论只覆盖这一个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、预览图、字节回归或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 内容 |
| --- | --- |
| 源码 | [`e367ae8d9ab7`](https://github.com/Bad0RANG3/Anyvoc/commit/e367ae8d9ab7f778bd2f55fc17845e93f0999d5e)（`Stage 5: seven filter models, three quality tiers and rate-scaled timing`） |
| Actions | [`46552977188`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46552977188)（run number 36，attempt 1） |
| Job | `142320837787`，`windows-2022`，runner `GitHub Actions 1000002373` |
| 结果 | `main` / `push`，`success`，10 个步骤全部 `success` |
| Run 创建（UTC） | 01:23:42 |
| Job 起止（UTC） | 01:23:45 – 01:45:01 |
| 时长 | **21 分 16 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`（`Verify dependency` 通过）；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` |

各步骤耗时（UTC）：`Set up job` 01:23:46–01:23:47、`Checkout source and pinned JUCE` 01:23:47–01:24:02、`Verify dependency` 01:24:02–01:24:03、`Configure` 01:24:03–01:25:50、`Build Release` 01:25:50–01:40:19（14 分 29 秒）、`Run all four test suites` 01:40:19–01:44:49（4 分 30 秒）、`Check profiler tooling without opening an audio device` 01:44:49–01:44:58、`Keep test evidence` 01:44:58–01:44:59、`Post Checkout source and pinned JUCE` 01:44:59–01:45:00、`Complete job` 01:45:00。

## 完整测试结果

| 程序 | 组数 | FAIL | JUnit 秒 | 程序自报 |
| --- | ---: | ---: | ---: | --- |
| EngineTests | 90 | 0 | 17.3981 | `Engine validation: 90 cases, 0 failure(s)` |
| ProcessorTests | 161 | 0 | 250.098 | `Processor validation: 161 cases, 0 failure(s)` |
| WavetableTests | 12 | 0 | 0.0780695 | `Wavetable validation: 12 cases, 0 failure(s)` |
| SfzTests | 8 | 0 | 0.755905 | `SFZ validation: 8 cases, 0 failure(s)` |
| PresetLibraryTests | 6 | 0 | 0.63905 | `Preset library validation: 6 cases, 0 failure(s)` |
| SpectralTests | 13 | 0 | 0.316944 | `Spectral validation: 13 cases, 0 failure(s)` |
| 合计 | **290** | **0** | 269（JUnit 取整） | — |

组数来自完整未截断 `LastTest.log` 的逐行统计：恰好 **290 行 `PASS `**、**0 行 `FAIL `**（全文件 409 行）。JUnit XML 的 `tests="6" failures="0" errors="0" skipped="0"`——JUnit 的 `tests` 属性是 CTest 目标数（6），不是用例总数；用例数只能从 `LastTest.log` 或各程序自报行取。**日志里含 `FAIL` 字样的行可能只是用例名的一部分（例如 `Failed preset save/load preserves sound`、`Favourite write/read failure preserves memory and disk`、`failed-save preservation`），计数必须用 `^FAIL ` 前缀。**

Stage 5 新增的九个用例在本次云端运行中同样通过：

- Engine（83 → 90）：`Filter models survive audio-rate modulation, self-oscillation and hostile bursts`、`Filter models stay quantified and stable`、`Sample rate pitch and envelope agreement`、`Quality tiers change cost not silence`、`Quality tiers survive repeated switching`、`Sample-rate invariance keeps the timing window`、`Sample-rate invariance matches across rates`。
- Processor（159 → 161）：`Filter models round trip, default and reach the audio`、`Render quality tiers state, migration and audio`。

同一轮里参数总数断言从 1,379 改为 1,384（hint 22 追加 `filterModel`／`filter2Model` 两个 Choice 各 7 项 → 1,381；hint 23 追加 `qualityTier`／`renderQualityTier`／`sampleRateInvariance` → 1,384），schema 断言从 21 改为 23（21 → 22 → 23 两次递增），调制目的总数仍为 68、调制源总数仍为 28（本版没有扩张调制矩阵）。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | **7 项 OK**（`Ran 7 tests in 0.192s`） |
| `Tests/MidiAllocationComparatorTests.py` | **27 项 OK**（`Ran 27 tests in 2.899s`） |
| `scripts/analyze_realtime_probe.py --self-test` | **20 项通过**，`"status": "PASS"`（`generated_utc` `2026-12-01T01:44:51.341894+00:00`） |
| `scripts/compare-cache-regression.py --self-test` | **12 项通过**，`"status": "PASS"` |

缓存比较器自检的输出与前几版**逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而每次不同（4,241 字节，本次 `37b91466…`）。

注意这两个自检的 `scope` 都写明不触碰真实音频：分析器是 `Synthetic script validation only; no audio device or production DSP was run`，比较器是 `Synthetic comparator controls only; no DSP render`。因此它们证明的是**比较与判定逻辑本身可信**，不能替代任何一次真实渲染的字节回归。

## 附件与归档

附件 `windows-test-evidence`，artifact id `15443636207`，14,204 字节，GitHub 公布的 digest 为 `sha256:674065b6e90521d985ff5353382ece71e652b0e8970a9226e74645fb4bb41411`，下载后本地重算完全一致。已按仓库既有命名习惯**平铺**归档为 `docs/github-ci-0.27.0-<part>`，成员路径 `Testing/Temporary/*` 折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 字节 | sha256 |
| --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | 159 | `71407da44116f5619e6281f8e42b21e41d00997b87c7bb13bee49980c426bb16` |
| `Testing/Temporary/LastTest.log` | 26,183 | `20fae6f9a5bbba548834be0843d365f2781b896fbdf5dedf9b0f47f4545a6924` |
| `test-results.xml` | 5,734 | `58de47f4770a58cf7d9ea2c211627b6ada0552d2c7dd1437b6174a27a50087eb` |
| `realtime-probe-analyzer-self-test.json` | 4,241 | `37b9146650f0f683caad9d11cc3f007dc50cfa5f865f9b8406dfc0802a447269` |
| `cache-comparator-self-test.json` | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | 1,180 | `f1ada932ffe89926b6e16fd00889f847eff00c58cc490df0b4863fb49047d773` |
| `midi-allocation-comparator-tests.txt` | 4,643 | `ca508dbed79a1db2cf2207d28dd591f87ad102de4792cfc9c4cf2ee4187cb169` |
| 原始附件 zip | 14,204 | `674065b6e90521d985ff5353382ece71e652b0e8970a9226e74645fb4bb41411` |

**登记范围**：本记录只覆盖 head `e367ae8d` 这一次运行。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与本次相同。

## 与本地验收的边界

- 云端只证明这一个 head 能在干净 Windows runner 上完成 Release 配置、构建、六套 CTest 与四个无设备自检；**不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡**。
- 本机 0.27.0 完整运行为 290 组 226.30 秒（CTest 口径）；云端 269 秒（JUnit 口径）。跨机器差异不构成回归判据。云端 ProcessorTests 250.10 秒、本机 217.35 秒，差异来自 runner 的 CPU 与磁盘。
- 本机的 `pluginval --strictness-level 10 --random-seed 0x1cb5a5 --validate-in-process`（`docs/pluginval-0.27.0.txt`，151 行 0 失败）、四演示逐字节比对（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）、27 份缓存回归（`docs/reports/cache-audio-comparison-0.27.0.json`，`audio_bytes_exact: true`）、98 张预览图（`docs/images/`）以及四份 0.27.0 定量报告都是本机产物，云端没有对应步骤。
- 真实声卡采集**本版未重跑**：沿用 0.25.0 的八槽满载机架数据（`docs/REALTIME-0.25.0.md`，11,250 次回调、p99 0.9077 ms / 预算 5.333 ms、超预算 0 次）。本版新增的 `quality-draft`／`quality-normal`／`quality-high` 三个实时探针场景**没有在真实声卡上采集**，`docs/reports/quality-cost-0.27.0.json` 的 0.9448× / 1.1519× 是离线渲染耗时比，不是回调预算。
- 真机多采样率矩阵没有完成：`docs/reports/quality-matrix-0.27.0.json` 的 16 个组合里只有 **2 个 measured**、**14 个 refused**（本机 WASAPI 只协商 48 kHz）。44.1／88.2／96 kHz 的逐字节证据因此仍缺失，`sampleRateInvariance` 的自动化测试全部是合成信号。
- 真人听音、外接 MIDI／**MPE 硬件控制器**、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。MPE 的逐样本证据全部来自合成 MIDI（`MidiBuffer`），物理控制器实测仍是未达成项。
- `dist/Anyvoc-0.27.0-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.27.0-PackageVerification.json`。
- 已知提示（非失败）：GitHub 对 `actions/checkout@11bd7190` 与 `actions/upload-artifact@ea165f8d` 给出 Node.js 20 弃用注解，仍强制以 Node.js 24 运行成功。下次改动工作流时一并升级这两个 action 的固定 SHA。
