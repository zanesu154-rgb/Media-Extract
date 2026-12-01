# 当前开发路线

> 2026-12-01 统一。当前事实以[根 README](<../README.md>)、源码和日期明确的验证记录为准；本页只维护一条执行队列，不将历史计划当作已实现功能。

## 1. 统一执行入口与当前检查点

**当前交付为 [Issue #3 工作台修正](https://github.com/zanesu154-rgb/Media-Extract/issues/3)。** Issue #1 的七项已通过用户桌面验收。本轮调整链接弹窗、复选框和待执行解析的 Cookie 选择。已有 0.6.3 预览构建和发布记录见[交付验证](<verification/production-flow/github-release-baseline.md>)。

**唯一下一动作是 Windows 桌面复验。** 按 [Issue #3 验收步骤](<verification/workspace/issue-3-workbench.md>)核对实装交互，并保留[此前 UI-40 视觉和设置复验](<verification/workspace/ui-40-task-first-workbench.md>)的证据边界。

### 已完成主线及保留边界

| 主题 | 当前结论 |
|---|---|
| G1 统一工作区 | 指定 Debug 场景已验收；生产仍由主窗口编排，独立执行器和租约实验不自动接入。 |
| G2 配置与认证 | 外部 yt-dlp 配置隔离、UTF-8 环境、启动默认、显式 Cookie 解析已接；全部网络／认证来源尚未统一。 |
| R08 选流与合集 | 多种单视频选流已按指定场景验收；公开合集有 Debug 专属路径及独立优化候选证据，不等于普通 Release 具有同样入口。 |
| G4 结果与历史 | 普通批次结果、路径观察及 Debug 历史／归档提示已接；不等于文件内容核验、可信续传或自动跳过。 |
| UI-40 工作台 | 已重建并补充高级规则、默认解析帧率和设置布局；最新桌面复验待完成。 |

详细编号、测试与未覆盖仍以[验证索引](<verification-index.md>)及[需求账](<planning/requirements.md>)为准；旧逐项进度完整保留在[路线快照](<archive/baseline-before-2026-12-01/roadmap-history.md>)，不另维护第二条队列。

## 2. 暂缓与后续规则

R21 焦点／滚动反馈、R09 弹窗位置暂缓；影响可达性、选项或执行数据时重评。R20 手动批量解析已接入，下载前自动预检查仍依赖共享解析上下文。会员专属档位在具备资格和样本时再验，不为测试清除或读取真实凭证。规划中的并发、直播、转换、模板与工具管理按[工作包](<planning/work-packages.md>)另行授权。

本地开发只用 x64 Debug；本轮云端普通 Release 位于独立 CI 路径，不重建用户日用 Release。每步区分静态、助手自动、用户现场和未覆盖证据，更新对应验证页；长期协作规则见[项目技能](<../skills/media-downloader-dev/SKILL.md>)。
