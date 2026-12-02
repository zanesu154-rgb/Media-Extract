# Media Downloader / Media-Extract

Windows x64 媒体下载客户端，基于 Qt Widgets、C++20 和 QProcess，调用 yt-dlp、FFmpeg、FFprobe。当前版本 **0.6.3**，以 [CMake](<CMakeLists.txt>) 为准。项目仓库：[zanesu154-rgb/Media-Extract](https://github.com/zanesu154-rgb/Media-Extract)。

## 当前基线（2026-12-02）

「下载任务」是默认工作台。通过弹窗添加链接，勾选待执行任务即可批量解析，也可以单独解析高亮任务。两种入口均可选择匿名或已导入的 Cookie。专业格式随高亮任务切换，应用时写回原行。底栏保留开始和取消操作，进度和状态在「当前执行」查看。[Issue #1](https://github.com/zanesu154-rgb/Media-Extract/issues/1) 的七项和 [Issue #3](https://github.com/zanesu154-rgb/Media-Extract/issues/3) 的五项均已通过用户桌面验收。

用户已确认 [Issue #5](https://github.com/zanesu154-rgb/Media-Extract/issues/5) 的 AcFun 原生 HLS 直接单条及混合批次下载均有画面与声音。现有已确认的音视频格式优先，满足条件的 AcFun 点播流可按原始 Format ID 下载并提示「音轨待确认」。本地及标签云端全套均 **57/57** 通过，云端普通 Release 编译、打包和启动检查通过。[预览版 v0.6.3-issue5.1](https://github.com/zanesu154-rgb/Media-Extract/releases/tag/v0.6.3-issue5.1) · [核对记录](<docs/verification/issue-7-doc-sync.md>)。

早期 [UI-40 验证记录](<docs/verification/workspace/ui-40-task-first-workbench.md>)保留原桌面复验结果。原视觉稿的逐区对照和对应设置专项复验仍待完成。

初次 GitHub 自动构建和预览发布见[交付验证记录](<docs/verification/production-flow/github-release-baseline.md>)。旧检查点保留于[历史快照](<docs/archive/baseline-before-2026-12-01/README.md>)。

## 能力与边界

| 领域 | 当前实现 |
|---|---|
| 下载 | 单视频解析、精确格式、自动规则、链接暂存与勾选、串行单项／批次；字幕、容器与后处理选项。暂存不等于持久队列，不支持并发调度。 |
| 工作台 | 待执行与当前执行分别展示。高亮用于详情和格式，下载勾选决定提交范围。专业格式仅载入当前高亮行的解析结果，未解析项显示空表。 |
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

下一项为 **R20 逐链接失败诊断**。当前支持手动单项与批量解析，下载前自动批量预检查仍待规划。R21 指定操作在现行工作台离线回归中未复现跳转，保留桌面重现时再查的记录。R09 偶发弹窗位置与会员专属样本暂缓。Chrome 直接读取 Cookie、通用播放列表、共享认证与网络上下文、可信续传仍有待处理的边界。详见[需求账](<docs/planning/requirements.md>)和[开发路线](<docs/development-roadmap.md>)。

新会话先读 [AGENTS.md](<AGENTS.md>)；源码入口见[代码地图](<docs/code-map.md>)，当前唯一队列见[开发路线](<docs/development-roadmap.md#1-统一执行入口与当前检查点>)，证据见[验证索引](<docs/verification-index.md>)。使用软件及下载内容时遵守站点规则与内容权利要求。
