# Anyvoc 0.23.5 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**两次推送的 head 都在云端成功完成**：发行提交合入后的 `85edf363`（运行 `46332312413`）与归档提交 `68cbd723`（运行 `46334896965`）。两次都完成了 Release 构建、五套 CTest 内部 **251 组（81／144／12／8／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项** 与 MIDI 分配比较器 **27 项**。后四类为独立的无设备合成自检，不并入 251 组。

结论限于这两个完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval、多采样规模实测或 DAW 验收通过**。

## 两次运行的身份与时间

| 项目 | 第一次（发行 head） | 第二次（归档 head） |
| --- | --- | --- |
| 源码 | [完整提交 85edf363](https://github.com/Bad0RANG3/Anyvoc/commit/85edf36302ca07ceee4ba6210714a59ad50f28b0)（`Merge Stage 3B: SFZ multisample engine (0.23.5)`），含 `f1ff4fb` 的 0.23.5 发行提交 | [完整提交 68cbd723](https://github.com/Bad0RANG3/Anyvoc/commit/68cbd723845dec1fa9efa1a8950d2b03e5b53930)（`Archive 0.23.5 cloud CI evidence and record the verdict`），只增加 CI 证据与文档表述 |
| Actions | [运行 46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413)，`main` / `push`，attempt 1，`success` | [运行 46334896965](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965)，`main` / `push`，attempt 1，`success` |
| Job | [windows / 141564703724](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413/job/141564703724)，`windows-2022`，`success` | [windows / 141572847552](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46334896965/job/141572847552)，`windows-2022`，`success` |
| Run 创建 | 2026-11-30 01:00:58 UTC（北京时间 09:00:58） | 2026-11-30 01:26:25 UTC（北京时间 09:26:25） |
| Job 起止 | 01:01:01–01:19:42 UTC，18 分 41 秒 | 01:26:27–01:41:12 UTC，**14 分 45 秒** |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；VS 2022 x64 Release，`ANYVOC_BUILD_TESTS=ON`、`ANYVOC_BUILD_REALTIME_PROBE=ON` | 同左 |

## 完整测试结果

| 程序 | 第一次 PASS | 第二次 PASS | FAIL | 第一次 JUnit 秒 | 第二次 JUnit 秒 |
| --- | ---: | ---: | ---: | ---: | ---: |
| EngineTests | 81 | 81 | 0 | 12.2397 | 9.64888 |
| ProcessorTests | 144 | 144 | 0 | 218.793 | 177.265 |
| WavetableTests | 12 | 12 | 0 | 0.0777606 | 0.0649497 |
| SfzTests | 8 | 8 | 0 | 0.766509 | 0.739769 |
| PresetLibraryTests | 6 | 6 | 0 | 0.629767 | 0.640987 |
| 合计 | **251** | **251** | **0** | **232.5067366** | **188.3596** |

组数来自完整未截断 `LastTest.log` 的逐行统计：两次都恰好 **251 行 `PASS `**，且**逐行用例名集合完全相同**（`Compare-Object` 无差异）；五套程序各自打印 `Engine validation: 81 cases`、`Processor validation: 144 cases`、`Wavetable validation: 12 cases`、`SFZ validation: 8 cases`、`Preset library validation: 6 cases`。JUnit XML 的 failure／error／disabled／skipped 均为 0。第二次 233 秒整（第一次取整也是 233 秒），但分项秒数明显更短，差异来自 runner 负载与本机时基，不构成回归。**日志里含 `FAIL` 字样的行可能只是用例名的一部分**（如 `PASS SFZ import rejections are safe`），计数必须用 `^PASS ` 前缀。

Stage 3B 新增的十三组用例在两次云端运行中同样通过：

Processor（5 组，139 → 144）：`SFZ import builds a playable multisample`、`SFZ import rejections are safe`、`Multisample state roundtrip embeds audio`、`Multisample state rejections`、`Source selector and multisample history`。

SfzTests（8 组，全部为本轮新增目标）：`Minimal region, inheritance and key/velocity lookup`、`Overlapping regions, implicit headers and precedence`、`Loop modes, loop bounds and rejected loop values`、`Path traversal, missing samples and undecodable audio`、`Malformed values, unknown opcodes and unknown headers`、`Note names and comment stripping`、`File entry point, empty files and hard limits`、`Documented opcode list matches the reader`。

Engine 侧另有两组多采样用例（`Multisample key/velocity zones, zone tuning and loop windows` 与 `Multisample map replacement, empty maps and bounded zone lookup`）随 81 组一同通过。

## 无设备自检

| 工具 | 第一次 | 第二次 |
| --- | --- | --- |
| `Tests/RealtimeRunnerTests.py` | 7 项 OK（0.172 秒级） | 7 项 OK，`Ran 7 tests in 0.141s` |
| `Tests/MidiAllocationComparatorTests.py` | 27 项 OK | 27 项 OK，`midi-allocation-comparator-tests.txt` 4,643 字节 |
| `scripts/analyze_realtime_probe.py --self-test` | 20 项通过 | `status=PASS`、20 项、0 失败，`generated_utc=2026-11-30T01:41:02Z` |
| `scripts/compare-cache-regression.py --self-test` | 12 项通过 | `status=PASS`、12 项 |

两次的 `cache-comparator-self-test.json` **逐字节相同**（489 字节，sha256 `e545127e…`）；分析器自检因写入生成时间而不同（4,241 字节，第一次 `9b4e1d78…`、第二次 `089b715d…`）。

## 附件与归档

两次附件都叫 `windows-test-evidence`，7 个成员，均已逐字节下载、解压并核对。

| 成员 | 第一次字节／sha256 | 第二次字节／sha256 |
| --- | --- | --- |
| `Testing/Temporary/CTestCostData.txt` | 134 / `497c1b49d089a5b22145cb10fe428a5dc8444a0d2aa971ab6e07193424afa968` | 134 / `0a126c8c36f2877d366b632b37a417ecec29de6b6aef384a649514ce8a31b810` |
| `Testing/Temporary/LastTest.log` | 23,439 / `56b61588afc5c49c2fffc108d255973e53f429797c24f973c2316830aee19a18` | 23,439 / `a8509bbb43d9fa8585e6e0ba53abc9de88dba0bf47c8eb390feb21baf0062215` |
| `test-results.xml` | 4,893 / `cdbc13cc518b833b95bbd3966b0ab154496a7b9cee2e575e94df1e34e7466f9c` | 4,893 / `be30db7221af1041a0fdb01be0c31cde8f57f4fc5d9a65be18fb2952a42b134b` |
| `realtime-probe-analyzer-self-test.json` | 4,241 / `9b4e1d7836b7b8cde1a68967d356237ef999ccb3c7c72477abe2e448a1b56c02` | 4,241 / `089b715d8abbf4f3b5668068cbcb1ae4894bf54006de603f155e4f15cf521d56` |
| `cache-comparator-self-test.json` | 489 / `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` | 489 / 同左（逐字节相同） |
| `realtime-runner-tests.txt` | 1,180 / `998df9c9310065624b4b5a0fe29d63059c05e64abf715bfa29c62ec16b415837` | 1,180 / `047696d1639e1a2250002c20b5ae07061541653793481d5ef9261818959dbc8f` |
| 原始附件 zip | 13,052 / `f3128c159236c35f333e63b512a1eb3a58e20afad4b54f0cdeac642a2c3d2381`（id `15338882971`） | 13,058 / `710c6c5ccf8646bd54f93bfb7f67d366799942d594d1639e24bbf8dcd71b57c5`（id `15340490433`，API `digest` 一致） |

按仓库既有命名习惯（与 `docs/github-ci-0.23.0-*` 一致）**平铺**归档，第一次 8 个文件为 `docs/github-ci-0.23.5-<part>`，第二次 8 个文件为 `docs/github-ci-0.23.5-run2-<part>`。成员路径 `Testing/Temporary/*` 在归档名里折叠为 `LastTest.log`、`CTestCostData.txt`。

## 与本地验收的边界

- 云端只证明这两个 head 能在干净 Windows runner 上完成 Release 配置、构建、五套 CTest 与四个无设备自检；不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡。
- 本机 0.23.5 的 251 组耗时 206.12 秒，两次云端分别为 232.51 与 188.36 秒；跨机器差异不构成回归判据。
- 多采样规模（64 区域／≥50 MB）的内存峰值、加载耗时与 16 复音实时回调耗时**仍未实测**，云端对此没有任何数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
- `dist/Anyvoc-0.23.5-Windows` 与两个 ZIP 是本机构建后打包的产物，与云端工件不是同一份二进制；包校验以 `dist/Anyvoc-0.23.5-PackageVerification.json` 为准。
