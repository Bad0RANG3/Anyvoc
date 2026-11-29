# Anyvoc 0.23.0 指定提交的 GitHub CI 验证

核对日期：2026-11-30。**提交 `f4ebac1c9183b0f42cac53764d56c5f1bc29234a` 的运行 46310022758 成功完成。** Release 构建、四套 CTest 内部 **236 组（79／139／12／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**及 MIDI 分配比较器 **27 项**全部通过。后四类为独立的无设备合成自检，不并入 236 组。

结论限于该完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval、混叠量化基准或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 本次证据 |
| --- | --- |
| 源码 | [完整提交 f4ebac1c](https://github.com/Bad0RANG3/Anyvoc/commit/f4ebac1c9183b0f42cac53764d56c5f1bc29234a)（`Merge feat/stage3a-audio-quality (0.23.0)`，含 `67cabb8` 的 0.23.0 发行提交） |
| Actions | [运行 46310022758](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46310022758)，`main` / `push`，attempt 1，`success` |
| Job | [windows / 141494077041](https://github.com/Bad0RANG3/Anyvoc/actions/runs/46310022758/job/141494077041)，`windows-2022`，`success`，16 分 32 秒 |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；Visual Studio 2022 x64 Release，开启测试与 `ANYVOC_BUILD_REALTIME_PROBE=ON` |
| Run 创建 | 2026-11-29 21:04:08 UTC（北京时间 2026-11-30 05:04:08） |
| Job 起止 | 21:04:11–21:20:43 UTC（北京时间 05:04:11–05:20:43），16 分 32 秒 |
| 配置 | 21:04:27–21:06:12 UTC，成功 |
| Release 构建 | 21:06:12–21:16:38 UTC，成功 |
| 四套 CTest | 21:16:38–21:20:32 UTC，成功 |
| 无设备工具检查 | 21:20:32–21:20:40 UTC，成功 |
| 附件上传 | 21:20:40–21:20:41 UTC，成功 |

## 完整测试与工具结果

| 程序 | 完整 LastTest PASS | FAIL | JUnit 秒数 |
| --- | ---: | ---: | ---: |
| EngineTests | 79 | 0 | 12.0963 |
| ProcessorTests | 139 | 0 | 219.353 |
| WavetableTests | 12 | 0 | 0.0764281 |
| PresetLibraryTests | 6 | 0 | 0.627638 |
| 合计 | **236** | **0** | **232.1533661** |

组数来自完整未截断 `LastTest.log` 的逐行统计（236 行 `PASS `），四套程序均输出 `Test Passed.`，并各自打印 `Engine validation: 79 cases`、`Processor validation: 139 cases`、`Wavetable validation: 12 cases`、`Preset library validation: 6 cases`。JUnit XML 的 failure／error／disabled／skipped 均为 0，根耗时为整数 232 秒。**注意：日志里另有 7 行含 `FAIL` 字样的是用例名的一部分**（如 `PASS Curve file round trips, bounded reads and failed-save preservation`），不是失败。

Stage 3A 新增的六条用例在云端同样通过，逐字为：

- `PASS Traditional versus high-quality interpolation kernel and sample playback`
- `PASS Interpolation quality switches, schema-16 migration and append-only layout`
- `PASS Wavetable Lab formula generation and the three new frame tools`
- `PASS Formula generation, grammar rejection and undo`
- `PASS Phase alignment, spectral filtering and crossfade frame tools`
- `PASS Sample and wavetable import bit depths, resample notice and rejected-import reasons`

- 实时探针分析器自检：**20 PASS／0 FAIL**（`status: PASS`，`self_test: true`，生成于 2026-11-29T21:20:33Z）。
- 缓存比较器自检：**12 PASS**（`status: PASS`）。
- 实时运行器测试：**7／7，0.172 秒**，`OK`。
- MIDI 分配比较器自检：**27／27，2.948 秒**，`OK`。

## 七成员附件与原始字节

`windows-test-evidence` 附件 ID **15329463389**，创建于 2026-11-29 21:20:41 UTC，下载 ZIP **12,492 字节**，SHA-256：

`b40a017ddbd4a5f17dd4d3850d6b5d176379496eba297f06ec41084bf3a3f1a5`

与 GitHub API 返回的 `digest`（`sha256:b40a017d…f1a5`）完全一致，ZIP CRC、路径安全与唯一性核对通过。七个成员逐字节保存如下：

| 原附件成员 | 仓库原件 | 字节 | SHA-256 |
| --- | --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | [github-ci-0.23.0-CTestCostData.txt](github-ci-0.23.0-CTestCostData.txt) | 113 | `c840f63ac07b5bb1c939a0fdac7aabd0d1da4629287a7cdeb88794f2cea35b72` |
| `Testing/Temporary/LastTest.log` | [github-ci-0.23.0-LastTest.log](github-ci-0.23.0-LastTest.log) | 22,044 | `ceacfcdef88bb921ba6bf2d75dc7e31617b9c385004ce055ac61ca0d03d92a9b` |
| `test-results.xml` | [github-ci-0.23.0-test-results.xml](github-ci-0.23.0-test-results.xml) | 4,284 | `18fe7118f9db8c7fe23e03703758c70af12cdba88b7868d26afd830fbd7414f3` |
| `realtime-probe-analyzer-self-test.json` | [github-ci-0.23.0-analyzer-self-test.json](github-ci-0.23.0-analyzer-self-test.json) | 4,241 | `7f0cdc6fb49133d820e956f894fdd50898a41aa53149e90bb9e1dba077a13ed4` |
| `cache-comparator-self-test.json` | [github-ci-0.23.0-comparator-self-test.json](github-ci-0.23.0-comparator-self-test.json) | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | [github-ci-0.23.0-runner-tests.txt](github-ci-0.23.0-runner-tests.txt) | 1,180 | `940d8e9840346a29540a7f3575396c6413d30e0d6b6d67f6ce87171b534027c7` |
| `midi-allocation-comparator-tests.txt` | [github-ci-0.23.0-midi-allocation-comparator-tests.txt](github-ci-0.23.0-midi-allocation-comparator-tests.txt) | 4,643 | `261cdd19263ebc6d9a572079b82d5a4782245ffe4d2e35feac0278596f073ef9` |

完整元数据见 [github-ci-0.23.0-verification.json](github-ci-0.23.0-verification.json)。

## 与 0.22.0 的差异

| 项目 | 0.22.0（`7f6d8da`） | 0.23.0（`f4ebac1`） |
| --- | --- | --- |
| 内部用例总数 | 230（78／136／10／6） | **236（79／139／12／6）** |
| JUnit 秒数合计 | 225.1763012 | 232.1533661 |
| Job 时长 | 16 分 31 秒 | 16 分 32 秒 |
| 附件字节 | 12,067 | 12,492 |
| 分析器／比较器／运行器／MIDI 自检 | 20／12／7／27 | 20／12／7／27（未变） |

EngineTests 从 78 增至 79，是 0.23.0 的插值内核与采样回放对照用例；ProcessorTests 从 136 增至 139，是新增的 HQ 开关与状态迁移、导入位深覆盖、波表公式与三个帧工具用例；WavetableTests 从 10 增至 12，是公式语法与谱处理工具的纯文档层用例。三套改动都只落在离屏渲染与文档模型上，云端无需音频设备即可覆盖。

## 适用范围

云端工作流未打开音频设备、未执行隔离 JUCE 插桩构建、未运行 pluginval、未生成混叠报告或插值 CPU 基准、未做原生界面演奏、真人听音或 DAW 验收。本次运行有一条信息性注解：`actions/checkout` 与 `actions/upload-artifact` 的 Node.js 20 运行时已被强制升级到 Node.js 24，不影响结果。后续新增提交须按对应新 head SHA 另行核验。
