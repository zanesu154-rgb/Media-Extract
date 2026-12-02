
#include "YtDlpEngine.h"
#include "LogSanitizer.h"
#include "../src/infrastructure/ytdlp/InvocationArguments.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QProcess>
#include <QDebug>
#include <QFile>
#include <QtGlobal>
#include <QRegularExpression>
#include <cmath>

// ============================================================
// YtdlpGuiRelease_2.0
//
// YtDlpEngine.cpp
//
// Version: 0.3.4
// Qt: 6.8.3
// C++: C++20
//
// 新增：
// 1. 总码率 TBR
// 2. 视频码率 VBR
// 3. 音频码率 ABR
// 4. 音频采样率 ASR
// 5. 音频声道
// 6. HDR / SDR
// 7. 下载协议
// 8. 音轨语言
// 9. 格式附加说明
// 10. 视频播放次数
// 11. Extractor 信息
// ============================================================

// ============================================================
// JSON 数值读取辅助函数
// ============================================================

static double readJsonNumber(
    const QJsonObject& object,
    const QString& key)
{
    const QJsonValue value = object.value(key);

    if (value.isDouble())
    {
        return value.toDouble();
    }

    if (value.isString())
    {
        bool ok = false;

        const double number =
            value.toString().toDouble(&ok);

        if (ok)
        {
            return number;
        }
    }

    return 0.0;
}

// ============================================================
// JSON 整数读取辅助函数
// ============================================================

static qint64 readJsonInteger(
    const QJsonObject& object,
    const QString& key)
{
    const double number =
        readJsonNumber(object, key);

    if (number <= 0.0)
    {
        return 0;
    }

    return static_cast<qint64>(number);
}

// ============================================================
// JSON 字符串读取辅助函数
// ============================================================

static QString readJsonString(
    const QJsonObject& object,
    const QString& key)
{
    const QJsonValue value = object.value(key);

    if (value.isString())
    {
        return value.toString();
    }

    return QString();
}

// ============================================================
// 构造函数
// ============================================================

YtDlpEngine::YtDlpEngine(QObject* parent)
    : YtDlpEngine(parent, QString{})
{
}

YtDlpEngine::YtDlpEngine(QObject* parent, const QString& executable)
    : QObject(parent)
{
    m_process = new QProcess(this);

    m_process->setProcessChannelMode(
        QProcess::SeparateChannels
    );

    connect(
        m_process,
        &QProcess::readyReadStandardOutput,
        this,
        &YtDlpEngine::handleStandardOutput
    );

    connect(
        m_process,
        &QProcess::readyReadStandardError,
        this,
        &YtDlpEngine::handleStandardError
    );

    connect(
        m_process,
        &QProcess::finished,
        this,
        [this](int exitCode, QProcess::ExitStatus exitStatus)
        {
            Q_UNUSED(exitCode);
            Q_UNUSED(exitStatus);

            handleFinished();
        }
    );

    connect(
        m_process,
        &QProcess::errorOccurred,
        this,
        [this](QProcess::ProcessError error)
        {
            Q_UNUSED(error);

            handleProcessError();
        }
    );

    // --------------------------------------------------------
    // 自动查找 yt-dlp.exe
    // --------------------------------------------------------

    if (!executable.isEmpty())
    {
        m_executablePath = executable;
        m_available = QFileInfo::exists(executable);
        return;
    }

    // 优先使用程序目录中的 yt-dlp.exe，
    // 与下载引擎保持相同的查找顺序。
    const QString localPath =
        QDir(QCoreApplication::applicationDirPath())
        .filePath("yt-dlp.exe");

    if (QFileInfo::exists(localPath))
    {
        m_executablePath = localPath;
    }
    else
    {
        m_executablePath =
            QStandardPaths::findExecutable("yt-dlp.exe");

        if (m_executablePath.isEmpty())
        {
            m_executablePath =
                QStandardPaths::findExecutable("yt-dlp");
        }
    }

    // 当前开发环境备用路径

    if (m_executablePath.isEmpty())
    {
        const QString fallbackPath =
            "C:/yt-dlp/yt-dlp.exe";

        if (QFileInfo::exists(fallbackPath))
        {
            m_executablePath = fallbackPath;
        }
    }

    m_available =
        !m_executablePath.isEmpty()
        && QFileInfo::exists(m_executablePath);

    if (m_available)
    {
        emit diagnosticMessage(
            "yt-dlp 已找到：" + m_executablePath
        );

        qInfo() << "yt-dlp executable:"
            << m_executablePath;
    }
    else
    {
        emit diagnosticMessage(
            "未找到 yt-dlp.exe，请检查系统 PATH。"
        );

        qWarning() << "yt-dlp executable was not found.";
    }
}

// ============================================================
// 析构函数
// ============================================================

YtDlpEngine::~YtDlpEngine()
{
    stopAndWait();
}

void YtDlpEngine::requestSilentStop()
{
    m_running = false;
    m_singleCheckError.clear();
    if (m_process->state() != QProcess::NotRunning)
        m_process->kill();
}

bool YtDlpEngine::stopAndWait()
{
    requestSilentStop();
    if (m_process->state() != QProcess::NotRunning)
        m_process->waitForFinished(1000);
    return m_process->state() == QProcess::NotRunning;
}

// ============================================================
// 引擎状态
// ============================================================

bool YtDlpEngine::isRunning() const
{
    return m_running || m_process->state() != QProcess::NotRunning;
}

// ============================================================
// 引擎可用性
// ============================================================

bool YtDlpEngine::isAvailable() const
{
    return m_available
        && QFileInfo::exists(m_executablePath);
}

// ============================================================
// 获取程序路径
// ============================================================

QString YtDlpEngine::executablePath() const
{
    return m_executablePath;
}

// ============================================================
// 开始视频解析
// ============================================================

void YtDlpEngine::inspect(const QString& url, const QString& temporaryCookieFile)
{
    inspectImpl(url, temporaryCookieFile, false);
}

void YtDlpEngine::inspectSingleCheck(const QString& url, const QString& temporaryCookieFile)
{
    inspectImpl(url, temporaryCookieFile, true);
}

void YtDlpEngine::inspectImpl(const QString& url, const QString& temporaryCookieFile, bool singleCheck)
{
    // Do not emit a terminal signal for a second request while the first owns the process.
    if (isRunning())
        return;

    const QString targetUrl = url.trimmed();

    if (targetUrl.isEmpty())
    {
        emit inspectionFailed(
            "视频链接不能为空。"
        );

        return;
    }

    if (!isAvailable())
    {
        emit inspectionFailed(
            "无法找到 yt-dlp.exe。\n"
            "请检查程序是否已经安装，以及 Windows PATH 是否正确。"
        );

        return;
    }

    // 清空上次输出

    m_standardOutput.clear();

    m_standardError.clear();
    m_singleCheckError.clear();
    m_singleCheckErrorTruncated = false;

    m_singleCheck = singleCheck;
    m_usingCookie = !temporaryCookieFile.isEmpty();
    m_running = true;

    emit inspectionStarted();
    emit diagnosticMessage(m_usingCookie ? QStringLiteral("开始解析视频（仅本次使用已导入 Cookie）。")
        : singleCheck ? QStringLiteral("开始匿名解析视频。") : "开始解析视频：" + targetUrl);

    const QStringList arguments = YtDlpAdapter::inspectionArguments(targetUrl, temporaryCookieFile);

    // 启动进程

    m_process->setProcessEnvironment(YtDlpAdapter::childEnvironment());
    m_process->setProgram(m_executablePath);

    m_process->setArguments(arguments);

    emit diagnosticMessage("[命令/解析] " + LogSanitizer::commandPreview(arguments));
    emit diagnosticMessage("命令按实际参数生成；参数值和链接已隐藏，仅供查看，不可直接执行。");
    m_process->start();

    qInfo() << "Starting yt-dlp:"
        << m_executablePath;

    // Do not log the raw argument list: it contains the original URL.
    qInfo() << "Inspection arguments configured (URL hidden).";
}

// ============================================================
// 读取标准输出
// ============================================================

void YtDlpEngine::handleStandardOutput()
{
    if (!m_process)
    {
        return;
    }

    const QByteArray data =
        m_process->readAllStandardOutput();

    if (!data.isEmpty())
    {
        m_standardOutput.append(data);
    }
}

// ============================================================
// 读取标准错误
// ============================================================

void YtDlpEngine::handleStandardError()
{
    if (!m_process)
    {
        return;
    }

    const QByteArray data =
        m_process->readAllStandardError();

    // Single checks keep only a bounded tail for classification. It never enters a signal or log.
    if (m_singleCheck && m_running && !data.isEmpty())
    {
        constexpr qsizetype limit = 16 * 1024;
        m_singleCheckError += data.right(limit);
        if (data.size() > limit || m_singleCheckError.size() > limit)
        {
            m_singleCheckError = m_singleCheckError.right(limit);
            m_singleCheckErrorTruncated = true;
        }
    }
    else if (!m_singleCheck && !m_usingCookie && !data.isEmpty())
    {
        m_standardError.append(
            QString::fromUtf8(data)
        );
    }
}

static InspectionFailure classifyInspectionFailure(const QByteArray& stderrTail, bool truncated)
{
    const qsizetype start = truncated ? stderrTail.indexOf('\n') : -1;
    if (truncated && start < 0) return InspectionFailure::Unconfirmed;

    // Read the terminal yt-dlp error only. Warnings and URL text are not evidence.
    const auto lines = QString::fromUtf8(stderrTail.mid(start + 1)).split(u'\n');
    QString terminalError;
    for (const auto& line : lines)
    {
        if (line.startsWith(QStringLiteral("ERROR:")))
            terminalError = line;
    }
    const auto message = LogSanitizer::sanitize(terminalError);
    static const QRegularExpression network(
        R"(\b(?:timed out|timeout expired|connection (?:refused|reset|aborted)|network is unreachable|name or service not known|temporary failure in name resolution|getaddrinfo failed|certificate verify failed|WinError (?:10051|10053|10054|10060|10061|11001))\b)",
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression login(
        R"(\b(?:HTTP Error 401|login required|authentication required|this video is private|this is a private video|sign in to (?:confirm|view|watch)|log in to (?:view|watch|access)|members-only content)\b)",
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression formats(
        R"(\b(?:no (?:video )?formats found|no (?:video )?formats (?:are )?available|requested format is not available)\b)",
        QRegularExpression::CaseInsensitiveOption);
    const bool hasNetwork = network.match(message).hasMatch();
    const bool hasLogin = login.match(message).hasMatch();
    const bool hasFormats = formats.match(message).hasMatch();
    if (hasNetwork + hasLogin + hasFormats != 1) return InspectionFailure::Unconfirmed;
    if (hasNetwork) return InspectionFailure::Network;
    if (hasLogin) return InspectionFailure::LoginRequired;
    return InspectionFailure::NoFormats;
}

// ============================================================
// 进程结束处理
// ============================================================

void YtDlpEngine::handleFinished()
{
    if (!m_process)
    {
        return;
    }

    handleStandardOutput();

    handleStandardError();

    // 如果用户取消了解析

    if (!m_running)
    {
        return;
    }

    m_running = false;

    const int exitCode =
        m_process->exitCode();

    const QProcess::ExitStatus exitStatus =
        m_process->exitStatus();

    const bool processSucceeded =
        exitStatus == QProcess::NormalExit && exitCode == 0;
    const auto failure = m_singleCheck && exitStatus == QProcess::NormalExit && exitCode != 0
        ? classifyInspectionFailure(m_singleCheckError, m_singleCheckErrorTruncated) : InspectionFailure::Unconfirmed;
    m_singleCheckError.clear();
    emit diagnosticMessage(QString("%1[返回/解析] 退出代码=%2，进程状态=%3；%4")
        .arg(processSucceeded ? "" : "ERROR: ")
        .arg(exitCode)
        .arg(exitStatus == QProcess::NormalExit ? "正常退出（未崩溃）" : "异常退出")
        .arg(processSucceeded ? "进程执行成功，仍需校验解析数据" : "进程执行失败"));
    emit diagnosticMessage(QString("[返回/解析 stdout] 收到 %1 字节 JSON/输出；原始内容不展示，避免签名链接或认证信息泄漏。")
        .arg(m_standardOutput.size()));
    if (!m_standardError.isEmpty())
        emit diagnosticMessage("[返回/解析 stderr] " + LogSanitizer::sanitize(m_standardError));

    if (exitStatus != QProcess::NormalExit)
    {
        const QString error =
            "yt-dlp 解析进程异常退出。";

        emit diagnosticMessage(error);

        emit inspectionFailed(error);

        return;
    }

    if (exitCode != 0)
    {
        QString error =
            m_standardError.trimmed();

        if (error.isEmpty())
        {
            error =
                QString("yt-dlp 退出代码：%1")
                .arg(exitCode);
        }

        emit diagnosticMessage(error);

        emit inspectionFailed(error, failure);

        return;
    }

    if (m_standardOutput.isEmpty())
    {
        const QString error =
            "yt-dlp 没有返回视频 JSON 信息。";

        emit inspectionFailed(error);

        return;
    }

    emit diagnosticMessage(
        "yt-dlp 解析完成，正在处理视频格式信息。"
    );

    parseJson(m_standardOutput);
}

// ============================================================
// 进程错误处理
// ============================================================

void YtDlpEngine::handleProcessError()
{
    if (!m_process)
    {
        return;
    }

    const QProcess::ProcessError error =
        m_process->error();

    if (error == QProcess::FailedToStart && m_running)
    {
        m_running = false;
        const QString message = m_usingCookie ? QStringLiteral("yt-dlp 启动失败。") :
            "yt-dlp 启动失败。\n"
            "程序路径：" + m_executablePath +
            "\n请检查文件是否存在以及访问权限。";

        emit diagnosticMessage(message);

        emit inspectionFailed(message);
    }
}

// ============================================================
// 取消解析
// ============================================================

void YtDlpEngine::cancel()
{
    if (!m_process || !m_running)
    {
        return;
    }

    m_running = false;

    m_process->kill();

    emit diagnosticMessage(
        "视频解析已取消。"
    );
}

// ============================================================
// 解析 JSON
// ============================================================

bool YtDlpEngine::parseJson(const QByteArray& jsonData)
{
    QJsonParseError parseError;

    const QJsonDocument document =
        QJsonDocument::fromJson(
            jsonData,
            &parseError
        );

    // --------------------------------------------------------
    // JSON 检查
    // --------------------------------------------------------

    if (parseError.error != QJsonParseError::NoError)
    {
        const QString error =
            "JSON 解析失败：" +
            parseError.errorString();

        emit diagnosticMessage(error);

        emit inspectionFailed(error);

        return false;
    }

    if (!document.isObject())
    {
        emit inspectionFailed(
            "yt-dlp 返回的数据不是有效的视频 JSON 对象。"
        );

        return false;
    }

    const QJsonObject root =
        document.object();

    if (m_singleCheck && (root.contains("entries") ||
        root.value("_type").toString(QStringLiteral("video")) != QStringLiteral("video") ||
        root.value("is_live").toBool() || root.value("live_status").toString() == QStringLiteral("is_live") ||
        root.value("live_status").toString() == QStringLiteral("is_upcoming")))
    {
        emit inspectionFailed(QStringLiteral("未返回普通单视频结果。"));
        return false;
    }

    // ========================================================
    // 视频基本信息
    // ========================================================

    VideoInfo info;

    info.id =
        readJsonString(root, "id");

    info.title =
        readJsonString(root, "title");

    info.uploader =
        readJsonString(root, "uploader");

    info.channel =
        readJsonString(root, "channel");

    info.thumbnail =
        readJsonString(root, "thumbnail");

    info.webpageUrl =
        readJsonString(root, "webpage_url");

    info.liveStatus =
        readJsonString(root, "live_status");

    info.extractor =
        readJsonString(root, "extractor");
    info.extractorKey = readJsonString(root, "extractor_key");

    info.duration =
        root.value("duration").isDouble()
        ? readJsonInteger(root, "duration")
        : -1;

    info.viewCount =
        readJsonInteger(root, "view_count");

    info.isLive =
        root.value("is_live").toBool()
        || info.liveStatus == "is_live";

    // ========================================================
    // 视频封面
    // ========================================================

    if (info.thumbnail.isEmpty())
    {
        const QJsonArray thumbnails =
            root.value("thumbnails").toArray();

        for (int i = thumbnails.size() - 1; i >= 0; --i)
        {
            const QJsonObject thumbnailObject =
                thumbnails.at(i).toObject();

            const QString url =
                readJsonString(thumbnailObject, "url");

            if (!url.isEmpty())
            {
                info.thumbnail = url;

                break;
            }
        }
    }

    // ========================================================
    // 视频格式
    // ========================================================

    const QJsonArray formats =
        root.value("formats").toArray();

    int diagnosticRows = 0;
    int diagnosticOmitted = 0;
    const auto diagnosticNumber = [](const QJsonObject& object, const char* key)
    {
        const QJsonValue value = object.value(QLatin1String(key));
        if (!value.isDouble() || !std::isfinite(value.toDouble()))
            return QStringLiteral("未知");
        const double number = value.toDouble();
        if (number < -1e12 || number > 1e12)
            return QStringLiteral("超范围");
        return QString::number(number, 'g', 10);
    };
    static const QRegularExpression numericFormatId(QStringLiteral("^[0-9]{1,20}$"));

    for (const QJsonValue& value : formats)
    {
        if (!value.isObject())
        {
            continue;
        }

        const QJsonObject object =
            value.toObject();

        VideoFormat format;

        // ----------------------------------------------------
        // 基本信息
        // ----------------------------------------------------

        format.formatId =
            readJsonString(object, "format_id");

        format.extension =
            readJsonString(object, "ext");

        format.resolution =
            readJsonString(object, "resolution");

        format.formatNote =
            readJsonString(object, "format_note");

        format.protocol =
            readJsonString(object, "protocol");

        format.audioLanguage =
            readJsonString(object, "language");

        // ----------------------------------------------------
        // 视频信息
        // ----------------------------------------------------

        format.videoCodec =
            readJsonString(object, "vcodec");

        format.width =
            static_cast<int>(
                readJsonInteger(object, "width")
                );

        format.height =
            static_cast<int>(
                readJsonInteger(object, "height")
                );

        format.fps =
            readJsonNumber(object, "fps");

        format.videoBitrate =
            readJsonNumber(object, "vbr");

        // ----------------------------------------------------
        // 音频信息
        // ----------------------------------------------------

        format.audioCodec =
            readJsonString(object, "acodec");

        format.audioBitrate =
            readJsonNumber(object, "abr");

        format.audioSampleRate =
            static_cast<int>(
                readJsonInteger(object, "asr")
                );

        format.audioChannels =
            static_cast<int>(
                readJsonInteger(object, "audio_channels")
                );

        // ----------------------------------------------------
        // 总码率
        // ----------------------------------------------------

        format.totalBitrate =
            readJsonNumber(object, "tbr");

        // ----------------------------------------------------
        // 动态范围
        // ----------------------------------------------------

        format.dynamicRange =
            readJsonString(object, "dynamic_range");

        // ----------------------------------------------------
        // 文件大小
        // ----------------------------------------------------

        format.fileSize =
            readJsonInteger(object, "filesize");

        format.approximateFileSize =
            readJsonInteger(object, "filesize_approx");

        // ----------------------------------------------------
        // 音视频流状态
        // ----------------------------------------------------

        format.hasVideo =
            !format.videoCodec.isEmpty()
            && format.videoCodec != "none";

        format.hasAudio =
            !format.audioCodec.isEmpty()
            && format.audioCodec != "none";

        // ----------------------------------------------------
        // 构建分辨率
        // ----------------------------------------------------

        if (format.resolution.isEmpty())
        {
            if (format.width > 0 &&
                format.height > 0)
            {
                format.resolution =
                    QString("%1x%2")
                    .arg(format.width)
                    .arg(format.height);
            }
            else if (!format.hasVideo && format.hasAudio)
            {
                format.resolution = "仅音频";
            }
            else
            {
                format.resolution = "未知";
            }
        }

        // ----------------------------------------------------
        // 加入格式列表
        // ----------------------------------------------------

        info.formats.append(format);

        // Diagnostic only: bounded numeric fields, never URLs, titles, codec
        // strings, format notes or arbitrary extractor IDs. Not a new sorter.
        if (diagnosticRows < 40 && numericFormatId.match(format.formatId).hasMatch())
        {
            ++diagnosticRows;
            emit diagnosticMessage(
                QString("格式数值诊断：ID=%1；width=%2；height=%3；fps=%4；vbr=%5；tbr=%6；quality=%7；preference=%8；source_preference=%9；hasVideo=%10；hasAudio=%11（码率单位kbps，未知不代表0；仅本次解析上下文）")
                    .arg(format.formatId)
                    .arg(diagnosticNumber(object, "width"))
                    .arg(diagnosticNumber(object, "height"))
                    .arg(diagnosticNumber(object, "fps"))
                    .arg(diagnosticNumber(object, "vbr"))
                    .arg(diagnosticNumber(object, "tbr"))
                    .arg(diagnosticNumber(object, "quality"))
                    .arg(diagnosticNumber(object, "preference"))
                    .arg(diagnosticNumber(object, "source_preference"))
                    .arg(format.hasVideo ? "是" : "否")
                    .arg(format.hasAudio ? "是" : "否"));
        }
        else
        {
            ++diagnosticOmitted;
        }
    }
    emit diagnosticMessage(QString("格式数值诊断摘要：显示%1条，省略%2条（最多40条，仅数字ID；不是完整排序证据）。")
        .arg(diagnosticRows).arg(diagnosticOmitted));

    // ========================================================
    // 基本信息检查
    // ========================================================

    if (info.title.isEmpty())
    {
        const QString error =
            "视频信息解析失败，未获取到视频标题。";

        emit diagnosticMessage(error);

        emit inspectionFailed(error);

        return false;
    }

    // ========================================================
    // 诊断信息
    // ========================================================

    if (m_singleCheck && root.value("formats").isArray() && formats.isEmpty())
    {
        emit inspectionFailed(QStringLiteral("未返回可用格式。"), InspectionFailure::NoFormats);
        return false;
    }

    if (!m_usingCookie && !m_singleCheck)
    {
        emit diagnosticMessage(QString("视频标题：%1").arg(info.title));
        emit diagnosticMessage(QString("上传者：%1").arg(info.uploader));
        emit diagnosticMessage(QString("提取器：%1").arg(info.extractor));
    }

    emit diagnosticMessage(
        QString("视频时长：%1 秒").arg(info.duration)
    );

    emit diagnosticMessage(
        QString("播放次数：%1").arg(info.viewCount)
    );

    emit diagnosticMessage(
        QString("可用格式数量：%1")
        .arg(info.formats.size())
    );

    // ========================================================
    // 格式统计
    // ========================================================

    int videoOnlyCount = 0;

    int audioOnlyCount = 0;

    int combinedCount = 0;

    for (const VideoFormat& format : info.formats)
    {
        if (format.hasVideo && format.hasAudio)
        {
            ++combinedCount;
        }
        else if (format.hasVideo)
        {
            ++videoOnlyCount;
        }
        else if (format.hasAudio)
        {
            ++audioOnlyCount;
        }
    }

    emit diagnosticMessage(
        QString("视频格式：%1 | 纯音频：%2 | 音视频合并：%3")
        .arg(videoOnlyCount)
        .arg(audioOnlyCount)
        .arg(combinedCount)
    );

    // ========================================================
    // 返回结果
    // ========================================================

    emit inspectionFinished(info);

    return true;
}
