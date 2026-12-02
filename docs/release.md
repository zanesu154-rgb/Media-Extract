# GitHub 构建与预览发布

项目版本 0.6.3。当前预览版 [v0.6.3-issue5.1](https://github.com/zanesu154-rgb/Media-Extract/releases/tag/v0.6.3-issue5.1) 包含工作台修正与 AcFun 下载修复，[标签工作流](https://github.com/zanesu154-rgb/Media-Extract/actions/runs/46663391717)已通过。首次预览版见[交付验证记录](<verification/production-flow/github-release-baseline.md>)。

## 工作流与产物

[Windows build and release](<../.github/workflows/windows-release.yml>) 在 `main` 推送、面向 `main` 的 PR、手动运行及 `v*` 标签推送时构建。Windows 2022 runner 安装 Qt 6.8.3/MSVC x64，先构建 Debug 并串行执行离线 CTest，再构建普通 Release；任一阶段失败即停止交付。

构建目录为 `out/build/ci-debug` 和 `out/build/ci-release`，打包临时目录为 `out/ci-stage`，下载产物在 `out/ci-release`。这些都是云端独立目录，不使用本机日用 `x64-release`。工作流不导入 Cookie、不运行真实站点下载，也不启用 R08 专属候选模式。

| 文件 | 用途 |
|---|---|
| `YtdlpGuiRelease_2.0.exe` | 优化编译后的主程序；依赖兼容 Qt 运行库，不能作为独立单文件使用。 |
| `MediaDownloader-0.6.3-windows-x64.zip` | 推荐便携包，包含主程序、Qt DLL、平台插件、VC++ 运行库安装程序、字体及许可说明。完整解压后运行。 |
| `MediaDownloader-Setup-0.6.3.exe` | 当前用户安装包，默认安装至 `%LOCALAPPDATA%\Programs\MediaDownloader`。 |
| `SHA256SUMS.txt` | 以上文件的 SHA256 校验值。 |

包中 `vc_redist.x64.exe` 是 Microsoft Visual C++ x64 运行库安装程序。系统缺少该运行库时，先在解压目录或应用安装目录运行它；当前安装包只复制它，不会自动安装。云端启动检查不能证明未安装运行库的机器可直接启动。

外部 `yt-dlp.exe`、`ffmpeg.exe` 和 `ffprobe.exe` **不在本轮包内**。从[发布说明](<releases/0.6.3.md>)链接的官方来源取得后，放到应用安装目录／解压目录内，与主程序同级，或加入 PATH。包内 `README-runtime.txt` 同样说明此前置条件；不将缺工具包称为完整下载环境。Qt 采用动态链接，包内提供许可文本及对应源码获取地址。软件和安装包未签名。

## 下载本次构建

进入仓库 **Actions → Windows build and release**，打开绿色成功的运行，在底部 Artifacts 下载 `MediaDownloader-windows-x64-<提交 SHA>` 并解压。推荐运行其中的安装包，或继续解压便携 ZIP。独立 EXE 不适合直接双击测试。

已发布的预览版可直接从 [Releases](https://github.com/zanesu154-rgb/Media-Extract/releases) 下载对应文件；本轮提交、运行及发行链接记在[验证记录](<verification/production-flow/github-release-baseline.md>)。

## 后续发布

1. 更新 CMake 项目版本及应用版本宏，准备对应 `docs/releases/<版本>.md`，同步工作流中的发布说明路径及包文档，不凭开发步骤编号自动升版本。
2. 在 x64 Debug 完成所需回归，提交到 `main`，确认工作区和提交范围；不操作日用 `x64-release`。
3. 在仓库目录的 Git 终端创建并推送与 CMake 版本一致的标签，例如 `git tag v0.6.3-preview.2`，然后 `git push origin v0.6.3-preview.2`。标签版本不符会拒绝打包。
4. 标签工作流成功后，自动将 EXE、ZIP、安装包和校验文件发布为 **prerelease**。普通分支／PR 构建只有 Actions artifact，不创建发行版；PR 只有只读仓库权限。
5. 在 Actions 中检查构建、测试、打包与发布均成功，并核对 Release 附件。需要重跑失败构建时使用原运行的 Re-run failed jobs；不要移动或覆盖已有标签。

也可在 Actions 页面点击 **Run workflow → main → Run workflow** 手动取得构建产物；该入口不会发布 Release。工作流使用 GitHub 自带 `GITHUB_TOKEN`，无需在源码或 Secrets 中保存个人令牌；创建 Release 的写权限只授予标签发布 job。

## 验证边界

离线回归、Release 编译、包结构检查与全新 runner 中的启动检查，均不能替代 Windows 桌面视觉、实际媒体下载、非开发机安装／升级／卸载和站点认证验收。普通 Release 的 Debug 专属历史与合集功能关闭；本版范围见[预览说明](<releases/0.6.3.md>)。

实现依据：[Qt 安装 action](https://github.com/jurplel/install-qt-action)、[GitHub artifact action](https://github.com/actions/upload-artifact)、[GitHub CLI release create](https://cli.github.com/manual/gh_release_create)。
