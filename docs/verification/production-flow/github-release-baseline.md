# 2026-12-01 项目基线与 GitHub Release 交付

## 范围

用户授权统一最新文档、提交源码到 `zanesu154-rgb/Media-Extract` 并执行构建，使工作流输出编译后的 Windows Release EXE。保持 0.6.3，不新增下载功能；保留本地和目标仓库历史，不操作用户日用 `x64-release`、真实 Cookie 或下载文件。

## 文档与实现

- README 汇总 UI-40、设置补充、Debug／Release 功能差异和未覆盖事项；旧 README 与路线完整转存至日期快照，调整相对链接。
- 修正代码地图中历史页占位、工作台组成、默认解析帧率等滞后表述；同步导航、构建、交付说明与发布说明。
- GitHub 工作流在干净 Windows runner 上构建 Debug 并执行离线回归，再构建普通 Release；独立打包 Qt 运行库、字体、安装 EXE 和 SHA256。外部媒体工具不捆绑，包内明确前置条件。
- 标签发布为预览版，工作流及发布记录不将旧自动测试或桌面反馈扩大成当前版本全场景通过。

- 首次本地配置发现预设强制引用的 VS 内部 `SegmentHeap.cmake` 不存在；仅移除 x64-debug 中的该引用，保留其他预设原值，保持其余架构、Qt 路径和构建类型不变。

## 实际执行

- 静态：18 份受影响文档／快照的本地链接目标均存在；PowerShell 打包脚本语法解析、`git diff --check` 通过。
- 本地 x64 Debug：移除预设失效引用后，沙箱内 MSVC PDB 服务报 C1902；使用已批准的沙箱外构建后配置成功，260/260 构建步骤通过，未修改 Windows 权限或执行策略。
- 本地离线 CTest 首轮 56/57，通过定向复跑确认同一项失败。测试全窗按文字定位字幕复选框存在同名控件歧义，已限定到工作台；随后诊断显示首批未撤销的 6 秒单次计时器误中断后续批次等待。改为可停止的局部计时器并在首批结束后停止，保留原超时时间及全部批次执行／归档证据断言，不修改生产下载代码。修复后定向 1/1（16.43 秒），全套 57/57（79.77 秒）通过，无跳过。
- Git：本地提交 `d03d545`；通过合并提交 `4787260` 保留目标仓库初始化历史。原 origin 保留为 upstream，新 origin 为用户指定仓库。
- 推送：GitHub 拒绝 OAuth 登录创建 workflow，因为缺少 workflow scope。用户完成官方设备授权后，提交 `934eae9` 已成功推送。首次运行 [46459064543](https://github.com/zanesu154-rgb/Media-Extract/actions/runs/46459064543) 已启动；为纳入本地发现的测试定位修复而主动取消，基于修复提交 `46ea604d0a37abdf6194906108deb151f9e6b1c8` 的新运行 [46459830880](https://github.com/zanesu154-rgb/Media-Extract/actions/runs/46459830880) 已成功：云端 57/57（52.00 秒），Release 构建、打包、启动检查及 artifact 上传均通过。

- Artifact：GitHub 已保存产物 `15399035731`，大小 102,209,196 字节。通过本地 CLI 下载整份 artifact 遇存储端 HTTP 503（Egress is over the account limit），不将本地下载记为通过。
- 自动发布：已推送 `v0.6.3-preview.1`，指向已验证的 `46ea604`。标签运行 [46461303360](https://github.com/zanesu154-rgb/Media-Extract/actions/runs/46461303360) 全部成功：Debug 全套 57/57（48.26 秒）、Release 编译、运行库打包、安装包生成、启动检查、artifact 下载及 Release 发布均通过。源码标签实际指向 `46ea604d0a37abdf6194906108deb151f9e6b1c8`。

## 已交付附件

[预览版 v0.6.3-preview.1](https://github.com/zanesu154-rgb/Media-Extract/releases/tag/v0.6.3-preview.1) 已发布，全部附件状态为 uploaded：

| 文件 | 字节数 |
|---|---:|
| `YtdlpGuiRelease_2.0.exe` | 897,024 |
| `MediaDownloader-0.6.3-windows-x64.zip` | 55,813,138 |
| `MediaDownloader-Setup-0.6.3.exe` | 46,562,722 |
| `SHA256SUMS.txt` | 295 |

GitHub 为三个二进制附件计算的 SHA256 均与发布的清单一致。主程序已独立下载，其本地 SHA256 及 PE 机器类型 `0x8664`（Windows x64）核对通过；没有运行本地下载的 Release EXE。随后分别下载 ZIP 和安装包，全部文件大小和本地 SHA256 均与清单及 GitHub 元数据一致；ZIP CRC、Qt 核心 DLL／平台插件、字体、许可、运行说明和内含主程序哈希检查通过。安装包未在本机安装。包内编译器运行库以 `vc_redist.x64.exe` 安装程序形式提供，未自动执行；已在 README、发布说明和实际 Release 说明中明确缺少 VC++ 运行库时的先行安装步骤，未宣称干净机器直接运行通过。

## 未覆盖

真实站点下载、凭证读取、Windows 最终视觉验收、非开发机安装／升级／卸载、签名。UI-40、R21、R09 及原有认证／列表边界继续保留。详细实机步骤见 UI-40 原验证页；本轮不要求用户重复已执行的自动测试。
