# Media Downloader / Media-Extract

Windows x64 媒体下载客户端，基于 Qt Widgets、C++20 和 QProcess，调用 yt-dlp、FFmpeg、FFprobe。当前版本 **0.6.3**，以 [CMake](<CMakeLists.txt>) 为准。项目仓库：[zanesu154-rgb/Media-Extract](https://github.com/zanesu154-rgb/Media-Extract)。

## 当前基线（2026-12-01）

当前源码包含 **Issue #3 工作台修正**。添加链接弹窗的输入框随窗口伸缩，待执行行只在首列提供下载勾选。单项和批量解析均可选择匿名或已导入的 Cookie。专业格式按任务显示，应用后保存在原任务。底栏保留两个下载操作，进度和状态在「当前执行」查看。设置中保存的默认解析帧率仅用于当前解析。详情和验收步骤见[Issue #3 验收](<docs/verification/workspace/issue-3-workbench.md>)。

Issue #3 的五项已通过桌面验收。用户已确认 AcFun 原生 HLS 的直接单条下载，以及先解析但保留自动选流的混合批次均通过实机验收。见 [Issue #5 验证](<docs/verification/production-flow/issue-5-acfun-download.md>)。

[UI-40 验证记录](<docs/verification/workspace/ui-40-task-first-workbench.md>)保留此前桌面复验①～③通过、④不通过的结论。2026-12-01 本地全套 Debug **57/57**、标签云端全套 **57/57** 通过；该预览构建的普通 Release 编译、打包与启动检查通过。**新版 Windows 桌面视觉和设置复验待完成**，自动构建不等于最终视觉验收。

本轮已统一文档并打通 GitHub 自动构建与预览发布；[v0.6.3-preview.1](https://github.com/zanesu154-rgb/Media-Extract/releases/tag/v0.6.3-preview.1) 已发布，执行结果见 [交付验证记录](<docs/verification/production-flow/github-release-baseline.md>)。旧检查点完整保留于[历史快照](<docs/archive/baseline-before-2026-12-01/README.md>)。

## 能力与边界

| 领域 | 当前实现 |
|---|---|
| 下载 | 单视频解析、精确格式、自动规则、链接暂存与勾选、串行单项／批次；字幕、容器与后处理选项。暂存不等于持久队列，不支持并发调度。 |
| 工作台 | 下载任务默认页；待执行与当前执行独立；筛选及搜索只改变显示。专业格式对应当前解析，不随暂存选行改变。 |
| 设置与日志 | 分类设置、启动默认与会话参数分开；只读日志支持脱敏、组合筛选、跟随、清空确认及 UTF-8 导出。 |
| 历史与合集 | 常规 Debug 提供最近 20 批历史及指定公开合集候选试用。普通 Release 不包含相应 Debug 专属入口，不能按 Debug 能力宣传。 |
| 凭证与停止 | 生产采用 M1 临时 Cookie 流程；普通解析不自动使用已导入 Cookie，登录解析需确认。停止后可继续或取消并保留文件，不保证无损续传。 |
| 架构 | 生产仍由主窗口编排，已接请求快照及映射；独立执行器、事件路由和凭证租约实验尚未替代生产。 |
| 发布 | GitHub Actions 先跑 Debug 离线回归，再编译普通 Release，输出主 EXE、Qt 运行库便携 ZIP、安装 EXE 和 SHA256。预览包不含三个外部下载工具；见[发布说明](<docs/releases/0.6.3.md>)。 |

## 获取和构建

- [预览发行](https://github.com/zanesu154-rgb/Media-Extract/releases) · [构建工作流](https://github.com/zanesu154-rgb/Media-Extract/actions/workflows/windows-release.yml)。`main` 推送、PR 和手动运行输出 Actions 产物；`v*` 标签成功构建后自动发布预览版。
- 推荐使用完整便携 ZIP 或安装 EXE；主程序 EXE 依赖 Qt DLL，不能单独复制运行。系统缺少 VC++ x64 运行库时先运行包内 `vc_redist.x64.exe`；下载媒体前安装 yt-dlp、FFmpeg 和 FFprobe。
- 本地开发使用 [x64 Debug 构建说明](<docs/build-and-test.md>)；云端 Release 使用独立 `out/build/ci-release`，不操作用户保留的 `x64-release`。
- 发布命令、文件说明和已知限制见[自动发布说明](<docs/release.md>)，本轮证据见[交付验证记录](<docs/verification/production-flow/github-release-baseline.md>)。

## 未完成事项

UI-40 最终桌面验收；R21 部分操作焦点／滚动反馈、R09 偶发弹窗位置继续暂缓。R20 已有手动单项和批量解析，启动下载前的自动批量预检查仍未实现；通用列表执行、共享认证／网络上下文和可信续传仍有边界。Chrome 直接读取 Cookie 的已知问题未解决；会员专属样本暂缓。完整需求见[需求账](<docs/planning/requirements.md>)，不因发布构建将未测场景标为通过。

新会话先读 [AGENTS.md](<AGENTS.md>)；源码入口见[代码地图](<docs/code-map.md>)，当前唯一队列见[开发路线](<docs/development-roadmap.md#1-统一执行入口与当前检查点>)，证据见[验证索引](<docs/verification-index.md>)。使用软件及下载内容时遵守站点规则与内容权利要求。
