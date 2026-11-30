# 批量与单项队列

[返回验证导航](<../../verification-index.md>) · G1-03f/g：结算、计数、标题、单批共享模型。

- [G4-12 历史请求对照](<g4-12-archive-request-evidence.md>)，Debug 自动回归通过，G4-12a 桌面通过；G4-12b 现场未测，仅有离线证据。
- [G4-11 下载前归档提示](<g4-11-pre-download-archive-hint.md>)，G4-11a 首次现场下载前无提示；目录修正及脱敏诊断通过 Debug 回归，现场复验通过。
- [G4-10 跨批归档预览](<g4-10-cross-batch-archive-preview.md>)，Debug 自动回归和桌面 G4-10a/b 均通过。
- [G4-09 批内媒体查重预览](<g4-09-batch-archive-preview.md>)，Debug 自动回归和现场 G4-09a 均通过。
- [G4-08 批次历史开关与删除](<g4-08-batch-history-controls.md>)，Debug 自动回归和现场 G4-08a/b 均通过。
- [G4-07 批次历史只读详情](<g4-07-batch-history-details.md>)，Debug 自动回归及现场 G4-07a 通过。
- [G4-06 常规 Debug 只读批次历史](<g4-06-regular-debug-batch-history.md>)：现场 G4-06a 通过，正常读取误提示修复后自动回归通过。
- [G4-05 隔离 Debug 批次历史试用](<g4-05-batch-history-trial.md>)：Debug 自动回归及指定现场 G4-05a/b 均通过。
- [G4-04 会话内最近普通批次结果](<g4-04-recent-batch-result.md>)：Debug 自动回归及指定现场 G4-04a/b 均通过。
- [G4-03 普通批次本地路径核对](<g4-03-local-output-observation.md>)：Debug 自动回归及指定现场 G4-03a 均通过；负例仅有受控证据。
- [G4-02 普通批次多路径报告与失败结算](<g4-02-batch-path-reports.md>)：Debug 自动通过，指定短列表现场 G4-02a 通过；部分失败仅有受控证据。
- [G4-01 普通批次结果与路径报告](<g4-01-batch-result.md>) — 按输入位置结算，Debug 自动回归及指定现场 G4-01a 均通过。
- [G1-03f-1 批量队列状态提取](<g1-03f-1-test-plan.md>) — 批量索引、结算计数与队列释放，不是回调身份保护。
- [G1-03f-2／3 逐项结算快照与批次序号汇总](<g1-03f-3-test-plan.md>) — 同一文件覆盖两个步骤：逐项状态离线验证与正常结束提示现场验收。
- [G1-03f-4 批量输入计数与序号说明](<g1-03f-4-test-plan.md>) — 前缀筛选与输入数，不是可下载性预检查。
- [G1-03f-5 批量取消结果说明](<g1-03f-5-test-plan.md>) — 当前取消项、已结算项及未启动项的区别。
- [G1-03f-6 当前下载视频展示（R19 首步）](<g1-03f-6-test-plan.md>) — 结构化标题、批次位置和标题刷新范围。
- [G1-03g-1 单视频接入现有队列状态模型](<g1-03g-1-test-plan.md>) — 显式区分单项与批量，复用状态登记和结算。
- [G1-03g-2 当前项目请求快照绑定](<g1-03g-2-test-plan.md>) — 当前项一次性按值关联；非持久历史。
- [G1-04s 暂存交接与单项互斥](<g1-04s-test-plan.md>) — 模拟回调直连内存队列；无新增现场操作。
