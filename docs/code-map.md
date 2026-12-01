# 生产接线与代码地图

[回到开发文档导航](<README.md>)。以下以现行 [CMake](<../CMakeLists.txt>) 和源码为准；版本看生效的 `project(... VERSION ...)`，不要读文件头的旧版本注释。搜索函数名比沿用历史行号可靠。先分清 **解析、待执行暂存、运行队列**，不要将三者或实验分支混作一套状态机。

## 实际运行路径

1. **入口与页面：** [主窗口实现](<../YtdlpGuiRelease_2.0.cpp>)及[声明](<../YtdlpGuiRelease_2.0.h>)负责应用入口、导航、设置和执行编排。`createHomePage` 构建默认「下载任务」工作台，使用链接弹窗，集中规则与暂存并嵌入 `createDownloadPage` 当前执行视图；`createHistoryPage` 在普通 Debug 启用最近 20 批历史、内联详情与删除控制，普通 Release 保留占位；`createSettingsPage` 按分类显示设置。当前按钮原名见 [当前控件](<gui/current-controls.md>)。
2. **解析：** `startVideoInspection` 检查占用与单链接输入，冻结本次解析输入；[YtDlpEngine](<../core/YtDlpEngine.cpp>) 的 `inspect` 启动 QProcess，用 `--dump-single-json --skip-download --no-playlist`，JSON 结果进入格式表和推荐。[InvocationArguments](<../src/infrastructure/ytdlp/InvocationArguments.h>) 为解析和下载共用 `--ignore-config` 及 `childEnvironment()`（`invocation_arguments`）；继承环境，仅覆写两个 Python UTF-8 变量，不隔离代理。普通解析不传应用凭证；「使用已导入 Cookie 解析…」显式确认后走 M1 临时副本，`finishInspectionCookie` 在进程终态后清理；不传浏览器选项。受控进程测试 `inspection_process`。
3. **待执行解析与暂存。** 「添加链接」弹窗经本地前缀筛选添加自动项。批量解析只取勾选项目，单项解析使用高亮项目。主窗 `startPendingParsing` 和 `parseNextPending` 通过 `SingleInspectionCheck` 串行获取元数据，`PendingBatchPanel` 按输入位置保存状态和结果。结构操作在解析期间锁定，仍可切换高亮和停止当前解析项。`showPendingFormats` 先清表再加载新选中的结果，「应用所选格式到任务」更新原行请求。下载确认取已勾选快照，成功登记后才移除交接项。
4. **共同启动与结算：** `prepareDownloadRequest` 绑定当前不可变请求 → 读回映射 → `prepareCookieForTask`（生产 M1）→ 最后绑定临时路径。`launchPreparedDownload` 换引擎实例、重开结算门禁及分配新 D 编号；[YtDlpDownloadEngine](<../core/YtDlpDownloadEngine.cpp>) 构造参数数组、调用外部工具并处理结构化进度和后处理。当前有效任务 Cookie 文件优先于浏览器选项。终态处理先过一次结算门禁，派发下一项有批次票据。停止后的继续沿同实例和 D 编号；确认取消结束整批、保留文件，不保证无损续传或所有迟到事件隔离。

## 按任务定位

下表测试列给出 **CTest 注册名**，可用[构建与验证页](<build-and-test.md>)的 `-R` 筛选；历史手工步骤、结果和证据边界查[验证索引](<verification-index.md>)。

| 修改主题 | 首读源码或搜索锚点 | 相关 CTest |
|---|---|---|
| 解析、格式筛选、精确和自动策略 | [解析引擎](<../core/YtDlpEngine.cpp>)；[FormatSelectionPolicy](<../src/domain/FormatSelectionPolicy.cpp>)、[AutomaticFormatSort](<../src/domain/AutomaticFormatSort.h>)、[ExactFormatPreparation](<../src/infrastructure/ytdlp/ExactFormatPreparation.h>)；主窗 `applyFormatFilters`／`buildBatchSelector`／`prepareSelectedOptions` | `format_selection_policy`, `automatic_format_sort`, `exact_format_preparation` |
| 单视频自动推荐 FPS 分组 | [FormatSelectionPolicy](<../src/domain/FormatSelectionPolicy.cpp>) 的 `recommendationFps`／`betterVideo`；与手动 `fpsCategory`、批量排序独立 | `format_selection_policy`, `parsed_fps_filter` |
| 当前解析的 FPS 筛选 | [ParsedFpsFilter](<../src/presentation/ParsedFpsFilter.h>) 重建档位与控制启用状态；主窗 `startVideoInspection`／`handleInspectionFinished`／`updateDownloadControls`；默认帧率可在设置中显式保存；重新解析按可用档位匹配或回退自动，不进入批次自动规则 | `parsed_fps_filter` |
| 画质启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`；[QualityStartupDefault](<../src/presentation/QualityStartupDefault.h>) 存高度值，筛选、推荐和自动派发继续读取当前下拉项数据 | `quality_startup_default` |
| 容器启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`／`readCommonDownloadOptions`；[ContainerStartupDefault](<../src/presentation/ContainerStartupDefault.h>) 兼容旧索引，新值用稳定 ID | `container_startup_default` |
| 下载类型启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`；[ModeStartupDefault](<../src/presentation/ModeStartupDefault.h>) 兼容旧索引，新值用稳定 ID；活跃规则读当前下拉数据 | `mode_startup_default` |
| 字幕组启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`；[SubtitleStartupDefault](<../src/presentation/SubtitleStartupDefault.h>) 按组读写并兼容旧值 | `subtitle_startup_default` |
| 后处理组启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`；[PostProcessingStartupDefault](<../src/presentation/PostProcessingStartupDefault.h>) 按组读写并兼容旧值 | `post_processing_startup_default` |
| 播放列表组启动默认／本次会话 | 主窗 `loadSettings`／`createHomePage`／`readCommonDownloadOptions`；[PlaylistStartupDefault](<../src/presentation/PlaylistStartupDefault.h>) 按组读写并保留旧数量限幅，执行仍读当前控件 | `playlist_startup_default` |
| 多行输入、暂存、勾选、精确恢复自动 | [HomeUrlInput](<../src/application/HomeUrlInput.h>)、[UrlInputEdit](<../src/presentation/UrlInputEdit.h>)、[BatchInputConfirmation](<../src/presentation/BatchInputConfirmation.h>)、[PendingBatchPanel](<../src/presentation/PendingBatchPanel.h>)、[PendingItemDetail](<../src/presentation/PendingItemDetail.h>) | `batch_url_input`, `url_input_edit`, `batch_input_confirmation`, `pending_batch_panel`, `mixed_pending`（[G1-04o 组件用例](<../tests/MixedPendingTests.cpp>)） |
| 请求快照、批次登记／派发／结算 | [DownloadRequest](<../src/domain/DownloadRequest.h>)、[Capture](<../src/infrastructure/ytdlp/DownloadRequestCapture.cpp>)、[Mapper](<../src/infrastructure/ytdlp/DownloadRequestMapper.cpp>)、[BatchDownloadQueue](<../src/application/BatchDownloadQueue.h>)、[BatchDispatchGate](<../src/application/BatchDispatchGate.h>)、[DownloadCompletionGate](<../src/application/DownloadCompletionGate.h>)；主窗 `startBatchDownload`／`scheduleNextBatchItem` | `download_request`, `download_request_capture`, `download_request_mapper`, `batch_download_queue`, `batch_dispatch_gate`, `download_completion_gate` |
| 准入、停止继续、M1、信号身份 | 主窗 `downloadSlotOccupied`、`initializeDownloadEngine`、`cancelCurrentDownload`、`prepareCookieForTask`、`cleanupTempCookieFile`；[DownloadAdmission](<../src/infrastructure/ytdlp/DownloadAdmission.h>)、[EngineSignalFence](<../src/infrastructure/ytdlp/EngineSignalFence.h>)及[下载引擎](<../core/YtDlpDownloadEngine.cpp>) | `download_admission`, `engine_signal_fence`；实际 M1/停止见指定现场记录，不由这些自动测试代替 |
| 任务概览、标题、码率与处理状态 | [CurrentQueueOverview](<../src/application/CurrentQueueOverview.h>)、[CurrentQueuePanel](<../src/presentation/CurrentQueuePanel.h>)、[CurrentVideoTitle](<../src/infrastructure/ytdlp/CurrentVideoTitle.h>)、[SelectedStreamSummary](<../src/infrastructure/ytdlp/SelectedStreamSummary.h>)、[ProcessorStatusText](<../src/infrastructure/ytdlp/ProcessorStatusText.h>) | `current_queue_overview`, `current_queue_panel`, `current_video_title`, `processor_status_text` |
| 固定区、折叠、日志与脱敏 | [HomeDownloadWorkspace](<../src/presentation/HomeDownloadWorkspace.h>)、[CollapsibleSection](<../src/presentation/CollapsibleSection.h>)、[RuntimeLogWindow](<../core/RuntimeLogWindow.h>)、[LogSanitizer](<../core/LogSanitizer.h>)、[LogHighlighter](<../core/LogHighlighter.h>)；主窗 `initializeLogPanel`／`appendLog` | `home_download_workspace`, `collapsible_section`, `runtime_log_window` |

## 独立实验：不要误认生产路径

- [CMake 主目标](<../CMakeLists.txt>)直接编译两个 `core` 引擎，链接 Qt Widgets、格式策略、请求 Capture/Mapper（及传递依赖 DownloadRequest），Windows 链接 `crypt32`。历史 G1-03b/d-1 的“请求模型/映射未接”已由后续 [G1-03e-1](<verification/production-flow/g1-03e-1-test-plan.md>)改变。
- [独立 CMake 目标](<../CMakeLists.txt>)中的 `SessionItemLifecycle`、`SerialDownloadSession`、`DownloadEventRouter`、`DownloadSignalBridge`、`SingleDownloadExecution`、`CredentialLease`／`CredentialLeaseManager` 没有链接主程序。存在于构建或测试中，不等于替代真实窗口编排；`single_download_process` 使用隔离的受控本地 helper，不运行生产 yt-dlp，也不证明媒体续传。
- 凭证文件归属、读取共享、清理和跨进程静止仍需满足[生产接入门槛](<verification/credentials/g1-production-gates.md>)；测试虚构文件及独立 Python 探针不是现有真实 Cookie 的生命周期保证。
