# 阶段备份索引

[返回历史档案](<README.md>) · [按编号找验证记录](<../verification-index.md>)

截至 2026-11-18，`out/backups/` 有 **31 个阶段备份目录**。下表只依据现有目录和文件名，不是内容校验、完整项目快照或 Git 回退点。未移动、删除或恢复任何备份。表中路径相对于对应备份目录；没有子路径的条目就存放在该备份目录顶层，**不代表原源码也位于项目根目录**。

查找时先看该步验证记录，再根据清单选文件。需要恢复须单独授权，并先核对原目标路径、当前改动和备份内容；不能整目录覆盖，也不能从没有列出的文件推断它们应被删除。`out/build/` 不属于备份；`x64-release` 不动。

## 下载流程、队列与信号（9 个）

| 验证记录 | 备份目录 | 目录内文件 |
|---|---|---|
| [G1-03e-6](<../verification/production-flow/g1-03e-6-test-plan.md>) | [g1-03e-6-before](<../../out/backups/g1-03e-6-before/>) | `CMakeLists.txt`、`development-roadmap.md`、`README.md`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-03f-1](<../verification/queue/g1-03f-1-test-plan.md>) | [g1-03f-1-before](<../../out/backups/g1-03f-1-before/>) | `CMakeLists.txt`、`development-roadmap.md`、`README.md`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-03f-2](<../verification/queue/g1-03f-3-test-plan.md>) | [g1-03f-2-before](<../../out/backups/g1-03f-2-before/>) | `BatchDownloadQueue.h`、`BatchDownloadQueueTests.cpp`、`development-roadmap.md`、`README.md` |
| [G1-03f-3](<../verification/queue/g1-03f-3-test-plan.md>) | [g1-03f-3-before](<../../out/backups/g1-03f-3-before/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-03f-4](<../verification/queue/g1-03f-4-test-plan.md>) | [g1-03f-4-before](<../../out/backups/g1-03f-4-before/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-03f-5](<../verification/queue/g1-03f-5-test-plan.md>) | [g1-03f-5-before](<../../out/backups/g1-03f-5-before/>) | `BatchDownloadQueueTests.cpp`、`BatchOutcomeSummary.h`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-03f-6](<../verification/queue/g1-03f-6-test-plan.md>) | [g1-03f-6-before](<../../out/backups/g1-03f-6-before/>) | `CMakeLists.txt`、`YtDlpDownloadEngine.cpp`、`YtDlpDownloadEngine.h`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-03g-1](<../verification/queue/g1-03g-1-test-plan.md>) | [g1-03g-1-before](<../../out/backups/g1-03g-1-before/>) | `BatchDownloadQueue.h`、`BatchDownloadQueueTests.cpp`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-03g-2](<../verification/queue/g1-03g-2-test-plan.md>) | [g1-03g-2-before](<../../out/backups/g1-03g-2-before/>) | `BatchDownloadQueue.h`、`BatchDownloadQueueTests.cpp`、`CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |

## 当前项目、待执行工作区与布局（19 个）

| 验证记录 | 备份目录 | 目录内文件 |
|---|---|---|
| [G1-04a](<../verification/workspace/g1-04a-test-plan.md>) | [g1-04a-before](<../../out/backups/g1-04a-before/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-04b 初版](<../verification/workspace/g1-04b-test-plan.md>) | [g1-04b-before](<../../out/backups/g1-04b-before/>) | `CurrentQueueOverview.h`、`CurrentQueueOverviewTests.cpp`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04b 布局修正](<../verification/workspace/g1-04b-test-plan.md>) | [g1-04b-layout-before](<../../out/backups/g1-04b-layout-before/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04c](<../verification/workspace/g1-04c-test-plan.md>) | [g1-04c-before](<../../out/backups/g1-04c-before/>) | `CurrentQueueOverview.h`、`CurrentQueueOverviewTests.cpp`、`CurrentQueuePanelTests.cpp`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04d](<../verification/workspace/g1-04d-test-plan.md>) | [g1-04d-before-20261116](<../../out/backups/g1-04d-before-20261116/>) | `CurrentQueueOverview.h`、`CurrentQueueOverviewTests.cpp`、`CurrentQueuePanelTests.cpp` |
| [G1-04e](<../verification/workspace/g1-04e-test-plan.md>) | [g1-04e-before-20261116](<../../out/backups/g1-04e-before-20261116/>) | `CurrentQueuePanelTests.cpp`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04f](<../verification/workspace/g1-04f-test-plan.md>) | [g1-04f-before-20261116](<../../out/backups/g1-04f-before-20261116/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-04g](<../verification/workspace/g1-04g-test-plan.md>) | [g1-04g-before-20261116](<../../out/backups/g1-04g-before-20261116/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04h](<../verification/workspace/g1-04h-test-plan.md>) | [g1-04h-before-20261116](<../../out/backups/g1-04h-before-20261116/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-04i](<../verification/workspace/g1-04i-test-plan.md>) | [g1-04i-before-20261116](<../../out/backups/g1-04i-before-20261116/>) | `PendingBatchPanel.h`、`PendingBatchPanelTests.cpp` |
| [G1-04j](<../verification/workspace/g1-04j-test-plan.md>) | [g1-04j-before-20261116](<../../out/backups/g1-04j-before-20261116/>) | `PendingBatchPanel.h`、`PendingBatchPanelTests.cpp` |
| [G1-04k](<../verification/workspace/g1-04k-test-plan.md>) | [g1-04k-before-20261117](<../../out/backups/g1-04k-before-20261117/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-04l](<../verification/workspace/g1-04l-test-plan.md>) | [g1-04l-before-20261117](<../../out/backups/g1-04l-before-20261117/>) | `CMakeLists.txt`、`src/application/BatchDownloadQueue.h`、`src/presentation/BatchInputConfirmation.h`、`src/presentation/PendingBatchPanel.h`、`tests/PendingBatchPanelTests.cpp`、`YtdlpGuiRelease_2.0.cpp`、`YtdlpGuiRelease_2.0.h` |
| [G1-04m](<../verification/workspace/g1-04m-test-plan.md>) | [g1-04m-before-20261117](<../../out/backups/g1-04m-before-20261117/>) | `MixedPendingTests.cpp`、`PendingBatchPanel.h` |
| [G1-04n](<../verification/workspace/g1-04n-test-plan.md>) | [g1-04n-before-20261117](<../../out/backups/g1-04n-before-20261117/>) | `PendingBatchPanel.h`、`PendingBatchPanelTests.cpp` |
| [G1-04o](<../verification/workspace/g1-04o-test-plan.md>) | [g1-04o-before-20261117](<../../out/backups/g1-04o-before-20261117/>) | `MixedPendingTests.cpp`、`PendingBatchPanel.h`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-05a](<../verification/workspace/g1-05a-test-plan.md>) | [g1-05a-before-20261116](<../../out/backups/g1-05a-before-20261116/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-05b](<../verification/workspace/g1-05b-test-plan.md>) | [g1-05b-before-20261116](<../../out/backups/g1-05b-before-20261116/>) | `CMakeLists.txt`、`YtdlpGuiRelease_2.0.cpp` |
| [G1-05c](<../verification/workspace/g1-05c-test-plan.md>) | [g1-05c-before-20261116](<../../out/backups/g1-05c-before-20261116/>) | `CollapsibleSection.h`、`CollapsibleSectionTests.cpp`、`YtdlpGuiRelease_2.0.cpp` |

## 会员格式专项（3 个）

| 验证记录 | 备份目录 | 目录内文件 |
|---|---|---|
| [会员码率](<../verification/member-formats/member-bitrate-test-plan.md>) | [member-bitrate-before](<../../out/backups/member-bitrate-before/>) | `CurrentVideoTitleTests.cpp`、`YtDlpDownloadEngine.cpp` |
| [会员编码](<../verification/member-formats/member-codec-test-plan.md>) | [member-codec-before](<../../out/backups/member-codec-before/>) | `CurrentVideoTitleTests.cpp`、`SelectedStreamSummary.h`、`YtDlpDownloadEngine.cpp` |
| [会员档位](<../verification/member-formats/member-tier-test-plan.md>) | [member-tier-before-20261116-1545](<../../out/backups/member-tier-before-20261116-1545/>) | `CurrentVideoTitleTests.cpp`、`SelectedStreamSummary.h`、`YtDlpDownloadEngine.cpp` |
