# 历史辅助脚本（不要运行）

[返回历史档案](<../README.md>) · 两个文件只从 `out/` 移到这里，内容未改；不属于日常构建、开发或回退流程。

| 脚本 | 原路径 | 为什么不运行 |
|---|---|---|
| [build-signal-bridge.cmd](<build-signal-bridge.cmd>) | `out/build-signal-bridge.cmd` | 写死旧的本机 VS Professional 工具路径，并使用相对构建目录；执行会构建 Debug 并运行 CTest。日常验证看[现行构建说明](<../../build-and-test.md>)。 |
| [g1-04l-extract.py](<g1-04l-extract.py>) | `out/g1-04l-extract.py` | G1-04l 已用过的一次性提取脚本，会尝试改写主窗口源码。**不要重跑**；见[当时的验收记录](<../../verification/workspace/g1-04l-test-plan.md>)。 |
