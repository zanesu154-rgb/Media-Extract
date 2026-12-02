
#pragma once

#include "../src/domain/InspectionFailure.h"
#include <QObject>
#include <QString>
#include <QVector>
#include <QProcess>
#include <QByteArray>
#include <QMetaType>

// ============================================================
// YtdlpGuiRelease_2.0
//
// YtDlpEngine.h
//
// Version: 0.3.4
// Qt: 6.8.3
// C++: C++20
//
// 功能：
// 1. 视频基本信息
// 2. 完整视频格式信息
// 3. 分辨率与 FPS
// 4. 视频、音频码率
// 5. 音频采样率与声道
// 6. HDR / SDR 信息
// 7. 下载协议
// 8. 格式 ID
// ============================================================

// ============================================================
// 视频格式信息
// ============================================================

struct VideoFormat
{
    // --------------------------------------------------------
    // 基本信息
    // --------------------------------------------------------

    QString formatId;

    QString extension;

    QString resolution;

    QString formatNote;

    QString protocol;

    // --------------------------------------------------------
    // 视频信息
    // --------------------------------------------------------

    QString videoCodec;

    int width = 0;

    int height = 0;

    double fps = 0.0;

    double videoBitrate = 0.0;

    // --------------------------------------------------------
    // 音频信息
    // --------------------------------------------------------

    QString audioCodec;

    QString audioLanguage;

    double audioBitrate = 0.0;

    int audioSampleRate = 0;

    int audioChannels = 0;

    // --------------------------------------------------------
    // 总码率
    // --------------------------------------------------------

    double totalBitrate = 0.0;

    // --------------------------------------------------------
    // 动态范围
    // --------------------------------------------------------

    QString dynamicRange;

    // --------------------------------------------------------
    // 文件大小
    // --------------------------------------------------------

    qint64 fileSize = 0;

    qint64 approximateFileSize = 0;

    // --------------------------------------------------------
    // 音视频流状态
    // --------------------------------------------------------

    bool hasVideo = false;

    bool hasAudio = false;
};

// ============================================================
// 视频基本信息
// ============================================================

struct VideoInfo
{
    QString id;

    QString title;

    QString uploader;

    QString channel;

    QString thumbnail;

    QString webpageUrl;

    QString liveStatus;

    QString extractor;

    qint64 duration = 0;

    qint64 viewCount = 0;

    bool isLive = false;

    QVector<VideoFormat> formats;
    QString extractorKey;
};

// ============================================================
// yt-dlp 解析引擎
// ============================================================

class YtDlpEngine final : public QObject
{
    Q_OBJECT

public:

    explicit YtDlpEngine(
        QObject* parent = nullptr
    );

    // Explicit executable for isolated tests (never falls back to PATH).
    YtDlpEngine(QObject* parent, const QString& executable);
    ~YtDlpEngine() override;

    // Silent shutdown, used before the window considers cleaning task resources.
    bool stopAndWait();
    void requestSilentStop();

    // 引擎状态

    bool isRunning() const;

    bool isAvailable() const;

    QString executablePath() const;

    // 视频解析

    void inspect(const QString& url, const QString& temporaryCookieFile = {});
    void inspectSingleCheck(const QString& url, const QString& temporaryCookieFile = {});

    // 取消解析

    void cancel();

signals:

    void inspectionStarted();

    void inspectionFinished(
        const VideoInfo& info
    );

    void inspectionFailed(
        const QString& error,
        InspectionFailure reason = InspectionFailure::Unconfirmed
    );

    void diagnosticMessage(
        const QString& message
    );

private:

    void handleFinished();

    void handleStandardOutput();

    void handleStandardError();

    void handleProcessError();

    bool parseJson(const QByteArray& jsonData);
    void inspectImpl(const QString& url, const QString& temporaryCookieFile, bool singleCheck);

    // 进程对象

    QProcess* m_process = nullptr;

    // yt-dlp 路径

    QString m_executablePath;

    // 输出缓冲区

    QByteArray m_standardOutput;

    QString m_standardError;
    QByteArray m_singleCheckError;
    bool m_singleCheckErrorTruncated = false;

    // 状态

    bool m_available = false;

    bool m_running = false;
    bool m_usingCookie = false;
    bool m_singleCheck = false;

};

// ============================================================
// Qt 元类型注册
// ============================================================

Q_DECLARE_METATYPE(VideoFormat)
Q_DECLARE_METATYPE(VideoInfo)
