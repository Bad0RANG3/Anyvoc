# Anyvoc 0.25.5 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**Stage 4B 合入 `main` 后的 head `ec12251370d0` 在云端成功完成**（运行 `46445754396`，第 30 次运行）。本次完成**六套 CTest 内部共 278 组**（Engine 82／Processor 157／Wavetable 12／Sfz 8／PresetLibrary 6／Spectral 13），以及实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**、MIDI 分配比较器 **27 项**四类独立的无设备自检。后四类不并入 CTest 组数。

结论只覆盖这一个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、预览图、字节回归或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 内容 |
| --- | --- |
| 源码 | [`ec12251370d0`](https://github.com/Bad0RANG3/Anyvoc/commit/ec12251370d0425f79fa4577b0d57a28ba8cc19b)（`Merge Stage 4B: the host-locked arpeggiator and clips`） |
| Actions | [`46445754396`](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46445754396)（run number 30，attempt 1） |
| Job | `141942603905`，`windows-2022`，runner `GitHub Actions 1000002369` |
| 结果 | `main` / `push`，`success`，11 个步骤全部 `success` |
| Run 创建（UTC） | 15:02:54 |
| Job 起止（UTC） | 15:02:57 – 15:16:47 |
| 时长 | **14 分 1 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`（`Verify dependency` 通过）；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` |

各步骤耗时（UTC）：`Set up job` 15:02:58–15:02:59、`Checkout source and pinned JUCE` 15:02:59–15:03:11、`Verify dependency` 15:03:11–15:03:12、`Configure` 15:03:12–15:04:20、`Build Release` 15:04:20–15:13:32（9 分 12 秒）、`Run all four test suites` 15:13:32–15:16:39（3 分 7 秒）、`Check profiler tooling without opening an audio device` 15:16:39–15:16:43、`Keep test evidence` 15:16:43–15:16:45、`Post Checkout source and pinned JUCE` 15:16:45–15:16:46、`Complete job` 15:16:46–15:16:46。

## 完整测试结果

| 程序 | 组数 | FAIL | JUnit 秒 | 程序自报 |
| --- | ---: | ---: | ---: | --- |
| EngineTests | 82 | 0 | 7.95389 | `Engine validation: 82 cases, 0 failure(s)` |
| ProcessorTests | 157 | 0 | 176.234 | `Processor validation: 157 cases, 0 failure(s)` |
| WavetableTests | 12 | 0 | 0.0553881 | `Wavetable validation: 12 cases, 0 failure(s)` |
| SfzTests | 8 | 0 | 0.40198 | `SFZ validation: 8 cases, 0 failure(s)` |
| PresetLibraryTests | 6 | 0 | 0.600126 | `Preset library validation: 6 cases, 0 failure(s)` |
| SpectralTests | 13 | 0 | 0.19508 | `Spectral validation: 13 cases, 0 failure(s)` |
| 合计 | **278** | **0** | 185（JUnit 取整） | — |

组数来自完整未截断 `LastTest.log` 的逐行统计：恰好 **278 行 `PASS `**、**0 行 `FAIL `**（全文件 398 行）。JUnit XML 的 `tests="6" failures="0" errors="0" skipped="0"`——JUnit 的 `tests` 属性是 CTest 目标数（6），不是用例总数；用例数只能从 `LastTest.log` 或各程序自报行取。**日志里含 `FAIL` 字样的行可能只是用例名的一部分，计数必须用 `^FAIL ` 前缀。**

Stage 4B 新增的用例在本次云端运行中同样通过：

Engine（82 组，与 0.25.0 相同，无新增）。

Processor（157 组，153 → 157）：`Arp follows the host grid, tempo changes, seeks and stops`、`Clip fires its notes on the bar grid`、`Clip ownership keeps an externally held key alive`、`Clip plays through the processor and survives undo and save`。同一轮里参数总数断言从 1,371 改为 1,375、schema 断言从 19 改为 20。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | **7 项 OK**（`Ran 7 tests in 0.097s`） |
| `Tests/MidiAllocationComparatorTests.py` | **27 项 OK**（`Ran 27 tests in 1.524s`） |
| `scripts/analyze_realtime_probe.py --self-test` | **20 项通过**，`"status": "PASS"` |
| `scripts/compare-cache-regression.py --self-test` | **12 项通过**，`"status": "PASS"` |

缓存比较器自检的输出与前几版**逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而每次不同（4,241 字节，本次 `b4d21a84…`）。

## 附件与归档

附件 `windows-test-evidence`，artifact id `15392021895`，14,001 字节，GitHub 公布的 digest 为 `sha256:9e6531897df5b727263cd194a8087a9668672d4dd3635ebaff1ee6e9042dc0d8`，下载后本地重算完全一致。已按仓库既有命名习惯**平铺**归档为 `docs/github-ci-0.25.5-<part>`，成员路径 `Testing/Temporary/*` 折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 字节 | sha256 |
| --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | 158 | `7bf09175b206eb13714be46c03a42a9dfa36b55c9ba7cf88dce7ff8434bd6953` |
| `Testing/Temporary/LastTest.log` | 25,529 | `219ec2becc3d880e3e8ad3ebb55fd07836d5d42d669ac6abfadb4d3b069cd907` |
| `test-results.xml` | 5,737 | `3c648cfd92241e53775c06ff023199e3e10173646fad779fe04d2f5d803ef36a` |
| `realtime-probe-analyzer-self-test.json` | 4,241 | `b4d21a844e155c91ca4ab4e182dcf8612a7262cc9f533333dfcb042586208c36` |
| `cache-comparator-self-test.json` | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | 1,180 | `87a5e55c191eea270c824d3af57dd6f05c2ea8d1d132207def43e48ce7960697` |
| `midi-allocation-comparator-tests.txt` | 4,643 | `94ead61cd7e2e92cbb84161a303917642d832060f4798c9fb6fb170cb1db854a` |
| 原始附件 zip | 14,001 | `9e6531897df5b727263cd194a8087a9668672d4dd3635ebaff1ee6e9042dc0d8` |

**登记范围**：本记录只覆盖 head `ec12251370d0` 这一次运行。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与本次相同。

## 与本地验收的边界

- 云端只证明这一个 head 能在干净 Windows runner 上完成 Release 配置、构建、六套 CTest 与四个无设备自检；**不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡**。
- 本机 0.25.5 完整运行为 278 组 236.68 秒；云端 185 秒（JUnit 口径）。跨机器差异不构成回归判据。云端 ProcessorTests 176.23 秒、本机约 205 秒，差异来自 runner 的 CPU 与磁盘。
- 本机的 `pluginval --strictness-level 5 --seed 0x1cb5a5`（`docs/pluginval-0.25.5.txt`）、四演示逐字节比对（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）、27 份缓存回归（`audio_bytes_exact: true`）与 97 张预览图都是本机产物，云端没有对应步骤。
- 真实声卡采集**本版未重跑**：沿用 0.25.0 的八槽满载机架数据（`docs/REALTIME-0.25.0.md`，11,250 次回调、p99 0.9077 ms / 预算 5.333 ms、超预算 0 次）。ARP 与 Clip 的音频线程开销在云端没有任何回调数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.25.5-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.25.5-PackageVerification.json`。
- 已知提示（非失败）：GitHub 对 `actions/checkout@11bd7190` 与 `actions/upload-artifact@ea165f8d` 给出 Node.js 20 弃用注解，仍强制以 Node.js 24 运行成功。下次改动工作流时一并升级这两个 action 的固定 SHA。