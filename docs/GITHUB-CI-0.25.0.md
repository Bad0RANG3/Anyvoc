# Anyvoc 0.25.0 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**Stage 4A 合入 `main` 后的 head `cf3bb4c6` 在云端成功完成**（运行 `46417383741`，第 29 次运行）。本次完成**六套 CTest 内部共 274 组**（Engine 82／Processor 153／Wavetable 12／Sfz 8／PresetLibrary 6／Spectral 13），以及实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**、MIDI 分配比较器 **27 项**四类独立的无设备自检。后四类不并入 CTest 组数。

结论只覆盖这一个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、预览图、字节回归或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 内容 |
| --- | --- |
| 源码 | [`cf3bb4c6`](https://github.com/Bad0RANG3/Anyvoc/commit/cf3bb4c6e1b151235e15552814c0ea8e7b3c1e7d)（`Merge Stage 4A: the reorderable effect rack and signal buses`） |
| Actions | [`46417383741`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46417383741)（run number 29，attempt 1） |
| Job | `141843434940`，`windows-2022`，runner `GitHub Actions 1000002367` |
| 结果 | `main` / `push`，`success`，9 个步骤全部 `success` |
| Run 创建（UTC） | 12:18:39 |
| Job 起止（UTC） | 12:18:43 – 12:39:10 |
| 时长 | **20 分 27 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`（`Verify dependency` 通过）；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` |

各步骤耗时（UTC）：`Checkout source and pinned JUCE` 12:18:44–12:19:01、`Verify dependency` 12:19:01–12:19:02、`Configure` 12:19:02–12:20:44、`Build Release` 12:20:44–12:34:54（14 分 10 秒）、`Run all four test suites` 12:34:54–12:38:57（4 分 3 秒）、`Check profiler tooling without opening an audio device` 12:38:57–12:39:06、`Keep test evidence` 12:39:06–12:39:07。

## 完整测试结果

| 程序 | 组数 | FAIL | JUnit 秒 | 程序自报 |
| --- | ---: | ---: | ---: | --- |
| EngineTests | 82 | 0 | 13.7697 | `Engine validation: 82 cases, 0 failure(s)` |
| ProcessorTests | 153 | 0 | 226.428 | `Processor validation: 153 cases, 0 failure(s)` |
| WavetableTests | 12 | 0 | 0.0769068 | `Wavetable validation: 12 cases, 0 failure(s)` |
| SfzTests | 8 | 0 | 0.759475 | `SFZ validation: 8 cases, 0 failure(s)` |
| PresetLibraryTests | 6 | 0 | 0.624927 | `Preset library validation: 6 cases, 0 failure(s)` |
| SpectralTests | 13 | 0 | 0.314974 | `Spectral validation: 13 cases, 0 failure(s)` |
| 合计 | **274** | **0** | 241（JUnit 取整） | — |

组数来自完整未截断 `LastTest.log` 的逐行统计：恰好 **274 行 `PASS `**、**0 行 `FAIL `**（全文件 393 行）。JUnit XML 的 `tests="6" failures="0" errors="0" skipped="0"`——JUnit 的 `tests` 属性是 CTest 目标数（6），不是用例总数；用例数只能从 `LastTest.log` 或各程序自报行取。**日志里含 `FAIL` 字样的行可能只是用例名的一部分，计数必须用 `^FAIL ` 前缀。**

Stage 4A 新增的用例在本次云端运行中同样通过：

Engine（82 组，81 → 82）：`FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder`。

Processor（153 组，149 → 153）：`Rack order, slot bypass, signal buses and declared latency`、`Rack order, new stages and bus map roundtrip with instance isolation`、`Reported tail describes the rack that is actually built`、`The FX page exposes the new stages and the bus map`。同一轮里参数总数断言从 1,338 改为 1,371、schema 断言从 18 改为 19。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | **7 项 OK**（`Ran 7 tests in 0.165s`） |
| `Tests/MidiAllocationComparatorTests.py` | **27 项 OK**（`Ran 27 tests in 2.784s`） |
| `scripts/analyze_realtime_probe.py --self-test` | **20 项通过**，`"status": "PASS"` |
| `scripts/compare-cache-regression.py --self-test` | **12 项通过**，`"status": "PASS"` |

缓存比较器自检的输出与前几版**逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而每次不同（4,241 字节，本次 `4ba276fd…`）。

## 附件与归档

附件 `windows-test-evidence`，artifact id `15379315492`，13,934 字节，GitHub 公布的 digest 为 `sha256:d28ee3582fcf96d20f76d17280be656331cb06ba6d46a2d6dd59578257fe536f`，下载后本地重算完全一致。已按仓库既有命名习惯**平铺**归档为 `docs/github-ci-0.25.0-<part>`，成员路径 `Testing/Temporary/*` 折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 字节 | sha256 |
| --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | 160 | `92572fe2e95018b0f311f05d5b56cc5be3325aa847497815c3f325648b7a4ab5` |
| `Testing/Temporary/LastTest.log` | 25,294 | `0cce77c01d63e5cfa31c342460e2a461f5dfa608c1ac778decc556380bafa6e5` |
| `test-results.xml` | 5,737 | `9a0c8c3680c1be906cef2f216b87157a251f8ec9540487d281f46f0dc8501d98` |
| `realtime-probe-analyzer-self-test.json` | 4,241 | `4ba276fdc16ff41422194bdc6ef516db0367f5764b10cfbb28e6995a73934b89` |
| `cache-comparator-self-test.json` | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | 1,180 | `a6746520c1afe6dc11b33904584138eeef315cea4a91e52d9ed2bd5ef9aa6674` |
| `midi-allocation-comparator-tests.txt` | 4,643 | `5b5c842d4ba09c6c6be6d160c86fff9fbe48f09ad51e76c7e4420fdc8b0928e6` |
| 原始附件 zip | 13,934 | `d28ee3582fcf96d20f76d17280be656331cb06ba6d46a2d6dd59578257fe536f` |

**登记范围**：本记录只覆盖 head `cf3bb4c6` 这一次运行。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与本次相同。

## 与本地验收的边界

- 云端只证明这一个 head 能在干净 Windows runner 上完成 Release 配置、构建、六套 CTest 与四个无设备自检；**不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡**。
- 本机 0.25.0 完整运行为 274 组 221.68 秒；云端 241 秒（JUnit 口径）。跨机器差异不构成回归判据。云端 ProcessorTests 226.43 秒、本机约 205 秒，差异来自 runner 的 CPU 与磁盘。
- 本机的 `pluginval --strictness-level 5 --seed 0x1cb5a5`（`docs/pluginval-0.25.0.txt`）、四演示逐字节比对（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）、27 份缓存回归（`audio_bytes_exact: true`）与 96 张预览图都是本机产物，云端没有对应步骤。
- 真实声卡 60 秒满载机架采集（`docs/REALTIME-0.25.0.md`，11,250 次回调、p99 0.9077 ms / 预算 5.333 ms、超预算 0 次）只能在本机复现，云端不提供任何回调数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.25.0-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.25.0-PackageVerification.json`。
- 已知提示（非失败）：GitHub 对 `actions/checkout@11bd7190` 与 `actions/upload-artifact@ea165f8d` 给出 Node.js 20 弃用注解，仍强制以 Node.js 24 运行成功。下次改动工作流时一并升级这两个 action 的固定 SHA。
