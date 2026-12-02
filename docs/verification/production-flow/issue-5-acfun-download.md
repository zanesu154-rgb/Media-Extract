# Issue #5 AcFun 单视频自动下载

[Issue #5](https://github.com/zanesu154-rgb/Media-Extract/issues/5) 报告的视频是原生 HLS，截图显示分辨率、帧率和总码率，音视频编码栏为空。原有选流只接收可确认的合一流或可配对的分流，因此推荐为空，下载前也会拒绝。

现有已确认组合仍优先。缺少可用组合时，AcFunVideo 点播的原生 MP4 HLS 可以按本视频的唯一 Format ID 下载。候选须有宽高，且两个编码均未声明。重复 ID、明确缺流、其他站点和直播不进入此规则。选流依次比较高度、帧率和码率，界面及日志将回退结果标为「音轨待确认」。按原格式请求，不另配音轨。通用播放列表仍沿用原有选流。

AcFun 上游从 HLS 提取格式，并补充站点返回的宽高、帧率、总码率和可取得的编码字段。参见 [yt-dlp AcFun 提取器](https://github.com/yt-dlp/yt-dlp/blob/master/yt_dlp/extractor/acfun.py)。开发期间，本机匿名查询历史样例 `ac48973913` 的格式信息时遇到 AcFun CDN 超时或 TLS 断开。现场验收结果见下文。

## Windows 复验

完整解压 Issue 中的便携 ZIP 到新目录，运行 `YtdlpGuiRelease_2.0.exe`。使用现有的 yt-dlp、FFmpeg 和 FFprobe，可通过 PATH 查找或放在程序同级。选择一个新的临时保存目录。沿用原 Issue 的设置：最高画质、MP4、视频和音频、自动帧率、无字幕和额外后处理、关闭整个播放列表。

1. 在「添加链接」加入原 AcFun 链接，勾选后直接点「开始待执行下载…」，在确认框开始下载。核对单条完成，播放文件并确认画面和声音。
2. 加入同一 AcFun 链接及另一条已知可下载的单视频。高亮 AcFun，点「解析视频」并选择与实际使用条件一致的解析方式。核对格式区自动选中一项，若走 HLS 回退应提示「音轨待确认」。无需点「应用所选格式到任务」。勾选两项后开始待执行下载，核对两条分别完成、文件对应正确，且两份文件均有画面和声音。为避免同名文件复用，可为本步使用另一个临时目录。

请在 Issue 回报 1、2 各自通过或不通过。若有一项失败，请附可公开的原 AcFun 视频链接或 `ac` 编号、yt-dlp 版本、本次使用的登录方式，以及运行日志中相应的「批量选流」和失败行。若文件生成但无声，请注明单条或混合场景与所选 Format ID。只需脱敏内容，无需 Cookie、带签名的媒体链接或完整 JSON。

## 验证记录

- [PR #6](https://github.com/zanesu154-rgb/Media-Extract/pull/6) 已合并（`9b9775b`），Issue 已在用户确认后按完成关闭。预览标签运行完成了普通 Release 编译、打包和启动检查。[Windows 工作流](https://github.com/zanesu154-rgb/Media-Extract/actions/runs/46663391717)
- **用户实机验收通过。** 用户确认第 1、2 项均通过，覆盖 AcFun 直接单条下载，以及先解析但保留自动选流的混合批次，含成品画面与声音检查。
- **自动验证通过。** 本地 `x64-debug` 构建成功，定向 CTest 4/4（25.47 秒），本地和云端全套均 57/57。受控夹具复现截图中的纵向分辨率与码率差异，核对两条流程的请求和结算。另用本机合成 HLS 验证 yt-dlp 按数字 ID 下载，FFprobe 检出两条流。[预览发布记录](https://github.com/zanesu154-rgb/Media-Extract/releases/tag/v0.6.3-issue5.1)

后续开发范围见[当前开发路线](<../../development-roadmap.md>)。
