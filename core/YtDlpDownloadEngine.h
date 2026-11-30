
#pragma once

// ============================================================
// Media Downloader
// YtDlpDownloadEngine.h
//
// Version: 0.5.0
// Qt: 6.8.3
// C++: C++20
//
// 下载引擎接口
//
// 功能规划：
// 1. 异步执行 yt-dlp
// 2. 下载指定 Format ID
// 3. 支持音视频合并
// 4. 支持输出容器设置
// 5. 实时下载进度
// 6. 下载速度和剩余时间
// 7. 取消下载
// 8. 诊断日志
//
// 本文件仅定义接口。
// ============================================================

#include <QObject>
#include <QString>
#include <QStringList>
#include <QProcess>
#include <QByteArray>
#include <QElapsedTimer>
#include <QMetaType>
#include <optional>
#include <memory>
namespace YtDlpAdapter { class OfflinePlaylistPublish; }
#include "../src/domain/VideoAudioSelector.h"
#include "../src/infrastructure/ytdlp/PlaylistAttribution.h"
#include "../src/infrastructure/ytdlp/ArchivePreview.h"
#include "../src/infrastructure/ytdlp/PlaylistSelectionSession.h"

// ============================================================
// 下载状态
// ============================================================

enum class DownloadState
{
    Idle,           // 空闲
    Preparing,      // 准备下载
    Downloading,    // 下载中
    PostProcessing, // 音视频合并、封装等后处理
    Completed,      // 下载完成
    Failed,         // 下载失败
    Cancelled,      // 用户取消
    StoppingForDecision,
    AwaitingDecision
};

// ============================================================
// 下载类型
// ============================================================

enum class DownloadMode
{
    VideoAndAudio,  // 视频和音频
    VideoOnly,      // 仅视频
    AudioOnly       // 仅音频
};

// ============================================================
// 下载配置
//
// 注意：
// formatId 表示界面当前选择的 Format ID。
// audioFormatId 可以指定搭配的音频格式。
//
// 当视频包含音频时，不必额外指定音频格式。
// 当视频不包含音频时，可以使用单独的音轨。
//
// 具体组合逻辑将在 CPP 中实现。
// ============================================================

struct DownloadOptions
{
    // 视频原始链接
    QString url;

    // 保存目录
    QString outputDirectory;

    // 用户选择的视频 Format ID
    QString formatId;

    // 显式格式表达式（批量下载时使用）。
    // 非空时优先于 formatId / 音频组合逻辑。
    QString formatExpression;

    // 可选的独立音频 Format ID
    QString audioFormatId;

    // Evidence for the selected format, independent of extractor/site name.
    // UnknownConfirmed is assigned only after explicit UI consent.
    VideoAudioSelector::StreamEvidence streamEvidence =
        VideoAudioSelector::StreamEvidence::Unspecified;

    // 输出容器：mp4 / mkv / webm
    QString container = "mp4";

    // 下载模式
    DownloadMode mode = DownloadMode::VideoAndAudio;

    // 是否允许合并音视频流
    bool mergeAudioVideo = true;

    // 是否覆盖已有文件
    bool overwriteExisting = false;

    // 是否将输出文件名限制为 Windows 安全字符
    bool restrictFilenames = false;

    // 是否保留下载过程产生的中间文件
    bool keepIntermediateFiles = false;

    // 是否下载字幕（--write-subs）
    bool writeSubtitles = false;

    // 是否下载自动生成字幕（--write-auto-subs）
    bool writeAutoSubtitles = false;

    // 是否排除弹幕 / 直播聊天字幕
    // （--compat-options no-live-chat）
    bool excludeLiveChat = false;

    // 字幕语言（--sub-langs），例如 "zh.*,en.*"；
    // 留空表示使用 yt-dlp 默认值。
    QString subtitleLanguages;

    // 身份验证：cookies.txt 文件路径（--cookies）。
    // 优先级高于 cookieBrowser。
    QString cookieFile;
    // Runtime only: do not downgrade a previously inspected login context.
    bool requireCookieFile = false;

    // 身份验证：从浏览器读取 Cookie（--cookies-from-browser），
    // 取值为 firefox / edge / chrome，留空表示不使用。
    QString cookieBrowser;

    // 是否把缩略图嵌入媒体文件（--embed-thumbnail）
    bool embedThumbnail = false;

    // 是否写入媒体元数据（--embed-metadata）
    bool embedMetadata = false;

    // 是否允许下载整个播放列表 / 频道（去掉 --no-playlist）
    bool allowPlaylist = false;

    // 播放列表最多下载多少个；0 表示不限制
    int playlistLimit = 0;
    bool observeArchive = false; // Runtime-only Debug batch preview.
};

// ============================================================
// 下载进度信息
// ============================================================

struct DownloadProgress
{
    // 当前状态
    DownloadState state = DownloadState::Idle;

    // 0.0 ~ 100.0
    // -1.0 表示暂时无法计算
    double percentage = -1.0;

    // 已下载字节数
    qint64 downloadedBytes = 0;

    // 总字节数（未知时为 0）
    qint64 totalBytes = 0;

    // 每秒下载字节数
    double speedBytesPerSecond = 0.0;

    // 剩余秒数（未知时为 -1）
    qint64 etaSeconds = -1;

    // 当前正在处理的文件
    QString currentFile;

    // Sanitized display title from a structured before_dl record; not an input URL.
    QString currentTitle;
    int currentPlaylistIndex = 0; // Observed source position, not an item total.
    QString offlinePlaylistAttribution; // Fixed labels only; never exposes raw IDs.

    // 人类可读的状态消息
    QString statusText;
};

// ============================================================
// yt-dlp 下载引擎
//
// 使用 QProcess 异步运行，避免冻结主线程。
//
// 初期每个引擎实例只运行一个下载任务。
// 后续多任务下载队列可管理多个引擎实例。
// ============================================================

class YtDlpDownloadEngine final : public QObject
{
    Q_OBJECT

public:

    explicit YtDlpDownloadEngine(
        QObject* parent = nullptr
    );

#ifndef NDEBUG
    struct OfflineFixtureExecutable { QString path; };
    explicit YtDlpDownloadEngine(OfflineFixtureExecutable fixture);
#endif
    ~YtDlpDownloadEngine() override;

    // ========================================================
    // 状态查询
    // ========================================================

    bool isAvailable() const;

    bool isRunning() const;

    DownloadState state() const;

    QString executablePath() const;

    DownloadOptions currentOptions() const;
    // Latest invocation only; tool reports are not file ownership evidence.
    QStringList reportedOutputPaths() const { return m_reportedOutputPaths; }
    bool outputPathReportsTruncated() const { return m_outputPathReportsTruncated; }
    const YtDlpAdapter::ArchiveObservation& archiveObservation() const { return m_archiveObservation; }

    // ========================================================
    // 下载控制
    // ========================================================

    // 启动下载
    // 如果参数无效或已经有任务运行，将通过信号报错。
    void startDownload(const DownloadOptions& options,
        std::optional<int> unifiedFirefoxMaxHeight = std::nullopt);

    // 用户主动取消下载
    void cancelDownload();

    // 请求停止传输，以便用户决定是否取消
    void stopForDecision();

    // 用户选择「否」后尝试续传
    void resumeStoppedDownload();

    // 用户选择「是」后确认取消
    void confirmStoppedDownloadCancellation();

signals:

    // ========================================================
    // 生命周期信号
    // ========================================================

    // 下载任务已开始准备
    void downloadStarted();

    // 状态变化
    void stateChanged(DownloadState state);

    // 收到新的下载进度
    void progressChanged(const DownloadProgress& progress);

    // 下载完成
    // outputFile 为最终输出文件路径；
    // 若 yt-dlp 未能报告路径，可能为空字符串。
    void downloadFinished(const QString& outputFile);

    // 下载失败
    void downloadFailed(const QString& error);

    // 下载已由用户取消
    void downloadCancelled();

    // 下载进程已停止，可以安全显示取消确认框
    void downloadStoppedForDecision();

    // ========================================================
    // 诊断日志信号
    // ========================================================

    // 普通日志
    void logMessage(const QString& message);

    // 详细诊断日志
    //
    // 后续开发者控制台会提供日志级别切换。
    // 显示前需要移除敏感信息，
    // 例如 cookie、token 和 URL 中的认证参数。
    void diagnosticMessage(const QString& message);

private:

    // ========================================================
    // 可执行程序检测
    // ========================================================

    friend struct CurrentVideoTitleTestAccess;
    void locateExecutable();

    // ========================================================
    // 下载命令构建
    // ========================================================

    QStringList buildArguments(
        const DownloadOptions& options
    ) const;

    // ========================================================
    // 下载进程事件
    // ========================================================

    void handleProcessStarted();

    void handleStandardOutput();

    void handleStandardError();

    void handleFirefoxSelectionOutput(const QByteArray& line);
    void failFirefoxSelection(const QString& reason);
    void closeFirefoxSelectionInput();
    void handleOfflinePlaylistLine(const QByteArray& line);
    void failOfflinePlaylist();

    void handleProcessFinished(
        int exitCode,
        QProcess::ExitStatus exitStatus
    );

    void handleProcessError(
        QProcess::ProcessError error
    );

    // ========================================================
    // 进度解析
    // ========================================================

    void processOutputLine(const QString& line, bool fromStdout = false);

    void parseProgressLine(const QString& line);

    void updateState(DownloadState newState);

    void emitProgress();

    // ========================================================
    // 任务结束与清理
    // ========================================================

    void resetProgress();

    void cleanupProcess();

    // ========================================================
    // FFprobe 检测进程管理
    //
    // 检测进程独立于下载进程，由引擎持有，
    // 以便在任务重启和引擎销毁时统一终止与释放。
    // ========================================================

    // 检测正常结束后释放检测进程对象
    void releaseFfprobeCheck();

    // 任务重启或引擎销毁时终止并释放检测进程对象
    void stopFfprobeCheck(bool waitForExit = false);

private:

    // ========================================================
    // QProcess
    // ========================================================

    QProcess* m_process = nullptr;

    // ========================================================
    // FFprobe 异步检测进程
    //
    // 仅在下载启动阶段使用，与下载进程互不影响。
    // 由引擎持有，统一终止和释放，避免检测进程残留。
    // ========================================================

    QProcess* m_ffprobeCheck = nullptr;

    // ========================================================
    // Windows 进程树管理
    //
    // 用于后续管理 yt-dlp 及其启动的 FFmpeg 等子进程。
    // 当前仅预留句柄，尚未启用。
    // ========================================================

    #ifdef Q_OS_WIN
        void* m_jobHandle = nullptr;
    #endif

    // ========================================================
    // yt-dlp 路径
    // ========================================================

    QString m_executablePath;
#ifndef NDEBUG
    std::optional<QString> m_offlineFixturePath;
#endif

    bool m_available = false;

    // ========================================================
    // 当前任务状态
    // ========================================================

    DownloadState m_state = DownloadState::Idle;

    DownloadOptions m_options;

    DownloadProgress m_progress;
    YtDlpAdapter::PlaylistAttribution m_offlinePlaylistAttribution;
    std::optional<YtDlpAdapter::PlaylistSelectionSession> m_offlinePlaylistSession;
    QUuid m_offlinePlaylistAttempt;
    bool m_publicPlaylistPreview = false;
    bool m_publicPlaylistDownload = false;
    QStringList m_publicPlaylistFiles;
#if defined(Q_OS_WIN) && !defined(NDEBUG)
    std::unique_ptr<YtDlpAdapter::OfflinePlaylistPublish> m_offlinePublish;
    bool m_offlinePublishRejected = false;
    QString m_publishSelectedExtension;
#endif
    bool m_publicBatchSharedOutput = false;
    QString m_publicBatchAdmittedPath;
    QSet<QString> m_publicBatchExistingNames;
    QHash<QString, QString> m_publicBatchProducedIds;
    int m_publicBatchSkipped = 0;
    std::optional<int> m_publicBatchHeight;
    QString m_publicBatchConfirmedVideoId;
    QString m_publicBatchSelectionFailure;

    // ========================================================
    // 运行控制
    // ========================================================

    // Diagnostics only: elapsed since this engine invocation, not UI click.
    QElapsedTimer m_diagnosticTimer;
    bool m_firstProgressLogged = false;
    QStringList m_reportedFormatIds;

    bool m_running = false;

    bool m_cancelRequested = false;

    // 是否正在等待取消确认
    bool m_decisionStopRequested = false;

    // ========================================================
    // 进程输出缓冲区
    //
    // 标准输出和错误输出需要分别缓存，
    // 因为一行日志可能分多次到达。
    // ========================================================

    QByteArray m_stdoutBuffer;

    QByteArray m_stderrBuffer;

    // One authorization applies to this launch and explicit continuation of this item.
    std::optional<int> m_unifiedFirefoxMaxHeight;
    QString m_firefoxExpectedSelection;
    QString m_firefoxSelectionFailure;
    bool m_firefoxSelectionConfirmed = false;
    bool m_firefoxCanMerge = false;
    bool m_firefoxCandidatesReceived = false;
    QString m_firefoxDiagnosticCategory;
#ifndef NDEBUG
    QString m_firefoxToolErrorDetail;
    qsizetype m_firefoxCandidateCount = 0;
#endif
    QByteArray m_firefoxDiagnosticTail;
    qsizetype m_firefoxHandshakeOutputBytes = 0;

    // ========================================================
    // 最终文件位置
    // ========================================================

    QString m_outputFile;
    QStringList m_reportedOutputPaths;
    bool m_outputPathReportsTruncated = false;
    YtDlpAdapter::ArchiveObservation m_archiveObservation;

    // ========================================================
    // 最近的非进度输出
    //
    // 失败时附加到错误信息里，便于定位（例如字幕阶段出错）。
    // ========================================================

    QStringList m_recentOutput;
};

// ============================================================
// Qt 元类型注册
//
// 后续如需跨线程队列信号传递，
// 可以在初始化时使用 qRegisterMetaType。
// ============================================================

Q_DECLARE_METATYPE(DownloadState)
Q_DECLARE_METATYPE(DownloadMode)
Q_DECLARE_METATYPE(DownloadOptions)
Q_DECLARE_METATYPE(DownloadProgress)