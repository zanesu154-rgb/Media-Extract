# 目标与早期架构

[早期项目与版本档案](<README.md>) · 项目目标、技术栈、模块职责与当时的源码树

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

## 1. 项目目标

Media Downloader 致力于将 yt-dlp 的**尽可能多的原生功能**转化为易用、可追溯的图形界面，包括单视频下载、批量下载、直播抓取、格式选择、字幕、后处理、网络参数、身份验证、更新、插件与诊断日志。

基本原则：**Qt 负责界面，C++ 负责业务编排，yt-dlp 负责网站提取与下载，FFmpeg 负责媒体处理。** 不重复实现 yt-dlp 已成熟的下载逻辑；尽量保持 GUI 选项与 yt-dlp 参数的可追溯映射。

当前项目仍为开发版本。部分功能已编码但尚未充分测试；**开发规划不等于已实现功能**。

## 2. 技术栈与运行依赖

| 项目 | 当前采用方案 |
|---|---|
| 开发环境 | Visual Studio 2026 / Windows |
| 语言标准 | C++20 |
| UI 框架 | Qt 6.8.3 Widgets（界面通过 C++ 构建） |
| 构建系统 | CMake + Ninja |
| 编译器 | MSVC |
| 视频信息解析 | `YtDlpEngine` + `QProcess` + Qt JSON |
| 下载执行 | `YtDlpDownloadEngine` + `QProcess` |
| 下载核心 | 外部 `yt-dlp` 可执行文件 |
| 媒体后处理 | FFmpeg（依具体操作而定） |
| 字体 | Noto Sans SC（遵守随附 OFL 许可证） |
| 本地化 | Qt 自带中文翻译（`qtbase_zh_CN`），启动时加载；打包时随 `translations/` 一同分发 |

yt-dlp 的某些站点提取功能还可能依赖 JavaScript 运行时及相关组件；具体按所使用的 yt-dlp 版本和站点需求部署。项目尚未实现对所有依赖的自动安装与更新。

## 3. 整体构建与架构思路

### 3.1 调用流程

```text
用户操作（Qt Widgets）
       │
       ├── 视频解析请求 → YtDlpEngine → QProcess → yt-dlp JSON 输出
       │                                      └→ VideoInfo / VideoFormat → 格式表
       │
       └── 下载请求 → DownloadOptions → YtDlpDownloadEngine
                                             │
                                             ├→ 生成 QStringList 参数
                                             ├→ QProcess 启动 yt-dlp
                                             ├→ 读取进度与诊断输出
                                             └→ FFmpeg 后处理（视任务需要）
                                                       ↓
                                             Qt 信号更新进度与状态
```

### 3.2 已有模块职责

- **`YtdlpGuiRelease_2_0`**：主窗口、页面导航、16 列格式表、画质和 FPS 筛选、下载控制及状态展示。
- **`YtDlpEngine`**：启动解析进程、读取 JSON、生成视频与格式信息、发出解析状态信号。
- **`YtDlpDownloadEngine`**：构建下载命令、启动进程、解析进度、管理单任务状态和取消流程。
- **`VideoInfo` / `VideoFormat`**：视频级与格式级信息模型。
- **`DownloadOptions` / `DownloadProgress` / `DownloadState`**：下载参数、进度和状态模型。

### 3.3 架构选择原因

1. **Qt Widgets** 适合 Windows 桌面控制面板、表格与设置界面，现有 UI 不需要迁移到 QML。
2. **`QProcess`** 将 yt-dlp 作为独立进程运行，通过异步信号避免在 GUI 线程同步等待下载完成。
3. **解析与下载解耦**，便于未来增加预览、批量解析、任务队列和并发下载。
4. **使用 `QStringList` 传参**，不经 `cmd.exe` 或 PowerShell 拼接执行下载命令，降低命令注入风险。
5. **逐步演进**：先稳定单任务，再抽出参数构建、环境管理和任务调度层，不推倒重写。

### 3.4 计划扩展的模块（尚未全部实现）

| 规划模块 | 职责 |
|---|---|
| `YtDlpEnvironment` | 统一发现、检测和管理 yt-dlp、FFmpeg、JavaScript 相关依赖 |
| `YtDlpArgumentBuilder` | 将各类 GUI 设置转换为经过校验的 yt-dlp 参数 |
| `DownloadTask` / `DownloadManager` | 任务身份、排队、并发、暂停/续传、批量控制 |
| `SettingsManager` | `QSettings` 或结构化配置持久化、预设导入导出 |
| `DownloadHistory` | 下载记录、归档、去重及文件定位 |
| `DiagnosticManager` | 日志级别、实时查看、命令预览、脱敏及导出 |
| `TaskFileTracker` | 记录每个任务拥有的文件，供安全清理与恢复使用 |

## 4. 源码目录

```text
YtdlpGuiRelease_2.0/
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── YtdlpGuiRelease_2.0.h
├── YtdlpGuiRelease_2.0.cpp
├── core/
│   ├── YtDlpEngine.h
│   ├── YtDlpEngine.cpp
│   ├── YtDlpDownloadEngine.h
│   └── YtDlpDownloadEngine.cpp
└── resources/
    └── fonts/
        ├── NotoSansSC[wght].ttf
        └── OFL.txt
```

`FontTest.cpp` 曾用于排查字体渲染问题。旧版本记录称已从工程及 CMake 目标中移除；**接手时应以最新目录与 `CMakeLists.txt` 核实**，不要仅凭本文判断其当前是否仍存在。`.vs/`、`out/` 为 IDE/构建生成目录，不应当视为手工维护的源码。

