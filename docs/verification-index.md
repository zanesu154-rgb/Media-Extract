# 阶段与专项验证导航

[开发文档](<README.md>) · [最新验收](<../README.md>)

按任务选一组，再从专题页打开具体编号。下面索引覆盖现有验证／设计记录；`test-plan` 也可能包含执行结果。**助手自动、用户现场、静态核对、未覆盖**要分开读；历史证据不表示本轮已重测。

- [GitHub 基线与 Release 交付](<verification/production-flow/github-release-baseline.md>)：2026-12-01 文档统一、源码提交、Debug 回归及隔离 Release 构建／打包。
- [Issue #7 项目文档核对](<verification/issue-7-doc-sync.md>)：已关闭 Issue 的实现、验收证据与保留事项。
- [基础策略与会话](<verification/foundations/README.md>)：G1-01/02、03a–c：格式、公共配置、请求、身份与串行会话。
- [独立执行](<verification/isolated-execution/README.md>)：G1-03d-1–9：映射、信号桥、受控测试进程，不是生产接线。
- [凭证实验与生产门槛](<verification/credentials/README.md>)：G1-03d-10–23：纯内存协议、虚构文件与接入条件，不是现行 M1 用法。
- [生产入口接线](<verification/production-flow/README.md>)：G1-03e-1–6：请求快照、准入、一次终态和旧实例信号门禁。
- [批量与单项队列](<verification/queue/README.md>)：G1-03f/g：结算、计数、标题、单批共享模型。
- [Issue #5 AcFun 单视频自动下载](<verification/production-flow/issue-5-acfun-download.md>)：原生 HLS 回退及单条、混合批次。
- [Issue #3 工作台修正](<verification/workspace/issue-3-workbench.md>)：链接弹窗伸缩、唯一下载勾选、单项和批量解析的 Cookie 选择。
- [Issue #1 工作台交互](<verification/workspace/issue-1-task-interactions.md>)：链接弹窗、批量与单项解析、逐任务格式、底栏及选中样式。
- [GUI 工作区与日志窗口](<verification/workspace/README.md>)：G1-04/05/06：当前项目、待执行列表、折叠区、固定操作和独立日志。
- [日志、选流与处理诊断](<verification/diagnostics/README.md>)：L1-2、R15/R17/R18：脱敏、等待、格式排序与处理提示。
- [B 站会员样本](<verification/member-formats/README.md>)：4K、码率、编码和站点档位的现场对照；不代表认证已统一。
