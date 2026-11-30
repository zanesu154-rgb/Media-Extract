# yt-dlp 本地参考（按参数查）

这是**本地上游快照**，不证明程序已支持某个选项；实际行为以有效工具版本、源码和对应测试为准。找 GUI 是怎么传参的，先读[代码地图](<../../code-map.md>)。仅查询资料不授权试跑真实下载、更新工具或读取凭证。

**常查：** [`-f`/`-S`](<format-options.md>) 与[选流语法](<format-selection.md>) · [下载进度 / `--print`](<diagnostics.md>) · [`--cookies`、`--cookies-from-browser`、`-P`](<download-files.md#filesystem-options>) · [`--ffmpeg-location`、嵌入封面/元数据](<post-processing.md>)。

下列分册保留原正文；[上游 README](<https://github.com/yt-dlp/yt-dlp#readme>)可能比快照更新。

- [上游导言与原目录](<upstream-contents.md>)：原目录也已指向拆分后的各节
- [安装、更新与发行文件](<installation.md>)：官方下载方式、发行文件、许可及更新渠道
- [依赖与 yt-dlp 自身构建](<dependencies.md>)：Python、FFmpeg/FFprobe、JS 等依赖，以及上游构建说明
- [通用命令选项](<general-options.md>)：版本、配置入口、别名、JS 运行时与直播起始
- [网络与视频选择](<network-and-selection.md>)：代理、地域、播放列表选择与数量限制
- [下载与文件系统选项](<download-files.md>)：限速/重试、输出路径、临时文件、Cookie 选项
- [缩略图、快捷方式和诊断](<diagnostics.md>)：详细输出、模拟、进度模板、兼容选项
- [视频格式、字幕与认证选项](<format-options.md>)：格式选择和排序开关、合并容器、字幕、认证参数
- [后处理选项](<post-processing.md>)：音频、转封装、元数据、章节、FFmpeg 路径
- [SponsorBlock、Extractor 与预设别名](<extra-options.md>)：对应命令行选项
- [配置发现与环境变量](<configuration.md>)：配置优先级、编码、netrc 和环境变量说明
- [输出模板语法](<output-template.md>)：输出字段、运算、默认值和路径语义
- [输出模板示例](<output-examples.md>)：文件名、多目录、播放列表与临时输出示例
- [格式表达式、过滤和排序](<format-selection.md>)：选择器组合、多流、排序优先级及字段
- [选流示例](<format-examples.md>)：组合流、容器、分辨率、大小与编码示例
- [元数据修改](<metadata.md>)：字段映射与模板示例
- [各站点 Extractor 参数](<extractor-arguments.md>)：上游按提取器列出的专有参数
- [插件](<plugins.md>)：发现、安装与接口
- [Python 嵌入](<embedding.md>)：上游 API 与示例；本项目运行路径不是嵌入 Python
- [与 youtube-dl 的默认差异](<youtube-dl-differences.md>)：功能和行为变化
- [弃用和移除](<deprecated.md>)：旧选项迁移、贡献和 Wiki 链接
