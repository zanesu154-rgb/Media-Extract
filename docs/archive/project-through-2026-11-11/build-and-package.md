# 早期构建和发布

[早期项目与版本档案](<README.md>) · 原 CMake、外部工具、便携和安装流程；不是现在的命令授权

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

## 5. 配置、构建与运行

### 5.1 开发环境

1. 安装 Visual Studio 2026，并配置 MSVC C++ 工具链和 CMake/Ninja 支持。
2. 安装 **Qt 6.8.3 MSVC x64**；当前预设使用 `C:/Qt/6.8.3/msvc2022_64`。
3. 准备 `yt-dlp`；对合并、提取或转换等操作准备 FFmpeg。
4. 保留 `resources/fonts/` 中的字体和许可证。

### 5.2 CMake 预设

`CMakePresets.json` 当前声明 `x64-debug`、`x64-release`、`x86-debug`、`x86-release`。由于共用的 Qt 路径是 **64 位 Qt**，**x86 预设目前不保证可用**；优先使用 x64 预设。

在 Visual Studio 2026 中打开项目文件夹并选择 `x64-debug` 构建，或在**已初始化 MSVC 环境且具备相关 VS 环境变量**的终端执行：

```powershell
cmake --preset x64-debug
cmake --build out/build/x64-debug
```

Release 构建：

```powershell
cmake --preset x64-release
cmake --build out/build/x64-release
```

当前典型输出：

```text
out/build/x64-debug/YtdlpGuiRelease_2.0.exe
out/build/x64-debug/resources/fonts/NotoSansSC[wght].ttf
```

> 注意：`CMakePresets.json` 中包含依赖 Visual Studio 安装目录环境变量的 CMake 配置；普通 PowerShell 不一定已设置这些环境变量。当前尚未配置正式安装包、Qt 运行库和外部工具的自动部署流程。

### 5.3 运行时工具发现

**V0.6.0 已完成的阶段性修改：**

- `YtDlpEngine` 和 `YtDlpDownloadEngine` 查找 yt-dlp 时，均优先使用程序目录中的 `yt-dlp.exe`，其次搜索系统 `PATH`，最后检查开发环境备用路径 `C:/yt-dlp/yt-dlp.exe`。
- 下载引擎检测 FFmpeg 时，优先查找程序目录中的 `ffmpeg.exe`，其次搜索系统 `PATH`。
- 音视频合并模式和仅音频模式均已接入 FFmpeg 检测及 `--ffmpeg-location` 参数。
- 在当前开发环境中，`C:/yt-dlp/ffmpeg.exe` 和 `C:/yt-dlp/ffprobe.exe` 均存在，且可以正常运行。
- V0.6.0 第十步至第十三步已经增加 FFprobe 配套检测：当任务需要 FFmpeg 时，下载引擎根据检测到的 FFmpeg 路径查找同目录下的 `ffprobe.exe`，检查其文件类型及可执行属性，并使用异步 `QProcess` 执行 `ffprobe -version`。正常场景已通过人工测试，且音视频合并保持正常。
- 当前 FFprobe 检测主要用于输出诊断信息，不会因为检测失败自动取消下载。检测进程使用 `QTimer::singleShot()` 设置 5000 毫秒超时；超时后调用 `QProcess::kill()` 请求终止检测进程，并通过超时标记避免重复输出普通失败提示。第十九步至第二十三步已通过模拟测试覆盖超时、启动失败、非零退出、版本前缀不匹配和文件缺失等分支。尚未单独验证真实等待满 5 秒的超时边界、复杂进程生命周期竞态及 FFmpeg / FFprobe 版本兼容性。
- 第二十四步已完成检测进程生命周期的源码核查并做了最小修改：检测进程由下载引擎成员 `m_ffprobeCheck` 持有，新增 `releaseFfprobeCheck()` / `stopFfprobeCheck()` 统一释放；启动新任务前先终止残留检测进程，引擎析构时先终止并等待检测进程退出，超时 `kill()` 之后追加 2 秒兜底释放。该修改已编译通过并通过人工测试；每个需要 FFmpeg 的新任务会输出一组检测日志，属设计内行为，不重复累积。
- 当前已验证成功的传参方式为 `--ffmpeg-location C:/yt-dlp/ffmpeg.exe`。传递目录路径 `C:/yt-dlp` 曾导致合并时提示 FFmpeg 未安装，原因待排查，暂不采用。
- FFmpeg 缺失时的模式化错误提示已完成代码修改并编译通过，但尚未实际触发验证。
- 目前尚未实现统一的工具环境管理类、设置页自定义路径、版本信息展示或自动更新功能。

**注意：** 当前只是逐步统一了部分查找及参数传递规则，不能认为 V0.6.0 的环境管理系统已经全部完成。

### 5.4 便携打包（个人使用与移植）

发布目标为**便携包**：`dist\MediaDownloader\` 整个文件夹拷到另一台电脑即可运行，不写注册表以外的系统位置，也不安装到 `Program Files`。

```powershell
# 先构建（建议 Release），再打包
cmake --preset x64-release
cmake --build out/build/x64-release

powershell -ExecutionPolicy Bypass -File .\package-portable.ps1
# 可选参数：
#   -Force            直接覆盖旧输出目录（不询问）
#   -BuildDir <dir>   指定构建目录
#   -QtBinDir <dir>   指定含 windeployqt.exe 的目录
#   -ToolsDir <dir>   指定 yt-dlp.exe / ffmpeg.exe / ffprobe.exe 所在目录（默认 C:\yt-dlp）
#   -SkipTools        只打包程序与 Qt 运行库
```

产物结构：

```text
dist/MediaDownloader/
├── YtdlpGuiRelease_2.0.exe
├── yt-dlp.exe
├── ffmpeg.exe
├── ffprobe.exe
├── README-portable.txt
├── resources/fonts/NotoSansSC[wght].ttf
└── Qt6*.dll、platforms/、styles/ …（由 windeployqt 生成）
```

与现有查找规则的配合：两个引擎都优先使用程序目录中的工具，因此把三个工具放在 exe 同级目录后，**不需要任何代码改动**即可生效；`--ffmpeg-location` 也会自动指向包内的 `ffmpeg.exe`。

**yt-dlp 更新（便携版）**：该文件夹可写，直接执行 `yt-dlp.exe -U`（或 `--update-to nightly`）即可自更新，也可手动替换 exe，不需要管理员权限；只要不把包放进 `Program Files` 就不会遇到权限问题。

脚本安全边界：只删除并重建自己的输出目录（会先询问，`-Force` 才跳过）；不修改源码、下载目录中的媒体或 `.part` 文件，也不改动 `-ToolsDir` 中的工具源文件。

**状态：脚本已创建，尚未在本机实际运行验证。**

### 5.5 安装包（setup.exe，最终交付形态）

个人使用与移植的最终目标是**一个双击即可安装的 exe**，因此用 Inno Setup 把 §5.4 的便携目录封装为安装程序。

```powershell
# 1) 安装 Inno Setup 6（只需一次）
winget install JRSoftware.InnoSetup

# 2) 构建 + 生成安装包
powershell -ExecutionPolicy Bypass -File .\build-installer.ps1

# 可选参数：
#   -Force        重新生成便携目录（不询问）
#   -SkipStage    复用已有 dist\MediaDownloader
#   -Version x.y.z 覆盖版本号（默认从 CMakeLists.txt 读取）
#   -ToolsDir <dir> 指定工具来源目录
```

产物：`dist\MediaDownloader-Setup-<版本>.exe`。

| 项目 | 取值 |
|---|---|
| 安装位置（默认） | `%LOCALAPPDATA%\Programs\MediaDownloader`（**按用户安装，不需要管理员权限**） |
| 快捷方式 | 开始菜单必建，桌面可选（默认不勾选） |
| 卸载 | 控制面板 / 设置中可卸载，只删除安装时写入的文件 |
| 升级 | `AppId` 固定，重新运行新版 setup.exe 即覆盖升级 |
| 运行中更新 | `CloseApplications=yes`，安装前提示关闭正在运行的程序 |

选择 `%LOCALAPPDATA%` 而不是 `Program Files` 的原因：安装目录可写，包内的 `yt-dlp.exe` 仍可直接 `-U` 自更新，不会遇到权限问题；同时仍是一个正式的安装包（开始菜单、卸载项、升级）。

**安装包不删除用户数据**：卸载程序只移除安装时写入的文件，不会触碰下载目录中的媒体、`.part` 文件，也不会删除注册表中的下载设置（`HKCU\Software\MediaDownloader\...`），需要时可手动删除。

第三方组件许可说明随安装包一起复制到安装目录：`THIRD-PARTY-NOTICES.txt`（yt-dlp、FFmpeg/FFprobe、Qt、Noto Sans SC）。

**状态：脚本已创建，尚未在本机实际运行验证。**

