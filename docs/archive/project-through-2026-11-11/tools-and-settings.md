# 工具检测与设置

[早期项目与版本档案](<README.md>) · 原 V0.6.0 的工具定位、检测、FFprobe 与设置

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

### V0.6.0 — 外部工具环境检测统一（开发中）

**开发目标：**

统一视频解析和下载过程中使用的 yt-dlp、FFmpeg、FFprobe 检测方式，为未来的工具路径设置、版本检测、自动更新以及便携版部署建立基础。

**已完成的代码修改：**

1. 修改 `core/YtDlpEngine.cpp`，使视频解析引擎优先查找程序目录中的 `yt-dlp.exe`，其次检查系统 `PATH` 和开发环境备用路径。
2. 修改 `core/YtDlpDownloadEngine.cpp`，使 FFmpeg 优先从程序目录查找，其次搜索系统 `PATH`。
3. 在下载引擎中保存检测到的 FFmpeg 路径，并使用 `--ffmpeg-location` 将其传递给 yt-dlp。
4. 扩展 FFmpeg 检测范围，使「仅音频」模式也能够使用检测到的 FFmpeg。
5. 区分音视频合并和仅音频提取场景下的 FFmpeg 缺失错误提示。
6. 检查当前开发环境中的 `ffprobe.exe`，确认它与 FFmpeg 位于同一个目录，且可以正常运行。
7. 尝试将 `--ffmpeg-location` 参数值由可执行文件路径改为目录路径，但实际测试出现合并失败，因此已恢复到此前验证成功的可执行文件完整路径。
8. 删除本轮排查过程中添加的临时 FFmpeg 诊断代码。
9. 在 `YtDlpDownloadEngine::startDownload()` 中增加 FFprobe 配套检测，根据检测到的 FFmpeg 路径定位同目录下的 `ffprobe.exe`。
10. 使用 `QFileInfo::isFile()` 和 `QFileInfo::isExecutable()` 检查 FFprobe 文件属性，同时对程序目录中的 FFmpeg 候选文件进行相同的文件属性检查。
11. 通过异步 `QProcess` 执行 `ffprobe -version`，检查进程退出状态、退出代码及版本输出，不阻塞主界面。
12. 在 `core/YtDlpDownloadEngine.cpp` 中为 FFprobe 异步检测增加 `QTimer::singleShot()` 超时控制，正式配置为 5000 毫秒。
13. 超时后设置 `ffprobeTimedOut` 动态属性，输出一次超时诊断，并调用 `QProcess::kill()` 请求终止 FFprobe 检测进程；`finished` 回调识别超时标记，避免重复报告普通检测失败。
14. 保留原有 `QProcess::FailedToStart`、非零退出代码以及版本输出前缀检查逻辑，分别通过临时修改代码的方式完成对应异常分支测试，测试结束后全部恢复正式配置。

**第十步至第十三步验收记录：**

- 第十步：FFprobe 同目录文件检测正常，音视频合并成功。
- 第十一步：FFprobe 文件类型及可执行属性检查正常，音视频合并成功。
- 第十二步：FFmpeg 文件属性检查通过，音视频合并成功。
- 第十三步：FFprobe 异步运行检测通过，版本信息正常显示，音视频合并成功。
- 截至第十三步时尚未实现超时控制及异常场景验证；相关功能与后续测试结果已在第十八步至第二十三步进一步完善，详见下方记录。

**第十八步至第二十三步验收记录：**

| 步骤 | 验证内容 | 实际结果 |
|---|---|---|
| 第十八步 | 添加 5000 毫秒异步检测超时控制 | 编译通过；正常 FFprobe 版本检测、下载及音视频合并成功 |
| 第十九步 | 临时将超时值改为 1 毫秒，模拟检测超时 | 成功触发一次超时日志；下载和合并正常；恢复 5000 毫秒后重新编译及验证通过 |
| 第二十步 | 临时使用不存在的 FFprobe 启动路径，模拟 `FailedToStart` | 启动失败提示只出现一次；下载和合并正常；恢复正式路径后验证通过 |
| 第二十一步 | 临时使用无效命令行参数，模拟 FFprobe 非零退出 | 普通运行失败提示只出现一次；下载和合并正常；恢复 `-version` 后验证通过 |
| 第二十二步 | 临时修改版本前缀判断，模拟输出格式不匹配 | 运行失败提示只出现一次；下载和合并正常；恢复原判断条件后验证通过 |
| 第二十三步 | 临时将检测文件名改为不存在的文件，模拟 FFprobe 缺失 | 文件缺失提示只出现一次；下载和合并正常；恢复 `ffprobe.exe` 后验证通过 |

**测试范围说明：**

- 以上结果来自开发者在 Windows / Visual Studio 2026 / `x64-debug` 环境中的人工测试反馈，并非自动化测试报告。
- 第十九步通过 1 毫秒超时模拟验证超时分支；尚未独立验证真实运行满 5000 毫秒后的行为。
- 第二十二步通过临时修改判断条件模拟版本前缀不匹配，并非使用真实的异常版本 FFprobe 文件。
- 第二十三步通过临时修改检测路径模拟文件缺失，没有删除、移动或修改真实的 FFprobe 文件。
- 全部临时代码均已恢复。最终正式配置为 `ffprobe.exe`、`-version`、`versionLine.startsWith("ffprobe version")` 和 5000 毫秒超时。
- 已测试异常分支均未影响 yt-dlp 下载和 FFmpeg 音视频合并，但仍需检查检测进程在复杂时序下的资源释放及生命周期行为。

**第二十四步（已通过测试）：FFprobe 检测进程生命周期核查与最小修改**

本步只针对 `core/YtDlpDownloadEngine.cpp` 中 `YtDlpDownloadEngine::startDownload()` 的 FFprobe 异步检测，不改变下载、音视频合并、后处理显示及取消流程，也不修改任何外部工具文件。

- **源码核查结论：** 原实现的信号连接、`QTimer::singleShot()` 上下文对象（`probeCheck`）、超时动态属性 `ffprobeTimedOut` 与 `deleteLater()` 的基本用法正确；正常退出、`FailedToStart`、超时终止三条路径都能释放检测进程对象，未发现会导致崩溃、重复诊断或阻塞界面的确定性缺陷。
- **发现的弱点：** ①检测进程没有成员句柄，若任务在 5 秒内被重新启动，会同时存在多个检测进程；②超时分支只调用 `kill()`，若个别情况下 `finished` 信号未到达，检测对象会残留到引擎析构；③引擎析构时若检测进程仍在运行，仅依赖 `QObject` 父子关系释放，进程终止时机不确定，可能出现 `QProcess: Destroyed while process is still running` 警告。
- **对应修改：** `core/YtDlpDownloadEngine.h` 新增成员 `QProcess* m_ffprobeCheck` 及 `releaseFfprobeCheck()`、`stopFfprobeCheck(bool waitForExit = false)` 两个私有函数；`core/YtDlpDownloadEngine.cpp` 中启动检测前调用 `stopFfprobeCheck()`，`finished`、`errorOccurred(FailedToStart)` 与超时分支统一改为 `releaseFfprobeCheck()`，超时 `kill()` 后追加 2000 毫秒兜底释放，析构函数开头调用 `stopFfprobeCheck(true)`。
- **验收结果：编译通过，四项人工测试全部通过。** ① 解析、下载音视频合并成功，日志出现“FFprobe 运行检测通过”；② 连续下载多个视频时每个任务只出现一组检测信息，2 个任务共 2 组、线性增长，没有重复创建或残留累积；检测信息只出现在日志/诊断面板，不是弹窗；③ 下载启动后关闭主窗口正常退出，无 `QProcess: Destroyed while process is still running` 警告；④ 取消下载并保留文件后可正常启动新任务并完成。

**第二十五步（已通过测试）：下载设置持久化**

- **目标：** 记住下载目录、合并输出容器、下载类型三项设置，重启程序后自动恢复，减少重复选择。
- **修改：** `YtdlpGuiRelease_2.0.h` 新增私有函数 `loadSettings()`、`saveSettings()`；`YtdlpGuiRelease_2.0.cpp` 引入 `QSettings`，构造函数在默认下载目录确定后调用 `loadSettings()`，设置页选择目录后、以及容器与下载类型变化时调用 `saveSettings()`。
- **存储位置：** Windows 注册表 `HKEY_CURRENT_USER\Software\MediaDownloader\YtdlpGuiRelease_2.0`，键为 `download/directory`、`download/container`、`download/mode`（容器与下载类型保存下拉框索引）。
- **安全与边界：** 只保存目录字符串和两个下拉框索引，不保存链接、Cookie、Token 或任何凭证；保存的目录不存在时回退到系统下载目录，不自动创建目录；恢复下拉框时使用 `QSignalBlocker`，避免构造函数阶段触发格式筛选。
- **验收结果：编译通过，5 项人工测试全部通过。** ① 设置页选择新目录、容器改为 MKV、下载类型改为「仅音频」后关闭程序；② 重启后下载目录、容器、下载类型三项全部恢复；③ 用恢复后的设置实际下载，文件落在恢复的目录中，说明持久化对实际下载生效而不只是界面显示；④ 改为 WebM / 视频和音频后再次重启，恢复结果正确；⑤ 把保存的目录改名或删除后启动，程序回退到系统下载目录，不崩溃且不自动创建目录。
- **重置方式：** 删除 `HKEY_CURRENT_USER\Software\MediaDownloader\YtdlpGuiRelease_2.0` 下的 `download/directory`、`download/container`、`download/mode` 三个键即可回到默认值，不必删除程序文件。

