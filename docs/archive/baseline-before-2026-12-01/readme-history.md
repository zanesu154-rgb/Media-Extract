> 历史快照：2026-12-01 基线统一前。原文中的当前、下一步和旧能力描述仅供追溯；现状以根 README、源码与现行路线为准。

# Media Downloader

Windows 媒体下载客户端，使用 Qt Widgets、C++20、QProcess、yt-dlp 和 FFmpeg。当前 [CMake 项目版本](<../../../CMakeLists.txt>)为 **0.6.3**；G1 等是开发步骤编号，不是发行版本。

**新会话从 [AGENTS.md](<../../../AGENTS.md>) 开始。** 本页只记当前事实与检查点；需要继续开发时，查[唯一开发队列](<../../development-roadmap.md#1-统一执行入口与当前检查点>)，再从[文档导航](<../../README.md>)选读源码、构建和测试入口。仅打开或阅读文档不授权修改源码。

## 当前检查点

**当前 [UI-40 下载任务工作台](<../../verification/workspace/ui-40-task-first-workbench.md>)**。按[任务效果图](<../../gui/full-vision-workbench.svg>)重建页头、规则栏、任务列表、右侧详情和固定操作区，不加入直播下载。前次桌面复验①～③通过、④不通过；新版 Debug 全套 57/57 通过，1:1 桌面视觉复验待完成。历史内联详情、设置分类和独立运行日志继续保留。

**前序 [UI-39 现有界面统一改版](<../../verification/workspace/ui-39-unified-workbench.md>)**。样式统一通过自动回归，但用户反馈整页视觉差距明显，由 UI-40 重排。

**前序 [UI-38 软件设置页内快速定位](<../../verification/workspace/ui-38-settings-quick-jump.md>)**。四个定位按钮只滚动到现有分组。Debug 主程序和测试目标构建通过，定向 7/7、全套 57/57 通过；未单独桌面验收，现由 UI-40 分类切换替代。现行视觉依据见[用户确认的五张效果图](<../../gui/visual-baseline.md>)。

**前序 [UI-37 下载任务队列筛选反馈](<../../verification/workspace/ui-37-task-filter-feedback.md>)**。状态筛选显示可见／总数，区分队列为空和筛选无匹配。Debug 定向 3/3、全套 57/57 和 Windows 桌面 UI-37a/b 均通过。

**前序 [UI-36 独立运行日志窗口布局对齐](<../../verification/workspace/ui-36-runtime-log-alignment.md>)**。筛选与日志操作分行，保留深色只读正文与底栏。Debug 定向 2/2、全套 57/57 和 Windows 桌面 UI-36a/b 均通过。

**前序 [UI-35 软件设置页布局对齐](<../../verification/workspace/ui-35-settings-alignment.md>)**。启动默认值分组并排，目录及登录说明区分各自的保存时机，运行环境改为两列。Debug 定向 7/7、全套 57/57 和 Windows 桌面 UI-35a/b 均通过。

**前序 [UI-34 历史记录页布局对齐](<../../verification/workspace/ui-34-history-workbench.md>)**。历史工具与批次列表分为两张卡，显示实际记录数及最新优先，保留已有历史操作与存储。Debug 定向 2/2、全套 57/57 和 Windows 桌面 UI-34a/b 均通过。

**前序 [UI-33 下载任务列表信息密度](<../../verification/workspace/ui-33-download-task-density.md>)**。修复后下载任务页显示四列，首页执行概览仍保留两列。Debug 定向 3/3、全套 57/57 和 Windows 桌面 UI-33a/b 均通过。

**前序 [UI-32 下载任务状态筛选](<../../verification/workspace/ui-32-download-task-status-filter.md>)**。任务工作台支持按状态筛选，右侧详情与原输入序号保持对应。Debug 定向 3/3、全套 57/57 通过，Windows 桌面 UI-32a/b 均通过。

**前序 [UI-31 下载任务工作台首版](<../../verification/workspace/ui-31-download-workbench.md>)**。顶部显示队列摘要，宽窗左右展示任务队列和详情，窄窗上下排列。Windows 桌面 UI-31a/b 均通过。

**前序 [UI-30 日志导出后打开保存文件夹](<../../verification/workspace/ui-30-runtime-log-export-location.md>)**。导出成功后可查看文件路径并打开保存文件夹。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-30a/b 均通过。

**前序 [UI-29 运行日志导出确认](<../../verification/workspace/ui-29-runtime-log-export-confirmation.md>)**。保存前可核对导出范围、总条数及筛选隐藏条数。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-29a/b 均通过。

**前序 [UI-28 运行日志导出范围](<../../verification/workspace/ui-28-runtime-log-export-scope.md>)**。可导出当前筛选结果或全部保留日志。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-28a/b 均通过。

**前序 [UI-27 运行日志空状态](<../../verification/workspace/ui-27-runtime-log-empty-state.md>)**。筛选无匹配和缓冲为空时显示对应提示。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-27a/b 均通过。

**前序 [UI-26 跟随最新日志开关](<../../verification/workspace/ui-26-runtime-log-follow.md>)**。可暂停自动滚动，通过「跳到最新日志」恢复跟随。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-26a/b 均通过。

**前序 [UI-25 按正文关键词筛选运行日志](<../../verification/workspace/ui-25-runtime-log-keyword.md>)**。正文关键词可与级别和编号组合筛选。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-25a/b 均通过。

**前序 [UI-24 跳到最新日志](<../../verification/workspace/ui-24-runtime-log-latest.md>)**。一键回到当前筛选结果末尾并继续跟随新记录。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-24a/b 均通过。

**前序 [UI-23 重置运行日志筛选](<../../verification/workspace/ui-23-runtime-log-reset-filters.md>)**。一键恢复全部级别并清空操作编号。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-23a/b 均通过。

**前序 [UI-22 运行日志计数](<../../verification/workspace/ui-22-runtime-log-count.md>)**。日志窗口底部显示筛选命中数和会话保留数。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-22a/b 均通过。

**前序 [UI-21 按操作编号筛选运行日志](<../../verification/workspace/ui-21-runtime-log-operation.md>)**。操作编号可与级别组合筛选。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-21a/b 均通过。

**前序 [UI-20 运行日志级别筛选](<../../verification/workspace/ui-20-runtime-log-level.md>)**。支持按级别查看和导出。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-20a/b 均通过。

**前序 [UI-19 命令预览的普通参数白名单](<../../verification/workspace/ui-19-command-preview-allowlist.md>)**。下载命令预览显示白名单内的参数值。Debug 定向 4/4、全套 57/57 通过，Windows 桌面 UI-19a/b 均通过。

**前序 [UI-18 导出运行日志](<../../verification/workspace/ui-18-runtime-log-export.md>)**。可将当前日志快照应用既有脱敏规则后保存为 UTF-8 文本。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-18a/b 均通过。

**前序 [UI-17 清空运行日志](<../../verification/workspace/ui-17-runtime-log-clear.md>)**。日志窗口支持确认后清空当前内容。Debug 定向 2/2、全套 57/57 通过，Windows 桌面 UI-17a/b 均通过。

**前序 [UI-16 首页链接区间距与临时保存目录](<../../verification/workspace/ui-16-home-session-directory.md>)**。增加链接框下方留白，首页可设本次启动期间有效的保存目录。Windows 桌面 UI-16a/b 均通过。

**前序 [UI-15 软件设置集中编辑启动默认值](<../../verification/workspace/ui-15-startup-default-settings.md>)**。六组默认参数集中保存，桌面 UI-15a/b/c 均通过。

**前序 [UI-14 首页工作台视觉对齐](<../../verification/workspace/ui-14-home-workbench-alignment.md>)**。九项布局调整的桌面 UI-14a/b 均通过。补充修正了按钮文字空间、链接框和进度条高度、滚动区尾部说明。修正后首屏定向 1/1、全套 57/57 和用户桌面复核均通过。

**前序 [UI-13 首页视觉细节](<../../verification/workspace/ui-13-home-visual-details.md>)**。桌面 UI-13a/b/c 均通过，整页视觉反馈由 UI-14 跟进。

**前序 [UI-12 首页首屏密度](<../../verification/workspace/ui-12-home-density.md>)**。宽版首屏和窄版详情可达性均通过桌面复验。

**前序 [UI-11 首页工作台](<../../verification/workspace/ui-11-home-workbench.md>)**。Qt 首页顶部集中链接、常用参数和保存目录；待执行列表与详情在宽窗口并排、窄窗口上下排列。Debug 定向 5/5、全套 57/57 及桌面 UI-11a/b 通过；用户反馈实装视觉与对照稿仍有明显差距，待改进。

**前序 UI 阶段交接审计**（[交接记录](<../../verification/workspace/ui-handoff-audit.md>)）：UI-01～UI-10 均按指定范围通过；既有未覆盖边界继续保留。

**当前 [UI-10 运行日志自动换行](<../../verification/workspace/ui-10-runtime-log-wrap.md>)**。独立日志窗口可按宽度换行，默认关闭；同一会话内关闭重开保留选择。Debug 定向 2/2、全套 57/57 及桌面 UI-10a/b 均通过。

**前序 [UI-09 软件设置页布局](<../../verification/workspace/ui-09-settings-layout.md>)**。默认下载目录移至页首，Cookie 状态单独成行，运行环境移至页尾。Debug 定向 2/2、全套 57/57 及桌面 UI-09a/b 均通过。

**前序 [UI-08 历史记录页布局](<../../verification/workspace/ui-08-history-layout.md>)**。常规 Debug 的历史操作分两行，状态提示位于表格上方。Debug 定向 2/2、全套 57/57 及桌面 UI-08a/b 均通过。

**前序 [UI-07 下载任务页布局](<../../verification/workspace/ui-07-download-task-layout.md>)**。「查看最近批次结果…」移到队列表格上方，表格下方新增「所选执行项目详情」标题。Debug 定向 3/3、全套 57/57 及桌面 UI-07a/b 均通过。

**前序 [UI-06 首页专业格式区](<../../verification/workspace/ui-06-professional-formats.md>)**。当前格式摘要常显于折叠按钮上方，保留表格横向滚动。Debug 定向 4/4、全套 57/57 及桌面 UI-06a/b 均通过。

**前序 [UI-05 首页固定下载区](<../../verification/workspace/ui-05-fixed-download-controls.md>)**。入口说明与按钮同排，状态独占一行；下载和取消行为不变。Debug 定向 3/3、全套 57/57 及桌面 UI-05a/b 均通过。

**前序 [UI-04 首页下载参数层级](<../../verification/workspace/ui-04-download-options.md>)**。「高级选项」紧跟常用参数，画质、容器和下载类型的保存按钮归入独立的「启动默认设置」。Debug 定向 5/5、全套 57/57 及桌面 UI-04a/b 均通过。

**前序 [UI-03 首页项目工作区空间优化](<../../verification/workspace/ui-03-home-project-space.md>)**。待执行常用按钮移到表格上方，仅首页执行概览缩短。Debug 定向 4/4、全套 57/57 及桌面 UI-03a/b 均通过。

**前序 [UI-02 首页工作区顺序](<../../verification/workspace/ui-02-home-workspace-order.md>)**。「项目工作区」紧跟「视频链接」，下载控制仍固定在首页底部。Debug 定向 3/3、全套 57/57 及桌面 UI-02a/b 均通过。

**前序 [UI-01 主窗口左侧导航](<../../verification/workspace/ui-01-sidebar.md>)**。四个既有页面已迁至左侧导航，保留页面内容、下载流程和独立运行日志。Debug 定向 4/4、全套 57/57 及桌面 UI-01a/b 均通过。

**前序 [G4-12 历史请求对照](<../../verification/queue/g4-12-archive-request-evidence.md>)**。常规 Debug 在下载前归档命中时对照受支持的历史请求，仅提示，不核验成品内容或跳过。定向 3/3、全套 57/57 通过，桌面 G4-12a 通过；G4-12b 现场未测，仅有离线证据。

**前序 [G4-11 下载前归档提示](<../../verification/queue/g4-11-pre-download-archive-hint.md>)**。常规 Debug 复用既有逐链接解析，历史命中时在下载前写入运行日志，不改变派发。G4-11a 首次现场结算命中 1 个，但两项下载前均无提示。统一目录处理并增加脱敏诊断后，Debug 定向 3/3、全套 57/57；G4-11a 现场复验通过，结算跨批命中 1 个。

**前序 [G4-10 跨批归档预览](<../../verification/queue/g4-10-cross-batch-archive-preview.md>)**。常规 Debug 批次结算可显示同一保存目录内仍有效的历史媒体匹配数，不自动跳过。Debug 定向 3/3、全套 57/57 及桌面 G4-10a/b 均通过。

**前序 [G4-09 批内媒体查重预览](<../../verification/queue/g4-09-batch-archive-preview.md>)**。常规 Debug 批次结束时显示同一批内的媒体识别与重复计数。Debug 干净重建后全套 57/57 通过，用户现场 G4-09a 通过。

**前序 [G4-08 批次历史开关与删除](<../../verification/queue/g4-08-batch-history-controls.md>)**。常规 Debug 可暂停保存新批次，并在确认后删除所选历史记录。Debug 定向 2/2、全套 57/57 和用户现场 G4-08a/b 均通过。

**前序 [G4-07 批次历史只读详情](<../../verification/queue/g4-07-batch-history-details.md>)**。旧批次摘要、新批次详情及重启保留均通过现场验收。

**前序：[R07 按批选择匿名下载](<../../verification/production-flow/r07-batch-anonymous-choice.md>)已按指定场景收尾。** 已导入 Cookie 时，普通单视频自动批次默认选择匿名下载。Debug 定向 4/4、全套 57/57 和用户现场 R07-A1 均通过。

**前序：[G4-06 常规 Debug 只读批次历史](<../../verification/queue/g4-06-regular-debug-batch-history.md>)已通过指定现场验收。** G4-06a 双窗口刷新通过。「批次历史正忙」误提示已修正，修复后 Debug 定向 2/2、全套 57/57 通过。

**前序：[G4-05 隔离 Debug 批次历史试用](<../../verification/queue/g4-05-batch-history-trial.md>)已按指定场景收尾。** 仅在隔离试用写最近 20 批成功／失败链接数，常规启动不变。Debug 定向 3/3、全套 57/57 及用户现场 G4-05a/b 均通过。

**前序：[G4-04 会话内最近普通批次结果](<../../verification/queue/g4-04-recent-batch-result.md>)已按指定场景收尾。** 下载任务页可只读查看最近一次正常收尾的普通批次，不写历史。Debug 定向 5/5、全套 57/57 及用户现场 G4-04a/b 均通过。

**前序：[G4-03 普通批次本地路径核对](<../../verification/queue/g4-03-local-output-observation.md>)已按指定场景收尾。** 摘要区分找到、未找到、未核对；找到不代表本次新建。Debug 定向 4/4、全套 57/57 及用户现场 G4-03a 均通过。

**前序：[G4-02 普通批次多路径报告与失败结算](<../../verification/queue/g4-02-batch-path-reports.md>)已按指定范围收尾。** Debug 定向 4/4、全套 57/57 通过，用户现场 G4-02a 通过；部分失败仅有受控证据，路径报告不是文件核验。

**前序：[G4-01 普通批次结果](<../../verification/queue/g4-01-batch-result.md>)已按指定场景收尾。** 普通批次结束摘要按成功链接统计有无最终路径报告，不核验文件、不写历史。Debug 定向 4/4、全套 57/57 及用户现场 G4-01a 均通过。

**前序：[R08 独立发布候选](<../../verification/production-flow/r08-release-candidate.md>)已完成 x64 Release 优化构建与本机启动检查，Debug 回归 57/57，现场 RC1/RC2 均通过。** R08 按指定公开合集勾选下载与普通路径复验范围收尾；仅本地验收，未正式发行或替换日常 Release。

**前序：[R08 无参数 Debug 首页合集勾选下载](<../../verification/production-flow/r08-normal-home-public-candidate.md>)已接入，构建、57/57 自动回归及无参数启动冒烟通过，现场 Rn1/Rn2 均通过。** 仍为匿名独立队列，集中保存，不接 Release。

**前序：[R08 常规 Debug 首页公开合集共存试用](<../../verification/production-flow/r08-regular-home-public-candidate-trial.md>)已通过全套 56/56 与启动冒烟，现场 Rco1/Rco2 均通过。** 普通批次使用受控工具，合集另行授权并写入独立目录；忙时按钮置灰已通过离线自动验证，现场未观察到。

**前序：[R08 常规 Debug 首页合集离线试用](<../../verification/production-flow/r08-regular-home-candidate-trial.md>)构建、全套 55/55 及启动冒烟通过，桌面 Rz1/Rz2 均通过（运行中按钮置灰未观察到）。** 仅专用启动器显示新入口，普通待执行项与候选下载分开。

**前序：[R08 Debug B 站公开合集勾选下载](<../../verification/production-flow/r08-home-bilibili-selected-download.md>)已接入独立试用入口，定向 6/6、全套 54/54 通过。** 只对已确认的 1–2 项另行授权下载；仅写专用批次目录，不入常规队列。指定真实合集的 Ry1/Ry2 均通过。R08 启动器管理的新测试产物统一位于 `out/r08-test-output/`，旧产物保留原处。

**前序：[R08 Debug 首页候选下载接线](<../../verification/production-flow/r08-home-candidate-download.md>)定向 5/5、全套 53/53，桌面 Rx1/Rx2 均通过。** 现有引擎以受控助手执行确认项，专用目录同名不覆盖；不接真实合集下载或常规入口。

**前序：[R08 Debug 首页候选串行模拟](<../../verification/production-flow/r08-home-candidate-simulation.md>)构建及离线定向 5/5、全套 52/52 通过，桌面 Rs1/Rs2 均通过。** 只消费已确认的候选；停止后不再派发。无真实下载或入队。

**前序：[R08 Debug 首页离线执行候选](<../../verification/production-flow/r08-home-playlist-candidates.md>)已通过定向 5/5、全套 52/52，桌面 Rc1/Rc2 均通过。** 只从已确认快照转换，重复视频保留各自归属和位置，不联网、不下载、不入队。

**前序：[R08 Debug 首页 B 站公开合集](<../../verification/production-flow/r08-home-bilibili-collection.md>)已通过定向 5/5、全套 51/51；改用逐条位置记录后，原合集 Rd2 展开 5 条，Rb1/Rb2 复验均通过。** 仅在隔离入口、用户确认后匿名读取合集前 5 个位置的元数据；不下载、不入队，常规启动和 Release 不变。[YouTube Rm1/Rm2](<../../verification/production-flow/r08-home-public-metadata.md>)仍未测。

**前序：[R08 主程序 Debug 首页离线展开](<../../verification/production-flow/r08-home-playlist-expansion.md>)已通过定向 5/5、全套 50/50，桌面 Rh1/Rh2 均通过。** 展开、勾选和确认直接在首页；快照只在本窗口内展示，不进入下载队列。常规启动、联网解析与 Release 未接入。

**前序：[R08 受控子进程列表展开](<../../verification/production-flow/r08-offline-playlist-expansion.md>)已通过 Debug 定向 5/5、全套 49/49，桌面 Rp3/Rp4 均通过。** 成功列表保留归属、原位置与重复条目；失败或归属不符的列表不进入勾选表。前序固定样例 Re1/Re2 已通过；未接联网解析、下载或常规首页。

**前序验收：[R08 常规首页真实样例试用](<../../verification/production-flow/r08-regular-home-field.md>)的 Rf1/Rf2 均通过（2026-11-23）。** 仅覆盖独立匿名 Debug 配置下，取消不启动以及指定公开短列表前两项的真实产物保存；默认路径、日常目录和 Release 不变。

**前序验收：[R08 常规 Debug 首页按批可选保存](<../../verification/production-flow/r08-regular-home-publish.md>)的 Ra1、Ra2 均通过（2026-11-23）。** Ra2 修正受控工具后复验通过；仅覆盖常规首页接线的隔离离线桌面样例。默认规则、日常目录和 Release 不变。

**前序验收：[R08 首页按批可选逐条目选流试用](<../../verification/production-flow/r08-optional-home-publish.md>)的 Pq1/Pq2 均通过（2026-11-23）。** 仅覆盖隔离 Debug 的指定匿名短列表：未勾走原规则、勾选走独立暂存与无覆盖保存，授权不跨批。常规启动、默认路径、日常目录和 Release 不变。

**前序验收：[R08 已有内容目录无覆盖保存试用](<../../verification/production-flow/r08-existing-directory-publish.md>)的 Px1/Px2 均通过（2026-11-22）。** 仅覆盖独立 Debug 入口、指定样例的已有文件保留和跨批同名跳过；默认路径、日常目录和 Release 不变。

**前序验收：[R08 首页实际产物名无覆盖保存试用](<../../verification/production-flow/r08-home-batch-publish.md>)的 Pn1/Pn2 均通过（2026-11-22）。** 仅覆盖独立 Debug 入口的取消确认及指定匿名公开短列表的实际成品保存与同名跳过；默认路径、日常目录和 Release 不变。

**当前检查点：[R08 主窗口公开列表批次下载测试](<../../verification/production-flow/r08-public-batch-transfer.md>)修复匿名门禁误判后，用户现场 Pb1/Pb2 均通过。** 仅覆盖隔离 Debug 入口下的指定匿名纯视频列表样例，未接默认下载路径。用户选定严格画质上限（方案 A）；[新版隔离入口](<../../verification/production-flow/r08-public-batch-height-cap.md>)已通过离线回归和用户现场 Pc1/Pc2。[列表范围兼容](<../../verification/production-flow/r08-public-batch-range.md>)通过自动回归和用户现场 Pr1/Pr2；现场仅覆盖单视频与短列表混排，默认路径未切换。[同名文件离线对照](<../../verification/production-flow/r08-playlist-existing-file.md>) 3/3 通过。用户选定保留并跳过；[共用输出目录的隔离实现](<../../verification/production-flow/r08-public-batch-shared-output.md>)通过离线回归及用户现场 Pd1/Pd2；指定样例复跑同名文件保留并跳过。[常规目录续传对照](<../../verification/production-flow/r08-playlist-resume-admission.md>)确认同名残留可能被接到不同的流上，用户选仅续传可核实残留；[隔离未知残留保护](<../../verification/production-flow/r08-public-batch-residual-gate.md>)离线回归及用户现场 Pt1/Pt2 均通过。[同 ID 换版离线对照](<../../verification/production-flow/r08-playlist-resume-identity.md>)表明只传条件请求头仍不能保证正确续传。用户选定可信续传独立安排，不作为本阶段 R08 接入前置。[常规批次接入核对](<../../verification/production-flow/r08-playlist-normal-batch-readiness.md>)已完成，隔离模式加强了目录复核和停止保护。[Debug 首页试用](<../../verification/production-flow/r08-home-batch-trial.md>)已接入隔离启动方式：按批授权，只写本批新建专用目录。离线回归及用户现场 Ph1/Ph2 均通过。[无覆盖提交离线对照](<../../verification/production-flow/r08-playlist-no-overwrite-publish.md>) 12/12。用户选定列表报错时仍可保存已核实的前序成品。[离线批次保存样例](<../../verification/production-flow/r08-offline-batch-publish.md>)已通过 Debug 自动回归及用户现场 Pp1/Pp2；仅覆盖合成样例，默认路径不变。

**前序：[R08 主窗口离线批次文件样例](<../../verification/production-flow/r08-offline-batch-transfer.md>)已通过自动验证及用户离线界面验收 Bt1/Bt2；未接真实站点或默认下载路径。** 前序[实际下载测试入口](<../../verification/production-flow/r08-public-playlist-download.md>) Rd1/Rd2 均通过，默认下载路径不变。 前序[本地合成传输](<../../verification/production-flow/r08-playlist-local-transfer.md>)通过。 前序[公开列表匿名模拟](<../../verification/production-flow/r08-public-playlist-preview.md>) Rp1/Rp2 均通过。 前序[正式引擎与独立工具的合成对照](<../../verification/production-flow/r08-playlist-standalone-engine.md>)离线通过。 前序[受控界面](<../../verification/production-flow/r08-playlist-engine-debug.md>) Pe1/Pe2 均通过。 用户确认保留现行规则：条目失败停止当前列表，批次继续下一条输入链接。前序[独立工具探针](<../../verification/production-flow/r08-playlist-interactive-probe.md>)通过。 前序[逐条目候选选流](<../../verification/production-flow/r08-playlist-offline-selection.md>) Ps1/Ps2 均通过。 前序[列表条目归属](<../../verification/production-flow/r08-playlist-attribution.md>) Pa1–Pa3 复验均通过。 前序[列表位置](<../../verification/production-flow/r08-playlist-position.md>) Pi1/Pi2 通过，真实站点未测。 前序[批量范围提示](<../../verification/production-flow/r08-playlist-batch-scope.md>) Pl1/Pl2 已通过。 前序「仅音频」Ao1/Ao2、「仅视频」Vo1/Vo2、Firefox 音视频 Fx1/Fx2 均已通过。

- **前序验收：** [R08 无登录来源的待执行音视频项逐链接选流](<../../verification/production-flow/r08-batch-video-audio-selection.md>) Debug 现场 Bs1/Bs2 均通过。

- **助手验证：** `x64-debug` 构建通过，独立工具探针 7/7、定向 CTest 5/5、全套 **48/48**。前序已导入 Cookie 批量选流的 Bc1/Bc2 现场通过。
- **前序验收：** [R08 当前单视频编码推荐偏好](<../../verification/production-flow/r08-video-codec-preference.md>) Debug 现场 Vc1/Vc2 均通过。
- **前序验收：** [R08 音轨未确认时按原 ID 尝试](<../../verification/production-flow/r08-unknown-exact.md>) Debug 现场 Ac1/Ac2 均通过，只覆盖手动入口和拒绝，不含实际下载。
- **前序验收：** [R08 音视频组合准入](<../../verification/production-flow/r08-video-audio-admission.md>) Debug 现场 Av1 通过，Av2 未测。
- **前序验收：** [R08 音频版本择优](<../../verification/production-flow/r08-audio-version-ranking.md>) Debug 现场 Aud3 通过，Aud4 未测。
- **前序验收：** [R08 严格原声筛选](<../../verification/production-flow/r08-original-audio-filter.md>) Debug 现场 Aud1 通过，Aud2 未测。
- **前序验收：** [R08 单视频自动推荐帧率分组](<../../verification/production-flow/r08-fps-recommendation-groups.md>) Fps3/Fps4 均通过。
- **前序验收：** [R20-c 手动单条联网检查](<../../verification/production-flow/r20-c-manual-single-check.md>) Debug Q1/Q2 均通过。
- **前序验收：** [R20-a 本地链接格式提示](<../../verification/production-flow/r20-a-local-link-format.md>) Debug P1/P2 均通过。
- **前序验收：** [G2-05b 登录来源提示](<../../verification/production-flow/g2-05b-login-source-hints.md>) Debug M1/M2 均通过。
- **前序验收：** [G2-05a 共用 UTF-8 启动环境](<../../verification/production-flow/g2-05a-child-utf8-environment.md>) Debug L1 通过。
- **前序验收：** [G2-04g FPS 当前解析筛选](<../../verification/production-flow/g2-04g-parsed-fps-filter.md>) Debug K1/K2 均通过。
- **前序验收：** [G2-04f 播放列表／频道启动默认](<../../verification/production-flow/g2-04f-startup-playlist.md>) Debug J1/J2 均通过。
- **前序验收：** [G2-04e 后处理启动默认](<../../verification/production-flow/g2-04e-startup-post-processing.md>) Debug I1/I2 均通过。
- **前序验收：** [G2-04d 字幕启动默认](<../../verification/production-flow/g2-04d-startup-subtitles.md>) Debug H1/H2 均通过。
- **前序验收：** [G2-04c 下载类型启动默认](<../../verification/production-flow/g2-04c-startup-mode.md>) Debug G1/G2 均通过。
- **前序验收：** [G2-04b 容器启动默认](<../../verification/production-flow/g2-04b-startup-container.md>) Debug F1/F2 均通过。
- **前序验收：** [G2-04a 画质启动默认](<../../verification/production-flow/g2-04a-startup-quality.md>) Debug E1/E2 均通过。
- **前序边界：** [G2-03](<../../verification/production-flow/g2-03-exact-cookie-context.md>) Debug 现场 D1 通过，D2/D3 未测，不为复测改变现有 Cookie。
- **用户现场验证：** G2-02a 的空闲可用、解析中置灰、结束后恢复（B1–B3）均通过，未执行删除；[G2-01](<../../verification/production-flow/g2-01-config-isolation.md>) 的公开单视频解析和命令预览（A1/A2）均通过。G1 最小统一下载工作区已按[指定 Debug 场景](<../../development-roadmap.md#1-统一执行入口与当前检查点>)验收收尾，不是 Release 或全场景验收。

## 当前能力与边界

| 领域 | 已接入与尚未完成 |
|---|---|
| 下载 | 单视频解析和精确格式下载，自动规则下载，串行单/批执行。首页待执行项支持暂存、勾选交接、精确快照与自动混排；不等于持久队列、并发调度或逐链接可下载预检查。播放列表/频道已有开关和数量限制，逐视频展开、跨视频格式与统计仍有边界。 |
| 界面 | 首页当前项目与下载任务页共享只读概览，选行独立；下载控制固定在首页。历史页仍是占位。对比[当前控件与已认可目标](<../../gui/README.md>)，不要把左侧导航效果图当作当前程序。 |
| 凭证与停止 | 生产仍走 M1：下载准备后绑定临时 Cookie，保留至相关执行结束；首页登录解析经单次确认后使用同一套 M1 准备流程；普通解析不使用它，浏览器来源和全部认证配置尚未统一。停止后由用户选择继续或确认取消，确认取消可结束整批，不保证无损续传或复杂进程树行为。独立执行 owner／凭证租约实验未替代生产。 |
| 日志 | 独立只读运行日志，带脱敏、分级和串行 P/D 编号；支持确认后清空当前窗口内容，也可导出应用现有脱敏规则的 UTF-8 文本。已有指定场景证据，不代表全输出边界已审计。 |
| 发布 | 有便携和安装脚本，安装、升级与干净环境等仍需发布验收。用户的 `x64-release` 供日常使用，**开发只用 `x64-debug`，不操作 Release**。 |

### 已知问题与验证前提

- **R21**：待执行区部分按钮点击后跳到当前输入项目，根因未确认，暂缓未修。**R09** 偶发弹窗位置也暂缓；**R20** 逐链接 yt-dlp 预检查未实现。详见[需求归并账](<../../planning/requirements.md#5-需求归并账>)。
- 用户曾确认已保存导入 Cookie；不要默认匿名，或要求为复测而清除/重导。浏览器直接读取的 Chrome DPAPI 失败仍未解决；导入路径的 [4K](<../../verification/member-formats/bilibili-member-test-plan.md>) 和 [1080P 高码率](<../../verification/member-formats/member-tier-test-plan.md>) 只是指定样本。用户于 2026-11-25 确认 B 站大会员已过期。后续现场验收使用无需大会员的样本，会员专属档位待资格恢复后再安排。
- 完整旧记录见[历史档案入口](<../../README.md#历史与第三方资料>)；历史中的命令、当前状态、权限与下一步不覆盖本页、源码或用户最新指令。

使用软件及下载内容时遵守站点规则、适用法律与内容权利要求。
