
#include "YtDlpDownloadEngine.h"
#include "LogSanitizer.h"
#include "../src/domain/VideoAudioSelector.h"
#include "../src/domain/AutomaticFormatSort.h"
#include "../src/infrastructure/ytdlp/ProcessorStatusText.h"
#include "../src/infrastructure/ytdlp/CurrentVideoTitle.h"
#include "../src/infrastructure/ytdlp/DownloadOutputDirectory.h"
#include "../src/infrastructure/ytdlp/OfflinePlaylistSelection.h"
#include "../src/infrastructure/ytdlp/OfflinePlaylistEngineGate.h"
#include "../src/infrastructure/ytdlp/SelectedStreamSummary.h"
#include "../src/infrastructure/ytdlp/InvocationArguments.h"
#include "../src/infrastructure/ytdlp/BatchVideoAudioSelection.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QTimer>

#include <algorithm>
#include <cmath>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#endif
#include "../src/infrastructure/ytdlp/OfflinePlaylistPublish.h"

// ============================================================
// Media Downloader
// YtDlpDownloadEngine.cpp
//
// Version: 0.5.1
// Qt: 6.8.3
// C++: C++20
//
// 功能：
// - 异步运行 yt-dlp
// - 指定格式下载
// - 独立视频和音轨合并
// - 实时下载进度解析
// - 取消下载
// - 完成文件路径检测
// - 基础诊断日志脱敏
//
// 当前每个引擎实例只支持一个运行中的任务。
// ============================================================

namespace
{
    bool offlinePlaylistAttributionEnabled()
    {
#ifndef NDEBUG
        const auto* app = QCoreApplication::instance();
        return app && !app->property("r08OfflineDataDir").toString().isEmpty();
#else
        return false;
#endif
    }

    constexpr auto ProgressPrefix = "MD_PROGRESS:";
    constexpr auto OutputPrefix = "MD_OUTPUT:";
    constexpr auto FirefoxCandidatesPrefix = "MD_FIREFOX_CANDIDATES:";
    constexpr auto FirefoxSelectedPrefix = "MD_FIREFOX_SELECTED:";
    constexpr qsizetype FirefoxHandshakeLimit = 2 * 1024 * 1024;
    constexpr int FirefoxSelectionTimeoutMs = 30000;

    // Only emit fixed labels. Never expose raw extractor stderr or browser paths.
    QString firefoxErrorCategory(const QByteArray& line)
    {
        const auto text = line.toLower();
        if (text.contains("error: no such option") || text.contains("error: invalid option") ||
            text.contains("error: invalid output template")) return QStringLiteral("工具不支持本次选流参数");
        if (text.contains("eoferror") || (text.contains("stdin") && text.contains("error:")))
            return QStringLiteral("选流输入通道未能完成应答");
        if (text.contains("error:") && ((text.contains("firefox") && text.contains("cookie")) ||
            text.contains("could not find firefox") || (text.contains("could not copy") && text.contains("cookie"))))
            return QStringLiteral("Firefox 登录信息读取失败");
        if (text.contains("error:") && (text.contains("requested format is not available") ||
            text.contains("invalid format specification"))) return QStringLiteral("工具无法使用指定格式");
        if (text.contains("error:") && (text.contains("login") || text.contains("sign in") ||
            text.contains("http error 401") || text.contains("http error 403")))
            return QStringLiteral("站点登录或访问被拒绝");
        if (text.contains("error:") && (text.contains("timed out") || text.contains("unable to download") ||
            text.contains("connection") || text.contains("http error")))
            return QStringLiteral("站点请求或解析失败");
        return {};
    }

#ifndef NDEBUG
    bool firefoxDetailedDiagnosticsEnabled()
    {
        const auto args = QCoreApplication::arguments();
        return args.contains(QStringLiteral("--isolated-r08-profile")) &&
            args.contains(QStringLiteral("--r08-selection-diagnostics"));
    }

    // Return canonical tool wording, never the original line (which may include a URL or path).
    QString firefoxErrorDetail(const QByteArray& line)
    {
        const auto text = line.toLower();
        if (!text.contains("error:")) return {};
        if (text.contains("requested format is not available"))
            return QStringLiteral("Requested format is not available");
        if (text.contains("invalid format specification"))
            return QStringLiteral("Invalid format specification");
        return {};
    }
#endif

    // Project only the fields used by the policy or the single-item admission check.
    // Never serialize a format object wholesale (it contains media URLs/headers).
    constexpr auto FirefoxCandidatesTemplate =
        "pre_process:MD_FIREFOX_CANDIDATES:["
        "%(.{id,_type,live_status,is_live,playlist,playlist_id,playlist_index,playlist_count,extractor_key,extractor})j,"
        "%(additional_urls.0&1|0)s,%(entries.0&1|0)s,"
        "%(formats.:.{format_id,ext,resolution,format_note,protocol,language,vcodec,width,height,fps,vbr,"
        "acodec,abr,asr,audio_channels,tbr,dynamic_range,filesize,filesize_approx})j]";
    constexpr auto FirefoxSelectedTemplate = "video:MD_FIREFOX_SELECTED:%(format_id)j";

    bool isLiteralFirefoxFormatId(const QString& id)
    {
        static const QRegularExpression pattern(QStringLiteral(R"(\A[A-Za-z0-9_.:-]{1,128}\z)"));
        return pattern.match(id).hasMatch();
    }

    bool missingField(const QJsonValue& value)
    {
        return value.isUndefined() || value.isNull();
    }

    std::optional<VideoInfo> parseFirefoxCandidates(const QByteArray& payload)
    {
        const QJsonDocument document = QJsonDocument::fromJson(payload);
        if (!document.isArray()) return std::nullopt;
        const QJsonArray fields = document.array();
        if (fields.size() != 4 || !fields.at(0).isObject() ||
            fields.at(1).toInt(-1) != 0 || fields.at(2).toInt(-1) != 0 || !fields.at(3).isArray())
            return std::nullopt;

        const QJsonObject metadata = fields.at(0).toObject();
        const QJsonValue type = metadata.value(QStringLiteral("_type"));
        const QJsonValue live = metadata.value(QStringLiteral("is_live"));
        const QJsonValue liveStatus = metadata.value(QStringLiteral("live_status"));
        if ((!missingField(type) && type.toString() != QStringLiteral("video")) ||
            (!missingField(live) && (!live.isBool() || live.toBool())) ||
            (!missingField(liveStatus) && liveStatus.toString() != QStringLiteral("not_live") &&
                liveStatus.toString() != QStringLiteral("was_live")))
            return std::nullopt;
        for (const auto* key : {"playlist", "playlist_id", "playlist_index", "playlist_count"})
            if (!missingField(metadata.value(QLatin1StringView(key)))) return std::nullopt;

        VideoInfo info;
        info.id = metadata.value(QStringLiteral("id")).toString();
        if (info.id.isEmpty() || info.id.size() > 512) return std::nullopt;
        info.extractor = metadata.value(QStringLiteral("extractor")).toString().left(256);
        info.extractorKey = metadata.value(QStringLiteral("extractor_key")).toString().left(256);
        if (info.extractor.isEmpty()) info.extractor = info.extractorKey;
        const QJsonArray formats = fields.at(3).toArray();
        if (formats.isEmpty() || formats.size() > 4096) return std::nullopt;
        info.formats.reserve(formats.size());
        QSet<QString> ids;
        for (const QJsonValue& value : formats)
        {
            if (!value.isObject()) return std::nullopt;
            const QJsonObject object = value.toObject();
            const auto text = [&object](const char* key) {
                return object.value(QLatin1StringView(key)).toString().left(2048);
            };
            const auto number = [&object](const char* key) {
                const auto v = object.value(QLatin1StringView(key));
                const double n = v.isString() ? v.toString().toDouble() : v.toDouble();
                return std::isfinite(n) && n > 0 ? n : 0.0;
            };
            const auto integer = [&number](const char* key) {
                const auto n = number(key);
                return n <= 2147483647.0 ? static_cast<int>(n) : 0;
            };
            const auto size = [&number](const char* key) {
                const auto n = number(key);
                return n < 9223372036854775808.0 ? static_cast<qint64>(n) : 0;
            };
            VideoFormat f;
            f.formatId = text("format_id");
            // IDs must be unique before answering; the exact filter must never expand into
            // multiple matched formats or interpret a reserved alias such as best/all.
            if (f.formatId.isEmpty() || ids.contains(f.formatId)) return std::nullopt;
            ids.insert(f.formatId);
            f.extension = text("ext");
            f.resolution = text("resolution");
            f.formatNote = text("format_note");
            f.protocol = text("protocol");
            f.audioLanguage = text("language");
            f.videoCodec = text("vcodec");
            f.audioCodec = text("acodec");
            f.width = integer("width");
            f.height = integer("height");
            f.fps = number("fps");
            f.videoBitrate = number("vbr");
            f.audioBitrate = number("abr");
            f.audioSampleRate = integer("asr");
            f.audioChannels = integer("audio_channels");
            f.totalBitrate = number("tbr");
            f.dynamicRange = text("dynamic_range");
            f.fileSize = size("filesize");
            f.approximateFileSize = size("filesize_approx");
            f.hasVideo = !f.videoCodec.isEmpty() && f.videoCodec != QStringLiteral("none");
            f.hasAudio = !f.audioCodec.isEmpty() && f.audioCodec != QStringLiteral("none");
            info.formats.append(f);
        }
        return info;
    }

    // ========================================================
    // 安全日志
    //
    // 为避免意外泄漏带认证参数的媒体链接，
    // 日志中隐藏 URL 和常见凭证字段。
    // ========================================================

    QString sanitizeLog(QString message)
    {
        return LogSanitizer::sanitize(message);
    }

    // ========================================================
    // 进度数字解析
    //
    // yt-dlp 的未知字段可能输出 NA。
    // ========================================================

    double parseNumber(QString text, double fallback)
    {
        text = text.trimmed();
        text.remove('%');

        bool ok = false;
        const double value = text.toDouble(&ok);

        return ok && std::isfinite(value)
            ? value
            : fallback;
    }

    qint64 parseInteger(const QString& text, qint64 fallback)
    {
        bool ok = false;
        const qint64 value = text.trimmed().toLongLong(&ok);

        return ok ? value : fallback;
    }

    // ========================================================
    // Format ID 基础校验
    //
    // Format ID 最终会进入 yt-dlp 格式选择表达式。
    // 因此不允许由用户输入格式表达式控制字符。
    // ========================================================

    bool isSafeFormatId(const QString& id)
    {
        if (id.isEmpty())
            return true;

        static const QRegularExpression pattern(
            R"(^[A-Za-z0-9_.:-]+$)"
        );

        return pattern.match(id).hasMatch();
    }

    QString normalizedContainer(QString container)
    {
        container = container.trimmed().toLower();

        if (container == "mkv" ||
            container == "webm")
        {
            return container;
        }

        return "mp4";
    }

    // ========================================================
    // 从缓冲区取出完整行
    //
    // 同时支持 CR 和 LF 行尾。
    // ========================================================

    QStringList extractLines(QByteArray& buffer)
    {
        QStringList lines;

        while (true)
        {
            const int lf = buffer.indexOf('\n');
            const int cr = buffer.indexOf('\r');

            int end = -1;

            if (lf >= 0 && cr >= 0)
                end = std::min(lf, cr);
            else if (lf >= 0)
                end = lf;
            else
                end = cr;

            if (end < 0)
                break;

            const QByteArray line = buffer.left(end);

            int consume = end + 1;

            if (buffer.size() > consume)
            {
                const char first = buffer.at(end);
                const char next = buffer.at(consume);

                if ((first == '\r' && next == '\n') ||
                    (first == '\n' && next == '\r'))
                {
                    ++consume;
                }
            }

            buffer.remove(0, consume);

            lines.append(QString::fromUtf8(line));
        }

        return lines;
    }
}

// ============================================================
// 构造
// ============================================================

YtDlpDownloadEngine::YtDlpDownloadEngine(QObject* parent)
    : QObject(parent)
{
    locateExecutable();
    resetProgress();
}

#ifndef NDEBUG
YtDlpDownloadEngine::YtDlpDownloadEngine(OfflineFixtureExecutable fixture)
    : m_offlineFixturePath(std::move(fixture.path))
{
    locateExecutable();
    resetProgress();
}
#endif

// ============================================================
// 析构
// ============================================================

YtDlpDownloadEngine::~YtDlpDownloadEngine()
{
    // 先停止启动阶段可能仍在运行的 FFprobe 检测进程。
    stopFfprobeCheck(true);

    if (m_process)
    {
        if (m_process->state() != QProcess::NotRunning)
        {
            m_process->kill();
            m_process->waitForFinished(1500);
        }

        delete m_process;
        m_process = nullptr;
    }

    #ifdef Q_OS_WIN
        if (m_jobHandle)
        {
            CloseHandle(
                static_cast<HANDLE>(m_jobHandle)
            );

            m_jobHandle = nullptr;
        }
    #endif
}

// ============================================================
// 查询接口
// ============================================================

bool YtDlpDownloadEngine::isAvailable() const
{
    return m_available;
}

bool YtDlpDownloadEngine::isRunning() const
{
    return m_running;
}

DownloadState YtDlpDownloadEngine::state() const
{
    return m_state;
}

QString YtDlpDownloadEngine::executablePath() const
{
    return m_executablePath;
}

DownloadOptions YtDlpDownloadEngine::currentOptions() const
{
    return m_options;
}

// ============================================================
// 查找 yt-dlp.exe
//
// 优先查找程序目录下的工具，
// 再查找 PATH，
// 最后检查现有开发环境目录。
// ============================================================

void YtDlpDownloadEngine::locateExecutable()
{
    m_executablePath.clear();
    m_available = false;
#ifndef NDEBUG
    if (m_offlineFixturePath)
    {
        // Revalidate on each launch; never replace a missing test tool with real yt-dlp.
        const QFileInfo tool(*m_offlineFixturePath);
        if (tool.isAbsolute() && tool.fileName() == "r08_offline_expansion_fixture.exe" &&
            tool.isFile() && tool.isExecutable() && !tool.isSymLink())
        {
            m_executablePath = tool.absoluteFilePath();
            m_available = true;
        }
        return;
    }
    if (const auto* app = QCoreApplication::instance(); app && (app->property("r08RegularCandidatePublic").toBool()
#ifdef R08_HOME_EXPANSION_TEST_DRIVER
        || !app->property("r08NormalCandidateProgram").toString().isEmpty()
#endif
        ))
    {
#ifdef R08_HOME_EXPANSION_TEST_DRIVER
        const QFileInfo tool(QDir(QCoreApplication::applicationDirPath()).filePath("controlled-process/yt-dlp.exe"));
#else
        const QFileInfo tool(QDir(QCoreApplication::applicationDirPath()).filePath("yt-dlp.exe"));
#endif
        if (tool.isFile() && tool.isExecutable() && !tool.isSymLink() && tool.canonicalFilePath() == tool.absoluteFilePath())
        {
            m_executablePath = tool.absoluteFilePath();
            m_available = true;
        }
        return; // No PATH/development fallback in this split-tool trial.
    }
#endif

#ifdef Q_OS_WIN
    const QString executableName = "yt-dlp.exe";
#else
    const QString executableName = "yt-dlp";
#endif

    const QString localPath =
        QDir(QCoreApplication::applicationDirPath())
        .filePath(executableName);

    if (QFileInfo::exists(localPath))
    {
        m_executablePath = localPath;
    }
    else
    {
        m_executablePath =
            QStandardPaths::findExecutable(executableName);
    }

#ifdef Q_OS_WIN
    if (m_executablePath.isEmpty())
    {
        const QString developmentPath =
            QStringLiteral("C:/yt-dlp/yt-dlp.exe");

        if (QFileInfo::exists(developmentPath))
            m_executablePath = developmentPath;
    }
#endif

    m_available =
        !m_executablePath.isEmpty() &&
        QFileInfo::exists(m_executablePath);
}

// ============================================================
// 构造 yt-dlp 参数
//
// 所有参数使用 QStringList 传递给 QProcess，
// 不经过 cmd.exe 或 PowerShell。
// ============================================================

QStringList YtDlpDownloadEngine::buildArguments(
    const DownloadOptions& options) const
{
    QStringList args;

    // 明确指定 yt-dlp 的输出编码。
    // 避免 Windows 控制台编码导致中文文件名乱码。
    args << "--encoding" << "utf-8";

    YtDlpAdapter::appendConfigIsolation(args);

    // 默认只处理单个视频；开启后允许整个播放列表 / 频道。
    if (!options.allowPlaylist)
    {
        args << "--no-playlist";
    }
    else if (options.playlistLimit > 0)
    {
        args << "--playlist-items"
            << QString("1-%1").arg(options.playlistLimit);
    }

    args << "--no-simulate";
    args << "--abort-on-error";

    // 每次进度输出独占一行
    args << "--newline";
    args << "--progress";

    // 进度输出模板：
    // 百分比 | 已下载字节 | 总字节 |
    // 估计总字节 | 下载速度 | ETA
    args << "--progress-template";
    args << QStringLiteral(
        "download:MD_PROGRESS:"
        "%(progress._percent_str)s|"
        "%(progress.downloaded_bytes)s|"
        "%(progress.total_bytes)s|"
        "%(progress.total_bytes_estimate)s|"
        "%(progress.speed)s|"
        "%(progress.eta)s|"
        "%(info.vcodec)s|"
        "%(info.acodec)s|"
        "%(info.format_id)s|"
        "%(info.width)s|%(info.height)s|%(info.fps)s|"
        "%(info.vbr)s|%(info.abr)s|%(info.tbr)s|%(info.quality)s|"
        "%(info.extractor_key)j|%(info.format)j|%(info.format_note)j"
    );

    // ========================================================
    // 后处理进度模板
    //
    // 用于识别 FFmpeg 合并等后处理操作。
    // started  = 开始
    // finished = 结束
    // ========================================================

    args << "--progress-template";
    args << QStringLiteral(
        "postprocess:MD_POSTPROCESS:"
        "%(progress.status)s|"
        "%(progress.postprocessor)s"
    );

    args << "--print" << YtDlpAdapter::videoTitlePrintTemplate(options.allowPlaylist, offlinePlaylistAttributionEnabled());

    // 后处理和移动完成后打印最终路径
    args << "--print";
    args << QStringLiteral(
        "after_move:MD_OUTPUT:%(filepath)s"
    );
    if (m_publicPlaylistDownload)
        args.last() = m_publicBatchHeight ? QStringLiteral("after_move:MD_LIST_FILE:%(.{id,playlist_index,filepath})j") :
            QStringLiteral("after_move:MD_LIST_FILE:%(.{playlist_index,filepath})j");
    if (options.observeArchive && !options.allowPlaylist && !m_offlinePlaylistSession)
        args << "--print" << QLatin1StringView(YtDlpAdapter::ArchivePrint);

    // --print 会启用安静模式，
    // 明确要求继续下载并显示进度。
    args << "--no-simulate";
    args << "--progress";

    // 保存路径
    args << "-P" << options.outputDirectory;

    // 文件名保留原始扩展名模板，
    // 方便 yt-dlp / FFmpeg 正确后处理。
    args << "-o";
    args << (m_publicPlaylistDownload && !m_publicBatchHeight ? QStringLiteral("项-%(playlist_index)d.%(ext)s") :
        QString::fromLatin1(YtDlpAdapter::PlaylistTitleTemplate));

    if (options.overwriteExisting)
        args << "--force-overwrites";
    else
        args << "--no-overwrites";

    if (options.restrictFilenames)
        args << "--restrict-filenames";

    if (options.keepIntermediateFiles)
        args << "--keep-video";

    // ========================================================
    // 字幕
    //
    // 只有当用户勾选字幕时才写入相关参数，
    // 保持默认下载行为完全不变。
    // ========================================================

    const QString subtitleLanguages =
        options.subtitleLanguages.trimmed();

    if (options.writeSubtitles)
        args << "--write-subs";

    if (options.writeAutoSubtitles)
        args << "--write-auto-subs";

    if ((options.writeSubtitles || options.writeAutoSubtitles) &&
        !subtitleLanguages.isEmpty())
    {
        args << "--sub-langs" << subtitleLanguages;
    }

    // 弹幕 / 直播聊天会被 yt-dlp 当作字幕轨，
    // 需要排掉时通过兼容选项关闭。
    if (options.excludeLiveChat)
    {
        args << "--compat-options" << "no-live-chat";
    }

    // ========================================================
    // 后处理：封面与元数据
    //
    // 嵌入封面时统一转成 jpg，避免 webp/png 在 mp4 中失败。
    // ========================================================

    if (options.embedThumbnail)
    {
        args << "--embed-thumbnail";
        args << "--convert-thumbnails" << "jpg";
    }

    if (options.embedMetadata)
    {
        args << "--embed-metadata";
    }

    // ========================================================
    // 身份验证（Cookie）
    //
    // cookies.txt 优先；只有文件有效时才使用浏览器读取，
    // 避免把不存在的路径传给 yt-dlp。
    // ========================================================

    const QString cookieFile = options.cookieFile.trimmed();

    const QString cookieBrowser =
        options.cookieBrowser.trimmed().toLower();

    if (!cookieFile.isEmpty() &&
        (options.requireCookieFile || QFileInfo::exists(cookieFile)))
    {
        args << "--cookies" << cookieFile;
    }
    else if (!cookieBrowser.isEmpty())
    {
        args << "--cookies-from-browser" << cookieBrowser;
    }

    const QString formatId =
        options.formatId.trimmed();

    const QString audioFormatId =
        options.audioFormatId.trimmed();

    const QString container =
        normalizedContainer(options.container);

    // ========================================================
    // Format ID 选择
    //
    // 批量下载时 GUI 会直接给出完整表达式（各视频的 Format ID
    // 不同，无法复用同一个 ID），此时跳过下面的组合逻辑。
    // ========================================================

    QString selector;

    const QString explicitExpression =
        options.formatExpression.trimmed();

    if (m_offlinePlaylistSession)
    {
        args << "--ignore-config" << "--no-plugin-dirs" << "--no-cache-dir" << "--color" << "never";
        args << "--print" << QString(FirefoxCandidatesTemplate).replace("MD_FIREFOX_CANDIDATES:", "MD_LIST_CANDIDATES:");
        args << "--print" << "video:MD_LIST_SELECTED:%(.{id,playlist_id,playlist_index,format_id})j";
        args.removeAll(QStringLiteral("--no-simulate"));
        args << (m_publicPlaylistDownload ? "--no-simulate" : "--simulate") << "-f" << "-";
        if (m_publicPlaylistPreview || m_publicPlaylistDownload)
            args << "--no-check-formats" << "--no-write-playlist-metafiles" << "--socket-timeout" << "10"
                 << "--use-extractors" << "default,-generic";
    }
    else if (m_unifiedFirefoxMaxHeight.has_value())
    {
        args << "--no-plugin-dirs" << "--no-cache-dir" << "--color" << "never"
             << "--no-write-playlist-metafiles";
        args << "--print" << QString::fromLatin1(FirefoxCandidatesTemplate);
        args << "--print" << QString::fromLatin1(FirefoxSelectedTemplate);
        args << "--no-simulate" << "-f" << "-";
        if (options.mode == DownloadMode::VideoAndAudio) args << "--merge-output-format" << container;
        if (options.mode == DownloadMode::AudioOnly) args << "--extract-audio" << "--audio-format" << "best";
    }
    else if (!explicitExpression.isEmpty())
    {
        selector = explicitExpression;
        args.append(AutomaticFormatSort::arguments(true, options.mode == DownloadMode::AudioOnly));

        args << "-f" << selector;

        if (options.mode == DownloadMode::AudioOnly)
        {
            args << "--extract-audio";
            args << "--audio-format" << "best";
        }
        else if (options.mode == DownloadMode::VideoAndAudio &&
            options.mergeAudioVideo)
        {
            args << "--merge-output-format" << container;
        }
    }
    else if (options.mode == DownloadMode::AudioOnly)
    {
        if (!audioFormatId.isEmpty())
            selector = audioFormatId;
        else if (!formatId.isEmpty())
            selector = formatId;
        else
            selector = "bestaudio/best";

        args << "-f" << selector;

        // 当来源是完整音视频时提取音频。
        // 保持原始音频格式，不强制转换 MP3。
        args << "--extract-audio";
        args << "--audio-format" << "best";
    }
    else if (options.mode == DownloadMode::VideoOnly)
    {
        selector = formatId.isEmpty()
            ? "bestvideo/best"
            : formatId;

        args << "-f" << selector;

        // 注意：
        // 如果指定格式本身有音轨，当前版本
        // 不会额外剥离该音轨。
    }
    else
    {
        // ====================================================
        // 视频和音频
        //
        // A. 未指定格式：
        //    yt-dlp 自动选择可用视频和音轨。
        //
        // B. 明确指定独立音轨：
        //    指定视频 + 指定音轨。
        //
        // C. 只指定视频 Format ID：
        //    先尝试该格式是否已经包含音频；
        //    若没有音频，再搭配最佳独立音轨。
        // ====================================================

        // The consented unknown-codec path must not reject the selected ID
        // merely because acodec is absent, nor assume bestaudio exists.
        selector = VideoAudioSelector::build(
            formatId, audioFormatId, options.mergeAudioVideo,
            options.streamEvidence);

        args << "-f" << selector;

        if (options.mergeAudioVideo)
        {
            args << "--merge-output-format"
                << container;
        }
    }

    // URL 必须放在 -- 后面，
    // 防止被当作命令行选项。
#ifndef NDEBUG
    if (m_offlinePlaylistSession && !m_publicPlaylistPreview && QCoreApplication::instance()->property("r08StandalonePlaylistProbe").toBool())
    {
        if (QCoreApplication::instance()->property("r08StandaloneLocalTransfer").toBool())
        {
            args.removeAll(QStringLiteral("--simulate"));
            args << "--no-simulate" << "--enable-file-urls";
        }
        args << "--proxy" << "http://127.0.0.1:1" << "--no-check-formats" << "--no-clean-info-json"
             << "--no-write-playlist-metafiles" << "--load-info-json"
             << QDir(options.outputDirectory).filePath(m_publicPlaylistDownload ? "../synthetic-playlist.json" : "synthetic-playlist.json");
        return args;
    }
#endif
    args << "--";
    args << options.url;

    return args;
}

// ============================================================
// 启动下载
// ============================================================

void YtDlpDownloadEngine::startDownload(
    const DownloadOptions& options, std::optional<int> unifiedFirefoxMaxHeight)
{
    if (m_running)
    {
        emit downloadFailed(
            "当前下载引擎已有任务正在运行。"
        );

        return;
    }

    m_diagnosticTimer.start();
    m_firstProgressLogged = false;
    m_reportedFormatIds.clear();
    m_reportedOutputPaths.clear();
    m_outputPathReportsTruncated = false;
    m_archiveObservation = {};

    // 上次完成的进程如有残留，先清理。
    cleanupProcess();

    locateExecutable();

    if (!m_available)
    {
        updateState(DownloadState::Failed);

        emit downloadFailed(
            "找不到 yt-dlp.exe，请检查程序目录或 PATH。"
        );

        return;
    }

    const QString url = options.url.trimmed();

    if (url.isEmpty())
    {
        updateState(DownloadState::Failed);

        emit downloadFailed("视频链接不能为空。");
        return;
    }

    m_offlinePlaylistSession.reset();
#if defined(Q_OS_WIN) && !defined(NDEBUG)
    m_offlinePublish.reset();
    m_offlinePublishRejected = false;
    m_publishSelectedExtension.clear();
#endif
    const bool listMarker = options.formatExpression == QLatin1StringView(YtDlpAdapter::OfflinePlaylistMarker);
    const bool publicPreview = options.formatExpression == QLatin1StringView(YtDlpAdapter::PublicPlaylistPreviewMarker);
    const bool batchTransfer = options.formatExpression == QLatin1StringView(YtDlpAdapter::OfflineBatchTransferMarker);
    const bool publicBatchTransfer = options.formatExpression.startsWith(QLatin1StringView(YtDlpAdapter::PublicBatchTransferMarker));
    const int publicBatchHeight = publicBatchTransfer ? YtDlpAdapter::publicBatchHeight(options.formatExpression) : -1;
    const bool publicDownload = batchTransfer || publicBatchTransfer ||
        options.formatExpression == QLatin1StringView(YtDlpAdapter::PublicPlaylistDownloadMarker);
    m_publicPlaylistPreview = false;
    m_publicPlaylistDownload = false;
    m_publicPlaylistFiles.clear();
    m_publicBatchHeight.reset();
    m_publicBatchSharedOutput = false;
    m_publicBatchAdmittedPath.clear();
    m_publicBatchExistingNames.clear();
    m_publicBatchProducedIds.clear();
    m_publicBatchSkipped = 0;
    m_publicBatchConfirmedVideoId.clear();
    m_publicBatchSelectionFailure.clear();
    bool publicModeEnabled = false;
#ifndef NDEBUG
    publicModeEnabled = QCoreApplication::instance()->property(
        publicDownload ? "r08PublicPlaylistDownload" : "r08PublicPlaylistPreview").toBool();
#endif
    const auto batchRoot = QCoreApplication::instance()->property("r08OfflineBatchTransferRoot").toString();
    if (batchTransfer)
    {
#ifndef NDEBUG
        const QDir output(options.outputDirectory);
        publicModeEnabled = !batchRoot.isEmpty() && offlinePlaylistAttributionEnabled() &&
            QFileInfo(output.absoluteFilePath("..")).canonicalFilePath() == batchRoot &&
            QFileInfo(QDir(batchRoot).filePath("controlled-test.permission")).isFile();
#endif
    }
    if (publicBatchTransfer)
    {
#ifndef NDEBUG
        const auto* app = QCoreApplication::instance();
        const auto root = app->property("r08PublicBatchRoot").toString();
        m_publicBatchSharedOutput = app->property("r08PublicBatchShared").toBool();
        publicModeEnabled = publicBatchHeight >= 0 && !options.restrictFilenames && YtDlpAdapter::isPublicBatchOutput(
            root, options.outputDirectory, m_publicBatchSharedOutput);
        if (publicModeEnabled && m_publicBatchSharedOutput)
        {
            QStringList names;
            publicModeEnabled = YtDlpAdapter::scanPlaylistOutput(options.outputDirectory, root, &names);
            if (publicModeEnabled) m_publicBatchAdmittedPath = root;
            for (const auto& name : names) m_publicBatchExistingNames.insert(name);
        }
#endif
    }
    if ((publicPreview || publicDownload) && (!publicModeEnabled ||
        !(batchTransfer ? YtDlpAdapter::isOfflineBatchTransferUrl(url) : YtDlpAdapter::isPublicPlaylistPreviewUrl(url)) ||
        (publicDownload && (options.overwriteExisting ||
             (!m_publicBatchSharedOutput && !YtDlpAdapter::isEmptyPlaylistTestDirectory(options.outputDirectory)))) ||
        !options.allowPlaylist || (publicBatchTransfer ? options.playlistLimit < 0 : options.playlistLimit != 2) ||
        options.mode != DownloadMode::VideoOnly ||
        options.requireCookieFile || !options.cookieBrowser.isEmpty() || !options.cookieFile.isEmpty() ||
        !options.formatId.isEmpty() || !options.audioFormatId.isEmpty() || options.embedMetadata || options.embedThumbnail ||
        options.writeSubtitles || options.writeAutoSubtitles || options.keepIntermediateFiles || unifiedFirefoxMaxHeight ||
        m_executablePath != QDir(QCoreApplication::applicationDirPath()).filePath("yt-dlp.exe")))
    {
        updateState(DownloadState::Failed);
        emit downloadFailed(publicBatchTransfer
            ? QStringLiteral("公开列表测试未启动：独立目录、匿名参数或同目录工具不符合要求。")
            : QStringLiteral("列表模拟未启动：测试入口、匿名参数或同目录工具不符合要求。"));
        return;
    }
    m_publicPlaylistPreview = publicPreview;
    m_publicPlaylistDownload = publicDownload;
    if (publicBatchTransfer) m_publicBatchHeight = publicBatchHeight;
    if (listMarker && (!offlinePlaylistAttributionEnabled() || !YtDlpAdapter::isOfflineInteractivePlaylistUrl(url) ||
        !options.allowPlaylist || options.playlistLimit != 2 || options.mode != DownloadMode::VideoOnly ||
        options.requireCookieFile || !options.cookieBrowser.isEmpty() || !options.cookieFile.isEmpty() ||
        !options.formatId.isEmpty() || !options.audioFormatId.isEmpty() || options.embedMetadata || options.embedThumbnail ||
        unifiedFirefoxMaxHeight ||
        m_executablePath != QDir(QCoreApplication::applicationDirPath()).filePath("yt-dlp.exe") ||
        !QFileInfo(QDir(options.outputDirectory).filePath("controlled-test.permission")).isFile()))
    {
        updateState(DownloadState::Failed);
        emit downloadFailed(QStringLiteral("离线列表选流仅允许受控样例及本地模拟工具。"));
        return;
    }
    const bool firefoxMarker = options.formatExpression.trimmed() == QStringLiteral("-");
    if (firefoxMarker != unifiedFirefoxMaxHeight.has_value() || (unifiedFirefoxMaxHeight &&
        (*unifiedFirefoxMaxHeight < 0 || (options.mode != DownloadMode::VideoAndAudio &&
            options.mode != DownloadMode::VideoOnly && options.mode != DownloadMode::AudioOnly) ||
        options.allowPlaylist || options.requireCookieFile || !options.cookieFile.isEmpty() ||
        !options.formatId.isEmpty() || !options.audioFormatId.isEmpty() ||
        options.streamEvidence != VideoAudioSelector::StreamEvidence::Unspecified ||
        options.cookieBrowser.trimmed().compare(QStringLiteral("firefox"), Qt::CaseInsensitive) != 0 ||
        !YtDlpAdapter::validBatchVideoAudioUrl(url, true))))
    {
        updateState(DownloadState::Failed);
        emit downloadFailed(QStringLiteral("Firefox 统一选流只支持已授权的 HTTPS 单视频音视频自动项。"));
        return;
    }
    m_unifiedFirefoxMaxHeight = unifiedFirefoxMaxHeight;
    m_firefoxExpectedSelection.clear();
    m_firefoxSelectionFailure.clear();
    m_firefoxSelectionConfirmed = false;
    m_firefoxCanMerge = false;
    m_firefoxCandidatesReceived = false;
    m_firefoxDiagnosticCategory.clear();
#ifndef NDEBUG
    m_firefoxToolErrorDetail.clear();
    m_firefoxCandidateCount = 0;
#endif
    m_firefoxDiagnosticTail.clear();
    m_firefoxHandshakeOutputBytes = 0;

    const QString directory =
        options.outputDirectory.trimmed();

    if (directory.isEmpty())
    {
        updateState(DownloadState::Failed);

        emit downloadFailed("请先选择下载目录。");
        return;
    }

    if (!isSafeFormatId(options.formatId.trimmed()) ||
        !isSafeFormatId(options.audioFormatId.trimmed()))
    {
        updateState(DownloadState::Failed);

        emit downloadFailed(
            "Format ID 含有不支持的字符，"
            "请重新解析并选择格式。"
        );

        return;
    }

    if (!QDir().mkpath(directory))
    {
        updateState(DownloadState::Failed);

        emit downloadFailed(
            "无法创建下载目录，请检查目录权限。"
        );

        return;
    }

    if (!QFileInfo(directory).isWritable())
    {
        updateState(DownloadState::Failed);

        emit downloadFailed(
            "下载目录不可写，请更换保存位置。"
        );

        return;
    }

    // 保存检测到的 FFmpeg 路径，供后续下载参数使用。
    QString ffmpeg;

    // 检查显式要求合并、提取音频或后处理嵌入的情况是否有 FFmpeg。
    const bool requiresFfmpeg = (options.mode == DownloadMode::VideoAndAudio &&
        options.mergeAudioVideo && !unifiedFirefoxMaxHeight) ||
        options.mode == DownloadMode::AudioOnly || options.embedThumbnail || options.embedMetadata;
    if (requiresFfmpeg || (unifiedFirefoxMaxHeight && options.mode == DownloadMode::VideoAndAudio && options.mergeAudioVideo))
    {

        #ifdef Q_OS_WIN
            // 优先检测程序目录中的 FFmpeg。
            const QString local =
                QDir(QCoreApplication::applicationDirPath())
                .filePath("ffmpeg.exe");

            // 检查程序目录中的 FFmpeg 是否为可执行文件。
            const QFileInfo ffmpegInfo(local);

            if (ffmpegInfo.isFile() &&
                ffmpegInfo.isExecutable())
            {
                ffmpeg = local;
            }
        #endif

        // 程序目录中没有 FFmpeg 时，再搜索系统 PATH。
        if (ffmpeg.isEmpty())
        {
            ffmpeg =
                QStandardPaths::findExecutable("ffmpeg");
        }

        if (ffmpeg.isEmpty() && requiresFfmpeg)
        {
            updateState(DownloadState::Failed);

            QString reason;

            if (options.mode == DownloadMode::AudioOnly)
            {
                reason = QStringLiteral(
                    "仅音频模式需要 FFmpeg 提取音频"
                );
            }
            else if (options.embedThumbnail ||
                options.embedMetadata)
            {
                reason = QStringLiteral(
                    "嵌入封面或写入元数据需要 FFmpeg"
                );
            }
            else
            {
                reason = QStringLiteral(
                    "音视频分离格式需要 FFmpeg 合并"
                );
            }

            emit downloadFailed(
                "未检测到 FFmpeg。" + reason +
                "，请检查程序目录或系统 PATH。"
            );

            return;
        }
    }

    m_firefoxCanMerge = !ffmpeg.isEmpty();

    // ========================================================
    // 检查 FFmpeg 同目录下是否存在 FFprobe
    //
    // 这里只进行检测，不改变 FFmpeg 参数或阻止下载。
    // ========================================================

    if (!ffmpeg.isEmpty())
    {
        const QString ffprobePath =
            QFileInfo(ffmpeg).dir().filePath("ffprobe.exe");

        const QFileInfo ffprobeInfo(ffprobePath);

        if (ffprobeInfo.isFile() &&
            ffprobeInfo.isExecutable())
        {
            emit diagnosticMessage(
                "检测到 FFprobe 文件：" + ffprobePath
            );

            // 上一次检测进程如果仍未结束，先清理，避免重复检测。
            stopFfprobeCheck();

            // 异步验证 FFprobe 能否正常启动。
            QProcess* probeCheck = new QProcess(this);

            m_ffprobeCheck = probeCheck;

            connect(
                probeCheck,
                &QProcess::finished,
                this,
                [this, probeCheck](
                    int exitCode,
                    QProcess::ExitStatus exitStatus)
                {
                    // 超时情况已单独报告，不再重复输出普通失败信息。
                    if (probeCheck->property("ffprobeTimedOut").toBool())
                    {
                        releaseFfprobeCheck();
                        return;
                    }
                    const QString versionLine =
                        QString::fromUtf8(
                            probeCheck->readAllStandardOutput()
                        ).section('\n', 0, 0).trimmed();

                    if (exitStatus == QProcess::NormalExit &&
                        exitCode == 0 &&
                        versionLine.startsWith("ffprobe version"))
                    {
                        emit diagnosticMessage(
                            "FFprobe 运行检测通过：" + versionLine
                        );
                    }
                    else
                    {
                        emit diagnosticMessage(
                            "FFprobe 运行检测失败，"
                            "部分后处理功能可能受到影响。"
                        );
                    }

                    releaseFfprobeCheck();
                }
            );

            connect(
                probeCheck,
                &QProcess::errorOccurred,
                this,
                [this, probeCheck](QProcess::ProcessError error)
                {
                    if (error == QProcess::FailedToStart)
                    {
                        emit diagnosticMessage(
                            "FFprobe 无法启动，请检查程序文件。"
                        );

                        releaseFfprobeCheck();
                    }
                }
            );

            probeCheck->start(
                ffprobePath,
                QStringList{ "-version" }
            );

            // FFprobe 运行检测最多等待 5 秒。
            // 使用 probeCheck 作为回调上下文，避免进程对象销毁后访问无效指针。
            QTimer::singleShot(
                5000,
                probeCheck,
                [this, probeCheck]()
                {
                    if (probeCheck->state() == QProcess::NotRunning)
                    {
                        return;
                    }

                    probeCheck->setProperty("ffprobeTimedOut", true);

                    emit diagnosticMessage(
                        "FFprobe 运行检测超时（5 秒），"
                        "已请求强制终止检测进程。"
                    );

                    probeCheck->kill();

                    // 兜底：极少数情况下 kill() 之后收不到 finished，
                    // 延时释放检测进程对象，避免对象长期残留。
                    QTimer::singleShot(
                        2000,
                        probeCheck,
                        [probeCheck]()
                        {
                            if (probeCheck->state() ==
                                QProcess::NotRunning)
                            {
                                probeCheck->deleteLater();
                            }
                        }
                    );
                }
            );
        }
        else
        {
            emit diagnosticMessage(
                "FFmpeg 所在目录未找到可执行的 ffprobe.exe。"
                "部分后处理功能可能受到影响。"
            );
        }
    }

    if (options.requireCookieFile && (options.cookieFile.trimmed().isEmpty() ||
        !QFileInfo(options.cookieFile).isFile() || !options.cookieBrowser.isEmpty()))
    {
        updateState(DownloadState::Failed);
        emit downloadFailed(QStringLiteral("本项解析使用的临时 Cookie 不可用；未启动下载。"));
        return;
    }

#if defined(Q_OS_WIN) && !defined(NDEBUG)
    const auto* publishApp = QCoreApplication::instance();
    const bool homePublish = publicBatchTransfer && !m_publicBatchSharedOutput &&
        publishApp->property("r08HomeTrialPublish").toBool();
    if (homePublish || (batchTransfer && publishApp->property("r08OfflinePublish").toBool()))
    {
        const auto root = homePublish ? publishApp->property("r08PublicBatchRoot").toString() : batchRoot;
        using Publish = YtDlpAdapter::OfflinePlaylistPublish;
        const bool regularTrial = homePublish && publishApp->property("r08RegularHomePublish").toBool();
        const auto existing = homePublish ? publishApp->property(regularTrial ? "r08RegularPublishDestination" : "r08ExistingDestination")
            .value<Publish::ExistingDestinationLease>() : Publish::ExistingDestinationLease{};
        if (regularTrial && (!existing || existing->parentPath() != root || !existing->valid()))
        {
            updateState(DownloadState::Failed);
            emit downloadFailed(QStringLiteral("本批保存目录身份已变化；未启动下载。"));
            return;
        }
        auto publish = std::make_unique<Publish>(root, QDir(directory).absolutePath(),
            existing ? existing->targetPath() : QDir(root).filePath("final"), existing);
        if (!publish->valid())
        {
            updateState(DownloadState::Failed);
            emit downloadFailed(QStringLiteral("试用保存目录无效或身份已变化；未启动下载。"));
            return;
        }
        m_offlinePublish = std::move(publish);
    }
#endif
    m_options = options;
    m_options.url = url;
    m_options.outputDirectory =
        YtDlpAdapter::absoluteDownloadDirectory(options.outputDirectory);

    resetProgress();
    if (listMarker || publicPreview || publicDownload)
    {
        m_offlinePlaylistAttempt = QUuid::createUuid();
        m_offlinePlaylistSession.emplace(m_offlinePlaylistAttempt, publicBatchTransfer);
    }
    if (offlinePlaylistAttributionEnabled())
        m_offlinePlaylistAttribution.beginAttempt(QUuid::createUuid());

    m_cancelRequested = false;
    m_running = true;
    m_outputFile.clear();

    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();

    m_process = new QProcess(this);

    m_process->setProcessEnvironment(YtDlpAdapter::childEnvironment());

    m_process->setProgram(m_executablePath);

    QStringList arguments = buildArguments(m_options);

    // 明确告诉 yt-dlp 使用检测到的 FFmpeg。
    if (!ffmpeg.isEmpty())
    {
        const int separatorIndex =
            arguments.lastIndexOf("--");

        if (separatorIndex >= 0)
        {
            arguments.insert(
                separatorIndex,
                "--ffmpeg-location"
            );

            arguments.insert(
                separatorIndex + 1,
                ffmpeg
            );
        }
    }

    m_process->setArguments(arguments);
    emit diagnosticMessage("[命令/下载] " + LogSanitizer::commandPreview(arguments));
    emit diagnosticMessage("命令按实际参数生成；参数值和链接已隐藏，仅供查看，不可直接执行。");

    // V0.6.0：临时诊断 FFmpeg 路径传递情况
    emit diagnosticMessage(
        QString("FFmpeg 诊断：合并选项=%1，检测路径=%2，已传递位置参数=%3")
        .arg(m_options.mergeAudioVideo ? "true" : "false")
        .arg(ffmpeg.isEmpty() ? "(空)" : ffmpeg)
        .arg(arguments.contains("--ffmpeg-location") ? "是" : "否")
    );

    m_process->setProcessChannelMode(
        QProcess::SeparateChannels
    );

    connect(
        m_process,
        &QProcess::started,
        this,
        &YtDlpDownloadEngine::handleProcessStarted
    );

    connect(
        m_process,
        &QProcess::readyReadStandardOutput,
        this,
        &YtDlpDownloadEngine::handleStandardOutput
    );

    connect(
        m_process,
        &QProcess::readyReadStandardError,
        this,
        &YtDlpDownloadEngine::handleStandardError
    );

    connect(
        m_process,
        QOverload<int, QProcess::ExitStatus>::of(
            &QProcess::finished
        ),
        this,
        &YtDlpDownloadEngine::handleProcessFinished
    );

    connect(
        m_process,
        &QProcess::errorOccurred,
        this,
        &YtDlpDownloadEngine::handleProcessError
    );

    updateState(DownloadState::Preparing);

    m_progress.statusText = "正在启动下载引擎";
    emitProgress();

    emit logMessage("下载任务准备启动。");

    // 不调用 waitForStarted：
    // 界面线程不会在这里阻塞。
    if (unifiedFirefoxMaxHeight)
    {
        QTimer::singleShot(FirefoxSelectionTimeoutMs, m_process, [this, process = m_process] {
            if (m_process == process && m_running && !m_firefoxSelectionConfirmed)
                failFirefoxSelection(QStringLiteral("Firefox 统一选流等待超时。"));
        });
    }
    if (m_offlinePlaylistSession)
    {
        QTimer::singleShot(m_publicPlaylistDownload ? 600000 : 20000, m_process, [this, process = m_process] {
            if (m_process == process && m_running && !m_cancelRequested && !m_decisionStopRequested)
                failOfflinePlaylist();
        });
    }
    m_process->start();
}

// ============================================================
// 下载进程已启动
// ============================================================

void YtDlpDownloadEngine::handleProcessStarted()
{
    if (!m_running)
        return;

#ifdef Q_OS_WIN

    // 创建当前下载任务的 Windows Job Object
    HANDLE job = CreateJobObjectW(nullptr, nullptr);

    // 设置 Job Object 关闭时自动终止关联进程
    if (job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};

        limits.BasicLimitInformation.LimitFlags =
            JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

        if (!SetInformationJobObject(
            job,
            JobObjectExtendedLimitInformation,
            &limits,
            sizeof(limits)))
        {
            const DWORD error = GetLastError();

            emit diagnosticMessage(
                QString("设置 Job Object 安全策略失败，错误码：%1")
                .arg(error)
            );

            CloseHandle(job);
            job = nullptr;
        }
    }

    // 原有进程关联逻辑从这里继续
    if (job)
    {
        const DWORD processId =
            static_cast<DWORD>(m_process->processId());

        HANDLE processHandle = OpenProcess(
            PROCESS_SET_QUOTA | PROCESS_TERMINATE,
            FALSE,
            processId
        );

        if (processHandle)
        {
            if (AssignProcessToJobObject(
                job, processHandle))
            {
                m_jobHandle = job;

                emit diagnosticMessage(
                    "yt-dlp 已加入 Windows Job Object。"
                );
            }
            else
            {
                const DWORD error = GetLastError();

                emit diagnosticMessage(
                    QString("进程关联 Job Object 失败，错误码：%1")
                    .arg(error)
                );

                CloseHandle(job);
            }

            CloseHandle(processHandle);
        }
        else
        {
            const DWORD error = GetLastError();

            emit diagnosticMessage(
                QString("无法打开下载进程，错误码：%1")
                .arg(error)
            );

            CloseHandle(job);
        }
    }
    else
    {
        emit diagnosticMessage(
            "Windows Job Object 不可用，"
            "当前任务无法保证子进程统一终止。"
        );
    }

#endif

    if (m_unifiedFirefoxMaxHeight)
    {
#ifdef Q_OS_WIN
        if (!m_jobHandle)
        {
            failFirefoxSelection(QStringLiteral("无法安全管理 Firefox 选流进程；未发送下载选择。"));
            return;
        }
#endif
        m_progress.statusText = QStringLiteral("正在使用 Firefox 登录态获取候选格式…");
        emitProgress();
        emit logMessage(QStringLiteral("Firefox 统一选流：本项在同一次 yt-dlp 调用中解析并下载。"));
    }
    else
    {
        updateState(DownloadState::Downloading);
        m_progress.statusText = "正在连接媒体服务器";
        emitProgress();
        emit downloadStarted();
    }

    emit logMessage("yt-dlp 下载进程已启动。");
    emit diagnosticMessage(QString("诊断计时：引擎调用至进程启动回调=%1毫秒（不含界面检查/Cookie准备）。")
        .arg(m_diagnosticTimer.elapsed()));
}

// ============================================================
// 读取标准输出
// ============================================================

void YtDlpDownloadEngine::handleStandardOutput()
{
    if (!m_process)
        return;

    if (m_offlinePlaylistSession)
    {
        const auto chunk = m_process->readAllStandardOutput();
        if (m_cancelRequested || m_decisionStopRequested) return;
        if (chunk.size() > FirefoxHandshakeLimit || m_stdoutBuffer.size() > FirefoxHandshakeLimit - chunk.size())
        {
            m_stdoutBuffer.clear();
            failOfflinePlaylist();
            return;
        }
        m_stdoutBuffer += chunk;
        auto eol = m_stdoutBuffer.indexOf('\n');
        while (eol >= 0 && m_offlinePlaylistSession->state() != YtDlpAdapter::PlaylistSelectionSession::State::Failed)
        {
            const auto line = m_stdoutBuffer.left(eol).trimmed();
            m_stdoutBuffer.remove(0, eol + 1);
            handleOfflinePlaylistLine(line);
            eol = m_stdoutBuffer.indexOf('\n');
        }
        return;
    }
    if (m_unifiedFirefoxMaxHeight)
    {
        const QByteArray chunk = m_process->readAllStandardOutput();
        if (m_cancelRequested || m_decisionStopRequested || !m_firefoxSelectionFailure.isEmpty()) return;
        if (chunk.size() > FirefoxHandshakeLimit || m_stdoutBuffer.size() > FirefoxHandshakeLimit - chunk.size() ||
            (!m_firefoxSelectionConfirmed && chunk.size() > FirefoxHandshakeLimit - m_firefoxHandshakeOutputBytes))
        {
            m_stdoutBuffer.clear();
            failFirefoxSelection(QStringLiteral("Firefox 选流输出超过限制。"));
            return;
        }
        if (!m_firefoxSelectionConfirmed) m_firefoxHandshakeOutputBytes += chunk.size();
        m_stdoutBuffer += chunk;
        qsizetype consumed = 0;
        while (true)
        {
            const auto eol = m_stdoutBuffer.indexOf('\n', consumed);
            if (eol < 0) break;
            const auto line = m_stdoutBuffer.mid(consumed, eol - consumed);
            consumed = eol + 1;
            handleFirefoxSelectionOutput(line.endsWith('\r') ? line.chopped(1) : line);
            if (m_cancelRequested || m_decisionStopRequested || !m_firefoxSelectionFailure.isEmpty()) break;
        }
        m_stdoutBuffer.remove(0, consumed);
        return;
    }

    m_stdoutBuffer.append(
        m_process->readAllStandardOutput()
    );

    const QStringList lines =
        extractLines(m_stdoutBuffer);

    for (const QString& line : lines)
        processOutputLine(line, true);
}

void YtDlpDownloadEngine::failOfflinePlaylist()
{
    m_offlinePlaylistSession->transportFailed(m_offlinePlaylistAttempt);
    if (!m_process || m_process->state() == QProcess::NotRunning) return;
    m_process->closeWriteChannel();
#ifdef Q_OS_WIN
    if ((m_publicPlaylistPreview || m_publicPlaylistDownload) && m_jobHandle && TerminateJobObject(static_cast<HANDLE>(m_jobHandle), 1))
    {
#ifndef NDEBUG
        m_offlinePublishRejected = bool(m_offlinePublish);
#endif
        return;
    }
#endif
    m_process->kill();
}

void YtDlpDownloadEngine::handleOfflinePlaylistLine(const QByteArray& line)
{
    constexpr auto candidate = "MD_LIST_CANDIDATES:";
    constexpr auto selected = "MD_LIST_SELECTED:";
    auto& session = *m_offlinePlaylistSession;
    using State = YtDlpAdapter::PlaylistSelectionSession::State;
    if (m_cancelRequested || m_decisionStopRequested || session.state() == State::Failed) return;
    const auto withinLimit = [this](int position) {
        const int limit = m_publicBatchHeight ? m_options.playlistLimit : 2;
        return position > 0 && (limit == 0 || position <= limit);
    };
    const auto positionOf = [this](const QJsonObject& frame) {
        const auto index = frame.value("playlist_index");
        if (m_publicBatchHeight && missingField(frame.value("playlist_id")) && missingField(index)) return 1;
        return index.toInt();
    };
    if (m_publicPlaylistDownload && line.startsWith("MD_LIST_FILE:"))
    {
        const auto frame = QJsonDocument::fromJson(line.mid(sizeof("MD_LIST_FILE:") - 1)).object();
        const auto index = frame.value("playlist_index");
        const int position = m_publicBatchHeight && session.confirmedStandalone()
            ? (missingField(index) ? 1 : 0) : index.toInt();
        const QFileInfo file(frame.value("filepath").toString());
        const QString parent = QFileInfo(m_options.outputDirectory).canonicalFilePath();
        if (m_publicBatchSharedOutput && parent != m_publicBatchAdmittedPath)
        { failOfflinePlaylist(); return; }
        const auto nameKey = file.fileName().toCaseFolded();
        const bool existing = m_publicBatchSharedOutput && m_publicBatchExistingNames.contains(nameKey);
        const auto producedId = m_publicBatchProducedIds.value(nameKey);
        const bool sameItemFile = m_publicBatchSharedOutput && !producedId.isEmpty() && producedId == m_publicBatchConfirmedVideoId;
        const bool skipped = existing || sameItemFile;
        if (session.state() != State::AwaitingCandidates || position != session.confirmedCount() ||
            position != m_publicPlaylistFiles.size() + 1 || !withinLimit(position) || parent.isEmpty() ||
            !file.isAbsolute() || !file.isFile() || file.isSymLink() || (!skipped && file.size() <= 0) ||
            file.canonicalPath() != parent || file.path() != QDir(m_options.outputDirectory).absolutePath() ||
            (m_publicBatchHeight ? frame.value("id").toString() != m_publicBatchConfirmedVideoId :
                !file.fileName().startsWith(QStringLiteral("项-%1.").arg(position))) ||
            (!skipped && m_publicPlaylistFiles.contains(file.canonicalFilePath())))
        { failOfflinePlaylist(); return; }
#if defined(Q_OS_WIN) && !defined(NDEBUG)
        if (m_offlinePublish && !m_offlinePublish->record(file.absoluteFilePath(), position,
            m_publicBatchHeight ? m_publicBatchConfirmedVideoId : QString{}, m_publishSelectedExtension))
        {
            m_publicBatchSelectionFailure = QStringLiteral("位置 %1 的暂存成品无法绑定；未提交该文件。 ").arg(position);
            failOfflinePlaylist();
            return;
        }
        if (m_offlinePublish)
            emit logMessage(QStringLiteral("位置 %1：成品已确认，等待保存。").arg(position));
#endif
        m_publicPlaylistFiles.append(file.canonicalFilePath());
        if (skipped)
        {
            ++m_publicBatchSkipped;
            emit logMessage(QStringLiteral("位置 %1：已跳过同名文件；原文件保留，未验证，不计为新下载。").arg(position));
        }
        else
        {
            if (m_publicBatchSharedOutput) m_publicBatchProducedIds.insert(nameKey, m_publicBatchConfirmedVideoId);
            m_outputFile = m_publicPlaylistFiles.last();
        }
        return;
    }
    const bool choosing = line.startsWith(candidate);
    if (!choosing && !line.startsWith(selected))
    {
        if (!m_publicPlaylistPreview && !m_publicPlaylistDownload && session.confirmedCount() && session.state() == State::AwaitingCandidates)
            processOutputLine(QString::fromUtf8(line));
        return;
    }
    const auto doc = QJsonDocument::fromJson(line.mid(line.indexOf(':') + 1));
    auto data = doc.array();
    if (choosing ? (data.size() != 4 || !data.at(0).isObject()) : !doc.isObject())
    {
        failOfflinePlaylist();
        return;
    }
    auto header = choosing ? data.at(0).toObject() : doc.object();
    const auto playlistId = header.value("playlist_id");
    const auto index = header.value("playlist_index");
    if (m_publicBatchHeight && !(missingField(playlistId) && missingField(index)) &&
        (!playlistId.isString() || playlistId.toString().trimmed().isEmpty() || index.toInt() <= 0))
    { failOfflinePlaylist(); return; }
    const YtDlpAdapter::PlaylistSelectionSession::Item item{playlistId.toString(), positionOf(header), header.value("id").toString()};
    if (!choosing)
    {
        const auto id = header.value("format_id").toString();
        if (!session.confirm(m_offlinePlaylistAttempt, item, id)) { failOfflinePlaylist(); return; }
        if (m_publicBatchHeight) m_publicBatchConfirmedVideoId = item.videoId;
        emit logMessage((m_publicPlaylistDownload ? QStringLiteral("列表实下载选流：位置 %1 已确认格式 %2。") :
            m_publicPlaylistPreview ? QStringLiteral("列表模拟选流：位置 %1 已确认格式 %2。") :
            QStringLiteral("离线列表选流：位置 %1 已确认格式 %2。")).arg(item.position).arg(id));
        return;
    }
    if (m_publicPlaylistDownload && (m_publicPlaylistFiles.size() != session.confirmedCount() || !withinLimit(item.position)))
    { failOfflinePlaylist(); return; }
    for (const auto* key : {"playlist", "playlist_id", "playlist_index", "playlist_count"})
        header.remove(QLatin1StringView(key));
    data.replace(0, header);
    auto info = parseFirefoxCandidates(QJsonDocument(data).toJson(QJsonDocument::Compact));
    if (!info) { failOfflinePlaylist(); return; }
    // The actual-download dialog promises video without audio: no muxed fallback here.
    if (m_publicPlaylistDownload && !m_publicBatchHeight)
        info->formats.removeIf([](const VideoFormat& format) {
            return FormatSelectionPolicy::streamKind(format) != FormatSelectionPolicy::StreamKind::VideoOnly;
        });
    QStringList ids;
    for (const auto& f : info->formats) ids.append(f.formatId);
    const auto prompt = session.candidates(m_offlinePlaylistAttempt, item, ids);
    DownloadOptions selection;
    selection.mode = DownloadMode::VideoOnly;
    const auto result = YtDlpAdapter::resolveVideoAudioSelection(selection, *info, m_publicBatchHeight.value_or(0));
    if (prompt && !result && m_publicBatchHeight)
        m_publicBatchSelectionFailure = QStringLiteral("位置 %1 没有符合当前画质限制的纯视频或合一流。 ").arg(item.position);
    if (prompt && result && m_publicBatchSharedOutput)
    {
        if (!YtDlpAdapter::scanPlaylistOutput(m_options.outputDirectory, m_publicBatchAdmittedPath))
            m_publicBatchSelectionFailure = QStringLiteral("位置 %1 的保存目录已变化或含有链接；未继续写入。 ").arg(item.position);
        else if (YtDlpAdapter::hasUnverifiedPlaylistResidue(QDir(m_options.outputDirectory), item.videoId))
            m_publicBatchSelectionFailure = QStringLiteral("位置 %1 存在无法核实来源的下载残留；已原样保留，未续传。可用新的测试目录重试。 ").arg(item.position);
        if (!m_publicBatchSelectionFailure.isEmpty())
        {
            failOfflinePlaylist();
            return;
        }
    }
#if defined(Q_OS_WIN) && !defined(NDEBUG)
    if (prompt && result && m_offlinePublish && m_publicBatchHeight)
    {
        m_publishSelectedExtension.clear();
        for (const auto& format : info->formats)
            if (format.formatId == result->formatId) m_publishSelectedExtension = format.extension;
        const auto name = QStringLiteral("title [%1].%2").arg(item.videoId, m_publishSelectedExtension);
        if (!YtDlpAdapter::matchesPlaylistPublishName(name, item.videoId, m_publishSelectedExtension) ||
            !m_offlinePublish->valid() ||
            !YtDlpAdapter::scanPlaylistOutput(m_options.outputDirectory, m_offlinePublish->stagePath()) ||
            YtDlpAdapter::hasUnverifiedPlaylistResidue(QDir(m_options.outputDirectory), item.videoId))
        {
            m_publicBatchSelectionFailure = QStringLiteral("位置 %1 的文件身份无法核实，或暂存目录已变化、含有关联残留；未继续写入。 ").arg(item.position);
            failOfflinePlaylist();
            return;
        }
    }
#endif
    const auto answer = prompt && result ? session.answer(*prompt, {result->formatId}) : std::nullopt;
    if (!answer) { failOfflinePlaylist(); return; }
    const auto wire = answer->toLatin1();
    if (!m_process || m_process->state() != QProcess::Running || m_process->write(wire) != wire.size())
        failOfflinePlaylist();
}

void YtDlpDownloadEngine::handleFirefoxSelectionOutput(const QByteArray& line)
{
    if (line.startsWith(FirefoxCandidatesPrefix))
    {
        if (!m_firefoxExpectedSelection.isEmpty())
        {
            failFirefoxSelection(QStringLiteral("Firefox 选流返回了多个项目。"));
            return;
        }
        m_firefoxCandidatesReceived = true;
        const auto info = parseFirefoxCandidates(line.mid(sizeof("MD_FIREFOX_CANDIDATES:") - 1));
        if (!info)
        {
            failFirefoxSelection(QStringLiteral("Firefox 选流未返回可验证的单视频格式；不支持列表或正在进行的直播。"));
            return;
        }
#ifndef NDEBUG
        m_firefoxCandidateCount = info->formats.size();
#endif
        auto options = m_options;
        options.formatExpression.clear();
        const auto selected = YtDlpAdapter::resolveVideoAudioSelection(options, *info, *m_unifiedFirefoxMaxHeight);
        const bool audioOnly = options.mode == DownloadMode::AudioOnly;
        const QString primaryId = !selected ? QString{} : audioOnly ? selected->audioFormatId : selected->formatId;
        const QString pairedId = !selected || audioOnly ? QString{} : selected->audioFormatId;
        if (!isLiteralFirefoxFormatId(primaryId) ||
            (!pairedId.isEmpty() && (!isLiteralFirefoxFormatId(pairedId) || pairedId == primaryId)))
        {
            failFirefoxSelection(audioOnly ? QStringLiteral("没有符合规则且可精确请求的音轨。")
                : QStringLiteral("没有符合规则且可精确请求的音视频格式。"));
            return;
        }
        if (!pairedId.isEmpty() && !m_firefoxCanMerge)
        {
            failFirefoxSelection(QStringLiteral("选中的音视频分流需要 FFmpeg 合并，未启动下载。"));
            return;
        }
        if (!m_process || m_process->state() != QProcess::Running) return;
        const auto literalSelector = [](const QString& id) {
            // yt-dlp treats an unquoted numeric operand to '=' as a number,
            // but format_id is a string. Use an anchored literal match for all IDs.
            QString literal = id; // The ID allowlist permits only '.' as a regex metacharacter here.
            literal.replace(u'.', QStringLiteral("\\."));
            return QStringLiteral("all[format_id~='^") + literal + QStringLiteral("$']");
        };
        QString selector = literalSelector(primaryId);
        m_firefoxExpectedSelection = primaryId;
        if (!pairedId.isEmpty())
        {
            selector += u'+' + literalSelector(pairedId);
            m_firefoxExpectedSelection += u'+' + pairedId;
        }
        const QByteArray reply = selector.toLatin1() + '\n';
        if (m_process->write(reply) != reply.size())
        {
            failFirefoxSelection(QStringLiteral("无法向 yt-dlp 提交精确格式；没有使用备用规则。"));
            return;
        }
        // Never send an empty/default selector or answer a second prompt. QProcess
        // closes after draining the one reply, including when a launcher inherits stdin.
        closeFirefoxSelectionInput();
        return;
    }
    if (line.startsWith(FirefoxSelectedPrefix))
    {
        const auto answer = QJsonDocument::fromJson(QByteArray("[") +
            line.mid(sizeof("MD_FIREFOX_SELECTED:") - 1) + ']');
        if (m_firefoxSelectionConfirmed || m_firefoxExpectedSelection.isEmpty() ||
            !answer.isArray() || answer.array().size() != 1 ||
            answer.array().at(0).toString() != m_firefoxExpectedSelection)
        {
            failFirefoxSelection(QStringLiteral("yt-dlp 未确认本项精确选流结果。"));
            return;
        }
        m_firefoxSelectionConfirmed = true;
        updateState(DownloadState::Downloading);
        m_progress.statusText = QStringLiteral("Firefox 选流完成，正在连接媒体服务器");
        emitProgress();
        emit downloadStarted();
        emit logMessage(QStringLiteral("Firefox 统一选流：已确认格式 %1。").arg(m_firefoxExpectedSelection));
        return;
    }
    if (m_firefoxSelectionConfirmed)
        processOutputLine(QString::fromUtf8(line), true);
}

void YtDlpDownloadEngine::closeFirefoxSelectionInput()
{
    if (m_unifiedFirefoxMaxHeight && m_process && m_process->state() != QProcess::NotRunning)
        m_process->closeWriteChannel();
}

void YtDlpDownloadEngine::failFirefoxSelection(const QString& reason)
{
    if (!m_running || m_cancelRequested || m_decisionStopRequested || !m_firefoxSelectionFailure.isEmpty()) return;
    m_firefoxSelectionFailure = reason;
    closeFirefoxSelectionInput();
    if (!m_process || m_process->state() == QProcess::NotRunning) return;
    // Give the actual CLI (which may be a PyInstaller child) EOF rather than
    // assuming that killing only the QProcess PID stops the browser consumer.
    QTimer::singleShot(1000, m_process, [this, process = m_process] {
        if (m_process != process || process->state() == QProcess::NotRunning) return;
#ifdef Q_OS_WIN
        if (m_jobHandle && TerminateJobObject(static_cast<HANDLE>(m_jobHandle), 1)) return;
#endif
        process->kill();
    });
}

// ============================================================
// 读取标准错误
// ============================================================

void YtDlpDownloadEngine::handleStandardError()
{
    if (!m_process)
        return;

    if (m_offlinePlaylistSession)
    {
        m_process->readAllStandardError(); // Never accept protocol records from stderr.
        return;
    }
    if (m_unifiedFirefoxMaxHeight)
    {
        const QByteArray chunk = m_process->readAllStandardError();
        if (m_cancelRequested || m_decisionStopRequested || !m_firefoxSelectionFailure.isEmpty()) return;
        if (!m_firefoxSelectionConfirmed)
        {
            // Unknown extractor diagnostics/table/stdout are not a protocol. Do not
            // surface pre-authorization-phase output, which may contain URLs or paths.
            if (chunk.size() > FirefoxHandshakeLimit - m_firefoxHandshakeOutputBytes)
                failFirefoxSelection(QStringLiteral("Firefox 选流输出超过限制。"));
            else
            {
                m_firefoxHandshakeOutputBytes += chunk.size();
                m_firefoxDiagnosticTail += chunk;
                const auto lines = extractLines(m_firefoxDiagnosticTail);
                for (const auto& line : lines)
                {
                    if (m_firefoxDiagnosticCategory.isEmpty()) m_firefoxDiagnosticCategory = firefoxErrorCategory(line.toUtf8());
#ifndef NDEBUG
                    if (m_firefoxToolErrorDetail.isEmpty() && firefoxDetailedDiagnosticsEnabled())
                        m_firefoxToolErrorDetail = firefoxErrorDetail(line.toUtf8());
#endif
                }
                constexpr qsizetype maxTail = 4096;
                if (m_firefoxDiagnosticTail.size() > maxTail) m_firefoxDiagnosticTail = m_firefoxDiagnosticTail.right(maxTail);
            }
            return;
        }
        if (chunk.size() > FirefoxHandshakeLimit || m_stderrBuffer.size() > FirefoxHandshakeLimit - chunk.size())
        {
            m_stderrBuffer.clear();
            failFirefoxSelection(QStringLiteral("Firefox 下载输出超过限制。"));
            return;
        }
        m_stderrBuffer += chunk;
        const auto lines = extractLines(m_stderrBuffer);
        for (const auto& line : lines)
            if (!line.contains(QStringLiteral("MD_FIREFOX_"))) processOutputLine(line);
        return;
    }

    m_stderrBuffer.append(
        m_process->readAllStandardError()
    );

    const QStringList lines =
        extractLines(m_stderrBuffer);

    for (const QString& line : lines)
        processOutputLine(line);
}

// ============================================================
// 处理日志与进度行
// ============================================================

void YtDlpDownloadEngine::processOutputLine(
    const QString& rawLine, bool fromStdout)
{
    const QString line = rawLine.trimmed();

    if (line.isEmpty())
        return;

    if (line.startsWith(QLatin1StringView(YtDlpAdapter::ArchivePrefix)))
    {
        if (fromStdout && m_options.observeArchive && !m_options.allowPlaylist && !m_offlinePlaylistSession &&
            m_running && !m_cancelRequested && !m_decisionStopRequested)
            m_archiveObservation.observe(line);
        return;
    }

    // Consume title protocol before any diagnostic/recent-output logging.
    if (line.startsWith(YtDlpAdapter::VideoTitlePrefix))
    {
        if (!m_running || m_cancelRequested || m_decisionStopRequested ||
            m_state == DownloadState::AwaitingDecision)
            return;
        // Start a new video's bounded numeric-diagnostic window, including repeated IDs.
        m_reportedFormatIds.removeIf([](const QString& value) { return value.startsWith("STREAM:"); });
        // Even an invalid new record clears the preceding video's title.
        const bool offline = offlinePlaylistAttributionEnabled();
        QJsonValue fixtureCandidates;
        const auto metadata = YtDlpAdapter::parseCurrentVideoRecord(line, m_options.allowPlaylist,
            offline ? &fixtureCandidates : nullptr);
        m_progress.currentTitle = metadata ? metadata->title : QString{};
        m_progress.currentPlaylistIndex = metadata ? metadata->playlistIndex : 0;
        m_progress.offlinePlaylistAttribution.clear();
        if (offline && !m_offlinePlaylistSession)
        {
            const auto item = m_offlinePlaylistAttribution.observe(m_progress.currentPlaylistIndex,
                metadata ? metadata->videoKey : std::nullopt);
            if (item)
                m_progress.offlinePlaylistAttribution =
                    YtDlpAdapter::offlineAttributionText(item->occurrence.observation, item->relation) + u'\n' +
                    YtDlpAdapter::offlinePlaylistSelectionText(fixtureCandidates, m_options.mode);
        }
        emitProgress();
        return;
    }

    // Keep structured progress in the progress UI rather than flooding the log.
    if (line.startsWith("MD_POSTPROCESS:"))
        emit diagnosticMessage("[返回/下载] " + sanitizeLog(line));

    // ========================================================
    // 识别 yt-dlp 后处理状态
    // ========================================================

    if (line.startsWith("MD_POSTPROCESS:"))
    {
        if (m_cancelRequested || m_decisionStopRequested)
            return;

        const QString content =
            line.mid(QString("MD_POSTPROCESS:").length());

        const QStringList fields =
            content.split('|');

        const QString status =
            fields.value(0).trimmed();

        const QString processor =
            fields.value(1).trimmed();

        if (status == "started" ||
            status == "processing")
        {
            updateState(DownloadState::PostProcessing);

            m_progress.speedBytesPerSecond = 0.0;
            m_progress.etaSeconds = -1;

            m_progress.statusText = YtDlpAdapter::processorStatusText(status, processor);

            emitProgress();
        }
        else if (status == "finished")
        {
            // Hooks also run before transfer; a finished step proves neither
            // finalization nor whole-task completion. Keep lifecycle unchanged.
            m_progress.statusText = YtDlpAdapter::processorStatusText(status, processor);

            emitProgress();
        }

        return;
    }

    // ========================================================
    // 进度模板
    // ========================================================

    if (line.startsWith(ProgressPrefix))
    {
        parseProgressLine(
            line.mid(QString(ProgressPrefix).length())
        );

        return;
    }

    // ========================================================
    // 最终文件路径
    // ========================================================

    if (line.startsWith(OutputPrefix))
    {
        m_outputFile =
            line.mid(QString(OutputPrefix).length()).trimmed();

        if (fromStdout && m_running && !m_offlinePlaylistSession &&
            !m_cancelRequested && !m_decisionStopRequested && !m_outputFile.isEmpty() &&
            !m_outputFile.contains(QChar::Null) && !m_reportedOutputPaths.contains(m_outputFile))
        {
            constexpr qsizetype maxReports = 64;
            constexpr qsizetype maxPathLength = 32767;
            if (m_outputFile.size() > maxPathLength || m_reportedOutputPaths.size() == maxReports)
                m_outputPathReportsTruncated = true;
            else
                m_reportedOutputPaths.append(m_outputFile);
        }

        m_progress.currentFile = m_outputFile;

        emit logMessage("下载文件已生成。");

        emitProgress();

        return;
    }

    const QString safeLine = sanitizeLog(line);

    // ========================================================
    // 后处理识别
    // ========================================================

    if (!m_cancelRequested &&
        !m_decisionStopRequested &&
        (line.startsWith("[Merger]") ||
        line.startsWith("[ExtractAudio]") ||
        line.startsWith("[VideoRemuxer]") ||
        line.startsWith("[Fixup") ||
        line.startsWith("[Metadata]") ||
        line.startsWith("[EmbedThumbnail]")))
    {
        updateState(DownloadState::PostProcessing);

        m_progress.statusText =
            "正在进行音视频合并或后处理";

        emitProgress();
    }

    // ========================================================
    // 错误识别
    // ========================================================

    if (line.startsWith("ERROR:", Qt::CaseInsensitive))
    {
        m_progress.statusText = safeLine;
        emitProgress();

        // External output is delivered once through diagnosticMessage below.
    }

    // Keep useful errors (including [download] network errors), but not empty
    // ERROR markers or consecutive duplicate lines in the failure context.
    const QString trimmedSafe = safeLine.trimmed();
    const bool useful = !trimmedSafe.isEmpty() &&
        trimmedSafe.compare("ERROR:", Qt::CaseInsensitive) != 0;
    const QString recentLine = trimmedSafe.size() > 300
        ? trimmedSafe.left(300) + "..." : trimmedSafe;
    if (useful &&
        (m_recentOutput.isEmpty() || m_recentOutput.constLast() != recentLine))
    {
        m_recentOutput.append(recentLine);

        while (m_recentOutput.size() > 10)
            m_recentOutput.removeFirst();
    }

    // 详细日志只发送脱敏后的内容。
    emit diagnosticMessage("[返回/下载] " + safeLine);
}

// ============================================================
// 下载进度解析
//
// 格式：
// percent|downloaded|total|estimated|speed|eta
// ============================================================

void YtDlpDownloadEngine::parseProgressLine(
    const QString& line)
{
    // 取消请求发出后，不再接收旧的下载进度。
    if (!m_running ||
        m_cancelRequested ||
        m_decisionStopRequested)
    {
        return;
    }

    const QStringList fields =
        line.split('|', Qt::KeepEmptyParts);

    if (fields.size() < 6)
    {
        emit diagnosticMessage(
            "收到无法解析的下载进度行。"
        );
        return;
    }

    if (!m_firstProgressLogged)
    {
        m_firstProgressLogged = true;
        emit diagnosticMessage(QString("诊断计时：引擎调用至首条有效字段进度=%1毫秒；仅代表收到进度，不保证首次网络字节时间。")
            .arg(m_diagnosticTimer.elapsed()));
    }

    // Only numeric format IDs (optionally combined with '+') are displayed.
    // Arbitrary extractor IDs can contain private data; never echo them raw.
    if (fields.size() >= 9)
    {
        const QString id = fields.at(8).trimmed();
        static const QRegularExpression numericId(QStringLiteral("^[0-9]{1,20}(?:\\+[0-9]{1,20}){0,3}$"));
        const QString display = numericId.match(id).hasMatch()
            ? id : QStringLiteral("[非数字或未知格式ID已隐藏]");
        if (!m_reportedFormatIds.contains(display))
        {
            m_reportedFormatIds.append(display);
            emit diagnosticMessage("实际进度格式ID：" + display + "（由yt-dlp进度info报告，非完整排序证据）。");
        }
        // Independent from ID-only diagnostics: old/partial records must not suppress numbers.
        const auto summary = YtDlpAdapter::selectedStreamSummary(fields);
        const auto key = QStringLiteral("STREAM:") + summary;
        if (!summary.isEmpty() && !m_reportedFormatIds.contains(key))
        {
            const auto count = std::count_if(m_reportedFormatIds.cbegin(), m_reportedFormatIds.cend(),
                [](const QString& value) { return value.startsWith("STREAM:"); });
            if (count < 20)
            {
                m_reportedFormatIds.append(key);
                emit diagnosticMessage(summary);
            }
            else if (count == 20 && !m_reportedFormatIds.contains(QStringLiteral("STREAM:LIMIT")))
            {
                m_reportedFormatIds.append(QStringLiteral("STREAM:LIMIT"));
                emit diagnosticMessage("本视频选流数值摘要已达20组，后续省略。");
            }
        }
    }

    const double percentage =
        parseNumber(fields.at(0), -1.0);

    const qint64 downloaded =
        parseInteger(fields.at(1), 0);

    const qint64 total =
        parseInteger(fields.at(2), 0);

    const qint64 estimated =
        parseInteger(fields.at(3), 0);

    const double speed =
        parseNumber(fields.at(4), 0.0);

    const qint64 eta =
        parseInteger(fields.at(5), -1);

    m_progress.percentage =
        percentage >= 0.0
        ? std::clamp(percentage, 0.0, 100.0)
        : -1.0;

    m_progress.downloadedBytes =
        std::max<qint64>(0, downloaded);

    m_progress.totalBytes =
        total > 0 ? total : std::max<qint64>(0, estimated);

    m_progress.speedBytesPerSecond =
        std::max(0.0, speed);

    m_progress.etaSeconds =
        eta >= 0 ? eta : -1;

    // 对于多个独立流，百分比代表当前流进度，
    // 不直接等于整个任务的总进度。
    // 根据当前媒体流的编码信息判断下载类型。
// 前六个字段是原有进度信息；
// 第七、八个字段分别是 vcodec 和 acodec。

    QString downloadStatus =
        "正在下载媒体数据（当前流进度）";

    if (fields.size() >= 8)
    {
        const QString videoCodec =
            fields.at(6).trimmed();

        const QString audioCodec =
            fields.at(7).trimmed();

        // 未知字段不参与类型判断，避免错误提示。
        const auto isKnownCodec = [](const QString& codec)
            {
                return !codec.isEmpty() &&
                    codec.compare("NA", Qt::CaseInsensitive) != 0;
            };

        if (isKnownCodec(videoCodec) &&
            isKnownCodec(audioCodec))
        {
            const bool hasVideo =
                videoCodec.compare("none", Qt::CaseInsensitive) != 0;

            const bool hasAudio =
                audioCodec.compare("none", Qt::CaseInsensitive) != 0;

            if (hasVideo && !hasAudio)
            {
                downloadStatus = "正在下载视频流...";
            }
            else if (!hasVideo && hasAudio)
            {
                downloadStatus = "正在下载音频流...";
            }
            else if (hasVideo && hasAudio)
            {
                downloadStatus = "正在下载音视频流...";
            }
        }
    }

    m_progress.statusText = downloadStatus;

    updateState(DownloadState::Downloading);

    emitProgress();
}

// ============================================================
// 状态更新
// ============================================================

void YtDlpDownloadEngine::updateState(
    DownloadState newState)
{
    if (m_state == newState)
        return;

    m_state = newState;
    m_progress.state = newState;

    emit stateChanged(newState);
}

// ============================================================
// 通知进度
// ============================================================

void YtDlpDownloadEngine::emitProgress()
{
    m_progress.state = m_state;

    emit progressChanged(m_progress);
}

// ============================================================
// 取消下载
// ============================================================

void YtDlpDownloadEngine::cancelDownload()
{
    if (!m_running)
        return;

    if (m_cancelRequested)
        return;

    m_cancelRequested = true;

    // 立即通知界面：当前正在停止进程，尚未确认取消完成。
    m_progress.statusText = "正在停止下载进程...";
    m_progress.speedBytesPerSecond = 0.0;
    m_progress.etaSeconds = -1;

    emitProgress();

    emit logMessage("用户请求取消下载。");

    // kill 是立即终止，不等待超时。
    // 已写入的部分文件由 yt-dlp 的实际行为决定，
    // 本阶段不会擅自删除用户目录中的文件。
    if (m_process &&
        m_process->state() != QProcess::NotRunning)
    {
        closeFirefoxSelectionInput();
#ifdef Q_OS_WIN
        if ((m_unifiedFirefoxMaxHeight || m_publicPlaylistDownload || m_publicPlaylistPreview) && m_jobHandle &&
            TerminateJobObject(static_cast<HANDLE>(m_jobHandle), 1)) return;
#endif
        m_process->kill();
    }
}

// ============================================================
// 处理进程启动/运行错误
// ============================================================

void YtDlpDownloadEngine::handleProcessError(
    QProcess::ProcessError error)
{
    if (!m_running)
        return;

    if (error == QProcess::FailedToStart && (m_cancelRequested || m_decisionStopRequested))
    {
        handleProcessFinished(-1, QProcess::CrashExit);
        return;
    }
    if (m_cancelRequested || m_decisionStopRequested)
        return;

    if (m_offlinePlaylistSession && (error == QProcess::WriteError || error == QProcess::ReadError))
    {
        failOfflinePlaylist();
        return;
    }
    if (error != QProcess::FailedToStart)
    {
        // 运行中的进程发生崩溃时，
        // 通常还会触发 finished 信号，
        // 由 finished 统一结束任务。
        emit diagnosticMessage(
            "下载进程报告运行错误。"
        );

        return;
    }

    const QString details =
        m_process
        ? sanitizeLog(m_process->errorString())
        : QString("未知进程错误");

    m_running = false;

    updateState(DownloadState::Failed);

    m_progress.statusText =
        "yt-dlp 启动失败";

    emitProgress();

    cleanupProcess();

    emit downloadFailed(
        "无法启动 yt-dlp：" + details
    );
}

// ============================================================
// 下载进程结束
// ============================================================

void YtDlpDownloadEngine::handleProcessFinished(
    int exitCode,
    QProcess::ExitStatus exitStatus)
{
    if (!m_running)
        return;

    const bool requestedStop = m_cancelRequested || m_decisionStopRequested;
    const bool processSucceeded = exitStatus == QProcess::NormalExit && exitCode == 0;

    // 读取退出前尚未消费的输出。
    handleStandardOutput();
    handleStandardError();

    if (m_offlinePlaylistSession)
    {
        if (!m_stdoutBuffer.isEmpty()) handleOfflinePlaylistLine(m_stdoutBuffer.trimmed());
        m_offlinePlaylistSession->finish(m_offlinePlaylistAttempt, exitStatus == QProcess::NormalExit, exitCode);
    }
    else if (!m_unifiedFirefoxMaxHeight)
    {
        if (!m_stdoutBuffer.isEmpty()) processOutputLine(QString::fromUtf8(m_stdoutBuffer), true);
        if (!m_stderrBuffer.isEmpty()) processOutputLine(QString::fromUtf8(m_stderrBuffer));
    }
    else if (!requestedStop && m_firefoxSelectionFailure.isEmpty() && !m_firefoxSelectionConfirmed)
    {
        if (m_firefoxDiagnosticCategory.isEmpty())
            m_firefoxDiagnosticCategory = firefoxErrorCategory(m_firefoxDiagnosticTail);
        const QString phase = !m_firefoxCandidatesReceived ? QStringLiteral("未收到候选格式") :
            m_firefoxExpectedSelection.isEmpty() ? QStringLiteral("未提交格式选择") : QStringLiteral("已提交格式选择，未收到确认");
        m_firefoxSelectionFailure = QStringLiteral("Firefox 选流失败：%1（退出代码：%2）。未使用备用规则。").arg(phase).arg(exitCode);
        if (!m_firefoxDiagnosticCategory.isEmpty())
            m_firefoxSelectionFailure += QStringLiteral(" 工具提示类别：%1。").arg(m_firefoxDiagnosticCategory);
#ifndef NDEBUG
        if (firefoxDetailedDiagnosticsEnabled())
        {
            if (m_firefoxToolErrorDetail.isEmpty())
                m_firefoxToolErrorDetail = firefoxErrorDetail(m_firefoxDiagnosticTail);
            emit diagnosticMessage(QStringLiteral("[R08 临时诊断] 工具错误=%1；候选数=%2；已提交格式 ID=%3。")
                .arg(m_firefoxToolErrorDetail.isEmpty() ? QStringLiteral("未识别（原文不记录）") : m_firefoxToolErrorDetail)
                .arg(m_firefoxCandidateCount)
                .arg(m_firefoxExpectedSelection.isEmpty() ? QStringLiteral("无") : m_firefoxExpectedSelection));
        }
#endif
    }
    m_firefoxDiagnosticTail.clear();
    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();

    const bool selectionSucceeded = !m_unifiedFirefoxMaxHeight ||
        (m_firefoxSelectionConfirmed && m_firefoxSelectionFailure.isEmpty());
    const bool offlineSucceeded = !m_offlinePlaylistSession ||
        (m_offlinePlaylistSession->state() == YtDlpAdapter::PlaylistSelectionSession::State::Succeeded &&
         (m_publicBatchHeight || !(m_publicPlaylistPreview || m_publicPlaylistDownload) ||
             m_offlinePlaylistSession->confirmedCount() == 2) &&
         (!m_publicPlaylistDownload || m_publicPlaylistFiles.size() == m_offlinePlaylistSession->confirmedCount()));
    bool publishSucceeded = true;
    QString publishSummary;
#if defined(Q_OS_WIN) && !defined(NDEBUG)
    if (m_offlinePublish)
    {
        // Only an orderly tool exit or our own protocol rejection can publish
        // confirmed prefix files; unexpected crashes and cancellation cannot.
        const auto result = m_offlinePublish->settle(!requestedStop &&
            (exitStatus == QProcess::NormalExit || m_offlinePublishRejected));
        if (m_offlinePublishRejected) publishSucceeded = false;
        publishSucceeded = publishSucceeded && result.blockedPosition == 0;
        m_outputFile = result.lastPublished;
        publishSummary = QStringLiteral("保存结果：已保存 %1，跳过同名 %2，已确认但留在暂存 %3。暂存目录：%4")
            .arg(result.published).arg(result.skipped).arg(result.retained).arg(m_offlinePublish->stagePath());
        if (result.blockedPosition)
            publishSummary += QStringLiteral("；位置 %1 保存失败，未继续提交（Windows 错误 %2）。")
                .arg(result.blockedPosition).arg(result.systemError);
        m_offlinePublish.reset();
        emit logMessage(publishSummary);
    }
#endif
    const bool operationSucceeded = processSucceeded && selectionSucceeded && offlineSucceeded && publishSucceeded;
    emit diagnosticMessage(QString("%1[返回/下载] 退出代码=%2，进程状态=%3；%4")
        .arg(requestedStop ? "WARNING: " : (operationSucceeded ? "" : "ERROR: "))
        .arg(exitCode)
        .arg(exitStatus == QProcess::NormalExit ? "正常退出（未崩溃）" : "异常退出")
        .arg(requestedStop ? "用户请求停止，不按普通执行失败判断"
             : (operationSucceeded ? "进程执行成功" : "下载或选流失败")));

    // ========================================================
// 用户请求停止下载并作出决定
// ========================================================

    if (m_decisionStopRequested)
    {
        m_running = false;
        m_decisionStopRequested = false;

        updateState(DownloadState::AwaitingDecision);

        m_progress.statusText =
            "下载进程已停止，等待用户决定";

        m_progress.speedBytesPerSecond = 0.0;
        m_progress.etaSeconds = -1;

        emitProgress();

        cleanupProcess();

        emit downloadStoppedForDecision();

        return;
    }

    const bool cancelled = m_cancelRequested;

    const bool success = !cancelled && operationSucceeded;

    const QString outputFile = m_outputFile;

    QString errorMessage;

    if (!success && !cancelled)
    {
        if (!offlineSucceeded)
        {
            errorMessage = m_publicBatchSelectionFailure + QStringLiteral("列表选流：已确认 %1 项，当前列表停止（退出代码：%2）。")
                .arg(m_offlinePlaylistSession->confirmedCount()).arg(exitCode);
        }
        else if (!m_firefoxSelectionFailure.isEmpty())
        {
            errorMessage = m_firefoxSelectionFailure;
        }
        else if (!publishSucceeded && processSucceeded)
        {
            errorMessage = QStringLiteral("下载完成，但成品保存失败。");
        }
        else if (m_progress.statusText.startsWith(
            "ERROR:", Qt::CaseInsensitive
        ) && m_progress.statusText.trimmed().size() > 6)
        {
            errorMessage = m_progress.statusText;
        }
        else
        {
            errorMessage =
                QString("yt-dlp 下载失败，退出代码：%1")
                .arg(exitCode);
        }

        // 媒体已经产出但进程仍返回失败：通常是字幕或后处理阶段出错。
        if (!publishSummary.isEmpty())
            errorMessage += QStringLiteral("\n\n") + publishSummary;
        else if (!outputFile.isEmpty())
        {
            errorMessage.prepend(
                "媒体文件已生成，但后续阶段（字幕/后处理）出错。\n\n"
            );
        }

        if (!m_recentOutput.isEmpty())
        {
            errorMessage += "\n\n最近输出：\n"
                + m_recentOutput.join('\n');
        }
    }

    m_cancelRequested = false;
    m_decisionStopRequested = false;
    m_running = false;

    if (cancelled)
    {
        updateState(DownloadState::Cancelled);

        m_progress.statusText = "下载已取消";

        emitProgress();

        cleanupProcess();

        emit logMessage("下载已取消。");
        emit downloadCancelled();

        return;
    }

    if (success)
    {
        updateState(DownloadState::Completed);

        m_progress.percentage = 100.0;
        m_progress.speedBytesPerSecond = 0.0;
        m_progress.etaSeconds = 0;
        m_progress.statusText = "下载完成";
        m_progress.currentFile = outputFile;

        emitProgress();

        cleanupProcess();

        if (m_publicBatchSharedOutput)
            emit logMessage(QStringLiteral("当前链接处理完成：新下载 %1，跳过同名 %2（旧文件未验证）。")
                .arg(m_publicPlaylistFiles.size() - m_publicBatchSkipped).arg(m_publicBatchSkipped));
        else
            emit logMessage("下载任务已完成。");
        emit downloadFinished(outputFile);

        return;
    }

    updateState(DownloadState::Failed);

    m_progress.statusText = errorMessage;

    emitProgress();

    cleanupProcess();

    // The failure callback owns the single localized task-failure summary.
    emit downloadFailed(errorMessage);
}

// ============================================================
// 重置进度
// ============================================================

void YtDlpDownloadEngine::resetProgress()
{
    m_progress = DownloadProgress{};

    m_state = DownloadState::Idle;
    m_progress.state = DownloadState::Idle;

    m_progress.percentage = -1.0;
    m_progress.etaSeconds = -1;

    m_recentOutput.clear();
}

// ============================================================
// 清理进程对象
//
// 不主动删除已下载文件。
// ============================================================

void YtDlpDownloadEngine::cleanupProcess()
{
    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();

    if (!m_process)
        return;

    if (m_process->state() != QProcess::NotRunning)
        return;

    #ifdef Q_OS_WIN
        if (m_jobHandle)
        {
            CloseHandle(
                static_cast<HANDLE>(m_jobHandle)
            );

            m_jobHandle = nullptr;
        }
    #endif

    m_process->disconnect(this);
    m_process->deleteLater();
    m_process = nullptr;
}

// ============================================================
// FFprobe 检测进程：正常结束后的释放
// ============================================================

void YtDlpDownloadEngine::releaseFfprobeCheck()
{
    if (!m_ffprobeCheck)
        return;

    QProcess* probeCheck = m_ffprobeCheck;

    m_ffprobeCheck = nullptr;

    // 检测已经结束，先断开全部信号再排队释放，
    // 避免残留回调在对象释放过程中再次触发。
    probeCheck->disconnect(this);
    probeCheck->deleteLater();
}

// ============================================================
// FFprobe 检测进程：终止并释放
//
// 任务重新启动或引擎销毁时调用，避免检测进程残留。
// waitForExit 仅供析构阶段使用，界面线程中不阻塞等待。
// ============================================================

void YtDlpDownloadEngine::stopFfprobeCheck(bool waitForExit)
{
    if (!m_ffprobeCheck)
        return;

    QProcess* probeCheck = m_ffprobeCheck;

    m_ffprobeCheck = nullptr;

    probeCheck->disconnect(this);

    if (probeCheck->state() != QProcess::NotRunning)
    {
        probeCheck->kill();

        if (waitForExit)
            probeCheck->waitForFinished(1000);
    }

    probeCheck->deleteLater();
}

// ============================================================
// 请求停止下载，等待用户决定
// ============================================================

void YtDlpDownloadEngine::stopForDecision()
{
    if (!m_running ||
        m_decisionStopRequested ||
        m_cancelRequested)
    {
        return;
    }

    m_decisionStopRequested = true;

    updateState(DownloadState::StoppingForDecision);

    m_progress.statusText = "正在停止下载进程...";
    m_progress.speedBytesPerSecond = 0.0;
    m_progress.etaSeconds = -1;

    emitProgress();

    emit logMessage("正在停止下载，等待用户决定。");

    if (m_process)
    {
        if (m_process->state() != QProcess::NotRunning)
        {
            closeFirefoxSelectionInput();
            bool jobTerminated = false;

    #ifdef Q_OS_WIN
            // 优先终止当前任务 Job Object 中的所有进程。
            if (m_jobHandle)
            {
                HANDLE job =
                    static_cast<HANDLE>(m_jobHandle);

                if (TerminateJobObject(job, 1))
                {
                    jobTerminated = true;

                    emit diagnosticMessage(
                        "已请求终止 Windows Job Object 中的所有进程。"
                    );
                }
                else
                {
                    const DWORD error = GetLastError();

                    emit diagnosticMessage(
                        QString(
                            "终止 Windows Job Object 失败，错误码：%1"
                        ).arg(error)
                    );
                }
            }
    #endif

            // Job Object 不可用或终止失败时，
            // 至少终止 yt-dlp 主进程。
            if (!jobTerminated)
            {
                emit diagnosticMessage(
                    "正在使用 QProcess 终止 yt-dlp 主进程。"
                );

                m_process->kill();
            }
        }
        else
        {
            handleProcessFinished(
                m_process->exitCode(),
                m_process->exitStatus()
            );
        }
    }
}

// ============================================================
// 重新启动下载，尝试使用保留文件续传
// ============================================================

void YtDlpDownloadEngine::resumeStoppedDownload()
{
    if (m_running ||
        m_state != DownloadState::AwaitingDecision)
    {
        return;
    }

    if (m_publicBatchHeight
#if defined(Q_OS_WIN) && !defined(NDEBUG)
        || QCoreApplication::instance()->property("r08OfflinePublish").toBool()
#endif
        )
    {
        emit logMessage(QStringLiteral("逐条目选流测试不支持续传；可确认取消并保留文件。"));
        return;
    }

    const DownloadOptions options = m_options;

    emit logMessage("用户选择继续下载。");

    startDownload(options, m_unifiedFirefoxMaxHeight);
}

// ============================================================
// 确认取消，保留已下载文件
// ============================================================

void YtDlpDownloadEngine::
confirmStoppedDownloadCancellation()
{
    if (m_running ||
        m_state != DownloadState::AwaitingDecision)
    {
        return;
    }

    updateState(DownloadState::Cancelled);

    m_progress.statusText =
        "下载已取消，已下载文件予以保留";

    m_progress.speedBytesPerSecond = 0.0;
    m_progress.etaSeconds = -1;

    emitProgress();

    emit logMessage(
        "用户确认取消下载，保留已下载文件。"
    );

    emit downloadCancelled();
}
