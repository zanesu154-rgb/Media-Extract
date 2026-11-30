# 早期登录与 Cookie

[早期项目与版本档案](<README.md>) · 原 V0.6.2 的实现与验证，不是当前安全保证

> 历史原文分册。旧状态、命令和计划不是现行依据。

---

### V0.6.2 — Cookie / 登录支持（已通过测试）

**目标：** 让需要登录的内容可用（B 站 CC 字幕、会员视频、年龄限制视频等）。

**背景依据（本次实测）：**

- 对 B 站视频执行 `yt-dlp --list-subs` 后，可见字幕轨只有 `danmaku xml`，并提示 `Subtitles are only available when logged in`；加 `--compat-options no-live-chat` 后输出 `There are no subtitles for the requested languages`，说明弹幕被当作字幕轨、CC 字幕需要登录。
- `--cookies-from-browser chrome` 在当前 Chrome 上失败：`ERROR: Failed to decrypt with DPAPI`（Chrome 127 起的 App-Bound Encryption，见 yt-dlp issue #10927），因此界面优先推荐 `cookies.txt` 与 Firefox。

**代码修改：**

1. `core/YtDlpDownloadEngine.h`：`DownloadOptions` 新增 `cookieFile`、`cookieBrowser`。
2. `core/YtDlpDownloadEngine.cpp`：`buildArguments()` 在字幕参数之后追加 `--cookies <文件>`（文件存在时优先）或 `--cookies-from-browser <浏览器>`；两者都为空时不产生任何参数。
3. `YtdlpGuiRelease_2.0.h`：新增成员 `m_cookiePathInput`、`m_cookieBrowserBox`、`m_cookieFile`。
4. `YtdlpGuiRelease_2.0.cpp`：
   - 设置页新增「Cookie / 登录」卡片：只读路径框 + 「选择 cookies.txt」/「清除」按钮 + 「从浏览器读取」下拉（不使用 / Firefox / Edge / Chrome）+ 加密限制说明。
   - `loadSettings()` / `saveSettings()` 增加 `download/cookieFile`、`download/cookieBrowser`。
   - `startSelectedDownload()` 校验 Cookie 文件存在性（不存在则提示并中止，避免静默降级），并把下拉框映射为 `firefox` / `edge` / `chrome`。
5. `YtdlpGuiRelease_2.0.cpp`（一键导入与布局修复）：
   - 新增匿名命名空间函数 `cookiesHeaderToNetscape()`，把浏览器请求头形式的 Cookie（`a=1; b=2`，也接受整行 `Cookie: ...`）转换为 Netscape 格式。
   - Cookie 卡片新增「Cookie 域名」输入框与「从剪贴板导入」按钮：读取剪贴板 → 域名留空时从首页链接自动推断（去掉 `www.`）→ 生成加密密文并自动选中；导入前提示该数据含登录凭证、请勿分享。
   - 新增 `prepareCookieHeader()`：剪贴板内容不含 `=`/`;` 时（即只复制了单个会话字段的值），自动补成 `字段名=值`，降低操作门槛。
   - **设置页包进 `QScrollArea`（`settingsScrollArea`）**，修复窗口较小时「Cookie / 登录」卡片被底部裁切、控件重叠的问题；样式表补上 `settingsScrollArea` 的背景规则。

**参数映射：**

| 界面 | yt-dlp 参数 |
|---|---|
| 已保存的加密 Cookie（临时解密后） | `--cookies <程序内部生成的随机临时路径>`（任务结束后整目录删除） |
| 从浏览器读取 = Firefox / Edge / Chrome | `--cookies-from-browser firefox` 等 |

**Cookie 加密存储（已通过测试）：**

- 目标：程序内部保证 Cookie 安全，用户不需要手动管理明文文件。
- `CMakeLists.txt`：`WIN32` 下链接 `crypt32`。
- `YtdlpGuiRelease_2.0.cpp` 匿名命名空间新增 `cookieDataPath()`、`protectCookieText()`、`unprotectCookieText()`、`writeProtectedCookieFile()`、`readProtectedCookieFile()`，基于 `CryptProtectData` / `CryptUnprotectData`（`CRYPTPROTECT_UI_FORBIDDEN`）。
- 存储位置：本机（非漫游）应用数据目录下的随机文件名密文，带隐藏属性，真实路径由程序内部记录、不对外暴露；导入（剪贴板或文件）后立即加密写入磁盘，**不再生成明文 cookies.txt**。
- `startSelectedDownload()`：在系统临时目录下建随机目录并写入随机名临时文件 → 传给 `--cookies`；同时在内部记录该目录位置以便异常退出后清理；解密失败则提示重新导入并中止。
- `cleanupTempCookieFile()` 在下载完成、失败、取消、析构时删除临时明文；**删除失败（文件仍被占用）时保留记录以便后续重试**，不会出现“删不掉又忘记”的残留；构造函数启动时清理上次异常退出的残留（旧格式 `cookie-*.txt` 与新格式随机目录都会清扫）。
- 设置页按钮改为「从文件导入…」「清除并删除」；「清除并删除」需要二次确认，只删除密文文件，不影响下载内容与其它设置。
- 兼容旧版本：启动时若发现旧设置指向明文 `cookies-*.txt`，自动读取并加密保存（原文件保留、不再引用）。
- 域名推断：依次使用「Cookie 域名」输入框 → 首页链接 → 上次成功解析的视频链接；都为空时弹出预填 `.bilibili.com` 的输入框。**域名框只接受合法域名**：保存前与启动恢复时都会校验，非法内容（例如把登录凭证误粘进去）不会被持久化，启动时还会删除旧的非法值；导入时遇到非法内容会立即清空并改用链接推断。

**安全加固与操作简化（已通过测试）：**

- DPAPI 增加**固定熵**（具体取值不在文档中公开）：即使同一 Windows 账户下的其它程序直接调用 `CryptUnprotectData`，缺少该熵也无法解密；解密时先按带熵格式尝试，失败再回退旧版无熵格式，因此旧版本保存的密文不会失效。
- 临时明文文件改用 `QUuid` 随机文件名（不再用进程号）；删除前**覆盖写零**（`wipeAndRemoveFile()`），降低被恢复工具读出的可能；启动时清理残留同样走覆盖删除。
- 新增全窗口快捷键 **`Ctrl+Alt+C`**：在任意页面按一次即导入剪贴板中的 Cookie，无需先切到设置页。
- 设置页新增**剪贴板检测**：进入设置页时自动判断剪贴板是否像 Cookie（含 `=` 且长度合理），是则提示“剪贴板中检测到 Cookie，可直接导入或按 Ctrl+Alt+C”。**只提示、不自动导入。**
- **风险告知与授权约束**：新增 `confirmCookieImport()`，每次导入默认弹出风险确认弹窗（泄露后果、保存方式、临时明文、本机风险、使用建议、授权边界），必须点「我已了解，继续导入」才继续；用户可主动勾选「以后不再提示（不推荐）」，勾选结果由程序内部记录；设置页卡片固定展示风险摘要。
- 明确约束：程序不自动读取浏览器、不自动导入剪贴板；导入只能由用户点击按钮或按 `Ctrl+Alt+C` 发起。
- **最小字段白名单（A）**：导入时若识别出已知站点的登录关键字段，只保留登录必需的最小字段集合（具体字段名见源码，不在文档中列出），丢弃埋点、指纹等无关项；无法识别的站点保留全部，避免破坏其它站点。
- **自动过期（B）**：已保存 Cookie 最长保留 7 天（`CookieMaxAgeDays`），启动时若超期则零覆盖删除并标记为已过期，设置页提示“已超过保存期限并被自动清除，请重新导入”；未过期时状态显示“已加密保存，N 天后自动清除”。

**待验证：** 未编译、未测试。需验证：设置页可滚动、Cookie 卡片完整可见；未设置 Cookie 时行为不变；「从剪贴板导入」后显示「已加密保存」，磁盘只出现一个随机名密文文件（隐藏属性、无明文、界面不显示路径）；下载期间临时文件存在、任务结束后连同目录一起消失；解密失败时提示重新导入；「清除并删除」需要确认且只删密文；重启后状态保持；诊断日志不输出 Cookie 内容。

**验收结果（已通过，2026-11-08）：** 编译通过；剪贴板导入与 `Ctrl+Alt+C` 正常；密文文件为随机名 + 隐藏属性；视频与字幕同时下载正常，不再出现"媒体成功但报退出码 1"；临时目录在任务结束后被删除。用户反馈"没有问题"。

