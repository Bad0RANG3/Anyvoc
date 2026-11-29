# Anyvoc 0.22.0 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**提交 `7f6d8da3e00d7d76112e44772009841a92fc4baa` 的运行 46295228019 成功完成。** Release 构建、四套 CTest 内部 **230 组（78／136／10／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**及 MIDI 分配比较器 **27 项**全部通过。后四类为独立的无设备合成自检，不并入 230 组。

结论限于该完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval 或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 本次证据 |
| --- | --- |
| 源码 | [完整提交 7f6d8da3](https://github.com/Bad0RANG3/Anyvoc/commit/7f6d8da3e00d7d76112e44772009841a92fc4baa)（`Merge feat/stage2-mod-targets (0.22.0)`，含 `3c4ecf1` 的 0.22.0 发行提交） |
| Actions | [运行 46295228019](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46295228019)，`main` / `push`，attempt 1，`success` |
| Job | [windows / 141447576632](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46295228019/job/141447576632)，`windows-2022`，`success`，16 分 31 秒 |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；Visual Studio 2022 x64 Release，开启测试与 `ANYVOC_BUILD_REALTIME_PROBE=ON` |
| Run 创建 | 2026-11-29 18:26:23 UTC（北京时间 2026-11-30 02:26:23） |
| Job 起止 | 18:26:26–18:42:57 UTC（北京时间 02:26:26–02:42:57），16 分 31 秒 |
| 配置 | 18:26:49–18:28:33 UTC，成功 |
| Release 构建 | 18:28:33–18:38:59 UTC，成功 |
| 四套 CTest | 18:38:59–18:42:45 UTC，成功 |
| 无设备工具检查 | 18:42:45–18:42:53 UTC，成功 |
| 附件上传 | 18:42:53–18:42:54 UTC，成功 |

## 完整测试与工具结果

| 程序 | 完整 LastTest PASS | FAIL | JUnit 秒数 |
| --- | ---: | ---: | ---: |
| EngineTests | 78 | 0 | 11.8954 |
| ProcessorTests | 136 | 0 | 212.579 |
| WavetableTests | 10 | 0 | 0.0688635 |
| PresetLibraryTests | 6 | 0 | 0.632537 |
| 合计 | **230** | **0** | **225.1763012** |

组数来自完整未截断 `LastTest.log` 的逐行统计，四套程序均输出 `Test Passed.`，并各自打印 `Engine validation: 78 cases`、`Processor validation: 136 cases`、`Wavetable validation: 10 cases`、`Preset library validation: 6 cases`。JUnit XML 的 failure／error／disabled／skipped 均为 0，根耗时为整数 225 秒。

Stage 2 新增的三条用例在云端同样通过，逐字为：

- `PASS Extended modulation destinations 36..67 host tail, Schema 14 migration and Schema 15 atomic rejection`
- `PASS Extended modulation destination bank priority, COPY, Remove-all, Undo/Redo and concurrent publication`
- `PASS Editor dropdowns, drag-and-drop and outer rings across PLAY, SYNTH, FILTER and FX`
- `PASS Extended oscillator, sub, noise and filter keytrack modulation oracles`
- `PASS Extended granular size, density and spray per-voice modulation oracles`
- `PASS Global FX targets polyphonic aggregation, tail continuity and smoothing`

- 实时探针分析器自检：**20 PASS／0 FAIL**（`status: PASS`，`self_test: true`，生成于 2026-11-29T18:42:46Z）。
- 缓存比较器自检：**12 PASS**（`status: PASS`）。
- 实时运行器测试：**7／7，0.167 秒**，`OK`。
- MIDI 分配比较器自检：**27／27，2.985 秒**，`OK`。

## 七成员附件与原始字节

`windows-test-evidence` 附件 ID **15324132433**，创建于 2026-11-29 18:42:54 UTC，下载 ZIP **12,067 字节**，SHA-256：

`d85cb0483f45f248c5bbbe3ac7cbd7698886885404feeb67899899e44a9a614d`

与 GitHub API 返回的 `digest`（`sha256:d85cb048…614d`）完全一致，ZIP CRC、路径安全与唯一性核对通过。七个成员逐字节保存如下：

| 原附件成员 | 仓库原件 | 字节 | SHA-256 |
| --- | --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | [github-ci-0.22.0-CTestCostData.txt](github-ci-0.22.0-CTestCostData.txt) | 113 | `ddc863eb68eb4bc25a215fc570ea44adac1721ea8ea7e46ab884517904add3cb` |
| `Testing/Temporary/LastTest.log` | [github-ci-0.22.0-LastTest.log](github-ci-0.22.0-LastTest.log) | 20,956 | `caa6b95801c7118eb512a8ef710c823910f564ac92318bac82cc784db25ff43e` |
| `test-results.xml` | [github-ci-0.22.0-test-results.xml](github-ci-0.22.0-test-results.xml) | 4,163 | `96b2173d3917acfdcea6440eab6523e6f6f42b0a26457cd291006dc7da3a7756` |
| `realtime-probe-analyzer-self-test.json` | [github-ci-0.22.0-analyzer-self-test.json](github-ci-0.22.0-analyzer-self-test.json) | 4,241 | `68860152bd92f2485f08d13adcf0536ae404f90268b91cc196d57b7b7c8bc0ee` |
| `cache-comparator-self-test.json` | [github-ci-0.22.0-comparator-self-test.json](github-ci-0.22.0-comparator-self-test.json) | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | [github-ci-0.22.0-runner-tests.txt](github-ci-0.22.0-runner-tests.txt) | 1,180 | `6e330531298e4e81b69a57419318765a41f66cd16883b72ff0d94720c793820d` |
| `midi-allocation-comparator-tests.txt` | [github-ci-0.22.0-midi-allocation-comparator-tests.txt](github-ci-0.22.0-midi-allocation-comparator-tests.txt) | 4,643 | `8175053fd72532f590e88565c4f98a220f194b02521092a968c18ba446283066` |

完整元数据见 [github-ci-0.22.0-verification.json](github-ci-0.22.0-verification.json)。

## 与 0.20.4 的差异

| 项目 | 0.20.4（`af1ebdd`） | 0.22.0（`7f6d8da`） |
| --- | --- | --- |
| 内部用例总数 | 220（75／129／10／6） | **230（78／136／10／6）** |
| JUnit 秒数合计 | 165.420672 | 225.1763012 |
| Job 时长 | 11 分 00 秒 | 16 分 31 秒 |
| 附件字节 | 11,726 | 12,067 |
| 分析器／比较器／运行器／MIDI 自检 | 20／12／7／27 | 20／12／7／27（未变） |

EngineTests 从 75 增至 78，是 0.22.0 新增的三条扩展目标 oracle；ProcessorTests 从 129 增至 136，是新增的 Schema 15 迁移、并发发布与界面下拉用例。

## 适用范围

云端工作流未打开音频设备、未执行隔离 JUCE 插桩构建、未运行 pluginval、未做原生界面演奏、真人听音或 DAW 验收。本次运行有一条信息性注解：`actions/checkout` 与 `actions/upload-artifact` 的 Node.js 20 运行时已被强制升级到 Node.js 24，不影响结果。后续新增提交须按对应新 head SHA 另行核验。
