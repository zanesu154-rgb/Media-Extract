# 打包与发布试验

[早期项目与版本档案](<README.md>) · 便携脚本、安装流程及后续早期打包记录

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

**第二十六步（已创建待运行验证）：便携打包脚本**

- **背景：** 发布目标为个人使用/测试的便携包，不安装到 `Program Files`，因此不采用“用户工具目录 + 提权更新”的方案；`yt-dlp` 更新依靠便携目录可写，直接 `yt-dlp.exe -U` 或手动替换即可。
- **新增文件：** `package-portable.ps1`（仓库根目录），一键生成 `dist\MediaDownloader\`。
- **产物：** 主程序、`yt-dlp.exe`、`ffmpeg.exe`、`ffprobe.exe`、`resources\fonts\`、windeployqt 生成的 Qt 运行库，以及 `README-portable.txt` 使用说明。
- **关键实现：** 自动识别构建目录（优先 `x64-release`）；从构建目录的 `CMakeCache.txt` 解析 `Qt6_DIR` 并回退到 `C:\Qt\6.8.3\msvc2022_64\bin` 查找 `windeployqt.exe`；按 Release/Debug 选择 `--release` / `--debug`；工具从 `-ToolsDir`（默认 `C:\yt-dlp`）复制，缺失时仅警告不中断。
- **安全边界：** 只删除并重建自己的输出目录（先询问，`-Force` 跳过）；不触碰源码、下载媒体、`.part` 文件或工具源文件。
- **未验证：** 脚本由本会话编写，尚未实际执行；待开发者在 PowerShell 中运行并确认产物可拷到其它目录/机器运行。

**第二十七步（已创建待运行验证）：Inno Setup 安装包**

- **目标：** 产出最终交付物 `dist\MediaDownloader-Setup-<版本>.exe`，双击即安装，替代手工拷贝文件夹。
- **新增文件：** `installer/setup.iss`（Inno Setup 6 脚本）、`build-installer.ps1`（暂存 + 编译一条龙）、`installer/THIRD-PARTY-NOTICES.txt`（第三方许可说明）。
- **关键选择：** 默认安装到 `%LOCALAPPDATA%\Programs\MediaDownloader`，`PrivilegesRequired=lowest`，不弹 UAC；这样安装目录可写，包内 `yt-dlp.exe` 仍能 `-U` 自更新。`AppId` 固定以便覆盖升级；`CloseApplications=yes` 在覆盖前提示关闭运行中的程序。
- **版本号来源：** `build-installer.ps1` 从 `CMakeLists.txt` 的 `VERSION` 读取；可用 `-Version` 覆盖。
- **安全边界：** 不写 `[UninstallDelete]`，卸载只删除安装时写入的文件；不触碰下载目录、媒体、`.part` 文件与注册表中的下载设置；不删除或修改 `C:\yt-dlp` 中的工具源文件。
- **未验证：** 尚未安装 Inno Setup、尚未实际运行脚本；待开发者执行 `build-installer.ps1` 并完成安装/卸载/升级测试。

**已通过的测试：**

- 视频解析引擎修改查找顺序后，能够正常解析视频并显示格式列表。
- 修改 FFmpeg 检测优先级后，音视频合并成功。
- 将 FFmpeg 完整路径传递给 yt-dlp 后，音视频合并成功。
- 「仅音频」下载成功，生成的音频可以正常播放。
- 仅音频下载完成后，普通视频下载仍然正常。
- 当前开发环境中的 `ffprobe.exe` 可以正常运行。
- 恢复使用 `C:/yt-dlp/ffmpeg.exe` 作为 `--ffmpeg-location` 参数值后，音视频合并恢复正常。
- 临时诊断代码已删除，编译通过。

**已发现但尚未解决的问题：**

- 将 `--ffmpeg-location` 设置为 `C:/yt-dlp` 时，本次测试出现 `ERROR: You have requested merging of multiple formats but ffmpeg is not installed`。
- 上述问题的具体原因尚未确认。当前采用已验证成功的 `C:/yt-dlp/ffmpeg.exe` 完整路径，不应未经测试再次切换为目录路径。
- FFmpeg 缺失时的错误提示已编译通过，但尚未实际触发验证。
- FFmpeg 与 FFprobe 的初步配套检测、FFprobe 异步运行检测和 5000 毫秒超时控制已实现；正常检测及多种模拟异常分支已通过人工测试。但真实 5000 毫秒超时边界、检测进程复杂生命周期和资源清理竞态尚未充分验证；FFmpeg / FFprobe 版本匹配检查也尚未实现。第二十四步已对检测进程生命周期做最小修改并通过编译与人工验收（成员持有、任务重启与析构统一释放、超时兜底释放），检测进程对象不再残留，每个任务只输出一组检测日志。
- 尚未建立统一的环境管理模块或设置页自定义工具路径功能。

**下一步：**

FFprobe 的同目录查找、文件属性检查、异步运行检测、5000 毫秒超时控制，以及常见模拟异常分支测试均已完成。下一步不再重复添加这些功能。

后续优先任务：

1. 第二十四步已完成 FFprobe 异步 `QProcess` 生命周期核查与最小修改（`finished`、`errorOccurred`、超时回调、`kill()`、`deleteLater()` 的交互，以及成员持有和统一释放），并已通过编译与人工验收，不再重复修改该部分。
2. 已随第二十四步验收确认：连续多次任务时检测进程不重复累积（每个任务一组检测日志属设计内行为），主窗口关闭或引擎析构时无 `QProcess: Destroyed while process is still running` 警告，且下载、音视频合并、后处理显示与取消不受影响。
3. 在安全、可控且不修改真实 FFmpeg / FFprobe 工具文件的前提下，补充真实 5000 毫秒超时边界验证。
4. 补测 FFmpeg 缺失时已经编译通过、但尚未实际触发验证的模式化错误提示。
5. 后续规划 FFmpeg / FFprobe 版本兼容性检查、统一环境管理模块及设置页自定义工具路径。
6. 保持已通过测试的 `--ffmpeg-location` 完整可执行文件路径传递方案，不未经测试改回目录路径。

每次项目源码只做一处最小修改，完成编译与测试后再继续；README.md 的修改则按用户要求，在需要同步文档时一次性列出本轮全部修改位置与完整 Markdown。不得破坏已经通过验收的下载、音视频合并、后处理显示及进程中断功能。

**当前状态：开发中，尚未完成 V0.6.0 全部验收。**

