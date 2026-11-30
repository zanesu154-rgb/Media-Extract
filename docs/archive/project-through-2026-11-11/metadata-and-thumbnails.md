# 封面与元数据

[早期项目与版本档案](<README.md>) · 原 V0.6.3 变更与测试

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

### V0.6.3 — 封面与元数据嵌入（已通过测试）

**目标：** 把缩略图与元数据直接写进媒体文件，省去手工处理。

**代码修改：**

1. `core/YtDlpDownloadEngine.h`：`DownloadOptions` 新增 `embedThumbnail`、`embedMetadata`。
2. `core/YtDlpDownloadEngine.cpp`：`buildArguments()` 追加 `--embed-thumbnail --convert-thumbnails jpg`（统一转 jpg，避免 webp/png 在 mp4 中失败）与 `--embed-metadata`；两项都未勾选时不产生任何参数。
3. `YtdlpGuiRelease_2.0.h/.cpp`：下载参数卡片新增第 4 行「后处理」——`嵌入封面`、`写入元数据` 两个复选框；`startSelectedDownload()` 读取；`updateDownloadControls()` 在下载期间禁用；`loadSettings()` / `saveSettings()` 增加 `download/embedThumbnail`、`download/embedMetadata`。
4. **版本号统一**：`CMakeLists.txt` 的 `project(VERSION ...)` 与 `APP_VERSION` 改为 `0.6.3`；状态栏改为按 `APP_VERSION` 动态显示，不再写死 `V0.5.4`。
5. **FFmpeg 前置检查扩展**：`startDownload()` 的 FFmpeg 检测条件加入 `embedThumbnail` / `embedMetadata`，缺失时给出对应原因（"嵌入封面或写入元数据需要 FFmpeg"），避免下载到一半才失败。
6. **界面本地化**：`main()` 启动时加载 Qt 自带中文翻译（`qtbase_zh_CN`，优先 Qt 安装目录、其次程序目录 `translations/`），修复消息框标准按钮显示 Yes/No、输入框右键菜单显示英文的问题；`package-portable.ps1` 的 windeployqt 参数由 `--no-translations` 改为 `--translations zh_CN`，保证打包后仍为中文。

**参数映射：**

| 界面 | yt-dlp 参数 |
|---|---|
| 嵌入封面 | `--embed-thumbnail --convert-thumbnails jpg` |
| 写入元数据 | `--embed-metadata` |

**验收结果（封面与元数据：已通过）：** 编译通过；两项都不勾时行为与之前一致；勾「嵌入封面」后媒体文件带封面；勾「写入元数据」后标题/上传者写入；两项与字幕同时使用正常；下载期间复选框禁用；重启后勾选状态保留；状态栏显示 `V0.6.3`。用户反馈"1–6 全过，封面能看到"。

**本地化修复（已通过）：** 用户反馈消息框标准按钮显示 `Yes`/`No`、输入框右键菜单为英文；已通过启动时加载 `qtbase_zh_CN` 并配合 `--translations zh_CN` 打包解决；「清除并删除」对话框改为自定义中文按钮「删除/取消」，不依赖翻译文件。用户反馈"没问题"。

