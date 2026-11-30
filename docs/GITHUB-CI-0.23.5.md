# Anyvoc 0.23.5 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**三次推送的 head 都在云端成功完成**：发行提交合入后的 `85edf363`（运行 `46332312413`）、归档提交 `68cbd723`（运行 `46334896965`）与打包脚本修复提交 `606b7c6`（运行 `46337469804`）。三次都完成了 Release 构建、五套 CTest 内部 **251 组（81／144／12／8／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项** 与 MIDI 分配比较器 **27 项**。后四类为独立的无设备合成自检，不并入 251 组。

结论限于这三个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval、多采样规模实测或 DAW 验收通过**。

## 三次运行的身份与时间

| 项目 | 第一次（发行 head） | 第二次（归档 head） | 第三次（打包修复 head） |
| --- | --- | --- | --- |
| 源码 | [85edf363](https://github.com/Bad0RANG3/Anyvoc/commit/85edf36302ca07ceee4ba6210714a59ad50f28b0)（`Merge Stage 3B: SFZ multisample engine (0.23.5)`） | [68cbd723](https://github.com/Bad0RANG3/Anyvoc/commit/68cbd723845dec1fa9efa1a8950d2b03e5b53930)（`Archive 0.23.5 cloud CI evidence and record the verdict`） | [606b7c6](https://github.com/Bad0RANG3/Anyvoc/commit/606b7c62a5b6b7bffd21736915fc189203545b57)（`Archive the second 0.23.5 cloud run and make repackaging reproducible`） |
| Actions | [46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413) | [46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965) | [46337469804](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46337469804) |
| Job | `141564703724` | `141572847552` | `141581030093` |
| 结果 | `main`/`push`/attempt 1，`success` | 同左，`success` | 同左，`success` |
| Run 创建（UTC） | 01:00:58 | 01:26:25 | 01:52:50 |
| Job 起止（UTC） | 01:01:01–01:19:42 | 01:26:27–01:41:12 | 01:52:54–02:12:33 |
| 时长 | **18 分 41 秒** | **14 分 45 秒** | **19 分 39 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` | 同左 | 同左 |

## 完整测试结果

| 程序 | 第一次 PASS | 第二次 PASS | 第三次 PASS | FAIL | 一／二／三 JUnit 秒 |
| --- | ---: | ---: | ---: | ---: | --- |
| EngineTests | 81 | 81 | 81 | 0 | 12.2397 / 9.64888 / 12.517 |
| ProcessorTests | 144 | 144 | 144 | 0 | 218.793 / 177.265 / 233 |
| WavetableTests | 12 | 12 | 12 | 0 | 0.0777606 / 0.0649497 / 0.0801277 |
| SfzTests | 8 | 8 | 8 | 0 | 0.766509 / 0.739769 / 0.835007 |
| PresetLibraryTests | 6 | 6 | 6 | 0 | 0.629767 / 0.640987 / 0.630445 |
| 合计 | **251** | **251** | **251** | **0** | **232.5067366 / 188.3596 / 247.063** |

组数来自完整未截断 `LastTest.log` 的逐行统计：三次都恰好 **251 行 `PASS `**，且**三次的逐行用例名集合完全相同**（`Compare-Object` 两两无差异）；五套程序各自打印 `Engine validation: 81 cases`、`Processor validation: 144 cases`、`Wavetable validation: 12 cases`、`SFZ validation: 8 cases`、`Preset library validation: 6 cases`。JUnit XML 的 failure／error／disabled／skipped 均为 0。三个 head 之间只有 CI 证据与打包脚本的差异，用例集合不变符合预期。**日志里含 `FAIL` 字样的行可能只是用例名的一部分**（如 `PASS SFZ import rejections are safe`），计数必须用 `^PASS ` 前缀。

Stage 3B 新增的十三组用例在三次云端运行中同样通过：

Processor（5 组，139 → 144）：`SFZ import builds a playable multisample`、`SFZ import rejections are safe`、`Multisample state roundtrip embeds audio`、`Multisample state rejections`、`Source selector and multisample history`。

SfzTests（8 组，全部为本轮新增目标）：`Minimal region, inheritance and key/velocity lookup`、`Overlapping regions, implicit headers and precedence`、`Loop modes, loop bounds and rejected loop values`、`Path traversal, missing samples and undecodable audio`、`Malformed values, unknown opcodes and unknown headers`、`Note names and comment stripping`、`File entry point, empty files and hard limits`、`Documented opcode list matches the reader`。

Engine 侧另有两组多采样用例（`Multisample key/velocity zones, zone tuning and loop windows` 与 `Multisample map replacement, empty maps and bounded zone lookup`）随 81 组一同通过。

## 无设备自检

| 工具 | 第一次 | 第二次 | 第三次 |
| --- | --- | --- | --- |
| `Tests/RealtimeRunnerTests.py` | 7 项 OK | 7 项 OK（0.141 秒） | 7 项 OK（0.192 秒） |
| `Tests/MidiAllocationComparatorTests.py` | 27 项 OK | 27 项 OK | 27 项 OK（2.954 秒） |
| `scripts/analyze_realtime_probe.py --self-test` | 20 项通过 | 20 项、0 失败 | 20 项、0 失败（`02:12:21Z`） |
| `scripts/compare-cache-regression.py --self-test` | 12 项通过 | 12 项 | 12 项 |

三次的 `cache-comparator-self-test.json` **逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而不同（4,241 字节）。

## 附件与归档

三次附件都叫 `windows-test-evidence`，均为 7 个成员，都已逐字节下载、解压并核对。按仓库既有命名习惯（与 `docs/github-ci-0.23.0-*` 一致）**平铺**归档：第一次 `docs/github-ci-0.23.5-<part>`，第二次 `docs/github-ci-0.23.5-run2-<part>`，第三次 `docs/github-ci-0.23.5-run3-<part>`。成员路径 `Testing/Temporary/*` 在归档名里折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 第一次（字节／sha256） | 第二次 | 第三次 |
| --- | --- | --- | --- |
| `Testing/Temporary/CTestCostData.txt` | 134 / `497c1b49…` | 134 / `0a126c8c…` | 129 / `4cd73282…` |
| `Testing/Temporary/LastTest.log` | 23,439 / `56b61588…` | 23,439 / `a8509bbb…` | 23,439 / `b404accd…` |
| `test-results.xml` | 4,893 / `cdbc13cc…` | 4,893 / `be30db72…` | 4,888 / `0cd72b7f…` |
| `realtime-probe-analyzer-self-test.json` | 4,241 / `9b4e1d78…` | 4,241 / `089b715d…` | 4,241 / `29dae23a…` |
| `cache-comparator-self-test.json` | 489 / `e545127e…` | 489 / 同左 | 489 / 同左 |
| `realtime-runner-tests.txt` | 1,180 / `998df9c9…` | 1,180 / `047696d1…` | 1,180 / `f1ada932…` |
| `midi-allocation-comparator-tests.txt` | 4,643 / `0f99418e…` | 4,643 / `b4b0e7c3…` | 4,643 / `6959134d…` |
| 原始附件 zip | 13,052 / `f3128c15…`（id `15338882971`） | 13,058 / `710c6c5c…`（id `15340490433`） | 13,039 / `d09a39bb…`（id `15341421149`） |

三个 zip 的字节数与 GitHub artifact API 公布的 `sha256:` digest 逐一相符。

**登记范围**：本记录只覆盖上述三个 head。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与这三个 head 相同。

## 与本地验收的边界

- 云端只证明这三个 head 能在干净 Windows runner 上完成 Release 配置、构建、五套 CTest 与四个无设备自检；不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡。
- 本机 0.23.5 当时 251 组耗时 206.12 秒（音频预算修复后为 252 组、216.29 秒），三次云端分别为 232.51、188.36、247.06 秒；跨机器差异不构成回归判据。
- 多采样规模已在本地做离线实测（--multisample-scale：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 wall/audio = 0.0718），但云端**不运行**该模式，也不提供任何声卡回调数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.23.5-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.23.5-PackageVerification.json`。
