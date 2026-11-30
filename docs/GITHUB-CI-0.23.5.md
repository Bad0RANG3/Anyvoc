# Anyvoc 0.23.5 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**提交 `85edf36302ca07ceee4ba6210714a59ad50f28b0` 的运行 46332312413 成功完成。** Release 构建、五套 CTest 内部 **251 组（81／144／12／8／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项** 与 MIDI 分配比较器 **27 项** 全部通过。后四类为独立的无设备合成自检，不并入 251 组。

结论限于该完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval、多采样规模实测或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 本次证据 |
| --- | --- |
| 源码 | [完整提交 85edf363](https://github.com/Bad0RANG3/Anyvoc/commit/85edf36302ca07ceee4ba6210714a59ad50f28b0)（`Merge Stage 3B: SFZ multisample engine (0.23.5)`），含 `f1ff4fb` 的 0.23.5 发行提交 |
| Actions | [运行 46332312413](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413)，`main` / `push`，attempt 1，`success` |
| Job | [windows / 141564703724](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46332312413/job/141564703724)，`windows-2022`，`success`，18 分 41 秒 |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；Visual Studio 2022 x64 Release，开启测试与 `ANYVOC_BUILD_REALTIME_PROBE=ON` |
| Run 创建 | 2026-11-30 01:00:58 UTC（北京时间 09:00:58） |
| Job 起止 | 01:01:01–01:19:42 UTC（北京时间 09:01:01–09:19:42），18 分 41 秒 |

## 完整测试与工具结果

| 程序 | 完整 LastTest PASS | FAIL | JUnit 秒数 |
| --- | ---: | ---: | ---: |
| EngineTests | 81 | 0 | 12.2397 |
| ProcessorTests | 144 | 0 | 218.793 |
| WavetableTests | 12 | 0 | 0.0777606 |
| SfzTests | 8 | 0 | 0.766509 |
| PresetLibraryTests | 6 | 0 | 0.629767 |
| 合计 | **251** | **0** | **232.5067366** |

组数来自完整未截断 `LastTest.log` 的逐行统计（251 行 `PASS `），五套程序均输出 `Test Passed.`，并各自打印 `Engine validation: 81 cases`、`Processor validation: 144 cases`、`Wavetable validation: 12 cases`、`SFZ validation: 8 cases`、`Preset library validation: 6 cases`。JUnit XML 的 failure／error／disabled／skipped 均为 0，总耗时取整为 233 秒。**注意：日志里另有若干行含 `FAIL` 字样的是用例名的一部分**（如 `PASS SFZ import rejections are safe`），不是失败。

Stage 3B 新增的十三组用例在云端同样通过，逐条为：

Processor（5 组，139 → 144）：

- `SFZ import builds a playable multisample`
- `SFZ import rejections are safe`
- `Multisample state roundtrip embeds audio`
- `Multisample state rejections`
- `Source selector and multisample history`

SfzTests（8 组，全部为本轮新增目标）：

- `Minimal region, inheritance and key/velocity lookup`
- `Overlapping regions, implicit headers and precedence`
- `Loop modes, loop bounds and rejected loop values`
- `Path traversal, missing samples and undecodable audio`
- `Malformed values, unknown opcodes and unknown headers`
- `Note names and comment stripping`
- `File entry point, empty files and hard limits`
- `Documented opcode list matches the reader`

Engine 侧另有两组多采样用例（`Multisample key/velocity zones, zone tuning and loop windows` 与 `Multisample map replacement, empty maps and bounded zone lookup`）随 81 组一同通过。

## 无设备自检

| 工具 | 结果 |
| --- | --- |
| `Tests/RealtimeRunnerTests.py` | 7 项 OK（作业日志） |
| `Tests/MidiAllocationComparatorTests.py` | 27 项 OK（`midi-allocation-comparator-tests.txt`，4,643 字节） |
| `scripts/analyze_realtime_probe.py --self-test` | 通过（`realtime-probe-analyzer-self-test.json`，4,241 字节，20 项） |
| `scripts/compare-cache-regression.py --self-test` | 通过（`cache-comparator-self-test.json`，489 字节，12 项） |

## 附件与归档

附件 `windows-test-evidence`（id `15338882971`，13,052 字节，sha256 `f3128c159236c35f333e63b512a1eb3a58e20afad4b54f0cdeac642a2c3d2381`）已逐字节下载并解压，7 个成员归档于 `docs/github-ci-0.23.5/`：

| 成员 | 字节 |
| --- | ---: |
| `Testing/Temporary/LastTest.log` | 23,439 |
| `test-results.xml` | 4,893 |
| `realtime-runner-tests.txt` | 1,180 |
| `midi-allocation-comparator-tests.txt` | 4,643 |
| `realtime-probe-analyzer-self-test.json` | 4,241 |
| `cache-comparator-self-test.json` | 489 |
| 原始附件 `windows-test-evidence.zip` | 13,052 |

## 与本地验收的边界

- 云端只证明该 head 能在干净 Windows runner 上完成 Release 配置、构建、五套 CTest 与四个无设备自检；不运行 pluginval、不生成预览图、不比较演示 WAV，也不接触声卡。
- 本机 0.23.5 的 251 组耗时 206.12 秒，云端 232.51 秒，差异来自 runner 性能，不构成回归。
- 多采样规模（64 区域／≥50 MB）的内存峰值、加载耗时与 16 复音实时回调耗时**仍未实测**，云端对此没有任何数据。
- 真人听音、外接 MIDI／MPE、ASIO 独占、DAW 工程重开与独立版退出重启仍未验收；本文件不改变这些结论。
