# 构建与验证（Windows / x64 Debug）

[回到开发文档导航](<README.md>)。下面的构建与测试命令用于获准的开发验证，不是接手或纯文档修改的必做步骤。**不要配置、生成、清理、覆盖或运行用户保留的 `x64-release`，不要读取其设置与凭证。**

## 环境与命令

[CMake](<../CMakeLists.txt>) 要求 3.21+、C++20、Qt 6.8.3 Widgets、AUTOMOC。[预设](<../CMakePresets.json>)采用 Ninja、MSVC `cl.exe`、`C:/Qt/6.8.3/msvc2022_64`。2026-12-01 已移除 x64-debug 对 VS 内部 `SegmentHeap.cmake` 的强制引用，避免缺少该文件时配置失败。原有 x86 预设共用 x64 Qt，不视为支持目标。[字体许可](<../resources/fonts/OFL.txt>)及配套 Noto Sans SC 字体是配置输入。

**Visual Studio**：打开项目文件夹，切换为 `x64-debug`，启动项选 `YtdlpGuiRelease_2.0.exe`（不是测试程序或受控 helper）。先构建再按 Ctrl+F5 不附加调试器启动；需定位断点才用 F5（附加调试器）。启动 GUI/真实下载另外按任务和授权决定。

**命令行**：从 Visual Studio 启动 **x64 Native Tools Command Prompt**，进入项目根目录。可用 `where cl`、`where cmake`、`where ninja`、`where ctest` 和 `echo %VSINSTALLDIR%` 核对环境；普通 PowerShell 不一定载入这些变量或工具。不要为了验证而改 Windows 权限/执行策略、重装或全量清理。

```bat
cmake --preset x64-debug -DBUILD_TESTING=ON
cmake --build out/build/x64-debug
ctest --test-dir out/build/x64-debug -N
ctest --test-dir out/build/x64-debug --output-on-failure --no-tests=error --parallel 1
```

逐条执行，前一条失败就停；`-N` 只列出测试，不算执行通过。预设配置和构建写入 `out/build/x64-debug`，CTest 执行构建出的测试，可能写 Debug 测试日志及受控临时文件；无需管理员。已有正确配置可直接增量构建。先检查失败目标、退出码和脱敏诊断；如果怀疑旧对象/头依赖造成 ABI 混用，先核对主窗及相关目标是否重编，再决定只在 Debug 做额外重建，不默认清空输出。

针对某一改动可先跑相关组（示例为待执行区），再按范围跑全套：

```bat
ctest --test-dir out/build/x64-debug -R "^(mixed_pending|pending_batch_panel)$" --output-on-failure
```

目标、注册名、`BUILD_TESTING` 和 Qt 测试运行环境以 [CMake](<../CMakeLists.txt>)为准。当前 `x64-debug` 登记 57 项。工作台走 `normal_home_public_candidate`，解析子进程走 `inspection_process`，选流规则走 `format_selection_policy`。其他用例见[代码地图](<code-map.md>)，最近验收及对应运行见[基线核对记录](<verification/issue-7-doc-sync.md>)。

## 如何选验证层

- **静态**：核对生产目标、信号接线、入参／状态边界。查不到不记为通过。
- **离线自动**：纯值、Qt 信号、offscreen Widgets 及本地受控进程。受控 helper 在独立测试目录，绝不替换正式 yt-dlp 或用户工具。offscreen 不能代替真实 DPI 与界面操作。
- **人工现场**：明确 x64 Debug、控件原名、样例、等待条件、预期音画/产物和失败返回点；只测获准的真实运行与数据，使用虚构凭证检查脱敏。不要清除用户 Cookie 或把诊断摘要当作最终产物测量。按[验证索引](<verification-index.md>)找到对应记录，分开写助手执行、用户现场及未覆盖项。

## R08 测试输出目录

项目内 `out/r08-test-output/` 是 R08 启动器管理的留存产物根目录。按试用类型及本次启动分目录；真实勾选下载在 `public-candidate/<本次运行>/output/`，离线候选在 `offline-candidate/<本次运行>/output/`，两类候选下载的自动回归在 `automated/`。每批保留自己的 `final` 和 `attempt-N`，以预览顶部显示的路径为准。不要复用旧批次或把测试产物写进日常下载目录。

独立预览器显式手选的输出目录、不会留存的自动测试临时文件，以及不经这些启动器的常规下载不在此约定内。既有试用产物不迁移、不自动清理。

## 工具与发布边界

开发时工具可从应用目录或 PATH 定位，yt-dlp 另有开发备用路径；FFmpeg 保持已验证的完整可执行文件传参。源码目录、进程工作目录与 EXE 目录不能混用，不擅自覆盖 PATH 工具或替换正在使用的程序。工具版本与参数兼容性以真实核对为准，本页不要求执行它们。

[便携脚本](<../package-portable.ps1>)、[安装脚本](<../build-installer.ps1>)、[Inno Setup 配置](<../installer/setup.iss>)和[第三方声明](<../installer/THIRD-PARTY-NOTICES.txt>)是发布入口，不是日常 Debug 流程。启用发布操作需要单独授权，先核对脚本输出位置、覆盖开关及依赖许可，不能拿缺工具警告或历史用法替代干净机器验收。

## GitHub 自动构建与预览发布

[发布工作流](<../.github/workflows/windows-release.yml>)在 Windows 2022 runner 上使用 MSVC x64 和 Qt 6.8.3。`out/build/ci-debug` 以 `BUILD_TESTING=ON` 构建并串行执行离线回归。`out/build/ci-release` 以 `BUILD_TESTING=OFF` 和 `R08_RELEASE_CANDIDATE=OFF` 构建普通 Release。CI 调用 [`scripts/package-ci.ps1`](<../scripts/package-ci.ps1>)打包，随后检查打包后的程序能否启动。产物包括主 EXE、含 Qt DLL 与 VC++ 运行库安装程序的便携 ZIP、安装 EXE 及 SHA256。媒体工具需单独取得。`main`、PR 和手动触发提供 Actions 产物，`v*` 标签还会发布预览版。详见[自动发布说明](<release.md>)。
