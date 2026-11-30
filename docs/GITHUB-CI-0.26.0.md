# Anyvoc 0.26.0 指定提交的 GitHub CI 验证

核对日期：2026-12-01。**Stage 4C 合入 `main` 后的 head `43175e05` 在云端成功完成**（运行 `46483501905`，第 34 次运行）。本次完成**六套 CTest 内部共 281 组**（Engine 83／Processor 159／Wavetable 12／Sfz 8／PresetLibrary 6／Spectral 13），以及实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**、MIDI 分配比较器 **27 项**四类独立的无设备自检。后四类不并入 CTest 组数。

结论只覆盖这一个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、预览图、字节回归或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 内容 |
| --- | --- |
| 源码 | [`43175e057d67`](https://github.com/Bad0RANG3/Anyvoc/commit/43175e057d673ca8c4b9f7b5c90b2722aecbb4b6)（`Stage 4C: give every note its own bend, slide and pressure`） |
| Actions | [`46483501905`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46483501905)（run number 34，attempt 1） |
| Job | `142076809531`，`windows-2022`，runner `GitHub Actions 1000002371` |
| 结果 | `main` / `push`，`success`，10 个步骤全部 `success` |
| Run 创建（UTC） | 18:22:05 |
| Job 起止（UTC） | 18:22:08 – 18:43:03 |
| 时长 | **20 分 55 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`（`Verify dependency` 通过）；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` |

各步骤耗时（UTC）：`Set up job` 18:22:09–18:22:10、`Checkout source and pinned JUCE` 18:22:10–18:22:27、`Verify dependency` 18:22:27–18:22:28、`Configure` 18:22:28–18:24:15、`Build Release` 18:24:15–18:38:30（14 分 15 秒）、`Run all four test suites` 18:38:30–18:42:50（4 分 20 秒）、`Check profiler tooling without opening an audio device` 18:42:50–18:42:59、`Keep test evidence` 18:42:59–18:43:00、`Post Checkout source and pinned JUCE` 18:43:00–18:43:01、`Complete job` 18:43:01–18:43:02。

## 完整测试结果

| 程序 | 组数 | FAIL | JUnit 秒 | 程序自报 |
| --- | ---: | ---: | ---: | --- |
| EngineTests | 83 | 0 | 14.1382 | `Engine validation: 83 cases, 0 failure(s)` |
| ProcessorTests | 159 | 0 | 242.804 | `Processor validation: 159 cases, 0 failure(s)` |
| WavetableTests | 12 | 0 | 0.0769992 | `Wavetable validation: 12 cases, 0 failure(s)` |
| SfzTests | 8 | 0 | 0.756535 | `SFZ validation: 8 cases, 0 failure(s)` |
| PresetLibraryTests | 6 | 0 | 0.63237 | `Preset library validation: 6 cases, 0 failure(s)` |
| SpectralTests | 13 | 0 | 0.318702 | `Spectral validation: 13 cases, 0 failure(s)` |
| 合计 | **281** | **0** | 258（JUnit 取整） | — |

组数来自完整未截断 `LastTest.log` 的逐行统计：恰好 **281 行 `PASS `**、**0 行 `FAIL `**（全文件 400 行）。JUnit XML 的 `tests="6" failures="0" errors="0" skipped="0"`——JUnit 的 `tests` 属性是 CTest 目标数（6），不是用例总数；用例数只能从 `LastTest.log` 或各程序自报行取。**日志里含 `FAIL` 字样的行可能只是用例名的一部分，计数必须用 `^FAIL ` 前缀。**

Stage 4C 新增的三个用例在本次云端运行中同样通过：

- Engine（82 → 83）：`MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility`。
- Processor（157 → 159）：`MPE zones state, migration and clamping`、`MPE editor panel and per-note bend`。

同一轮里参数总数断言从 1,375 改为 1,379、schema 断言从 20 改为 21、调制源断言从 25 改为 28。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | **7 项 OK**（`Ran 7 tests in 0.184s`） |
| `Tests/MidiAllocationComparatorTests.py` | **27 项 OK**（`Ran 27 tests in 2.912s`） |
| `scripts/analyze_realtime_probe.py --self-test` | **20 项通过**，`"status": "PASS"` |
| `scripts/compare-cache-regression.py --self-test` | **12 项通过**，`"status": "PASS"` |

缓存比较器自检的输出与前几版**逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而每次不同（4,241 字节，本次 `ec4588af…`）。

## 附件与归档

附件 `windows-test-evidence`，artifact id `15411020732`，14,073 字节，GitHub 公布的 digest 为 `sha256:d274a084b3c4afe32636c1a197901d5915b217e454646b94412eb4256b69c36a`，下载后本地重算完全一致。已按仓库既有命名习惯**平铺**归档为 `docs/github-ci-0.26.0-<part>`，成员路径 `Testing/Temporary/*` 折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 字节 | sha256 |
| --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | 159 | `9e762a17f7ca4e2c35ed5725f6f5fc9139ff43aefac32a65726ed5076a45851b` |
| `Testing/Temporary/LastTest.log` | 25,696 | `6b2f1c9d3f343e3676a36d08f865310fe63242da840c14ba31689f4c46e25542` |
| `test-results.xml` | 5,736 | `1dfbf263eec6d54afb22f745bef0c37450967b51a4c9b03b0f65a6e092aeb128` |
| `realtime-probe-analyzer-self-test.json` | 4,241 | `ec4588affb331016258972926c9a282dfcebca0f04c4e25cf7f8999b8aca120f` |
| `cache-comparator-self-test.json` | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | 1,180 | `66064362a7ad50d6e3d7e4e1523d63745a165026ae52bec6ed24790b3cfb1daa` |
| `midi-allocation-comparator-tests.txt` | 4,643 | `570eeab8de8314b553fc828b675e3f7599efd33994bdf27be72147169dcef355` |
| 原始附件 zip | 14,073 | `d274a084b3c4afe32636c1a197901d5915b217e454646b94412eb4256b69c36a` |

**登记范围**：本记录只覆盖 head `43175e05` 这一次运行。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与本次相同。

## 与本地验收的边界

- 云端只证明这一个 head 能在干净 Windows runner 上完成 Release 配置、构建、六套 CTest 与四个无设备自检；**不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡**。
- 本机 0.26.0 完整运行为 281 组 230.31 秒；云端 258 秒（JUnit 口径）。跨机器差异不构成回归判据。云端 ProcessorTests 242.80 秒、本机约 222.73 秒，差异来自 runner 的 CPU 与磁盘。
- 本机的 `pluginval --strictness-level 5 --random-seed 0x1cb5a5`（`docs/pluginval-0.26.0.txt`）、四演示逐字节比对（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）、27 份缓存回归（`audio_bytes_exact: true`）与 98 张预览图都是本机产物，云端没有对应步骤。
- 真实声卡采集**本版未重跑**：沿用 0.25.0 的八槽满载机架数据（`docs/REALTIME-0.25.0.md`，11,250 次回调、p99 0.9077 ms / 预算 5.333 ms、超预算 0 次）。MPE 的每音符表达解码在云端没有任何回调数据。
- 真人听音、外接 MIDI／**MPE 硬件控制器**、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。MPE 的逐样本证据全部来自合成 MIDI（`MidiBuffer`），物理控制器实测是 0.26.0 的未达成项。
- `dist/Anyvoc-0.26.0-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.26.0-PackageVerification.json`。
- 已知提示（非失败）：GitHub 对 `actions/checkout@11bd7190` 与 `actions/upload-artifact@ea165f8d` 给出 Node.js 20 弃用注解，仍强制以 Node.js 24 运行成功。下次改动工作流时一并升级这两个 action 的固定 SHA。
