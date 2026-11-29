# Anyvoc 0.20.4 指定提交的 GitHub CI 验证

核对日期：2026-11-29。**提交 `af1ebddf78965047d5d763ab2bddf9b590a7d537` 的运行 44302253865 成功完成。** Release 构建、四套 CTest 内部 **220 组（75／129／10／6）**、实时分析器 **20 项**、缓存比较器 **12 项**、运行器 **7 项**及 MIDI 分配比较器 **27 项**全部通过。后四类为独立的无设备合成自检，不并入 220 组。

结论限于该完整 head 的云端构建与无设备自动检查，**不代表本机原生演奏、真人听音、真实声卡回调期限、pluginval 或 DAW 验收通过**。

## 运行身份与时间

| 项目 | 本次证据 |
| --- | --- |
| 源码 | [完整提交 af1ebddf](https://github.com/Bad0RANG3/Anyvoc/commit/af1ebddf78965047d5d763ab2bddf9b590a7d537)（包含 `6f0121b` 生产 ARP 修复及 `0.20.4` 归档） |
| Actions | [运行 44302253865](https://github.com/Bad0RANG3/Anyvoc/actions/runs/44302253865)，`main` / `push`，attempt 1，`success` |
| Job | [windows / 134794684597](https://github.com/Bad0RANG3/Anyvoc/actions/runs/44302253865/job/134794684597)，`windows-2022`，`success` |
| 依赖与构建 | 固定 JUCE `29396c22c93392d6738e021b83196283d6e4d850`；Visual Studio 2022 x64 Release，开启测试与 `ANYVOC_BUILD_REALTIME_PROBE=ON` |
| Run 创建 | 2026-11-18 12:15:52 UTC（北京时间 20:15:52） |
| Job 起止 | 12:15:55–12:26:55 UTC（北京时间 20:15:55–20:26:55），11 分 00 秒 |
| 配置 | 12:16:09–12:17:23 UTC，成功 |
| Release 构建 | 12:17:23–12:24:00 UTC，成功 |
| 四套 CTest | 12:24:00–12:26:46 UTC，成功 |
| 无设备工具检查 | 12:26:46–12:26:52 UTC，成功 |
| 附件上传 | 12:26:52–12:26:53 UTC，成功 |

## 完整测试与工具结果

| 程序 | 完整 LastTest PASS | FAIL | JUnit 秒数 |
| --- | ---: | ---: | ---: |
| EngineTests | 75 | 0 | 6.504 |
| ProcessorTests | 129 | 0 | 158.266 |
| WavetableTests | 10 | 0 | 0.048159 |
| PresetLibraryTests | 6 | 0 | 0.602513 |
| 合计 | **220** | **0** | **165.420672** |

组数来自完整未截断 `LastTest.log` 的逐行统计，四套程序均输出 `Test Passed.`。JUnit XML 的 failure／error／disabled／skipped 均为 0，根耗时为整数 165 秒。

- 实时探针分析器自检：**20 PASS／0 FAIL**。
- 缓存比较器自检：**12 PASS**。
- 实时运行器测试：**7／7，0.089 秒**，`OK`。
- MIDI 分配比较器自检：**27／27，1.614 秒**，`OK`。

## 七成员附件与原始字节

`windows-test-evidence` 附件 ID **14426438423**，创建于 2026-11-18 12:26:53 UTC，下载 ZIP **11,726 字节**，SHA-256：

`8c757a9cc714328e0372704761b67eeec1a0ff0325b944cc82360d1de098ccb4`

与 GitHub API 返回的 `digest` 完全一致，ZIP CRC、路径安全与唯一性核对通过。七个成员逐字节保存如下：

| 原附件成员 | 仓库原件 | 字节 | SHA-256 |
| --- | --- | ---: | --- |
| `Testing/Temporary/CTestCostData.txt` | [github-ci-0.20.4-CTestCostData.txt](github-ci-0.20.4-CTestCostData.txt) | 110 | `7dc0d24bce3c3e33acb4710b611aab305682430058cfc223ac1c277d19b2c917` |
| `Testing/Temporary/LastTest.log` | [github-ci-0.20.4-LastTest.log](github-ci-0.20.4-LastTest.log) | 20,054 | `9f8d5c984e40dac7f06b7e490c14924c743b00b5d9d9a3539ecac11673ff5e1b` |
| `test-results.xml` | [github-ci-0.20.4-test-results.xml](github-ci-0.20.4-test-results.xml) | 4,160 | `8713c4d2c920148fc502a33e2443a4ba986d47b3c42e4486e34220dd48cc829f` |
| `realtime-probe-analyzer-self-test.json` | [github-ci-0.20.4-analyzer-self-test.json](github-ci-0.20.4-analyzer-self-test.json) | 4,241 | `a9856533c41194f00e8dbf326f2ab97a21ae6b8258509918e6624604439633bd` |
| `cache-comparator-self-test.json` | [github-ci-0.20.4-comparator-self-test.json](github-ci-0.20.4-comparator-self-test.json) | 489 | `e545127e55fd737f0fd90eb5f296e803eb1bb6b04c5ad9de5d10fc1492fbcb8f` |
| `realtime-runner-tests.txt` | [github-ci-0.20.4-runner-tests.txt](github-ci-0.20.4-runner-tests.txt) | 1,180 | `ce3ce9f9974b11a71b7f86ed29a51d69103a12b9ce6ab6efa74a3f60a214b74f` |
| `midi-allocation-comparator-tests.txt` | [github-ci-0.20.4-midi-allocation-comparator-tests.txt](github-ci-0.20.4-midi-allocation-comparator-tests.txt) | 4,643 | `1a7bf847197eafd2c510af2b3e7bed87dfdac1a5335ed381ed82b85f96d3cafe` |

完整元数据见 [github-ci-0.20.4-verification.json](github-ci-0.20.4-verification.json)。

## 适用范围

云端工作流未打开音频设备、未执行隔离 JUCE 插桩构建、未运行 pluginval、未做原生界面演奏、真人听音或 DAW 验收。后续新增提交须按对应新 head SHA 另行核验。
