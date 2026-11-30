# 字幕与边界

[早期项目与版本档案](<README.md>) · 原 V0.6.1 和当时的部分验收

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

### V0.6.1 — 字幕下载（部分通过）

**目标：** 在「下载参数」卡片中增加字幕选项，把 yt-dlp 的字幕能力接入 GUI，默认不勾选，完全不影响原有下载行为。

**代码修改：**

1. `core/YtDlpDownloadEngine.h`：`DownloadOptions` 新增 `writeSubtitles`、`writeAutoSubtitles`、`subtitleLanguages` 三个字段。
2. `core/YtDlpDownloadEngine.cpp`：`buildArguments()` 在 `--keep-video` 之后按条件追加 `--write-subs`、`--write-auto-subs`、`--sub-langs <语言>`；三项都不勾选时不产生任何字幕参数。
3. `YtdlpGuiRelease_2.0.h`：新增前置声明 `QCheckBox` 与成员 `m_subtitlesCheck`、`m_autoSubtitlesCheck`、`m_subtitleLangsEdit`。
4. `YtdlpGuiRelease_2.0.cpp`：在下载参数网格第 3 行（跨两列）加入「下载字幕」「下载自动生成字幕」两个复选框与「字幕语言」输入框；`startSelectedDownload()` 读取这三个控件，并用 `QRegularExpression` 校验语言字符串只含字母、数字、点、星号、逗号、连字符；`updateDownloadControls()` 在下载期间禁用这三个控件；`loadSettings()` / `saveSettings()` 增加 `download/subtitles`、`download/autoSubtitles`、`download/subtitleLangs` 三个键。

**参数映射：**

| 界面 | yt-dlp 参数 |
|---|---|
| 下载字幕 | `--write-subs` |
| 下载自动生成字幕 | `--write-auto-subs` |
| 字幕语言（非空时） | `--sub-langs zh.*,en.*` |

**补充修复（已通过测试）：**

- 问题：语言填 `zh.*` 时按正则匹配，会同时下载 `zh-CN`、`zh-Hans`、`zh-Hant`、`zh-HK` 多条；B 站还会把 `danmaku`（弹幕）当字幕轨一起下载。
- 修改：`DownloadOptions` 新增 `excludeLiveChat`，`buildArguments()` 在需要时追加 `--compat-options no-live-chat`；界面新增「排除弹幕」复选框与「常用语言」下拉（`zh-Hans` / `zh-CN` / `zh-Hant` / `zh-HK` / `en-US` / `ja` / `all`），下拉只负责把代码填进输入框，仍可手工修改；输入框占位提示与说明文字改写为“精确代码只下载一条”。- 待验证：填 `zh-Hans` 只产生一个 `.vtt`；勾「排除弹幕」后不再出现 `danmaku.xml`；下拉选择能正确回填代码。
- 语言下拉扩充（本轮）：改为用 `itemData` 保存代码，共 28 项，覆盖 `zh-Hans`、`zh-CN`、`ai-zh`（B 站 AI 字幕）、`zh-Hant`、`zh-HK`、`zh-TW`、`en-US`、`en`、`ja`、`ko`、`ru`、`de-DE`、`fr-FR`、`es-ES`、`pt-BR`、`it`、`ar`、`th`、`vi`、`id`、`tr`、`pl`、`nl`、`uk`、`hi`，以及 `all`、`all,-danmaku`、`zh.*`（全部中文变体）。

**验收结果（已通过）：**

- 编译通过。
- 测试 1（默认不勾选时下载参数与原行为完全一致）：**通过**。
- 测试 2（非法字幕语言被拦截并提示）：**通过**。
- 测试 3 / 4 / 5（字幕文件生成、语言过滤、自动字幕）：**已通过**（Cookie 生效后）。B 站视频可列出并下载 CC 字幕；语言填 `zh.*` 时会按正则匹配下载多条中文，属于参数用法问题，已由本轮「排除弹幕 + 常用语言预设 + 精确代码提示」缓解。
- 后续计划：`--sub-format srt` 按需增加；`zh.*` 多语言并存属于 yt-dlp 正则语义，无法在下载后自动去重（不删除用户文件）。

