# R08：列表逐项选流会话（离线验证）

[开发路线](<../../development-roadmap.md>) · [验证索引](<README.md>) · [独立工具探针](<r08-playlist-interactive-probe.md>)

用户确认保留现行规则：条目失败停止当前播放列表；外层批次按失败结算该输入链接，并继续下一条输入链接。不全局启用 `--ignore-errors`。

[会话模型](<../../../src/infrastructure/ytdlp/PlaylistSelectionSession.h>)限定从位置 1 开始的平坦连续列表。以执行尝试、列表 ID、位置、视频 ID 关联候选和确认。同一视频在不同位置仍须各答一次。仅对当前候选内的字面 Format ID 生成精确表达式；过期尝试或旧提示不能再次应答。当前确认不匹配、空或非法候选、传输失败、异常或非零退出均不能标成成功。即使零退出，至少要有一次确认且不能有未结应答；这只代表已观测协议完成，不证明列表没有静默漏项，更不代表文件完成。

[测试](<../../../tests/PlaylistSelectionSessionTests.cpp>)还将无候选帧的非零退出交给现有 `BatchDownloadQueue` 结算，验证失败链接结算一次、下一链接独立开启会话。本步未把模型接入实际 QProcess、生产引擎或 GUI，也未改现行下载、选流和统计；真实站点、嵌套、凭证、取消和媒体文件均不是本步证据。CMake 变更前备份已校验：`out/backups/r08-playlist-session-20261120-203344-381/`。

`x64-debug` 构建通过；定向 CTest **4/4**（2.30 秒），全套 **46/46**（16.91 秒）。本步无需用户手动验收。
