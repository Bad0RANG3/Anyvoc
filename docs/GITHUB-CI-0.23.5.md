# Anyvoc 0.23.5 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**四次推送的 head 都在云端成功完成**：发行提交合入后的 `85edf363`（运行 `46332312413`）、归档提交 `68cbd723`（运行 `46334896965`）、打包脚本修复提交 `606b7c6`（运行 `46337469804`），以及**音频预算修复与规模实测提交 `b586b81`（运行 `46345075854`）**。前三次各完成五套 CTest 内部 **251 组（81／144／12／8／6）**，第四次为 **252 组（81／145／12／8／6）**；四次都完成实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**与 MIDI 分配比较器 **27 项**。后四类为独立的无设备合成自检，不并入 CTest 组数。

结论限于这四个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、多采样规模实测或 DAW 验收通过**。

## 四次运行的身份与时间

| 项目 | 第一次（发行 head） | 第二次（归档 head） | 第三次（打包修复 head） | 第四次（音频预算 head） |
| --- | --- | --- | --- | --- |
| 源码 | [85edf363](https://github.com/Bad0RANG3/Anyvoc/commit/85edf36302ca07ceee4ba6210714a59ad50f28b0)（`Merge Stage 3B: SFZ multisample engine (0.23.5)`） | [68cbd723](https://github.com/Bad0RANG3/Anyvoc/commit/68cbd723845dec1fa9efa1a8950d2b03e5b53930)（`Archive 0.23.5 cloud CI evidence and record the verdict`） | [606b7c6](https://github.com/Bad0RANG3/Anyvoc/commit/606b7c62a5b6b7bffd21736915fc189203545b57)（`Archive the second 0.23.5 cloud run and make repackaging reproducible`） | [b586b81](https://github.com/Bad0RANG3/Anyvoc/commit/b586b811d64e4bf136b1cc9b7a5284aa76a7559d)（`Stage 3B: make the audio budget import-time exact and measure scale`） |
| Actions | [46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413) | [46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965) | [46337469804](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46337469804) | [46345075854](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46345075854) |
| Job | `141564703724` | `141572847552` | `141581030093` | `141605363305` |
| 结果 | `main`/`push`，`success` | 同左，`success` | 同左，`success` | 同左，`success` |
| Run 创建（UTC） | 01:00:58 | 01:26:25 | 01:52:50 | 03:07:38 |
| Job 起止（UTC） | 01:01:01–01:19:42 | 01:26:27–01:41:12 | 01:52:54–02:12:33 | 03:07:41–03:25:36 |
| 时长 | **18 分 41 秒** | **14 分 45 秒** | **19 分 39 秒** | **17 分 55 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` | 同左 | 同左 | 同左 |

## 完整测试结果

| 程序 | 一 | 二 | 三 | 四 | FAIL | 一／二／三／四 JUnit 秒 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| EngineTests | 81 | 81 | 81 | 81 | 0 | 12.2397 / 9.64888 / 12.517 / 12.47 |
| ProcessorTests | 144 | 144 | 144 | **145** | 0 | 218.793 / 177.265 / 233 / 222.52 |
| WavetableTests | 12 | 12 | 12 | 12 | 0 | 0.0777606 / 0.0649497 / 0.0801277 / 0.08 |
| SfzTests | 8 | 8 | 8 | 8 | 0 | 0.766509 / 0.739769 / 0.835007 / 0.89 |
| PresetLibraryTests | 6 | 6 | 6 | 6 | 0 | 0.629767 / 0.640987 / 0.630445 / 0.63 |
| 合计 | **251** | **251** | **251** | **252** | **0** | 232.51 / 188.36 / 247.06 / **236.0** |

组数来自完整未截断 `LastTest.log` 的逐行统计：前三次都恰好 **251 行 `PASS `**，第四次 **252 行**；五套程序各自打印 `Engine validation: 81 cases`、`Processor validation: 145 cases`、`Wavetable validation: 12 cases`、`SFZ validation: 8 cases`、`Preset library validation: 6 cases`（第四次）。JUnit XML 的 failure／error／disabled／skipped 均为 0。**日志里含 `FAIL` 字样的行可能只是用例名的一部分**（如 `PASS SFZ import rejections are safe`），计数必须用 `^PASS ` 前缀。

Stage 3B 新增的用例在四次云端运行中同样通过：

Processor（5 组，139 → 144）：`SFZ import builds a playable multisample`、`SFZ import rejections are safe`、`Multisample state roundtrip embeds audio`、`Multisample state rejections`、`Source selector and multisample history`；第四次再加 **`Multisample audio budgets`**（144 → 145），它锁住「导入判据 = 恢复判据」这条不变量。

SfzTests（8 组，全部为本轮新增目标）：`Minimal region, inheritance and key/velocity lookup`、`Overlapping regions, implicit headers and precedence`、`Loop modes, loop bounds and rejected loop values`、`Path traversal, missing samples and undecodable audio`、`Malformed values, unknown opcodes and unknown headers`、`Note names and comment stripping`、`File entry point, empty files and hard limits`、`Documented opcode list matches the reader`。

Engine 侧另有两组多采样用例（`Multisample key/velocity zones, zone tuning and loop windows` 与 `Multisample map replacement, empty maps and bounded zone lookup`）随 81 组一同通过。

## 无设备自检

| 工具 | 第一次 | 第二次 | 第三次 | 第四次 |
| --- | --- | --- | --- | --- |
| `Tests/RealtimeRunnerTests.py` | 7 项 OK | 7 项 OK（0.141 秒） | 7 项 OK（0.192 秒） | 7 项 OK |
| `Tests/MidiAllocationComparatorTests.py` | 27 项 OK | 27 项 OK | 27 项 OK（2.954 秒） | 27 项 OK |
| `scripts/analyze_realtime_probe.py --self-test` | 20 项通过 | 20 项、0 失败 | 20 项、0 失败（`02:12:21Z`） | 20 项、0 失败 |
| `scripts/compare-cache-regression.py --self-test` | 12 项通过 | 12 项 | 12 项 | 12 项 |

四次的 `cache-comparator-self-test.json` **逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而不同（4,241 字节）。

## 附件与归档

四次附件都叫 `windows-test-evidence`，均为 7 个成员，都已逐字节下载、解压并核对。按仓库既有命名习惯（与 `docs/github-ci-0.23.0-*` 一致）**平铺**归档：第一次 `docs/github-ci-0.23.5-<part>`，第二次 `-run2-<part>`，第三次 `-run3-<part>`，第四次 `-run4-<part>`。成员路径 `Testing/Temporary/*` 在归档名里折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 一（字节／sha256） | 二 | 三 | 四 |
| --- | --- | --- | --- | --- |
| `Testing/Temporary/CTestCostData.txt` | 134 / `497c1b49…` | 134 / `0a126c8c…` | 129 / `4cd73282…` | 133 / `e9509ff4…` |
| `Testing/Temporary/LastTest.log` | 23,439 / `56b61588…` | 23,439 / `a8509bbb…` | 23,439 / `b404accd…` | 23,471 / `d517f882…` |
| `test-results.xml` | 4,893 / `cdbc13cc…` | 4,893 / `be30db72…` | 4,888 / `0cd72b7f…` | 4,892 / `958eaafc…` |
| `realtime-probe-analyzer-self-test.json` | 4,241 / `9b4e1d78…` | 4,241 / `089b715d…` | 4,241 / `29dae23a…` | 4,241 / `70656b3e…` |
| `cache-comparator-self-test.json` | 489 / `e545127e…` | 489 / 同左 | 489 / 同左 | 489 / 同左 |
| `realtime-runner-tests.txt` | 1,180 / `998df9c9…` | 1,180 / `047696d1…` | 1,180 / `f1ada932…` | 1,180 / `6eec6aba…` |
| `midi-allocation-comparator-tests.txt` | 4,643 / `0f99418e…` | 4,643 / `b4b0e7c3…` | 4,643 / `6959134d…` | 4,643 / `f162d990…` |
| 原始附件 zip | 13,052 / `f3128c15…`（id `15338882971`） | 13,058 / `710c6c5c…`（id `15340490433`） | 13,039 / `d09a39bb…`（id `15341421149`） | 13,056 / `380f2923…`（id `15344467402`） |

四个 zip 的字节数与 GitHub artifact API 公布的 `sha256:` digest 逐一相符。

**登记范围**：本记录只覆盖上述四个 head。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与第四次相同。

## 与本地验收的边界

- 云端只证明这四个 head 能在干净 Windows runner 上完成 Release 配置、构建、五套 CTest 与四个无设备自检；不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡。
- 本机 0.23.5 前后两次完整运行分别为 251 组 206.12 秒与 252 组 216.29 秒；四次云端分别为 232.51、188.36、247.06、236.0 秒。跨机器差异不构成回归判据。
- 多采样规模已在本地做离线实测（`--multisample-scale`：64 键区／58.6 MB 源库、导入 1.20 秒、峰值工作集增量 27.8 MB、16 复音 `wall/audio = 0.0718`），但云端**不运行**该模式，也不提供任何声卡回调数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.23.5-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.23.5-PackageVerification.json`。
