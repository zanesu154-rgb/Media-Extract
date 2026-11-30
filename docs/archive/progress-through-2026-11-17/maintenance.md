# 当时的维护与构建说明

[开发进度快照 · 2026-11-17](<README.md>) · 旧时的已知问题、后续路线、脚本与维护规则

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

## 5. 已知问题与后续路线

- **暂缓：** 部分弹窗偶发到屏幕左上角。尚无稳定复现/根因，用户要求先不处理；不要混入日志修改。
- 解析和下载的凭证/网络配置尚未统一；批量 FPS 条件、列表链接上下文及多个输出结果需要专项核对。
- 任务和历史页仍有占位，顺序批量不等于队列、持久化、并发或历史实现。
- 优先逐步提取参数构建、环境服务、任务模型、文件归属和历史；再做并发、直播、代理/限速/重试、音频转换/章节/模板等。
- yt-dlp 更新需区分官方独立版与 pip/包管理器，显示目标路径和来源；运行中不替换工具，不擅自覆盖用户 PATH 工具。
- 发布计划把工具放到主程序 EXE 同级，不是源码目录或当前工作目录；JavaScript 运行时/EJS 依赖与二进制许可需要实际核对。
- 后续路线是规划，不作任何功能已经实现的保证；每次只推进一个可测试源码步骤。

## 6. 构建与代码入口

Windows / Visual Studio 2026 / MSVC x64 / C++20 / Qt 6.8.3（`C:/Qt/6.8.3/msvc2022_64`）/ CMake + Ninja。Qt Widgets 链接 Core/Gui，Windows Cookie 使用 crypt32。

在 VS 打开文件夹选择 `x64-debug`，或在已初始化 MSVC/VS 环境的终端执行：

```powershell
cmake --preset x64-debug
cmake --build out/build/x64-debug
# 发布构建
cmake --preset x64-release
cmake --build out/build/x64-release
```

预设引用 VSINSTALLDIR；普通 PowerShell 可能缺环境。x86 预设共用 x64 Qt，不作为已支持目标。字体文件与许可证必须保留。构建配置见[CMake](<../../../CMakeLists.txt>)和[预设](<../../../CMakePresets.json>)。

- [主窗口](<../../../YtdlpGuiRelease_2.0.cpp>) / [声明](<../../../YtdlpGuiRelease_2.0.h>)：页面、设置、Cookie 及当前批量编排。
- [解析引擎](<../../../core/YtDlpEngine.cpp>)：QProcess + JSON。
- [下载引擎](<../../../core/YtDlpDownloadEngine.cpp>)：参数、进度、取消和 FFprobe 检测。
- 工具自动查找：应用目录 → PATH → yt-dlp 开发备用路径；FFmpeg 优先应用目录再 PATH。保留已验证 FFmpeg 完整文件路径传参。
- [便携脚本](<../../../package-portable.ps1>)、[安装脚本](<../../../build-installer.ps1>)、[Inno Setup 配置](<../../../installer/setup.iss>)：均需实际发布验收，缺工具警告不代表完整包；具体历史用法见存档。不要未经检查使用 Force 重建输出。

## 7. 维护约定

每轮集中记录“改了什么、谁测了什么、哪些没测、下一步是什么”。长期规则维护在[开发技能](<../../../skills/media-downloader-dev/SKILL.md>)，历史详情维护在带日期归档。没有测试反馈不能把待验证改为通过；不得用旧存档覆盖新状态。

