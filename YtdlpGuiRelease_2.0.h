
#pragma once

// ============================================================
// Media Downloader
// YtdlpGuiRelease_2.0.h
//
// Version: 0.5.3
// Qt: 6.8.3
// C++: C++20
//
// 新增：
// 1. 下载按钮
// 2. 取消下载按钮
// 3. 下载进度条
// 4. 下载速度、剩余时间和任务状态
// 5. 独立下载引擎
// 6. 下载进度信号处理
//
// 保留原有：
// - 视频解析
// - 格式表格
// - FPS 和画质筛选
// - 自动选择最高画质
// - 手动选择 Format ID
// ============================================================

#include <QMainWindow>
#include <QString>
#include <QUuid>
#include "core/YtDlpEngine.h"
#include "src/application/BatchDispatchGate.h"
#include "src/application/BatchDownloadQueue.h"
#include "src/application/RecentBatchResult.h"
#include "src/application/DownloadCompletionGate.h"
#include "src/infrastructure/ytdlp/EngineSignalFence.h"
#ifndef NDEBUG
#include "src/infrastructure/ytdlp/ArchivePreview.h"
#include "src/infrastructure/ytdlp/CrossBatchArchive.h"
#endif

// ============================================================
// 前置声明
// ============================================================

class QWidget;
class QStackedWidget;
class QListWidget;
class QLineEdit;
class QPushButton;
class QLabel;
class QComboBox;
class QCheckBox;
class QSpinBox;
class QTableWidget;
class RuntimeLogWindow;

namespace DownloadRequests { class DownloadRequest; }
namespace YtDlpAdapter { class SingleInspectionCheck; }
class YtDlpEngine;
class YtDlpDownloadEngine;

struct DownloadProgress;
struct DownloadOptions;

enum class DownloadState;

// ============================================================
// 主窗口
// ============================================================

class YtdlpGuiRelease_2_0 final : public QMainWindow
{
    Q_OBJECT

public:

    explicit YtdlpGuiRelease_2_0(
        QWidget* parent = nullptr
    );

    ~YtdlpGuiRelease_2_0() override;

private:

    // ========================================================
    // 窗口初始化
    // ========================================================

    void initializeWindow();

    void initializeNavigation();

    void initializePages();

    void initializeStyle();

    // M1 remains the sole runtime Cookie owner. Mapping precedes preparation.
    bool prepareDownloadRequest(const DownloadRequests::DownloadRequest& request,
        DownloadOptions& options, QString& errorMessage, bool reuseInspectionLogin = false, bool firefoxSelection = false);
    void launchPreparedDownload(const DownloadOptions& options, std::optional<int> firefoxMaxHeight = std::nullopt);
    bool downloadSlotOccupied() const;
    DownloadCompletionGate m_downloadCompletionGate;
    EngineSignalFence m_downloadSignalFence;
    void initializeLogPanel();
    void appendLog(const QString& source, const QString& message,
                   const QString& explicitLevel = QString());
    RuntimeLogWindow* m_logWindow = nullptr;
    // Session-local operation labels, unrelated to URLs or credentials.
    quint64 m_inspectionLogSequence = 0;
    quint64 m_downloadLogSequence = 0;

    // ========================================================
    // 页面创建
    // ========================================================

    QWidget* createHomePage();

    QWidget* createDownloadPage();

    QWidget* createHistoryPage();

    QWidget* createSettingsPage();

    // ========================================================
    // 页面切换
    // ========================================================

    void switchPage(int index);

    // ========================================================
    // 视频解析引擎
    // ========================================================

    void initializeEngine();

    void startVideoInspection(bool useImportedCookie = false);
    void finishInspectionCookie();
    bool m_inspectionOwnsCookie = false;
    quint64 m_importedCookieRevision = 0;
    std::optional<quint64> m_inspectionCookieRevision;
    bool matchesCurrentExactCookie(const DownloadRequests::DownloadRequest& request) const;
    QPushButton* m_parseWithCookieButton = nullptr;
    QString m_inspectionInputUrl; // Frozen at inspection start; never derived from later edits.

    void handleInspectionStarted();

    void handleInspectionFinished(
        const VideoInfo& info
    );

    void handleInspectionFailed(
        const QString& error
    );

    void handleDiagnosticMessage(
        const QString& message
    );

    // ========================================================
    // 视频信息展示
    // ========================================================

    void displayVideoInfo(
        const VideoInfo& info
    );

    void displayVideoFormats(
        const VideoInfo& info
    );

    // ========================================================
    // 格式选择系统 V0.4
    // ========================================================

    void applyFormatFilters();

    void selectBestFormat();

    // Translate controls to value-only policy input; policy never reads widgets.
    int recommendedFormatIndex() const;

    void handleFormatSelectionChanged();

    void updateSelectedFormatInfo();

    void clearFormatSelection();

    // ========================================================
    // V0.5.3 下载引擎
    // ========================================================

    // 创建下载引擎并连接信号
    void initializeDownloadEngine();

    // Read shared UI values only; no URL/format strategy or Cookie preparation.
    DownloadOptions readCommonDownloadOptions() const;

    // 点击“开始下载”
    bool prepareSelectedOptions(DownloadOptions& options);
    void addSelectedToPending();
    QPushButton* m_addExactButton = nullptr;

    // 点击“取消下载”
    void cancelCurrentDownload();

    // 下载进程启动
    void handleDownloadStarted();

    // 下载状态变化
    void handleDownloadStateChanged(
        DownloadState state
    );

    // 下载进度更新
    void handleDownloadProgress(
        const DownloadProgress& progress
    );

    // 下载成功
    void handleDownloadFinished(
        const QString& outputFile
    );

    std::optional<BatchDownloadQueue::PathReports> batchPathReports() const;
    bool isDedicatedR08Batch() const;

    // 下载失败
    void handleDownloadFailed(
        const QString& error
    );

    // 用户取消下载
    void handleDownloadCancelled();

    // 下载进程已停止，显示用户选择窗口
    void handleDownloadStoppedForDecision();

    // 下载过程中的普通日志
    void handleDownloadLog(
        const QString& message
    );

    // 下载过程中的详细诊断信息
    void handleDownloadDiagnostic(
        const QString& message
    );

    // 更新下载按钮可用状态
    void updateDownloadControls();
    void showDownloadOutputFolder(const QString& path);

    // ========================================================
    // 设置持久化
    //
    // 使用 QSettings 保存下载目录、合并容器和下载类型，
    // 下次启动时自动恢复；不保存任何凭证或链接。
    // ========================================================

    // 读取上次保存的下载设置
    void loadSettings();

    // 保存当前下载设置
    void saveSettings();

    // 删除本次下载临时解密的 Cookie 文件
    void cleanupTempCookieFile();

    // 刷新设置页中的 Cookie 状态
    void updateCookieStatusText();

    // 刷新 Cookie 操作提示（含剪贴板检测）
    void updateCookieHint();

    // 记录 Cookie 导入时间（用于自动过期）
    void markCookieImported();

    // ========================================================
    // 批量下载
    // ========================================================

    // 从链接框收集多个链接（按空白/换行分隔）
    QStringList collectUrlBatch() const;

    // 为当前任务准备 Cookie；失败时写 errorMessage
    bool prepareCookieForTask(QString& errorMessage);

    // 根据画质/下载类型生成批量用的格式表达式
    QString buildBatchSelector() const;

    // 启动批量下载
    // true means inputs were registered with the execution queue, not download success.
    bool startBatchDownload(const QList<PendingDownloadItem>& items, std::optional<quint64> importedCookieRevision, bool firefoxAuthorized,
        bool homeTrial = false, bool anonymous = false);

    // 启动队列中的下一个链接
    void startNextBatchItem();
    void scheduleNextBatchItem(int delayMs);
    void startBatchVideoAudioSelection(DownloadOptions options, int maxHeight, std::optional<quint64> importedCookieRevision);
    std::optional<quint64> m_batchImportedCookieRevision;
    bool m_batchFirefoxAuthorized = false;
    bool m_batchAnonymous = false;
    QString m_homeTrialBatchRoot;
    void failBatchVideoAudioSelection(const QString& reason);
    void launchBatchRequest(const DownloadRequests::DownloadRequest& request, bool reuseInspectionLogin = false,
        std::optional<int> firefoxMaxHeight = std::nullopt, const VideoInfo* inspection = nullptr);
    void finishBatchCancellation();
    YtDlpAdapter::SingleInspectionCheck* m_batchSelection = nullptr;
    QUuid m_batchSelectionId;
    bool m_batchSelectionCancelling = false;
    BatchDispatchGate m_batchDispatchGate;

    // 队列结束后收尾（统计与提示）
    void finishBatch();

    // 导入 Cookie 前的风险确认；返回 false 表示用户取消
    bool confirmCookieImport();

private:

    // ========================================================
    // 导航
    // ========================================================

    QListWidget* m_navigation = nullptr;

    // ========================================================
    // 页面
    // ========================================================

    QStackedWidget* m_pages = nullptr;

    // ========================================================
    // 视频链接
    // ========================================================

    class UrlInputEdit* m_urlInput = nullptr;

    QPushButton* m_parseButton = nullptr;

    // ========================================================
    // 视频基本信息
    // ========================================================

    QWidget* m_homeVideoCard = nullptr;
    QLabel* m_videoTitleLabel = nullptr;

    QLabel* m_videoUploaderLabel = nullptr;

    QLabel* m_videoDurationLabel = nullptr;

    QLabel* m_videoStatusLabel = nullptr;

    QLabel* m_thumbnailLabel = nullptr;

    // ========================================================
    // 下载参数
    // ========================================================

    QComboBox* m_qualityBox = nullptr;

    QComboBox* m_containerBox = nullptr;

    QComboBox* m_modeBox = nullptr;
    QCheckBox* m_requireOriginalAudioCheck = nullptr;
    bool requiresOriginalAudio() const;

    QComboBox* m_fpsBox = nullptr;
    int m_startupParsedFps = 0;

    // ========================================================
    // 字幕选项
    // ========================================================

    QCheckBox* m_subtitlesCheck = nullptr;

    QCheckBox* m_autoSubtitlesCheck = nullptr;

    QCheckBox* m_excludeLiveChatCheck = nullptr;

    QLineEdit* m_subtitleLangsEdit = nullptr;

    QComboBox* m_subtitlePresetBox = nullptr;

    // ========================================================
    // 后处理选项：封面与元数据
    // ========================================================

    QCheckBox* m_embedThumbnailCheck = nullptr;

    QCheckBox* m_embedMetadataCheck = nullptr;

    // ========================================================
    // 播放列表选项
    // ========================================================

    QCheckBox* m_playlistCheck = nullptr;

    QSpinBox* m_playlistLimitSpin = nullptr;

    // ========================================================
    // Cookie / 登录
    // ========================================================

    QLineEdit* m_cookiePathInput = nullptr;
    QPushButton* m_cookieClearButton = nullptr;
    bool canClearSavedCookie() const;

    QComboBox* m_cookieBrowserBox = nullptr;

    QLineEdit* m_cookieDomainEdit = nullptr;

    // 剪贴板检测提示
    QLabel* m_cookieHintLabel = nullptr;

    // 加密 Cookie 文件路径（cookies.dat）
    QString m_cookieFile;

    // 本次下载临时解密的 Cookie 文件（结束即删除）
    QString m_cookieTempFile;

    // 存放临时 Cookie 文件的随机目录（结束即删除）
    QString m_cookieTempDir;

    // Cookie 是否因超过保存期限被自动清除
    bool m_cookieExpired = false;

    // ========================================================
    // 批量下载状态
    // ========================================================

    BatchDownloadQueue m_batchQueue;
    RecentBatchResult m_recentBatchResult;
    QPushButton* m_recentBatchResultButton = nullptr;
    void showBatchResultDetails(const QList<RecentBatchResult::Row>& rows, const QString& title, const QString& tableName);
#ifndef NDEBUG
    void refreshBatchHistory();
    QList<QList<RecentBatchResult::Row>> m_batchHistoryDetails;
    QPushButton* m_batchHistoryDetailsButton = nullptr;
    QPushButton* m_batchHistoryDeleteButton = nullptr;
    QCheckBox* m_batchHistoryEnabled = nullptr;
    QByteArray m_batchHistoryRevision;
    YtDlpAdapter::BatchArchivePreview m_batchArchivePreview;
    CrossBatchArchive::Batch m_crossBatchArchive;
    void setBatchHistoryEnabled(bool enabled);
    void deleteSelectedBatchHistory();
    QString m_batchHistoryWriteNotice;
    QTableWidget* m_batchHistoryTable = nullptr;
    QLabel* m_batchHistoryStatus = nullptr;
    QLabel* m_batchHistoryCount = nullptr;
#endif
    class CurrentQueueOverview* m_queueOverview = nullptr;
    QLabel* m_queueOverviewLabel = nullptr;

    // ========================================================
    // 视频格式表格
    // ========================================================

    QTableWidget* m_formatsTable = nullptr;

    // ========================================================
    // 当前格式选择
    // ========================================================

    QString m_selectedFormatId;

    QLabel* m_selectedFormatLabel = nullptr;

    QPushButton* m_autoSelectButton = nullptr;

    bool m_manualFormatSelection = false;

    bool m_hasVideoInfo = false;

    // ========================================================
    // V0.5.3 下载控件
    // ========================================================

    // 开始下载

    // 批量下载
    QPushButton* m_batchButton = nullptr;
    class PendingBatchPanel* m_pendingBatchPanel = nullptr;
    YtDlpAdapter::SingleInspectionCheck* m_pendingCheck = nullptr;
    QUuid m_pendingCheckId;
    bool inspectionBusy() const;
    QList<int> m_pendingParseRows;
    int m_activePendingParse = -1;
    int m_displayedPendingParse = -1;
    VideoInfo m_videoInfo;
    void startPendingParsing(QList<int> rows);
    void parseNextPending();
    void showPendingFormats(int row);

    // 取消下载
    QPushButton* m_cancelDownloadButton = nullptr;

    // 当前下载进度

    // 下载状态
    QLabel* m_downloadStatusLabel = nullptr;
    QLabel* m_currentVideoLabel = nullptr;

    // 当前下载速度
    QLabel* m_downloadSpeedLabel = nullptr;

    // 预计剩余时间
    QLabel* m_downloadEtaLabel = nullptr;

    // 当前任务下载路径
    QLabel* m_downloadPathLabel = nullptr;

    // ========================================================
    // 保存目录
    //
    // ========================================================

    QString m_defaultDownloadDirectory;
    QString m_downloadDirectory;
    bool m_hasSessionDownloadDirectory = false;
    QPushButton* m_sessionDownloadDirectoryButton = nullptr;

    // ========================================================
    // 视频解析引擎
    // ========================================================

    YtDlpEngine* m_ytdlpEngine = nullptr;

    // ========================================================
    // 视频下载引擎
    // ========================================================

    YtDlpDownloadEngine* m_downloadEngine = nullptr;

};