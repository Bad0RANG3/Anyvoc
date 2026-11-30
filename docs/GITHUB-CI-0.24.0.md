# Anyvoc 0.24.0 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**Stage 3C 合入 `main` 后的 head `38204c43` 在云端成功完成**（运行 `46375884843`，第 28 次运行）。本次完成**六套 CTest 内部共 269 组**（Engine 81／Processor 149／Wavetable 12／SFZ 8／PresetLibrary 6／Spectral 13），以及实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**、MIDI 分配比较器 **27 项**四项独立的无设备自检。后四类不并入 CTest 组数。

结论只覆盖这一个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调、pluginval、多采样规模实测或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 内容 |
| --- | --- |
| 源码 | [38204c43](https://github.com/Bad0RANG3/Anyvoc/commit/38204c43779926bbbf1f92507b9722f591505acf)（`Merge Stage 3C: the spectral source`） |
| Actions | [46375884843](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46375884843)（run number 28，attempt 1） |
| Job | `141703163970`，`windows-2022`，runner `GitHub Actions 1000002365` |
| 结果 | `main` / `push`，`success`，8 个步骤全部 `success` |
| Run 创建（UTC） | 07:43:08 |
| Job 起止（UTC） | 07:43:11 – 08:03:15 |
| 时长 | **20 分 4 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`（`Verify dependency` 通过）；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` |

各步骤耗时（UTC）：Configure 07:43:32–07:45:09、Build Release 07:45:09–07:58:45（13 分 36 秒）、CTest 07:58:45–08:03:03（4 分 18 秒）、工具自检 08:03:03–08:03:10、上传工件 08:03:10–08:03:12。

## 完整测试结果

| 程序 | 组数 | FAIL | JUnit 秒 | 程序自报 |
| --- | ---: | ---: | ---: | --- |
| EngineTests | 81 | 0 | 11.5502 | `Engine validation: 81 cases, 0 failure(s)` |
| ProcessorTests | 149 | 0 | 244.817 | `Processor validation: 149 cases, 0 failure(s)` |
| WavetableTests | 12 | 0 | 0.0812939 | `Wavetable validation: 12 cases, 0 failure(s)` |
| SfzTests | 8 | 0 | 0.702937 | `SFZ validation: 8 cases, 0 failure(s)` |
| PresetLibraryTests | 6 | 0 | 0.615183 | `Preset library validation: 6 cases, 0 failure(s)` |
| SpectralTests | 13 | 0 | 0.314996 | `Spectral validation: 13 cases, 0 failure(s)` |
| 合计 | **269** | **0** | 258（JUnit 取整） | — |

组数来自完整未截断 `LastTest.log` 的逐行统计：恰好 **269 行 `PASS `**、**0 行 `FAIL `**。JUnit XML 的 `tests="6" failures="0" errors="0" skipped="0"`——JUnit 的 `tests` 属性是 CTest 目标数（6），不是用例总数；用例数只能从 `LastTest.log` 或各程序自报行取。**日志里含 `FAIL` 字样的行可能只是用例名的一部分，计数必须用 `^FAIL ` 前缀。**

Stage 3C 新增的用例在本次云端运行中同样通过：

Spectral（13 组，本轮全新目标）：`Pure tone keeps its frequency`、`Two tones stay separate`、`Sweep tracks the head position`、`Pulse train keeps its harmonics`、`Position scans without moving pitch`、`Speed changes duration not pitch`、`Formant and tilt shape the tone`、`Silence and short input are handled`、`Cache rejects invalid geometry`、`Reset clears the ring`、`Sixteen voices stay bounded`、`Quantised phases stay usable`、`Analysis is deterministic`。

Processor（149 组，145 → 149）：新增 `Spectral mode analyses and plays`、`Spectral state roundtrip rebuilds the analysis`、`Spectral state rejections` 与 `SFZ region amp envelope applies per region`。同一轮里 `testSourceModeEditorAndHistory` 的判据从四态改为五态。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | **7 项 OK**（`Ran 7 tests in 0.124s`） |
| `Tests/MidiAllocationComparatorTests.py` | **27 项 OK**（`Ran 27 tests in 2.093s`） |
| `scripts/analyze_realtime_probe.py --self-test` | **20 项通过**，`"status": "PASS"` |
| `scripts/compare-cache-regression.py --self-test` | **12 项通过**，`"status": "PASS"` |

缓存比较器自检的输出与前几版**逐字节相同**（489 字节，sha256 `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f`）；分析器自检因写入生成时间而每次不同（4,241 字节，本次 `fdf9c772…`）。

## 附件与归档

附件 `windows-test-evidence`，artifact id `15358135268`，13,805 字节，GitHub 公布的 digest 为 `sha256:00fd496e10bb7cd2dca91a37ab4215ab035c3d65d7e2cb7487b4308c7743b7e8`，下载后本地重算完全一致。已按仓库既有命名习惯**平铺**归档为 `docs/github-ci-0.24.0-<part>`，成员路径 `Testing/Temporary/*` 折叠为 `LastTest.log`、`CTestCostData.txt`。

| 成员 | 字节 | sha256 |
| --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | 160 | `fece3991d024fc25c935c7dcf6f7c65296106da71e21a83c75b950f9c4534159` |
| `Testing/Temporary/LastTest.log` | 24,950 | `add947857880b92f0d6160897cc3a0c335c015113a2907b4b1c3ebb28561e1af` |
| `test-results.xml` | 5,737 | `58d03f2fae7b60924a2171a88f2c4286f4b190c516dcc7110cc4c064e623d165` |
| `realtime-probe-analyzer-self-test.json` | 4,241 | `fdf9c77263bf93637e01f0242b3d41acd496df1a901cd828a52676479fcc7fa0` |
| `cache-comparator-self-test.json` | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | 1,180 | `c4257a118c2411e891f81952322e75985e9d0f964fc0a1e2cd97e8ddec34ea6d` |
| `midi-allocation-comparator-tests.txt` | 4,643 | `aee62c1458023d04450ee3c8ab36be6a62d0e62cd1e2eb44c6090f8b5b54be29` |
| 原始附件 zip | 13,805 | `00fd496e10bb7cd2dca91a37ab4215ab035c3d65d7e2cb7487b4308c7743b7e8` |

**登记范围**：本记录只覆盖 head `38204c43` 这一次运行。此后仅增删文档与 CI 证据的提交不再逐一登记——若继续把每次运行写回文档，文档改动本身又会触发下一次运行，永远收敛不了；其结论以仓库 Actions 页面为准，且用例集合按定义与本次相同。

## 与本地验收的边界

- 云端只证明这一个 head 能在干净 Windows runner 上完成 Release 配置、构建、六套 CTest 与四个无设备自检；**不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡**。
- 本机 0.24.0 完整运行为 269 组 213.01 秒；云端 258 秒（JUnit 口径）。跨机器差异不构成回归判据。云端 ProcessorTests 244.82 秒、本机 205.90–206.16 秒，差异来自 runner 的 CPU 与磁盘。
- 本机的 `pluginval --strictness-level 5 --seed 0x1cb5a5`（`docs/pluginval-0.24.0.txt`）、四演示逐字节比对（`3140a289`／`29a826a0`／`4885d2a3`／`1d5e9aa5`）、27 份缓存回归（`audio_bytes_exact: true`）与 95 张预览图都是本机产物，云端没有对应步骤。
- 真实声卡 60 秒频谱采集（`docs/REALTIME-0.24.0.md`，11,250 次回调、p99 3.0434 ms / 预算 5.333 ms）只能在本机复现，云端不提供任何回调数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.24.0-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；两者的文件数与 SHA-256 会随包内文档改动而变化，权威数字只取包外 `dist/Anyvoc-0.24.0-PackageVerification.json`。
- 已知提示（非失败）：GitHub 对 `actions/checkout@11bd7190` 与 `actions/upload-artifact@ea165f8d` 给出 Node.js 20 弃用注解，仍强制以 Node.js 24 运行成功。下次改动工作流时一并升级这两个 action 的固定 SHA。
