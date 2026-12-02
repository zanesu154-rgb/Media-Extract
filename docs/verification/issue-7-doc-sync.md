# Issue #7 项目文档核对

2026-12-02 以 `main` 的 `458e835` 为核对基线。原任务见 [GitHub Issue #7](https://github.com/zanesu154-rgb/Media-Extract/issues/7)。

| 已关闭事项 | 合并后的实现 | 验收记录 |
|---|---|---|
| [Issue #1](https://github.com/zanesu154-rgb/Media-Extract/issues/1) | 待执行任务支持串行解析与单项停止，解析与精确格式写回原行，勾选与高亮独立，底栏固定两个下载操作。[PR #2](https://github.com/zanesu154-rgb/Media-Extract/pull/2) | 用户在 #3 确认 1～7 项通过。合并前 Windows CI 57/57，通过普通 Release 编译、打包、启动检查。[专项记录](<workspace/issue-1-task-interactions.md>) |
| [Issue #3](https://github.com/zanesu154-rgb/Media-Extract/issues/3) | 链接弹窗的输入框随高度伸缩，仅首列可勾选。单项和批量解析共用入口，支持显式选择已导入 Cookie，逐项清理临时文件。[PR #4](https://github.com/zanesu154-rgb/Media-Extract/pull/4) | 用户在 #5 确认 1～5 项通过。本地及 Windows CI 均 57/57。[专项记录](<workspace/issue-3-workbench.md>) |
| [Issue #5](https://github.com/zanesu154-rgb/Media-Extract/issues/5) | AcFun 点播缺少已确认的音视频组合时，合资格的原生 MP4 HLS 按唯一原 Format ID 请求，显示「音轨待确认」。[PR #6](https://github.com/zanesu154-rgb/Media-Extract/pull/6) | 用户确认直接单条及先解析后自动选流的混合批次均有画面和声音。本地及标签 CI 均 57/57，受控 HLS 成品经 FFprobe 检出两条流。[专项记录](<production-flow/issue-5-acfun-download.md>) |

## 保留状态

- R21 的开始、移除、清空三个操作有现行主窗离线回归，期间未复现原跳转。若桌面再现，仍需定位焦点或滚动的原因。[需求记录](<../planning/requirements.md#r21补充2026-11-16>)
- UI-40 保留原视觉对照与设置专项的待复验状态。#1 和 #3 的部分工作台功能有独立用户验收。[UI-40 记录](<workspace/ui-40-task-first-workbench.md>)
- R20 已有用户触发的单项和批量解析，缺少逐链接失败诊断与下载前自动批量预检查。R09 偶发弹窗位置暂缓。普通 Debug 的历史与合集证据依各自范围使用，共享认证、Chrome Cookie 读取和可信续传仍有保留项。[需求账](<../planning/requirements.md>)

当前只安排 [R20 逐链接失败诊断](<../development-roadmap.md#1-统一执行入口与当前检查点>)。

## 本次文档检查

核对了工作台、解析和选流入口、CMake 注册及 CI 配置。`git diff --check` 和新增相对链接检查通过。现有本地 `x64-debug` 的 `ctest -N` 列出 57 项。本次仅更新 Markdown，上表运行结果为相应交付的既有证据。
