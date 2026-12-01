
#include "YtdlpGuiRelease_2.0.h"
#include "src/application/BatchOutcomeSummary.h"
#include "src/application/CurrentQueueOverview.h"
#include "src/presentation/CurrentQueuePanel.h"
#include "src/presentation/CollapsibleSection.h"
#include "src/presentation/HomeDownloadWorkspace.h"
#include "src/presentation/HomeToolbarLayout.h"
#include "src/presentation/HomeElidedLabel.h"
#include "src/presentation/HomeParameterCombo.h"
#include "src/presentation/OpenOutputFolder.h"
#include "src/presentation/HomeProjectSection.h"
#include "src/presentation/ParsedFormatSection.h"
#include "src/infrastructure/ytdlp/CurrentVideoTitle.h"
#include "src/infrastructure/ytdlp/LocalOutputObservation.h"
#include "src/infrastructure/ytdlp/OfflinePlaylistEngineGate.h"
#ifndef NDEBUG
#include "src/infrastructure/BatchHistoryStore.h"
#include "src/infrastructure/ytdlp/ArchiveRequestEvidence.h"
#endif
#ifndef NDEBUG
#include "src/infrastructure/ytdlp/OptionalPlaylistPublish.h"
#endif
#if !defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE)
#include "src/presentation/OfflinePlaylistExpansionWindow.h"
#endif
#include "src/application/BatchUrlInput.h"
#include "src/application/HomeUrlInput.h"
#include "src/presentation/BatchInputConfirmation.h"
#include "src/presentation/QualityStartupDefault.h"
#include "src/presentation/ContainerStartupDefault.h"
#include "src/presentation/ModeStartupDefault.h"
#include "src/presentation/SubtitleStartupDefault.h"
#include "src/presentation/PostProcessingStartupDefault.h"
#include "src/presentation/PlaylistStartupDefault.h"
#include "src/presentation/ParsedFpsFilter.h"
#include "src/presentation/PendingBatchPanel.h"
#include "src/infrastructure/ytdlp/SingleInspectionCheck.h"
#include "src/infrastructure/ytdlp/BatchVideoAudioSelection.h"
#include "src/application/SingleUrlInput.h"
#include "src/presentation/UrlInputEdit.h"
#include "core/YtDlpEngine.h"
#include "core/YtDlpDownloadEngine.h"
#include "core/LogSanitizer.h"
#include "src/domain/FormatSelectionPolicy.h"
#include "src/infrastructure/ytdlp/ExactFormatPreparation.h"
#include "src/domain/DownloadOptionValidation.h"
#include "src/infrastructure/ytdlp/DownloadRequestCapture.h"
#include "src/infrastructure/ytdlp/DownloadAdmission.h"

#include <QApplication>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QClipboard>
#include <QInputDialog>
#include <QDialog>
#include <QPlainTextEdit>
#include "core/RuntimeLogWindow.h"
#include <QScrollBar>
#include <QMenuBar>
#include <QMenu>
#include <QSpinBox>
#include <QDateTime>
#include <QShortcut>
#include <QKeySequence>
#include <QTranslator>
#include <QLibraryInfo>
#include <QTimer>
#include <QUuid>
#include <QRandomGenerator>
#include <QUrl>
#include <QFile>
#include <QTemporaryDir>
#include <QFont>
#include <QFontDatabase>
#include <QFileDialog>
#include <QDir>
#include <QDebug>
#include <QSignalBlocker>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QColor>
#include <QBrush>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QStatusBar>
#include <QMessageBox>
#include <QStyle>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QListWidget>
#include <QListWidgetItem>
#include <QListView>
#include <QStackedWidget>
#include <QSizePolicy>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QFileInfo>
#include <QSettings>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wincrypt.h>
#ifndef NDEBUG
#include "src/infrastructure/ytdlp/OfflinePlaylistPublish.h"
#endif
#endif
#include <QScreen>
#include <QSize>

#include <algorithm>
#include <cmath>

// ============================================================
// Media Downloader
// Version: 0.5.4
// Qt: 6.8.3
// C++: C++20
//
// 主窗口与下载引擎集成
//
// - 视频解析
// - 16 列原始格式表格
// - 最高画质、FPS、码率自动选择
// - 手动 Format ID 选择
// - 下载目录选择
// - 异步下载
// - 进度、速度、ETA
// - 取消下载
//
// 当前阶段：单任务下载
// ============================================================

namespace
{

    using FormatSelectionPolicy::StreamKind;
    using FormatSelectionPolicy::streamKind;
    using FormatSelectionPolicy::effectiveHeight;
    using FormatSelectionPolicy::audioCandidate;
    using FormatSelectionPolicy::matchesFps;
    using FormatSelectionPolicy::videoBitrate;
    using FormatSelectionPolicy::betterAudio;

    QString kindText(StreamKind kind)
    {
        switch (kind)
        {
        case StreamKind::Muxed:
            return "完整音视频";
        case StreamKind::VideoOnly:
            return "独立视频流";
        case StreamKind::AudioOnly:
            return "独立音频流";
        default:
            return "类型待确认";
        }
    }

    QString textOrDash(const QString& text)
    {
        return text.trimmed().isEmpty() ? "--" : text;
    }

    QString formatFps(double fps)
    {
        if (fps <= 0)
            return "--";

        return QString::number(fps, 'f', 2)
            .replace(QRegularExpression(R"(\.?0+$)"), "")
            + " FPS";
    }

    QString formatBitrate(double kbps)
    {
        if (kbps <= 0)
            return "--";

        if (kbps >= 1000)
        {
            return QString("%1 Mbps")
                .arg(kbps / 1000, 0, 'f', 2);
        }

        return QString("%1 kbps")
            .arg(kbps, 0, 'f', 0);
    }

    QString formatSize(qint64 bytes)
    {
        if (bytes <= 0)
            return "--";

        const double value = static_cast<double>(bytes);

        if (value >= 1073741824.0)
        {
            return QString("%1 GB")
                .arg(value / 1073741824.0, 0, 'f', 2);
        }

        if (value >= 1048576.0)
        {
            return QString("%1 MB")
                .arg(value / 1048576.0, 0, 'f', 2);
        }

        if (value >= 1024.0)
        {
            return QString("%1 KB")
                .arg(value / 1024.0, 0, 'f', 2);
        }

        return QString("%1 B").arg(bytes);
    }

    QString formatDuration(qint64 seconds)
    {
        if (seconds < 0)
            return "未知";

        const qint64 h = seconds / 3600;
        const qint64 m = (seconds % 3600) / 60;
        const qint64 s = seconds % 60;

        if (h > 0)
        {
            return QString("%1:%2:%3")
                .arg(h, 2, 10, QChar('0'))
                .arg(m, 2, 10, QChar('0'))
                .arg(s, 2, 10, QChar('0'));
        }

        return QString("%1:%2")
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0'));
    }

    QString formatEta(qint64 seconds)
    {
        return seconds < 0
            ? "未知"
            : formatDuration(seconds);
    }

    QString formatSpeed(double bytesPerSecond)
    {
        if (bytesPerSecond <= 0)
            return "--";

        return formatSize(
            static_cast<qint64>(bytesPerSecond)
        ) + "/s";
    }

    constexpr int WorkbenchPageInset = 24;
    constexpr int WorkbenchPageTop = 16;

    QLabel* pageTitle(const QString& text)
    {
        auto* label = new QLabel(text);
        label->setObjectName("pageTitle");
        return label;
    }

    QLabel* mutedLabel(const QString& text)
    {
        auto* label = new QLabel(text);
        label->setObjectName("mutedText");
        label->setWordWrap(true);
        return label;
    }

    QLabel* sectionTitle(const QString& text)
    {
        auto* label = new QLabel(text);
        label->setObjectName("sectionTitle");
        return label;
    }

    QFrame* createCard()
    {
        auto* card = new QFrame;
        card->setObjectName("contentCard");
        card->setFrameShape(QFrame::NoFrame);
        return card;
    }

    QPushButton* primaryButton(const QString& text)
    {
        auto* button = new QPushButton(text);

        button->setObjectName("primaryButton");
        button->setMinimumSize(132, 50);
        button->setCursor(Qt::PointingHandCursor);
        button->setAttribute(Qt::WA_StyledBackground, true);

        return button;
    }

    QPushButton* secondaryButton(const QString& text)
    {
        auto* button = new QPushButton(text);
        button->setObjectName("secondaryButton");
        button->setMinimumHeight(46);
        button->setCursor(Qt::PointingHandCursor);
        return button;
    }

    QWidget* optionWidget(
        const QString& title,
        QComboBox*& combo,
        const QStringList& choices)
    {
        auto* widget = new QWidget;
        auto* layout = new QVBoxLayout(widget);

        layout->setContentsMargins(0, 0, 0, 5);
        layout->setSpacing(10);

        layout->addWidget(mutedLabel(title));

        combo = new QComboBox;
        combo->addItems(choices);
        combo->setFixedHeight(50);

        layout->addWidget(combo);

        return widget;
    }

    // ========================================================
    // 浏览器 Cookie 头 → Netscape cookies.txt
    //
    // 为减少泄露面：若能识别出已知站点的登录关键字段，
    // 只保留这些字段，丢弃埋点、指纹等无关项；
    // 无法识别时保留全部，避免破坏其它站点。
    // ========================================================

    // 登录所需的最小字段集合（大小写不敏感）。
    const QStringList& essentialCookieNames()
    {
        static const QStringList names = {
            QStringLiteral("SESSDATA"),
            QStringLiteral("bili_jct"),
            QStringLiteral("DedeUserID")
        };

        return names;
    }

    QString cookiesHeaderToNetscape(
        const QString& header,
        const QString& domain)
    {
        QString normalizedDomain = domain.trimmed();

        if (normalizedDomain.isEmpty())
            return QString();

        const bool includeSubdomains =
            normalizedDomain.startsWith('.');

        if (!includeSubdomains)
            normalizedDomain.prepend('.');

        QStringList names;
        QStringList values;

        for (const QString& rawPair : header.split(';'))
        {
            QString pair = rawPair.trimmed();

            // 允许直接粘贴整行 "Cookie: a=1; b=2"。
            if (pair.startsWith("Cookie:", Qt::CaseInsensitive))
                pair = pair.mid(7).trimmed();

            if (pair.isEmpty())
                continue;

            const int separator = pair.indexOf('=');

            if (separator <= 0)
                continue;

            const QString name = pair.left(separator).trimmed();
            const QString value = pair.mid(separator + 1).trimmed();

            if (name.isEmpty() || value.isEmpty())
                continue;

            names << name;
            values << value;
        }

        if (names.isEmpty())
            return QString();

        // 已知站点：只保留登录必需字段。
        const QStringList& essential = essentialCookieNames();

        bool hasEssential = false;

        for (const QString& name : names)
        {
            if (essential.contains(name, Qt::CaseInsensitive))
            {
                hasEssential = true;
                break;
            }
        }

        QStringList lines;

        lines << "# Netscape HTTP Cookie File";

        for (int i = 0; i < names.size(); ++i)
        {
            if (hasEssential &&
                !essential.contains(names.at(i), Qt::CaseInsensitive))
            {
                continue;
            }

            lines << QString(
                "%1\t%2\t/\tTRUE\t2147483647\t%3\t%4"
            )
            .arg(normalizedDomain)
            .arg(includeSubdomains ? "TRUE" : "FALSE")
            .arg(names.at(i))
            .arg(values.at(i));
        }

        if (lines.size() <= 1)
            return QString();

        return lines.join('\n') + '\n';
    }

    // ========================================================
    // 兼容"只复制了一个 Cookie 值"的用法
    //
    // 剪贴板里没有 name=value 结构时，按会话字段处理。
    // ========================================================

    QString prepareCookieHeader(const QString& text)
    {
        const QString trimmed = text.trimmed();

        if (trimmed.isEmpty())
            return trimmed;

        if (trimmed.contains('=') ||
            trimmed.contains(';') ||
            trimmed.startsWith("Cookie:", Qt::CaseInsensitive))
        {
            return trimmed;
        }

        return "SESSDATA=" + trimmed;
    }

    // ========================================================
    // 校验 Cookie 域名
    //
    // 同时用于防止把登录凭证误粘进"域名"输入框并写进设置。
    // ========================================================

    bool isPlausibleCookieDomain(const QString& domain)
    {
        if (domain.isEmpty() || domain.size() > 253)
            return false;

        static const QRegularExpression pattern(
            R"(^\.?[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\.[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?)+$)"
        );

        return pattern.match(domain).hasMatch();
    }

    // ========================================================
    // Cookie 加密存储（Windows DPAPI）
    //
    // 磁盘上只保存 CryptProtectData 产生的密文；
    // 只有当前 Windows 用户能解密，复制走文件也没用。
    // ========================================================

    // 已保存 Cookie 的最长保留天数，到期自动清除。
    constexpr int CookieMaxAgeDays = 7;

    // 与临时文件一致的"中性"后缀池。
    QString randomNeutralSuffix()
    {
        static const QStringList suffixes = {
            QStringLiteral(".cache"),
            QStringLiteral(".tmp"),
            QStringLiteral(".bin"),
            QStringLiteral(".dat"),
            QStringLiteral("")
        };

        return suffixes.at(
            QRandomGenerator::global()->bounded(
                static_cast<int>(suffixes.size())
            )
        );
    }

    // 生成随机文件名（混淆用途，不承载安全强度）。
    QString randomCookieFileName()
    {
        return QUuid::createUuid().toString(
            QUuid::WithoutBraces
        ) + randomNeutralSuffix();
    }

#ifndef NDEBUG
    QString homeExpansionFixture()
    {
        return qApp->property("r08HomeExpansionFixture").toString();
    }

    QString offlineExpansionFixtureProgram()
    {
        const QDir dir(QCoreApplication::applicationDirPath());
        const QFileInfo fixture(dir.filePath(QStringLiteral("r08_offline_expansion_fixture.exe")));
        return fixture.isFile() && !fixture.isSymLink() ? fixture.absoluteFilePath() : QString{};
    }

    QString publicBatchRoot()
    {
        return qApp->property("r08PublicBatchRoot").toString();
    }

    bool offlinePublishProfile()
    {
        return qApp->property("r08OfflinePublish").toBool();
    }

    QString homeTrialParent()
    {
        return qApp->property("r08HomeTrialParent").toString();
    }

    bool regularPublishFieldTrial()
    {
        return qApp->property("r08RegularPublishFieldTrial").toBool();
    }

    bool regularPublishProfile()
    {
        return qApp->arguments().size() == 1 || qApp->property("r08RegularPublishFixture").toBool();
    }

    QString regularPublishTempRoot()
    {
        const auto fixtureRoot = qApp->property("r08RegularPublishFixtureTemp").toString();
        return fixtureRoot.isEmpty() ? QDir::tempPath() : fixtureRoot;
    }

    QString optionalPublishParent()
    {
        return qApp->property("r08OptionalPublishParent").toString();
    }

    bool optionalPublishDirectoryValid(const QString& path)
    {
#ifdef Q_OS_WIN
        using Lease = YtDlpAdapter::OfflinePlaylistPublish::ExistingDestinationLease;
        const auto lease = qApp->property("r08OptionalLegacyDirectory").value<Lease>();
        return lease && lease->parentPath() == optionalPublishParent() && lease->targetPath() == path && lease->valid();
#else
        Q_UNUSED(path);
        return false;
#endif
    }

    bool publicBatchProfile()
    {
        return !publicBatchRoot().isEmpty() || !homeTrialParent().isEmpty();
    }

    bool acceptsPublicBatchOptions(const DownloadOptions& options)
    {
        return options.allowPlaylist && options.playlistLimit >= 0 && options.mode == DownloadMode::VideoOnly &&
            options.cookieBrowser.isEmpty() && !options.writeSubtitles && !options.writeAutoSubtitles &&
            !options.embedThumbnail && !options.embedMetadata;
    }
#endif

    QString cookieDataDir()
    {
#if !defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE)
        const auto fixtureDir = qApp->property("r08OfflineDataDir").toString();
        if (!fixtureDir.isEmpty())
            return QDir().mkpath(fixtureDir) ? fixtureDir : QString{};
#endif
        // 使用"本机应用数据目录"（非漫游目录），
        // 避免域环境下被同步到其它设备。
        QString dir =
            QStandardPaths::writableLocation(
                QStandardPaths::AppLocalDataLocation
            );

        if (dir.isEmpty())
        {
            dir = QStandardPaths::writableLocation(
                QStandardPaths::AppDataLocation
            );
        }

        if (dir.isEmpty())
            return QString();

        QDir().mkpath(dir);

        return dir;
    }

    // 隐藏文件属性：资源管理器默认不显示，降低被顺手发现的概率。
    void markFileHidden(const QString& path)
    {
#ifdef Q_OS_WIN
        const wchar_t* native =
            reinterpret_cast<const wchar_t*>(path.utf16());

        const DWORD attributes = GetFileAttributesW(native);

        if (attributes == INVALID_FILE_ATTRIBUTES)
            return;

        SetFileAttributesW(
            native,
            attributes | FILE_ATTRIBUTE_HIDDEN
        );
#else
        Q_UNUSED(path);
#endif
    }

    // 解析加密 Cookie 文件的保存路径。
    //
    // 文件名随机、后缀中性、带隐藏属性；真实路径记录在
    // cookies/dataFile 中，因此程序始终知道在哪，而按名字扫描
    // 的工具不会把注意力放在它上面。
    QString cookieDataPath()
    {
        const QString dir = cookieDataDir();

        if (dir.isEmpty())
            return QString();

        QSettings settings;

        QString stored =
            settings.value("cookies/dataFile").toString().trimmed();

        // 兼容旧版本固定文件名。
        if (stored.isEmpty())
        {
            const QString legacy =
                QDir(dir).filePath("cookies.dat");

            if (QFileInfo::exists(legacy))
                stored = legacy;
        }

        if (stored.isEmpty())
        {
            stored = QDir(dir).filePath(
                randomCookieFileName()
            );

            settings.setValue("cookies/dataFile", stored);
        }

        return stored;
    }

#ifdef Q_OS_WIN
    // 固定熵：即使同一 Windows 账户下的其它程序
    // 直接调用 DPAPI，也无法在没有该熵的情况下解密。
    DATA_BLOB cookieEntropy()
    {
        static const QByteArray key =
            QByteArrayLiteral("MediaDownloader|cookie|v1");

        DATA_BLOB blob{};

        blob.pbData = reinterpret_cast<BYTE*>(
            const_cast<char*>(key.constData())
        );

        blob.cbData = static_cast<DWORD>(key.size());

        return blob;
    }

    QByteArray protectCookieText(const QByteArray& plain)
    {
        if (plain.isEmpty())
            return QByteArray();

        DATA_BLOB input{};

        input.pbData = reinterpret_cast<BYTE*>(
            const_cast<char*>(plain.constData())
        );

        input.cbData = static_cast<DWORD>(plain.size());

        DATA_BLOB output{};

        DATA_BLOB entropy = cookieEntropy();

        if (!CryptProtectData(
            &input,
            L"MediaDownloader Cookie",
            &entropy,
            nullptr,
            nullptr,
            CRYPTPROTECT_UI_FORBIDDEN,
            &output))
        {
            return QByteArray();
        }

        const QByteArray encrypted(
            reinterpret_cast<const char*>(output.pbData),
            static_cast<int>(output.cbData)
        );

        LocalFree(output.pbData);

        return encrypted;
    }

    QByteArray unprotectCookieText(const QByteArray& encrypted)
    {
        if (encrypted.isEmpty())
            return QByteArray();

        DATA_BLOB input{};

        input.pbData = reinterpret_cast<BYTE*>(
            const_cast<char*>(encrypted.constData())
        );

        input.cbData = static_cast<DWORD>(encrypted.size());

        DATA_BLOB output{};

        // 先按带熵的新格式解密。
        DATA_BLOB entropy = cookieEntropy();

        BOOL ok = CryptUnprotectData(
            &input,
            nullptr,
            &entropy,
            nullptr,
            nullptr,
            CRYPTPROTECT_UI_FORBIDDEN,
            &output);

        // 失败时再尝试旧版本（无熵）的密文。
        if (!ok)
        {
            ok = CryptUnprotectData(
                &input,
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                CRYPTPROTECT_UI_FORBIDDEN,
                &output);
        }

        if (!ok)
            return QByteArray();

        const QByteArray plain(
            reinterpret_cast<const char*>(output.pbData),
            static_cast<int>(output.cbData)
        );

        LocalFree(output.pbData);

        return plain;
    }
#endif

    // 写入加密 Cookie 文件；返回是否成功。
    bool writeProtectedCookieFile(
        const QString& path,
        const QByteArray& plain)
    {
        if (path.isEmpty())
            return false;

#ifdef Q_OS_WIN
        const QByteArray encrypted =
            protectCookieText(plain);

        if (encrypted.isEmpty())
            return false;

        QFile file(path);

        if (!file.open(
            QIODevice::WriteOnly |
            QIODevice::Truncate))
        {
            return false;
        }

        file.write(encrypted);
        file.close();

        // 写入后立即设为隐藏，降低被顺手发现/批量扫描的概率。
        markFileHidden(path);

        return true;
#else
        Q_UNUSED(path);
        Q_UNUSED(plain);

        return false;
#endif
    }

    // 读取并解密 Cookie；失败返回空。
    QByteArray readProtectedCookieFile(const QString& path)
    {
        if (path.isEmpty())
            return QByteArray();

        QFile file(path);

        if (!file.open(QIODevice::ReadOnly))
            return QByteArray();

        const QByteArray encrypted = file.readAll();

        file.close();

#ifdef Q_OS_WIN
        return unprotectCookieText(encrypted);
#else
        Q_UNUSED(encrypted);

        return QByteArray();
#endif
    }

    // ========================================================
    // 覆盖写零后再删除
    //
    // NTFS 不保证物理擦除，但可以避免文件内容被简单恢复工具
    // 直接读出，属于力所能及的加固。
    // ========================================================

    void wipeAndRemoveFile(const QString& path)
    {
        if (path.isEmpty())
            return;

        QFile file(path);

        if (file.open(QIODevice::ReadWrite))
        {
            const qint64 size = file.size();

            if (size > 0)
            {
                const QByteArray zeros(4096, '\0');

                qint64 remaining = size;

                file.seek(0);

                while (remaining > 0)
                {
                    const qint64 chunk =
                        qMin<qint64>(remaining, zeros.size());

                    file.write(zeros.constData(), chunk);

                    remaining -= chunk;
                }

                file.flush();
            }

            file.close();
        }

        QFile::remove(path);
    }

    QTableWidgetItem* tableItem(const QString& text)
    {
        auto* item = new QTableWidgetItem(text);

        item->setTextAlignment(
            Qt::AlignLeft | Qt::AlignVCenter
        );

        item->setToolTip(text);

        return item;
    }

    QString loadApplicationFont()
    {
        const QString path =
            QDir(QCoreApplication::applicationDirPath())
            .filePath("resources/fonts/NotoSansSC[wght].ttf");

        const int id =
            QFontDatabase::addApplicationFont(path);

        if (id < 0)
        {
            qWarning() << "Font load failed:" << path;
            return "Segoe UI";
        }

        const QStringList families =
            QFontDatabase::applicationFontFamilies(id);

        return families.isEmpty()
            ? "Segoe UI"
            : families.first();
    }

    const VideoFormat* formatById(const VideoInfo& video, const QString& id)
    {
        if (id.isEmpty()) return nullptr;
        for (const VideoFormat& f : video.formats)
        {
            if (f.formatId == id)
                return &f;
        }

        return nullptr;
    }

    FormatSelectionPolicy::VideoAudioPlans currentVideoAudioPlans(const VideoInfo& video, const QComboBox* container)
    {
        return FormatSelectionPolicy::videoAudioPlans(video.formats,
            container ? ContainerStartupDefault::currentId(*container) : QStringLiteral("mp4"));
    }
}

// ============================================================
// 构造与析构
// ============================================================

YtdlpGuiRelease_2_0::YtdlpGuiRelease_2_0(QWidget* parent)
    : QMainWindow(parent)
{
    initializeWindow();
    initializePages();
    initializeStyle();
    initializeLogPanel();
#ifndef NDEBUG
    // The preview has no engine or persisted settings, even in the main window.
    if (!homeExpansionFixture().isEmpty())
    {
        statusBar()->showMessage(qApp->property("r08HomePublicCandidateDownload").toBool()
            ? QStringLiteral("R08 公开合集试用：展开和下载分别授权，不加入常规下载队列")
            : qApp->property("r08HomePublicMetadata").toBool()
            ? QStringLiteral("R08 元数据试用：确认后才联网，不下载、不入队")
            : QStringLiteral("R08 离线试用：不解析真实链接，不加入下载队列"));
        return;
    }
#endif
    initializeEngine();
    initializeDownloadEngine();

    m_downloadDirectory =
        QStandardPaths::writableLocation(
            QStandardPaths::DownloadLocation
        );

    if (m_downloadDirectory.isEmpty())
        m_downloadDirectory = QDir::homePath();

    // M1-1：启动时不清理其它执行留下的 Cookie 临时文件。
    // 设置中的路径和 cookie-* 名称都不能证明文件归属，
    // 也不能证明对应任务已经停止；递归删除可能误删文件，
    // 或破坏另一个程序实例正在使用的凭证。
    // 在实现归属校验和活跃租约检测之前，异常退出残留暂时保留。
    // 本实例正常任务结束时仍由 cleanupTempCookieFile() 清理。

#if !defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE)
    const auto isolatedOutput = qApp->property("r08NoArgsDefaultOutput").toString();
    if (!isolatedOutput.isEmpty()) m_downloadDirectory = isolatedOutput;
#endif
    // 恢复上次保存的下载目录、合并容器和下载类型。
    loadSettings();
    m_defaultDownloadDirectory = m_downloadDirectory;

    showDownloadOutputFolder(m_downloadDirectory);

    updateDownloadControls();

    statusBar()->showMessage(
        QString("V%1 | 下载功能已接入")
            .arg(QString::fromLatin1(APP_VERSION))
    );
}

YtdlpGuiRelease_2_0::~YtdlpGuiRelease_2_0()
{
    delete m_pendingCheck; // Stop the isolated child and discard its undelivered callback.
    const bool batchInspectionStopped = !m_batchSelection || m_batchSelection->stopAndWait();
    delete m_batchSelection;
    m_downloadSignalFence.invalidate();
    // M1-3：先销毁下载引擎，执行其现有进程停止和等待流程，
    // 再清理 Cookie，避免进程仍在使用文件时提前覆盖或删除。
    // 停止期间不再向正在析构的窗口发送完成通知或弹出对话框。
    if (m_downloadEngine)
    {
        QObject::disconnect(m_downloadEngine, nullptr, this, nullptr);
        delete m_downloadEngine;
        m_downloadEngine = nullptr;
    }

    // Do not remove an inspection-owned file unless the child is confirmed stopped.
    if (!batchInspectionStopped) return;
    if (m_inspectionOwnsCookie && m_ytdlpEngine && !m_ytdlpEngine->stopAndWait())
        return;
    cleanupTempCookieFile();
}

// ============================================================
// 读取上次保存的下载设置
//
// 恢复已保存的界面设置；
// 保存的目录不存在时保留系统默认目录，不创建目录。
// ============================================================

void YtdlpGuiRelease_2_0::loadSettings()
{
    QSettings settings;
    m_startupParsedFps = ParsedFpsFilter::loadStartupRate(settings);

    const QString directory =
        settings.value("download/directory")
        .toString()
        .trimmed();

    if (!directory.isEmpty() &&
        QFileInfo(directory).isDir())
    {
        m_downloadDirectory = directory;
    }

    if (m_qualityBox)
        QualityStartupDefault::restore(settings, *m_qualityBox);

    // 恢复时必须屏蔽信号：
    // 构造函数阶段表格与视频信息尚未就绪，
    // 此时不应触发格式筛选。
    if (m_containerBox)
        ContainerStartupDefault::restore(settings, *m_containerBox);

    if (m_modeBox)
        ModeStartupDefault::restore(settings, *m_modeBox);

    const auto subtitleDefaults = SubtitleStartupDefault::load(settings);
    if (m_subtitlesCheck)
        m_subtitlesCheck->setChecked(subtitleDefaults.subtitles);
    if (m_autoSubtitlesCheck)
        m_autoSubtitlesCheck->setChecked(subtitleDefaults.autoSubtitles);
    if (m_excludeLiveChatCheck)
        m_excludeLiveChatCheck->setChecked(subtitleDefaults.excludeLiveChat);
    if (m_subtitleLangsEdit)
        m_subtitleLangsEdit->setText(subtitleDefaults.languages);

    const auto postDefaults = PostProcessingStartupDefault::load(settings);
    if (m_embedThumbnailCheck)
        m_embedThumbnailCheck->setChecked(postDefaults.embedThumbnail);
    if (m_embedMetadataCheck)
        m_embedMetadataCheck->setChecked(postDefaults.embedMetadata);

    const auto playlistDefaults = PlaylistStartupDefault::load(settings);
    if (m_playlistCheck)
        m_playlistCheck->setChecked(playlistDefaults.allowPlaylist);
    if (m_playlistLimitSpin)
    {
        m_playlistLimitSpin->setValue(playlistDefaults.playlistLimit);
        m_playlistLimitSpin->setEnabled(playlistDefaults.allowPlaylist);
    }

#ifndef NDEBUG
    // This isolated test must not resolve, reserve or migrate an imported Cookie.
    // A reserved path is nonempty even in a fresh anonymous profile.
    if (publicBatchProfile() || offlinePublishProfile() || !optionalPublishParent().isEmpty() || regularPublishFieldTrial() ||
        qApp->property("r08RegularCandidatePublic").toBool()) return;
#endif
    // Cookie：加密文件固定在 AppData 下。
    m_cookieFile = cookieDataPath();

    // 兼容旧版本：以前保存的是明文 cookies.txt，
    // 或旧版本误存在 Roaming 下的 cookies.dat；
    // 启动时统一迁移到当前路径，原文件保留不动。
    const QString legacyPath =
        settings.value("download/cookieFile").toString().trimmed();

    const bool legacyIsPlainText =
        legacyPath.endsWith(".txt", Qt::CaseInsensitive);

    const bool legacyIsProtected =
        legacyPath.endsWith("cookies.dat", Qt::CaseInsensitive);

    if (!legacyPath.isEmpty() &&
        legacyPath.compare(m_cookieFile, Qt::CaseInsensitive) != 0 &&
        (legacyIsPlainText || legacyIsProtected) &&
        QFileInfo(legacyPath).isFile() &&
        !QFileInfo(m_cookieFile).isFile())
    {
        QByteArray legacyData;

        if (legacyIsPlainText)
        {
            QFile legacyFile(legacyPath);

            if (legacyFile.open(QIODevice::ReadOnly))
            {
                legacyData = legacyFile.readAll();

                legacyFile.close();
            }
        }
        else
        {
            legacyData = readProtectedCookieFile(legacyPath);
        }

        if (!legacyData.isEmpty() &&
            writeProtectedCookieFile(m_cookieFile, legacyData))
        {
            markCookieImported();
        }
    }

    // 到期自动清除，避免凭证长期留存。
    if (!m_cookieFile.isEmpty() &&
        QFileInfo(m_cookieFile).isFile())
    {
        const QDateTime importedAt = QDateTime::fromString(
            settings.value("cookies/importedAt").toString(),
            Qt::ISODate);

        if (!importedAt.isValid())
        {
            // 旧版本保存的文件没有时间戳，从现在开始计时。
            settings.setValue(
                "cookies/importedAt",
                QDateTime::currentDateTime().toString(Qt::ISODate)
            );
        }
        else if (importedAt.daysTo(
            QDateTime::currentDateTime()) >= CookieMaxAgeDays)
        {
            wipeAndRemoveFile(m_cookieFile);

            settings.remove("cookies/importedAt");

            m_cookieExpired = true;
        }
    }

    updateCookieStatusText();

    // 恢复上次使用的 Cookie 域名；
    // 只接受合法域名，避免把误粘进来的登录凭证长期留在设置里。
    if (m_cookieDomainEdit)
    {
        const QString savedDomain =
            settings.value("download/cookieDomain")
            .toString()
            .trimmed();

        if (isPlausibleCookieDomain(savedDomain))
        {
            const QSignalBlocker blocker(m_cookieDomainEdit);

            m_cookieDomainEdit->setText(savedDomain);
        }
        else if (!savedDomain.isEmpty())
        {
            // 旧版本可能保存过非域名的内容，直接清掉。
            settings.remove("download/cookieDomain");
        }
    }

    if (m_cookieBrowserBox)
    {
        const int browser =
            settings.value("download/cookieBrowser", 0).toInt();

        if (browser >= 0 &&
            browser < m_cookieBrowserBox->count())
        {
            const QSignalBlocker blocker(m_cookieBrowserBox);

            m_cookieBrowserBox->setCurrentIndex(browser);
        }
    }
}

// ============================================================
// 保存下载目录和登录相关偏好；下载参数的启动默认由各自按钮保存。
// ============================================================

void YtdlpGuiRelease_2_0::saveSettings()
{
    QSettings settings;

    settings.setValue("download/cookieFile", m_cookieFile);

    if (m_cookieBrowserBox)
    {
        settings.setValue(
            "download/cookieBrowser",
            m_cookieBrowserBox->currentIndex()
        );
    }

    if (m_cookieDomainEdit)
    {
        // 只保存合法域名；其它内容（例如误粘的登录凭证）不落盘。
        const QString domain =
            m_cookieDomainEdit->text().trimmed();

        if (isPlausibleCookieDomain(domain))
        {
            settings.setValue("download/cookieDomain", domain);
        }
        else
        {
            settings.remove("download/cookieDomain");
        }
    }
}

// ============================================================
// 删除本次下载临时解密的 Cookie 文件
//
// 下载进入传输阶段、任务结束、失败或取消时调用。
// 不会触碰加密的 cookies.dat 或用户自己的文件。
//
// 删除失败（文件仍被 yt-dlp 占用）时保留记录，
// 以便后续清理时重试，避免明文文件被永久遗留。
// ============================================================

void YtdlpGuiRelease_2_0::cleanupTempCookieFile()
{
    if (m_cookieTempFile.isEmpty() && m_cookieTempDir.isEmpty())
        return;

    if (!m_cookieTempFile.isEmpty())
        wipeAndRemoveFile(m_cookieTempFile);

    // 只删除位于系统临时目录下的任务目录，
    // 绝不删除其它位置（防止配置被篡改时误删用户文件）。
    bool dirGone = true;

    if (!m_cookieTempDir.isEmpty())
    {
        const QString tempRoot =
            QDir::cleanPath(QDir::tempPath());

        const QString dirPath =
            QDir::cleanPath(
                QFileInfo(m_cookieTempDir).absoluteFilePath()
            );

        const bool insideTemp =
            dirPath.startsWith(
                tempRoot + '/',
                Qt::CaseInsensitive
            );

        if (insideTemp && QDir(m_cookieTempDir).exists())
            QDir(m_cookieTempDir).removeRecursively();

        dirGone = !QDir(m_cookieTempDir).exists();
    }

    const bool fileGone =
        m_cookieTempFile.isEmpty() ||
        !QFileInfo::exists(m_cookieTempFile);

    if (!fileGone || !dirGone)
    {
        // 仍被占用：保留记录，下次清理继续尝试。
        return;
    }

    m_cookieTempFile.clear();
    m_cookieTempDir.clear();

    QSettings settings;
    settings.remove("cookies/tempDir");
}

// ============================================================
// 刷新设置页中的 Cookie 状态
// ============================================================

void YtdlpGuiRelease_2_0::updateCookieStatusText()
{
    if (!m_cookiePathInput)
        return;

    const bool saved =
        !m_cookieFile.isEmpty() &&
        QFileInfo(m_cookieFile).isFile();

    QString text;

    if (saved)
    {
        QSettings settings;

        const QDateTime importedAt = QDateTime::fromString(
            settings.value("cookies/importedAt").toString(),
            Qt::ISODate);

        int daysLeft = CookieMaxAgeDays;

        if (importedAt.isValid())
        {
            const int used = static_cast<int>(
                importedAt.daysTo(QDateTime::currentDateTime())
            );

            daysLeft = qBound(
                0,
                CookieMaxAgeDays - used,
                CookieMaxAgeDays
            );
        }

        text = QStringLiteral("已保存（%1 天后需重新导入）")
            .arg(daysLeft);
    }

    m_cookiePathInput->setText(text);

    if (saved)
    {
        m_cookiePathInput->setPlaceholderText(QString());
    }
    else if (m_cookieExpired)
    {
        m_cookiePathInput->setPlaceholderText(
            QStringLiteral(
                "已失效，请重新导入"
            )
        );
    }
    else
    {
        m_cookiePathInput->setPlaceholderText(
            QStringLiteral("尚未保存 Cookie")
        );
    }

    // 不显示任何保存路径：位置由程序内部管理。
    m_cookiePathInput->setToolTip(
        saved
        ? QStringLiteral("已保存，无需手动管理")
        : QString()
    );
}

// ============================================================
// 记录 Cookie 的导入时间
//
// 用于自动过期；每次成功导入后调用。
// ============================================================

void YtdlpGuiRelease_2_0::markCookieImported()
{
    ++m_importedCookieRevision;
    QSettings settings;

    settings.setValue(
        "cookies/importedAt",
        QDateTime::currentDateTime().toString(Qt::ISODate)
    );

    m_cookieExpired = false;
}

void YtdlpGuiRelease_2_0::updateCookieHint()
{
    if (!m_cookieHintLabel)
        return;

    const QString clipboard =
        QGuiApplication::clipboard()->text().trimmed();

    const bool looksLikeCookie =
        !clipboard.isEmpty() &&
        clipboard.contains('=') &&
        clipboard.size() < 20000;

    m_cookieHintLabel->setText(
        looksLikeCookie
        ? QStringLiteral(
            "剪贴板中检测到 Cookie，可直接点「从剪贴板导入」，"
            "或在任意页面按 Ctrl+Alt+C。"
        )
        : QStringLiteral(
            "用法：在已登录的浏览器中按 F12 → 「应用」→ 左侧 Cookie → "
            "选中目标站点，复制登录相关的会话字段值，"
            "回到这里点「从剪贴板导入」（或任意页面按 Ctrl+Alt+C）。\n"
            "「Cookie 域名」只填站点域名（如 .bilibili.com），"
            "不要把登录信息粘进域名框。"
        )
    );
}

// ============================================================
// 导入 Cookie 前的风险确认
//
// 只在用户主动发起导入时调用；首次导入必须确认，
// 确认结果记录在 cookies/riskAccepted。
// ============================================================

bool YtdlpGuiRelease_2_0::confirmCookieImport()
{
    QSettings settings;

    if (settings.value("cookies/riskAccepted", false).toBool())
        return true;

    QMessageBox box(this);

    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("导入登录信息的风险提示");
    box.setTextFormat(Qt::PlainText);

    box.setText(
        "导入 Cookie 等同于把该网站的登录状态交给本程序，"
        "请先了解风险：\n\n"
        "1. 泄露后果：取得该登录信息的人可以以你的身份使用该网站，"
        "可能查看或修改你的账号内容。\n"
        "2. 本机风险：以你的账户身份运行的其它程序，"
        "有可能读取本程序正在使用的登录信息，"
        "程序无法防御这类恶意程序。\n"
        "3. 使用建议：建议使用专用小号；不要在公共或共享电脑上导入；"
        "不用时请点「清除并删除」；在网站退出登录或改密码即可立即失效。\n"
        "4. 授权边界：本程序不会自动读取浏览器，也不会自动导入剪贴板；"
        "只有你点击导入按钮或按 Ctrl+Alt+C 时才会执行。\n\n"
        "是否继续导入？"
    );

    QPushButton* acceptButton =
        box.addButton(
            "我已了解，继续导入",
            QMessageBox::AcceptRole
        );

    QPushButton* cancelButton =
        box.addButton(
            "取消",
            QMessageBox::RejectRole
        );

    // 默认每次导入都提示；用户可主动选择不再提示。
    auto* dontAskAgain = new QCheckBox("以后不再提示（不推荐）");
    box.setCheckBox(dontAskAgain);

    box.setDefaultButton(cancelButton);
    box.setEscapeButton(cancelButton);

    box.exec();

    if (box.clickedButton() != acceptButton)
        return false;

    if (dontAskAgain->isChecked())
        settings.setValue("cookies/riskAccepted", true);

    return true;
}

// ============================================================
// 主窗口与导航
// ============================================================

void YtdlpGuiRelease_2_0::initializeWindow()
{
    setWindowTitle("Media Downloader");
    resize(1200, 760);
    setMinimumSize(900, 600);

    auto* central = new QWidget(this);
    central->setObjectName("centralRoot");

    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto* header = new QFrame(central);
    header->setObjectName("workbenchHeader");
    auto* top = new QHBoxLayout(header);
    top->setContentsMargins(19, 0, 19, 0);
    top->setSpacing(13);
    header->setFixedHeight(56);

    auto* mark = new QLabel(QStringLiteral("↓"), header);
    mark->setObjectName("workbenchMark");
    mark->setFixedSize(27, 27);
    mark->setAlignment(Qt::AlignCenter);
    auto* brand = new QLabel("Media Downloader");
    brand->setObjectName("brand");

    top->addWidget(mark);
    top->addWidget(brand);
    top->addStretch();
    // The native title bar already provides the window controls.

    root->addWidget(header);

    initializeNavigation();
    auto* workspace = new QHBoxLayout;
    workspace->setSpacing(0);
    auto* sidebar = new QFrame(central);
    sidebar->setObjectName("workbenchSidebar");
    sidebar->setFixedWidth(202);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(12, 17, 12, 20);
    sidebarLayout->setSpacing(6);
    auto* sidebarHeading = new QLabel(QStringLiteral("工作空间"), sidebar);
    sidebarHeading->setObjectName("workspaceNavHeading");
    sidebarLayout->addWidget(sidebarHeading);
    sidebarLayout->addWidget(m_navigation, 0);
    sidebarLayout->addStretch();
    auto* sidebarSummary = new QFrame(sidebar);
    sidebarSummary->setObjectName("workbenchSidebarSummary");
    auto* sidebarSummaryLayout = new QVBoxLayout(sidebarSummary);
    sidebarSummaryLayout->setContentsMargins(14, 12, 12, 12);
    sidebarSummaryLayout->setSpacing(5);
    auto* queueState = new QLabel(QStringLiteral("● 等待开始"));
    queueState->setObjectName("workbenchSidebarState");
    sidebarSummaryLayout->addWidget(queueState);
    auto* queuePolicy = new QLabel(QStringLiteral("任务调度：串行"));
    queuePolicy->setObjectName("workbenchSidebarPolicy");
    sidebarSummaryLayout->addWidget(queuePolicy);
    auto* queueSpeed = new QLabel(QStringLiteral("速度：--"));
    queueSpeed->setObjectName("workbenchSidebarSpeed");
    sidebarSummaryLayout->addWidget(queueSpeed);
    sidebarLayout->addWidget(sidebarSummary);
    workspace->addWidget(sidebar);

    m_pages = new QStackedWidget;
    m_pages->setObjectName("pageContainer");
    workspace->addWidget(m_pages, 1);
    root->addLayout(workspace, 1);

    setCentralWidget(central);

    connect(
        m_navigation,
        &QListWidget::currentRowChanged,
        this,
        &YtdlpGuiRelease_2_0::switchPage
    );
}

void YtdlpGuiRelease_2_0::initializeNavigation()
{
    m_navigation = new QListWidget;
    m_navigation->setObjectName("navigation");

    m_navigation->setViewMode(QListView::ListMode);
    m_navigation->setFlow(QListView::TopToBottom);
    m_navigation->setWrapping(false);
    m_navigation->setMovement(QListView::Static);
    m_navigation->setSpacing(0);

    m_navigation->setHorizontalScrollBarPolicy(
        Qt::ScrollBarAlwaysOff
    );

    m_navigation->setVerticalScrollBarPolicy(
        Qt::ScrollBarAlwaysOff
    );

    m_navigation->setFrameShape(QFrame::NoFrame);
    m_navigation->setFocusPolicy(Qt::StrongFocus);
    m_navigation->setAccessibleName(QStringLiteral("主导航"));
    m_navigation->setMinimumWidth(0);
    class NavigationDelegate final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;
        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            if (index.flags() & Qt::ItemIsSelectable || index.row() != 2)
            {
                QStyledItemDelegate::paint(painter, option, index);
                return;
            }
            painter->save();
            const auto bounds = option.rect.adjusted(10, 0, -10, 0);
            painter->setPen(QColor("#E0E7F0"));
            painter->drawLine(bounds.left(), bounds.top() + 7, bounds.right(), bounds.top() + 7);
            auto font = option.font;
            font.setPointSize(9);
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(QColor("#526176"));
            painter->drawText(bounds.adjusted(0, 11, 0, -2), Qt::AlignLeft | Qt::AlignVCenter,
                index.data(Qt::AccessibleTextRole).toString());
            painter->restore();
        }
    };
    m_navigation->setItemDelegate(new NavigationDelegate(m_navigation));

    for (const QString& name : {QStringLiteral("下载任务"), QStringLiteral("历史记录"),
         QStringLiteral("管理与诊断"), QStringLiteral("软件设置")})
    {
        auto* item = new QListWidgetItem(name, m_navigation);
        const bool heading = name == QStringLiteral("管理与诊断");
        item->setSizeHint(QSize(122, heading ? 48 : 42));
        if (heading)
        {
            item->setFlags(Qt::NoItemFlags);
            item->setData(Qt::AccessibleTextRole, name);
            item->setText(QString{});
            auto headingFont = m_navigation->font();
            headingFont.setPointSize(9);
            headingFont.setWeight(QFont::DemiBold);
            item->setFont(headingFont);
        }
    }
    m_navigation->setFixedHeight(190);

    m_navigation->setCurrentRow(0);
}

void YtdlpGuiRelease_2_0::initializePages()
{
    m_pages->addWidget(createHomePage());
    m_pages->addWidget(createHistoryPage());
#ifndef NDEBUG
    if (!homeExpansionFixture().isEmpty())
    {
        // Keep the real task view available to verify it stays empty.
        m_navigation->item(3)->setFlags(Qt::NoItemFlags);
        m_pages->setCurrentIndex(0);
        return; // Do not create credential controls or their window shortcut.
    }
#endif
    auto* settingsPage = createSettingsPage();
#ifndef NDEBUG
    if (publicBatchProfile() || offlinePublishProfile() || !optionalPublishParent().isEmpty() ||
        qApp->property("r08RegularPublishFixture").toBool()) settingsPage->setEnabled(false);
#endif
    m_pages->addWidget(settingsPage);
    m_pages->setCurrentIndex(0);
}

void YtdlpGuiRelease_2_0::switchPage(int index)
{
    const int pageIndex = index == 3 ? 2 : index;
    if (!m_pages || index < 0 || index >= m_navigation->count() || index == 2 || pageIndex >= m_pages->count())
    {
        return;
    }

    m_pages->setCurrentIndex(pageIndex);
#ifndef NDEBUG
    if (pageIndex == 1 && m_batchHistoryTable) refreshBatchHistory();
#endif
    statusBar()->showMessage(QStringLiteral("当前位置：") + m_navigation->item(index)->text());
}

// ============================================================
// 视频解析引擎
// ============================================================

void YtdlpGuiRelease_2_0::initializeEngine()
{
#ifndef NDEBUG
    if (qApp->property("r08RegularCandidatePublic").toBool()
#ifdef R08_HOME_EXPANSION_TEST_DRIVER
        || !qApp->property("r08NormalCandidateProgram").toString().isEmpty()
#endif
        )
    {
#ifdef R08_HOME_EXPANSION_TEST_DRIVER
        const auto localTool = qApp->property("r08RegularCandidateFixture").toString();
#else
        const auto localTool = QDir(QCoreApplication::applicationDirPath()).filePath("yt-dlp.exe");
#endif
        m_ytdlpEngine = new YtDlpEngine(this, localTool);
    }
    else
#endif
        m_ytdlpEngine = new YtDlpEngine(this);

    connect(
        m_ytdlpEngine,
        &YtDlpEngine::inspectionStarted,
        this,
        &YtdlpGuiRelease_2_0::handleInspectionStarted
    );

    connect(
        m_ytdlpEngine,
        &YtDlpEngine::inspectionFinished,
        this,
        &YtdlpGuiRelease_2_0::handleInspectionFinished
    );

    connect(
        m_ytdlpEngine,
        &YtDlpEngine::inspectionFailed,
        this,
        &YtdlpGuiRelease_2_0::handleInspectionFailed
    );

    connect(
        m_ytdlpEngine,
        &YtDlpEngine::diagnosticMessage,
        this,
        &YtdlpGuiRelease_2_0::handleDiagnosticMessage
    );
}

bool YtdlpGuiRelease_2_0::inspectionBusy() const
{
    return m_activePendingParse >= 0 || (m_ytdlpEngine && m_ytdlpEngine->isRunning());
}

void YtdlpGuiRelease_2_0::startPendingParsing(QList<int> rows)
{
    if (rows.isEmpty() || inspectionBusy() || m_batchQueue.running() || downloadSlotOccupied()) return;
    if (!m_ytdlpEngine || !m_ytdlpEngine->isAvailable())
    {
        QMessageBox::information(this, "无法解析视频", "找不到 yt-dlp，未启动解析。");
        return;
    }
    if (!m_pendingCheck)
        m_pendingCheck = new YtDlpAdapter::SingleInspectionCheck(m_ytdlpEngine->executablePath(), this);

    m_pendingParseRows = std::move(rows);
    parseNextPending();
}

void YtdlpGuiRelease_2_0::parseNextPending()
{
    using Check = YtDlpAdapter::SingleInspectionCheck;
    using State = PendingBatchPanel::ParseState;
    const auto urls = m_pendingBatchPanel->urls();
    while (!m_pendingParseRows.isEmpty())
    {
        const int row = m_pendingParseRows.takeFirst();
        if (row < 0 || row >= urls.size()) continue;
        const QUrl url(urls.at(row), QUrl::StrictMode);
        if (!url.isValid() || url.host().isEmpty() || url.authority().contains(u'@') ||
            (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http")))
        {
            m_pendingBatchPanel->setInspection(row, State::Failed);
            continue;
        }

        m_activePendingParse = row;
        m_pendingCheckId = QUuid::createUuid();
        if (m_pendingCheck->startWithMetadata(m_pendingCheckId, urls.at(row), 30000,
            [this, row](QUuid id, Check::Outcome outcome, const VideoInfo& info) {
                if (id != m_pendingCheckId) return;
                m_pendingCheckId = {};
                const State state = outcome == Check::Outcome::Parsed ? State::Parsed
                    : outcome == Check::Outcome::Cancelled ? State::Stopped : State::Failed;
                m_pendingBatchPanel->setInspection(row, state,
                    state == State::Parsed ? std::optional<VideoInfo>{info} : std::nullopt);
                parseNextPending();
            }))
        {
            ++m_inspectionLogSequence;
            appendLog("解析", QStringLiteral("开始解析待执行第 %1 项。").arg(row + 1), "INFO");
            m_pendingBatchPanel->setInspection(row, State::Parsing);
            m_pendingBatchPanel->setActiveInspection(row, true);
            updateDownloadControls();
            return;
        }
        m_pendingBatchPanel->setInspection(row, State::Failed);
    }
    m_pendingCheckId = {};
    m_activePendingParse = -1;
    m_pendingBatchPanel->setActiveInspection(-1, false);
    updateDownloadControls();
}

void YtdlpGuiRelease_2_0::showPendingFormats(int row)
{
    m_displayedPendingParse = row;
    const auto* inspection = m_pendingBatchPanel->inspection(row);
    m_inspectionInputUrl = row >= 0 ? m_pendingBatchPanel->urls().value(row) : QString{};
    m_inspectionCookieRevision.reset();
    m_hasVideoInfo = inspection && inspection->video.has_value();
    m_videoInfo = m_hasVideoInfo ? *inspection->video : VideoInfo{};
    clearFormatSelection();
    m_homeVideoCard->setVisible(m_hasVideoInfo);
    {
        const QSignalBlocker blocker(m_formatsTable);
        m_formatsTable->setRowCount(0);
    }
    m_addExactButton->setText(row >= 0 ? QStringLiteral("应用所选格式到任务") : QStringLiteral("添加当前精确格式"));
    if (m_hasVideoInfo)
    {
        displayVideoInfo(m_videoInfo);
        displayVideoFormats(m_videoInfo);
    }
    {
        const QSignalBlocker blocker(m_fpsBox);
        ParsedFpsFilter::reset(*m_fpsBox, m_videoInfo.formats, m_startupParsedFps);
    }
    applyFormatFilters();
    const auto saved = m_pendingBatchPanel->exactFormatId(row);
    for (int i = 0; !saved.isEmpty() && i < m_formatsTable->rowCount(); ++i)
    {
        if (!m_formatsTable->isRowHidden(i) && m_formatsTable->item(i, 0)->text() == saved)
        {
            m_formatsTable->selectRow(i);
            break;
        }
    }
    updateDownloadControls();
}

void YtdlpGuiRelease_2_0::startVideoInspection(bool useImportedCookie)
{
#ifndef NDEBUG
    if (publicBatchProfile() || offlinePublishProfile() || regularPublishFieldTrial()) return;
#endif
    if (!m_ytdlpEngine ||
        !m_ytdlpEngine->isAvailable())
    {
        QMessageBox::warning(
            this, "解析引擎不可用",
            "找不到 yt-dlp.exe，请检查 PATH。"
        );
        return;
    }

    if (inspectionBusy() || m_batchQueue.running() ||
        downloadSlotOccupied())
    {
        return;
    }

    const QString url = m_urlInput->text().trimmed();

    if (url.isEmpty())
    {
        QMessageBox::information(
            this, "提示", "请先输入视频链接。"
        );
        return;
    }
    if (singleUrlInput(url).isEmpty())
    {
        QMessageBox::information(this, "解析一个链接", "解析视频仅接受一个链接。\n多个链接请点击“添加待执行”，随后另行确认开始，逐链接自动选流。");
        return;
    }

    if (useImportedCookie)
    {
        const QUrl target(url, QUrl::StrictMode);
        if (!target.isValid() || target.scheme() != QStringLiteral("https") ||
            target.host().isEmpty() || !target.userInfo().isEmpty())
        {
            QMessageBox::information(this, "无法使用 Cookie 解析", "请使用不含账户信息的 HTTPS 视频链接。");
            return;
        }
        QMessageBox consent(QMessageBox::Question, "仅本次使用已导入 Cookie",
            QString("仅在本次解析中使用软件已保存的 Cookie（链接站点：%1）。\n"
                    "只解析，不下载；不会读取浏览器，也不会记住这次选择。").arg(target.host()),
            QMessageBox::NoButton, this);
        consent.setTextFormat(Qt::PlainText);
        auto* confirm = consent.addButton("使用 Cookie 解析", QMessageBox::AcceptRole);
        auto* cancel = consent.addButton("取消", QMessageBox::RejectRole);
        consent.setDefaultButton(cancel);
        consent.setEscapeButton(cancel);
        consent.exec();
        if (consent.clickedButton() != confirm || !canClearSavedCookie() ||
            m_urlInput->text().trimmed() != url)
            return;

        QString error;
        if (!prepareCookieForTask(error))
        {
            QMessageBox::warning(this, "无法使用 Cookie 解析", error);
            return;
        }
        if (m_cookieTempFile.isEmpty())
        {
            QMessageBox::information(this, "无法使用 Cookie 解析", "没有可用的已导入 Cookie。本次未启动解析。");
            return;
        }
        m_inspectionOwnsCookie = true;
    }

    m_pendingBatchPanel->table->clearSelection();
    m_displayedPendingParse = -1;
    m_addExactButton->setText(QStringLiteral("添加当前精确格式"));
    m_hasVideoInfo = false;
    m_videoInfo = VideoInfo{};

    clearFormatSelection();

    ParsedFpsFilter::reset(*m_fpsBox);

    {
        QSignalBlocker tableBlocker(m_formatsTable);
        m_formatsTable->setRowCount(0);
    }

    m_homeVideoCard->show();
    m_videoTitleLabel->setText("正在解析...");
    m_videoUploaderLabel->setText("上传者：--");
    m_videoDurationLabel->setText("时长：--");
    m_videoStatusLabel->setText("媒体类型：解析中");
    m_thumbnailLabel->setText("封面：等待获取");

    updateDownloadControls();

    ++m_inspectionLogSequence;
    appendLog("解析", "开始新的解析操作。", "INFO");
    m_inspectionInputUrl = url;
    m_inspectionCookieRevision = useImportedCookie ? std::optional<quint64>{m_importedCookieRevision} : std::nullopt;
    m_ytdlpEngine->inspect(url, m_inspectionOwnsCookie ? m_cookieTempFile : QString{});
}

void YtdlpGuiRelease_2_0::finishInspectionCookie()
{
    if (!m_inspectionOwnsCookie || m_ytdlpEngine->isRunning())
        return;
    m_inspectionOwnsCookie = false;
    cleanupTempCookieFile();
    if (!m_cookieTempDir.isEmpty() || !m_cookieTempFile.isEmpty())
        appendLog("解析", "临时登录信息尚未清理，后续任务将先重试清理。", "WARN");
}

void YtdlpGuiRelease_2_0::handleInspectionStarted()
{
    m_parseButton->setEnabled(false);
    m_parseButton->setText("正在解析...");

    updateDownloadControls();

    statusBar()->showMessage("正在解析视频...");
}

void YtdlpGuiRelease_2_0::handleInspectionFinished(
    const VideoInfo& info)
{
    finishInspectionCookie();
    m_parseButton->setText("解析视频");
    m_parseButton->setEnabled(true);

    m_videoInfo = info;
    m_hasVideoInfo = true;

    displayVideoInfo(info);
    displayVideoFormats(info);

    ParsedFpsFilter::reset(*m_fpsBox, info.formats, m_startupParsedFps);

    applyFormatFilters();
    updateDownloadControls();

    statusBar()->showMessage(
        QString("解析成功，共 %1 种格式")
        .arg(info.formats.size())
    );
}

void YtdlpGuiRelease_2_0::handleInspectionFailed(
    const QString& error)
{
    finishInspectionCookie();
    m_parseButton->setText("解析视频");
    m_parseButton->setEnabled(true);

    m_hasVideoInfo = false;
    m_videoInfo = VideoInfo{};

    clearFormatSelection();
    updateDownloadControls();

    m_videoStatusLabel->setText("媒体类型：解析失败");
    appendLog("解析", "解析失败；请查看本次退出代码及下方已脱敏错误。", "ERROR");
    appendLog("解析", error, "ERROR");

    // L1-2：错误弹窗也属于输出边界，不能显示原始认证参数。
    // 使用纯文本，避免将外部错误内容解释为富文本。
    QMessageBox dialog(this);
    dialog.setIcon(QMessageBox::Warning);
    dialog.setWindowTitle("解析失败");
    dialog.setTextFormat(Qt::PlainText);
    dialog.setText(LogSanitizer::sanitize(error));
    dialog.setStandardButtons(QMessageBox::Ok);
    dialog.exec();
}

void YtdlpGuiRelease_2_0::initializeLogPanel()
{
    auto* logWindow = new RuntimeLogWindow(this);
    m_logWindow = logWindow;
    // All open actions restore the visible line prefix as well as the window.
    const auto openLog = [logWindow] { logWindow->showLog(); };
    auto* button = new QPushButton("运行日志 ↗", this);
    button->setObjectName("openRuntimeLogButton");
    button->setToolTip("打开独立只读日志窗口；关闭窗口不会清空本次日志");
    auto* sidebar = findChild<QFrame*>(QStringLiteral("workbenchSidebar"));
    auto* sideLayout = static_cast<QVBoxLayout*>(sidebar->layout());
    sideLayout->insertWidget(sideLayout->count() - 2, button);
    connect(button, &QPushButton::clicked, logWindow, openLog);
    appendLog("系统", "日志窗口已就绪（只读、最多保留 20000 行，每行最多 4096 字符，不自动保存）。");
}

void YtdlpGuiRelease_2_0::appendLog(
    const QString& source, const QString& message, const QString& explicitLevel)
{
    if (!m_logWindow || message.isEmpty())
        return;
    const QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    QString operation = "-";
    if (source == "解析" && m_inspectionLogSequence != 0)
        operation = QString("P%1").arg(m_inspectionLogSequence, 3, 10, QChar('0'));
    else if ((source == "下载" || source == "下载诊断") && m_downloadLogSequence != 0)
        operation = QString("D%1").arg(m_downloadLogSequence, 3, 10, QChar('0'));
    const QStringList lines = LogSanitizer::sanitize(message).split('\n');

    for (const QString& line : lines)
    {
        QString payload = line.trimmed();
        if (payload.startsWith("[返回/下载] "))
            payload = payload.mid(QStringLiteral("[返回/下载] ").size()).trimmed();
        if (payload.isEmpty() || payload.compare("ERROR:", Qt::CaseInsensitive) == 0)
            continue;

        // Initial classification is inferred from existing messages, not a new
        // task state protocol. A RESULT can be a failed exit: inspect its value.
        QString level = "INFO";
        if (line.startsWith("WARNING:", Qt::CaseInsensitive))
            level = "WARN";
        else if (line.contains("ERROR:", Qt::CaseInsensitive) ||
            line.contains("失败") || line.contains("异常退出"))
            level = "ERROR";
        else if (line.contains("WARNING:", Qt::CaseInsensitive) ||
                 line.contains("警告"))
            level = "WARN";
        else if (line.contains("[命令/"))
            level = "COMMAND";
        else if (line.contains("[返回/"))
            level = "RESULT";
        else if (source.contains("诊断"))
            level = "DEBUG";

        // Explicit lifecycle severity survives removal of sensitive error text.
        if (!explicitLevel.isEmpty())
            level = explicitLevel;

        const QString bounded = line.size() > 4096
            ? line.left(4096) + QStringLiteral(" …[本行超长，显示已截断]")
            : line;
        const auto prefix = QString("[%1] [%2] [%3] [%4] ").arg(timestamp, level, source, operation);
        m_logWindow->appendLine(level, prefix + bounded, operation, prefix.size());
    }
}

void YtdlpGuiRelease_2_0::handleDiagnosticMessage(
    const QString& message)
{
    appendLog("解析", message);
    qInfo() << "[解析引擎]" << LogSanitizer::sanitize(message);
}

// ============================================================
// 视频信息
// ============================================================

void YtdlpGuiRelease_2_0::displayVideoInfo(
    const VideoInfo& info)
{
    m_videoTitleLabel->setText(
        info.title.isEmpty() ? "未知标题" : info.title
    );

    m_videoUploaderLabel->setText(
        "上传者：" +
        (info.uploader.isEmpty() ? "未知" : info.uploader)
    );

    m_videoDurationLabel->setText(
        "时长：" + formatDuration(info.duration)
    );

    QString type = "普通视频";

    if (info.isLive)
        type = "正在直播";
    else if (info.liveStatus == "is_upcoming")
        type = "预约直播";
    else if (info.liveStatus == "was_live")
        type = "直播回放";

    m_videoStatusLabel->setText("媒体类型：" + type);

    if (!info.thumbnail.isEmpty())
    {
        m_thumbnailLabel->setText(
            QString("封面地址：<a href=\"%1\">查看图片</a>")
            .arg(info.thumbnail.toHtmlEscaped())
        );

        m_thumbnailLabel->setTextFormat(Qt::RichText);
        m_thumbnailLabel->setOpenExternalLinks(true);
    }
    else
    {
        m_thumbnailLabel->setText("封面：暂无");
    }
}

void YtdlpGuiRelease_2_0::displayVideoFormats(
    const VideoInfo& info)
{
    QSignalBlocker blocker(m_formatsTable);

    m_formatsTable->setSortingEnabled(false);
    m_formatsTable->setRowCount(0);

    for (int index = 0; index < info.formats.size(); ++index)
    {
        const VideoFormat& f = info.formats.at(index);

        const int row = m_formatsTable->rowCount();
        m_formatsTable->insertRow(row);

        const qint64 bytes =
            f.fileSize > 0
            ? f.fileSize
            : f.approximateFileSize;

        QString resolution = textOrDash(f.resolution);

        if (resolution == "--" && effectiveHeight(f) > 0)
        {
            resolution =
                QString("%1P（推断）").arg(effectiveHeight(f));
        }

        const QStringList values = {
            textOrDash(f.formatId),
            resolution,
            formatFps(f.fps),
            formatBitrate(f.totalBitrate),
            formatBitrate(f.videoBitrate),
            formatBitrate(f.audioBitrate),
            textOrDash(f.videoCodec),
            textOrDash(f.audioCodec),
            f.audioSampleRate > 0
                ? QString("%1 Hz").arg(f.audioSampleRate)
                : "--",
            f.audioChannels > 0
                ? QString("%1 ch").arg(f.audioChannels)
                : "--",
            textOrDash(f.dynamicRange),
            textOrDash(f.protocol),
            textOrDash(f.audioLanguage),
            textOrDash(f.formatNote),
            textOrDash(f.extension.toUpper()),
            formatSize(bytes)
        };

        const StreamKind kind = streamKind(f);

        QColor background("#FFFFFF");

        if (kind == StreamKind::Muxed)
            background = QColor("#EDF6FF");
        else if (kind == StreamKind::AudioOnly)
            background = QColor("#F6F8FC");
        else if (kind == StreamKind::Unknown)
            background = QColor("#FFF9E9");

        for (int col = 0; col < values.size(); ++col)
        {
            auto* item = tableItem(values.at(col));
            item->setBackground(QBrush(background));
            m_formatsTable->setItem(row, col, item);
        }

        auto* idItem = m_formatsTable->item(row, 0);

        idItem->setData(Qt::UserRole, index);

        idItem->setToolTip(
            "Format ID：" + f.formatId +
            "\n类型：" + kindText(kind) +
            "\n识别高度：" +
            QString::number(effectiveHeight(f)) +
            "\nFPS：" + formatFps(f.fps) +
            "\nVBR：" + formatBitrate(f.videoBitrate)
        );

        // 解析出的所有格式默认显示。
        m_formatsTable->setRowHidden(row, false);
    }

    m_formatsTable->resizeRowsToContents();
}

// ============================================================
// 格式选择
// ============================================================

void YtdlpGuiRelease_2_0::clearFormatSelection()
{
    m_selectedFormatId.clear();
    m_manualFormatSelection = false;

    if (m_formatsTable)
    {
        QSignalBlocker blocker(m_formatsTable);
        m_formatsTable->clearSelection();
        m_formatsTable->setCurrentItem(nullptr);
    }

    if (m_selectedFormatLabel)
        m_selectedFormatLabel->setText("当前格式：尚未选择");
}

bool YtdlpGuiRelease_2_0::requiresOriginalAudio() const
{
    return ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::audioOnly &&
        m_requireOriginalAudioCheck && m_requireOriginalAudioCheck->isChecked();
}

void YtdlpGuiRelease_2_0::applyFormatFilters()
{
    if (!m_hasVideoInfo || !m_formatsTable)
        return;

    const int maxHeight = m_qualityBox->currentData().toInt();

    const double targetFps =
        m_fpsBox->currentData().toDouble();

    const int mode = ModeStartupDefault::currentCode(m_modeBox);

    {
        QSignalBlocker blocker(m_formatsTable);

        for (int row = 0;
            row < m_formatsTable->rowCount();
            ++row)
        {
            const auto* item =
                m_formatsTable->item(row, 0);

            if (!item)
                continue;

            const int index =
                item->data(Qt::UserRole).toInt();

            if (index < 0 ||
                index >= m_videoInfo.formats.size())
                continue;

            const VideoFormat& f =
                m_videoInfo.formats.at(index);

            const FormatSelectionPolicy::Criteria criteria{
                mode, maxHeight, targetFps, requiresOriginalAudio(), m_videoInfo.extractor
            };
            m_formatsTable->setRowHidden(
                row, !FormatSelectionPolicy::isVisible(f, criteria));
        }
    }

    m_manualFormatSelection = false;
    selectBestFormat();
}

int YtdlpGuiRelease_2_0::recommendedFormatIndex() const
{
    const FormatSelectionPolicy::Criteria criteria{
        ModeStartupDefault::currentCode(m_modeBox),
        m_qualityBox->currentData().toInt(),
        m_fpsBox->currentData().toDouble(),
        requiresOriginalAudio(), m_videoInfo.extractor
    };
    if (criteria.mode == ModeStartupDefault::videoAndAudio)
    {
        const auto plans = currentVideoAudioPlans(m_videoInfo, m_containerBox);
        return FormatSelectionPolicy::recommendedIndex(m_videoInfo.formats, criteria, &plans);
    }
    return FormatSelectionPolicy::recommendedIndex(m_videoInfo.formats, criteria);
}

void YtdlpGuiRelease_2_0::selectBestFormat()
{
    if (!m_hasVideoInfo || !m_formatsTable)
        return;

    // Recommendation is based on source data and criteria, not hidden UI rows.
    const int recommendedIndex = recommendedFormatIndex();
    int bestRow = -1;
    for (int row = 0; row < m_formatsTable->rowCount(); ++row)
    {
        const auto* item = m_formatsTable->item(row, 0);
        if (item && recommendedIndex >= 0 &&
            item->data(Qt::UserRole).toInt() == recommendedIndex)
        {
            bestRow = row;
            break;
        }
    }

    {
        QSignalBlocker blocker(m_formatsTable);

        m_formatsTable->clearSelection();
        m_formatsTable->setCurrentItem(nullptr);

        if (bestRow >= 0)
        {
            m_formatsTable->setCurrentCell(bestRow, 0);
            m_formatsTable->selectRow(bestRow);

            m_formatsTable->scrollToItem(
                m_formatsTable->item(bestRow, 0),
                QAbstractItemView::PositionAtCenter
            );
        }
    }

    m_manualFormatSelection = false;
    m_selectedFormatId.clear();

    if (bestRow >= 0)
    {
        const int index =
            m_formatsTable->item(bestRow, 0)
            ->data(Qt::UserRole).toInt();

        m_selectedFormatId =
            m_videoInfo.formats.at(index).formatId;
    }

    updateSelectedFormatInfo();
}

void YtdlpGuiRelease_2_0::handleFormatSelectionChanged()
{
    if (!m_hasVideoInfo || !m_formatsTable)
        return;

    const QModelIndexList rows =
        m_formatsTable->selectionModel()->selectedRows();

    if (rows.isEmpty())
        return;

    const int row = rows.first().row();

    if (m_formatsTable->isRowHidden(row))
        return;

    const auto* item = m_formatsTable->item(row, 0);

    if (!item)
        return;

    const int index =
        item->data(Qt::UserRole).toInt();

    if (index < 0 ||
        index >= m_videoInfo.formats.size())
        return;

    m_selectedFormatId =
        m_videoInfo.formats.at(index).formatId;

    m_manualFormatSelection = true;

    updateSelectedFormatInfo();
}

void YtdlpGuiRelease_2_0::updateSelectedFormatInfo()
{
    if (!m_selectedFormatLabel)
        return;

    const VideoFormat* f =
        formatById(m_videoInfo, m_selectedFormatId);

    if (!m_hasVideoInfo || !f)
    {
        m_selectedFormatLabel->setText(
            requiresOriginalAudio()
                ? "无法确认原声音轨。取消「只选有原声标记的音轨」后可手动选择。"
                : m_hasVideoInfo && ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::videoAndAudio
                    ? "当前条件下未找到可用的音视频组合。可调整画质、帧率或合并容器。"
                    : "当前格式：没有可用的选中格式"
        );

        updateDownloadControls();
        return;
    }

    const QString mode =
        m_manualFormatSelection
        ? "手动选择"
        : "自动选择";

    const QString resolution =
        effectiveHeight(*f) > 0
        ? QString("%1P").arg(effectiveHeight(*f))
        : textOrDash(f->resolution);

    QString text =
        QString(
            "%1 | Format ID：%2 | %3 | %4 | "
            "视频码率：%5 | %6"
        )
        .arg(mode)
        .arg(f->formatId)
        .arg(resolution)
        .arg(formatFps(f->fps))
        .arg(formatBitrate(videoBitrate(*f)))
        .arg(kindText(streamKind(*f)));

    if (ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::videoAndAudio)
    {
        const auto plans = currentVideoAudioPlans(m_videoInfo, m_containerBox);
        const auto plan = plans.constFind(f->formatId);
        if (m_displayedPendingParse < 0 && m_playlistCheck && m_playlistCheck->isChecked())
            text += QStringLiteral("\n精确音视频组合仅限单视频。请关闭「下载整个播放列表 / 频道」。");
        else if (plan == plans.constEnd() && m_manualFormatSelection &&
            FormatSelectionPolicy::canTryUnknownVideoAudio(m_videoInfo.formats, *f))
            text += QStringLiteral("\n音轨未确认。确认后可将原 Format ID 保存到待执行任务。");
        else if (plan == plans.constEnd())
            text += QStringLiteral("\n当前格式没有可确认的音视频组合，不能按精确格式下载或添加。");
        else if (plan.value().isEmpty())
            text += QStringLiteral("\n音视频组合：同一格式自带音轨（不强制转封装）");
        else
            text += QStringLiteral("\n音视频组合：独立音轨 ID %1").arg(plan.value());
    }
    m_selectedFormatLabel->setText(text);
    m_selectedFormatLabel->setToolTip(text);

    updateDownloadControls();
}

// ============================================================
// 下载引擎初始化
// ============================================================

void YtdlpGuiRelease_2_0::initializeDownloadEngine()
{
    // Revoke queued callbacks before disconnecting. Never synchronously delete
    // a sender that may still be on an emit stack (including a modal loop).
    m_downloadSignalFence.rotate();
    if (m_downloadEngine)
    {
        QObject::disconnect(m_downloadEngine, nullptr, this, nullptr);
        m_downloadEngine->deleteLater();
    }
    m_downloadEngine = new YtDlpDownloadEngine(this);

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::downloadStarted,
        this,
        m_downloadSignalFence.guard<>([this]() { handleDownloadStarted(); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::stateChanged,
        this,
        m_downloadSignalFence.guard<DownloadState>([this](DownloadState state) { handleDownloadStateChanged(state); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::progressChanged,
        this,
        m_downloadSignalFence.guard<const DownloadProgress&>([this](const DownloadProgress& progress) { handleDownloadProgress(progress); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::downloadFinished,
        this,
        m_downloadSignalFence.guard<const QString&>([this](const QString& file) { handleDownloadFinished(file); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::downloadFailed,
        this,
        m_downloadSignalFence.guard<const QString&>([this](const QString& error) { handleDownloadFailed(error); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::downloadCancelled,
        this,
        m_downloadSignalFence.guard<>([this]() { handleDownloadCancelled(); })
    );

    // 下载进程停止后，显示用户决策窗口
    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::downloadStoppedForDecision,
        this,
        m_downloadSignalFence.guard<>([this]() { handleDownloadStoppedForDecision(); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::logMessage,
        this,
        m_downloadSignalFence.guard<const QString&>([this](const QString& message) { handleDownloadLog(message); })
    );

    connect(
        m_downloadEngine,
        &YtDlpDownloadEngine::diagnosticMessage,
        this,
        m_downloadSignalFence.guard<const QString&>([this](const QString& message) { handleDownloadDiagnostic(message); })
    );
}

// ============================================================
// 开始真实下载
// ============================================================

// ============================================================
// 为当前任务准备 Cookie
//
// 单任务与批量任务共用；失败时通过 errorMessage 返回原因。
// ============================================================

bool YtdlpGuiRelease_2_0::prepareCookieForTask(QString& errorMessage)
{
    errorMessage.clear();
    cleanupTempCookieFile();

    // M1-4：清理失败时保留原有记录，不用新路径覆盖残留凭证的记录。
    if (!m_cookieTempFile.isEmpty() || !m_cookieTempDir.isEmpty())
    {
        errorMessage =
            "上一次任务的临时登录信息尚未清理成功。\n"
            "为避免遗留更多明文文件，本次不启动下载。\n"
            "请确认相关下载进程已退出，稍后重试。";

        return false;
    }

    if (m_cookieFile.isEmpty() ||
        !QFileInfo(m_cookieFile).isFile())
    {
        return true;
    }

    const QByteArray plain =
        readProtectedCookieFile(m_cookieFile);

    if (plain.isEmpty())
    {
        errorMessage =
            "已保存的 Cookie 无法用当前 Windows 账户解密。\n"
            "请在「设置」页重新导入。";

        return false;
    }

    // M1-5：由 Qt 独占创建新目录，不把已存在的随机路径视为创建成功。
    // 默认自动清理仅用于所有权交接前的退出路径。
    QTemporaryDir taskDirectory(
        QDir(QDir::tempPath()).filePath(
            QStringLiteral("MediaDownloader-cookie-XXXXXX")
        )
    );

    if (!taskDirectory.isValid())
    {
        errorMessage =
            "无法创建临时目录。请检查系统临时目录权限。";

        return false;
    }

    const QString taskDir = taskDirectory.path();
    const QString tempPath =
        QDir(taskDir).filePath(randomCookieFileName());

    // 交由现有任务清理流程管理，不能在本函数返回时自动删除。
    // yt-dlp 在启动后及收尾时仍可能需要访问 Cookie 文件。
    m_cookieTempDir = taskDir;
    taskDirectory.setAutoRemove(false);
    {
        QSettings settings;
        settings.setValue("cookies/tempDir", taskDir);
    }

    QFile tempFile(tempPath);

    // 不截断意外已存在的文件；只创建新文件。
    if (!tempFile.open(
        QIODevice::WriteOnly |
        QIODevice::NewOnly))
    {
        cleanupTempCookieFile();

        errorMessage =
            "无法创建临时登录信息文件。请检查系统临时目录权限。";

        return false;
    }

    m_cookieTempFile = tempPath;

    const qint64 written = tempFile.write(plain);
    const bool flushed = tempFile.flush();
    const bool writeSucceeded =
        written == plain.size() &&
        flushed &&
        tempFile.error() == QFileDevice::NoError;

    tempFile.close();

    if (!writeSucceeded)
    {
        cleanupTempCookieFile();

        errorMessage =
            "临时登录信息未能完整写入，本次不启动下载。\n"
            "请检查可用磁盘空间及目录权限。";

        return false;
    }

    return true;
}

// ============================================================
// 从链接框收集多个链接
// ============================================================

QStringList YtdlpGuiRelease_2_0::collectUrlBatch() const
{
    return m_urlInput ? parseHomeUrlInput(m_urlInput->text()).urls : QStringList{};
}

// ============================================================
// 批量下载使用的格式表达式
//
// 批量时各视频的 Format ID 不同，按"画质上限 + 下载类型"
// 生成通用表达式，由 yt-dlp 为每个视频各自匹配。
// ============================================================

QString YtdlpGuiRelease_2_0::buildBatchSelector() const
{
    const int maxHeight = m_qualityBox ? m_qualityBox->currentData().toInt() : 0;

    const int mode =
        ModeStartupDefault::currentCode(m_modeBox);

    const QString heightFilter =
        maxHeight > 0
        ? QString("[height<=%1]").arg(maxHeight)
        : QString();

    if (mode == ModeStartupDefault::audioOnly)
        return QStringLiteral("bestaudio/best");

    if (mode == ModeStartupDefault::videoOnly)
    {
        return maxHeight > 0
            ? QStringLiteral("bestvideo")
                + heightFilter
                + QStringLiteral("/best")
            : QStringLiteral("bestvideo/best");
    }

    if (maxHeight > 0)
    {
        return QStringLiteral("bestvideo")
            + heightFilter
            + QStringLiteral("+bestaudio/best")
            + heightFilter;
    }

    return QStringLiteral("bestvideo*+bestaudio/best");
}

// ============================================================
// Shared option values; each item reads its own current UI configuration.
// URL/format policy and task-scoped Cookie file are assigned by the caller.
// ============================================================

DownloadOptions YtdlpGuiRelease_2_0::readCommonDownloadOptions() const
{
    DownloadOptions options;
    options.outputDirectory = m_downloadDirectory;
    options.container = m_containerBox
        ? ContainerStartupDefault::currentId(*m_containerBox)
        : QStringLiteral("mp4");
    options.overwriteExisting = false;
    options.mergeAudioVideo = true;
    options.writeSubtitles = m_subtitlesCheck && m_subtitlesCheck->isChecked();
    options.writeAutoSubtitles = m_autoSubtitlesCheck && m_autoSubtitlesCheck->isChecked();
    options.subtitleLanguages = m_subtitleLangsEdit
        ? m_subtitleLangsEdit->text().trimmed()
        : QString();
    options.excludeLiveChat = m_excludeLiveChatCheck && m_excludeLiveChatCheck->isChecked();
    options.embedThumbnail = m_embedThumbnailCheck && m_embedThumbnailCheck->isChecked();
    options.embedMetadata = m_embedMetadataCheck && m_embedMetadataCheck->isChecked();
    options.allowPlaylist = m_playlistCheck && m_playlistCheck->isChecked();
    options.playlistLimit = options.allowPlaylist && m_playlistLimitSpin
        ? m_playlistLimitSpin->value()
        : 0;

    const int mode = ModeStartupDefault::currentCode(m_modeBox);
    if (mode == ModeStartupDefault::audioOnly)
        options.mode = DownloadMode::AudioOnly;
    else if (mode == ModeStartupDefault::videoOnly)
        options.mode = DownloadMode::VideoOnly;
    else
        options.mode = DownloadMode::VideoAndAudio;

    const int cookieBrowserIndex = m_cookieBrowserBox
        ? m_cookieBrowserBox->currentIndex()
        : 0;
    if (cookieBrowserIndex == 1)
        options.cookieBrowser = "firefox";
    else if (cookieBrowserIndex == 2)
        options.cookieBrowser = "edge";
    else if (cookieBrowserIndex == 3)
        options.cookieBrowser = "chrome";

    return options;
}

bool YtdlpGuiRelease_2_0::downloadSlotOccupied() const
{
    return m_downloadEngine && YtDlpAdapter::occupiesDownloadSlot(
        m_downloadEngine->isRunning(), m_downloadEngine->state());
}

bool YtdlpGuiRelease_2_0::canClearSavedCookie() const
{
    return YtDlpAdapter::canClearSavedCookie(
        inspectionBusy(),
        m_batchQueue.running(), downloadSlotOccupied());
}

bool YtdlpGuiRelease_2_0::matchesCurrentExactCookie(const DownloadRequests::DownloadRequest& request) const
{
    return YtDlpAdapter::exactCookieContextMatches(request, m_importedCookieRevision,
        !m_cookieFile.isEmpty() && QFileInfo(m_cookieFile).isFile());
}

static const QString& exactCookieMismatchMessage()
{
    static const QString message = QStringLiteral("已导入的 Cookie 在这次精确格式解析后发生变更或已不可用。请使用当前登录来源重新解析并选择格式；暂存的旧精确项目请重新添加，或恢复自动规则。");
    return message;
}

bool YtdlpGuiRelease_2_0::prepareDownloadRequest(
    const DownloadRequests::DownloadRequest& request, DownloadOptions& options, QString& errorMessage,
    bool reuseInspectionLogin, bool firefoxSelection)
{
    if (!matchesCurrentExactCookie(request))
    {
        errorMessage = exactCookieMismatchMessage();
        return false;
    }
    // Associate the immutable request with the current single/batch item before M1 IO.
    if (!m_batchQueue.bindCurrentRequest(request))
    {
        errorMessage = QStringLiteral("当前项目与下载请求不匹配，或请求已登记；未准备凭证或启动下载。");
        return false;
    }
    // Read back the captured value rather than remapping unrelated caller state.
    const auto captured = m_batchQueue.currentRequest();
    options = YtDlpAdapter::toDownloadOptions(*captured);
    if (m_batchQueue.batchMode() && m_batchAnonymous)
    {
        const auto selection = captured->selection();
        const auto* exact = std::get_if<DownloadRequests::ExactSelection>(&selection);
        if (!reuseInspectionLogin || firefoxSelection || !exact || exact->importedCookieRevision ||
            !options.cookieBrowser.isEmpty() || !options.cookieFile.isEmpty() || options.requireCookieFile)
        {
            errorMessage = QStringLiteral("匿名选流与下载的登录方式不匹配，本项未启动。");
            return false;
        }
        return true;
    }
#ifndef NDEBUG
    if (!optionalPublishParent().isEmpty() && !publicBatchProfile())
    {
        if (!optionalPublishDirectoryValid(options.outputDirectory) || !m_cookieFile.isEmpty() ||
            !options.cookieBrowser.isEmpty() || options.requireCookieFile || !options.cookieFile.isEmpty())
        {
            errorMessage = QStringLiteral("隔离原路径的目录或匿名条件已变化；未启动下载。");
            return false;
        }
        return true; // Same request mapping and selector, but no credential IO in this launcher.
    }
#endif
    if (firefoxSelection)
    {
        if (options.cookieBrowser != QStringLiteral("firefox") || options.formatExpression != QStringLiteral("-") ||
            QFileInfo(m_cookieFile).isFile())
        {
            if (errorMessage.isEmpty()) errorMessage = QStringLiteral("Firefox 登录来源不再符合本批授权。");
            return false;
        }
        return true;
    }
    if (reuseInspectionLogin)
    {
        // Do not re-prepare (which would delete the inspection's file), or
        // switch sources between inspection and download.
        const auto selection = captured->selection();
        const auto* exact = std::get_if<DownloadRequests::ExactSelection>(&selection);
        if (!exact || !options.cookieBrowser.isEmpty() ||
            (exact->importedCookieRevision && !QFileInfo(m_cookieTempFile).isFile()))
        {
            errorMessage = QStringLiteral("逐链接选流的登录来源不匹配。");
            return false;
        }
        if (exact->importedCookieRevision)
        {
            options.cookieFile = m_cookieTempFile;
            options.requireCookieFile = true;
        }
        return true;
    }
#ifndef NDEBUG
    if (publicBatchProfile() || offlinePublishProfile())
    {
        const bool expectedMarker = offlinePublishProfile()
            ? options.formatExpression == QLatin1StringView(YtDlpAdapter::OfflineBatchTransferMarker)
            : options.formatExpression.startsWith(QLatin1StringView(YtDlpAdapter::PublicBatchTransferMarker));
        const bool regularTrial = qApp->property("r08RegularHomePublish").toBool();
        const bool credentialPresent = regularTrial
            ? YtDlpAdapter::hasTrialCredentialEvidence(m_cookieFile, m_cookieTempFile, m_cookieTempDir)
            : !m_cookieFile.isEmpty();
        if (credentialPresent || !options.cookieBrowser.isEmpty() || !expectedMarker ||
            (regularTrial && !YtDlpAdapter::canOfferOptionalPlaylistPublish(options, {{options.url, std::nullopt}}, credentialPresent, regularPublishFieldTrial())))
        {
            errorMessage = QStringLiteral("此测试只允许匿名逐条目选流请求。");
            return false;
        }
        return true;
    }
#endif
    if (!prepareCookieForTask(errorMessage))
        return false;
    options.cookieFile = m_cookieTempFile;
    const auto selection = captured->selection();
    if (const auto* exact = std::get_if<DownloadRequests::ExactSelection>(&selection);
        exact && exact->importedCookieRevision)
    {
        options.cookieBrowser.clear();
        if (options.cookieFile.isEmpty())
        {
            errorMessage = exactCookieMismatchMessage();
            return false;
        }
    }
    return true;
}

void YtdlpGuiRelease_2_0::launchPreparedDownload(const DownloadOptions& options, std::optional<int> firefoxMaxHeight)
{
    // Only full new operations rotate the sender; resume keeps the same sender.
    // Admission has already been checked by the single/batch entry points.
    initializeDownloadEngine();
    m_downloadCompletionGate.begin();
    ++m_downloadLogSequence;
    appendLog("下载", "开始新的下载操作。", "INFO");
    m_currentVideoLabel->setText(YtDlpAdapter::currentVideoText({},
        m_batchQueue.batchMode() ? m_batchQueue.index() + 1 : 0,
        m_batchQueue.batchMode() ? m_batchQueue.total() : 0));
    m_currentVideoLabel->setToolTip("<qt>" + m_currentVideoLabel->text().toHtmlEscaped() + "</qt>");
#ifndef NDEBUG
    auto launchOptions = options;
    launchOptions.observeArchive = m_batchQueue.batchMode() && !isDedicatedR08Batch() &&
        qApp->property("g4RegularBatchHistory").toBool() && !options.allowPlaylist && !firefoxMaxHeight;
    m_downloadEngine->startDownload(launchOptions, firefoxMaxHeight);
#else
    m_downloadEngine->startDownload(options, firefoxMaxHeight);
#endif
}

// ============================================================
// 启动批量下载
// ============================================================

bool YtdlpGuiRelease_2_0::startBatchDownload(
    const QList<PendingDownloadItem>& items, std::optional<quint64> importedCookieRevision, bool firefoxAuthorized,
    bool homeTrial, bool anonymous)
{
    if (!m_downloadEngine ||
        downloadSlotOccupied() ||
        m_batchQueue.running() ||
        inspectionBusy())
    {
        QMessageBox::information(
            this,
            "下载进行中",
            "请等待当前下载或解析结束后再开始批量下载。"
        );
        return false;
    }
    if (items.isEmpty()) return false;
    if (anonymous && (homeTrial || isDedicatedR08Batch() || importedCookieRevision || firefoxAuthorized ||
        !YtDlpAdapter::supportsBatchVideoAudioSelection(readCommonDownloadOptions()) ||
        std::any_of(items.cbegin(), items.cend(), [](const PendingDownloadItem& item) {
            return item.exactRequest || !YtDlpAdapter::validBatchVideoAudioUrl(item.url);
        })))
    {
        QMessageBox::warning(this, "匿名批次未启动", "本批匿名下载仅支持普通单视频自动项，请核对链接和下载设置。");
        return false;
    }
    QString trialRoot;
#ifdef NDEBUG
    if (homeTrial) return false;
#else
    const auto optionalParent = optionalPublishParent();
    if (anonymous && !optionalParent.isEmpty()) return false;
#ifdef Q_OS_WIN
    const bool regularTrial = homeTrial && regularPublishProfile() && optionalParent.isEmpty() &&
        !publicBatchProfile() && !offlinePublishProfile();
#else
    const bool regularTrial = false;
#endif
    if (regularPublishFieldTrial() && !regularTrial) return false;
    if (!regularTrial && optionalParent.isEmpty() && homeTrial != !homeTrialParent().isEmpty()) return false;
    if (regularTrial && (importedCookieRevision || firefoxAuthorized ||
        !YtDlpAdapter::canOfferOptionalPlaylistPublish(readCommonDownloadOptions(), items,
            YtDlpAdapter::hasTrialCredentialEvidence(m_cookieFile, m_cookieTempFile, m_cookieTempDir), regularPublishFieldTrial()) ||
        !YtDlpAdapter::isLocalTrialTool(QCoreApplication::applicationDirPath(), m_downloadEngine->executablePath())))
    {
        QMessageBox::warning(this, "逐条目试用未启动", "匿名来源、批次参数或同目录工具已变化；未启动，待执行项目仍保留。");
        return false;
    }
    if (!optionalParent.isEmpty())
    {
        if (!optionalPublishDirectoryValid(m_downloadDirectory) ||
            (homeTrial && (importedCookieRevision || firefoxAuthorized ||
                !YtDlpAdapter::canOfferOptionalPlaylistPublish(readCommonDownloadOptions(), items, !m_cookieFile.isEmpty()))))
        {
            QMessageBox::warning(this, "隔离批次未启动", "目录或逐条目选流条件已变化；未启动，待执行项目仍保留。");
            return false;
        }
    }
    if (offlinePublishProfile())
    {
        const auto options = readCommonDownloadOptions();
        if (!acceptsPublicBatchOptions(options) || options.playlistLimit != 2 || !m_cookieFile.isEmpty() ||
            importedCookieRevision || firefoxAuthorized || std::any_of(items.cbegin(), items.cend(), [](const PendingDownloadItem& item) {
                return item.exactRequest || !YtDlpAdapter::isOfflineBatchTransferUrl(item.url);
            }))
        {
            QMessageBox::warning(this, "离线保存样例未启动", "仅接受指定合成链接、仅视频、列表上限 2，且不启用字幕、封面或元数据。待执行项目仍保留。");
            return false;
        }
    }
    if (publicBatchProfile() && (!acceptsPublicBatchOptions(readCommonDownloadOptions()) ||
        !m_cookieFile.isEmpty() || importedCookieRevision || firefoxAuthorized || items.size() > 2 ||
        std::any_of(items.cbegin(), items.cend(), [](const PendingDownloadItem& item) {
            return item.exactRequest || !YtDlpAdapter::isPublicPlaylistPreviewUrl(item.url);
        })))
    {
        QMessageBox::warning(this, "公开列表测试未启动", "仅接受 1 至 2 条公开 HTTPS 自动链接：匿名、仅视频、开启列表选项，且不启用字幕、封面或元数据。待执行项目仍保留。");
        return false;
    }
#endif
    bool hasAutomatic = false;
    for (const auto& item : items)
    {
        if (!validPendingItem(item)) return false;
        if (!item.exactRequest) hasAutomatic = true;
        else if (!matchesCurrentExactCookie(*item.exactRequest))
        {
            QMessageBox::warning(this, "精确格式需要重新解析", exactCookieMismatchMessage());
            return false; // Keep all checked rows staged; no queue has been registered.
        }
    }
    if (hasAutomatic)
    {
    using Login = YtDlpAdapter::BatchVideoAudioLogin;
    const auto login = anonymous ? Login::Anonymous :
        YtDlpAdapter::batchVideoAudioLogin(readCommonDownloadOptions(), QFileInfo(m_cookieFile).isFile());
    if ((login == Login::Imported && !importedCookieRevision) ||
        (login == Login::Firefox && !firefoxAuthorized) ||
        (importedCookieRevision && login != Login::Imported) || (firefoxAuthorized && login != Login::Firefox))
    {
        QMessageBox::warning(this, "需要确认本批登录来源", "本批未获得当前登录来源的选流授权，未启动；待执行项目仍保留。");
        return false;
    }
    if ((login == Login::Imported || login == Login::Firefox) &&
        std::any_of(items.cbegin(), items.cend(), [](const PendingDownloadItem& item) {
            return !item.exactRequest && !YtDlpAdapter::validBatchVideoAudioUrl(item.url, true);
        }))
    {
        QMessageBox::warning(this, "登录选流仅支持 HTTPS", "本批含不符合 HTTPS 要求的自动项，未启动；待执行项目仍保留。");
        return false;
    }
    const QString subtitleLanguages = m_subtitleLangsEdit
        ? m_subtitleLangsEdit->text().trimmed() : QString();
    if (!DownloadOptionValidation::isValidSubtitleLanguages(subtitleLanguages))
    {
        QMessageBox::warning(this, "字幕语言无效",
            "字幕语言只允许字母、数字、点、星号、逗号和连字符。\n例如：zh.*,en.*");
        return false;
    }
    if (m_downloadDirectory.isEmpty())
        m_downloadDirectory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (m_downloadDirectory.isEmpty())
    {
        m_downloadDirectory = QFileDialog::getExistingDirectory(this, "选择下载目录");
        if (m_downloadDirectory.isEmpty()) return false;
    }
    }
    if (importedCookieRevision && (*importedCookieRevision != m_importedCookieRevision || !QFileInfo(m_cookieFile).isFile()))
    {
        QMessageBox::warning(this, "登录来源已变更", "已导入的 Cookie 已变更或不可用。请重新确认批量下载；待执行项目仍保留。");
        return false;
    }
#ifndef NDEBUG
#ifdef Q_OS_WIN
    using Publish = YtDlpAdapter::OfflinePlaylistPublish;
    Publish::ExistingDestinationLease regularDestination;
#endif
    if (homeTrial)
    {
        const bool existingTarget = qApp->property("r08ExistingDestination").isValid();
#ifdef Q_OS_WIN
        if (existingTarget)
        {
            using Lease = YtDlpAdapter::OfflinePlaylistPublish::ExistingDestinationLease;
            const auto destination = qApp->property("r08ExistingDestination").value<Lease>();
            if (!destination || !destination->valid())
            {
                QMessageBox::warning(this, "试用保存未启动", "已有内容试用目录无效或身份已变化；未联网，待执行项目仍保留。");
                return false;
            }
        }
#endif
        trialRoot = regularTrial ? YtDlpAdapter::createRegularHomePublishDirectory(regularPublishTempRoot(), m_downloadDirectory) :
            YtDlpAdapter::createPublicBatchTrialDirectory(optionalParent.isEmpty() ? homeTrialParent() : optionalParent);
        if (trialRoot.isEmpty() || (!regularTrial && qApp->property("r08HomeTrialPublish").toBool() && !existingTarget &&
            !QDir(trialRoot).mkdir(QStringLiteral("final"))))
        {
            QMessageBox::warning(this, "逐条目选流试用未启动", "无法新建专用保存目录；未联网，待执行项目仍保留。");
            return false;
        }
#ifdef Q_OS_WIN
        if (regularTrial)
        {
            regularDestination = std::make_shared<Publish::ExistingDestination>(trialRoot, Publish::ExistingDestination::Child::Final);
            if (!regularDestination->valid())
            {
                QMessageBox::warning(this, "逐条目选流试用未启动", "无法绑定本批目录；未联网，待执行项目仍保留。");
                return false;
            }
        }
#endif
    }
#endif
    if (!m_batchQueue.beginPending(items)) return false;
#ifndef NDEBUG
    m_batchArchivePreview = {};
    m_crossBatchArchive = {};
#endif
    m_homeTrialBatchRoot = trialRoot;
#ifndef NDEBUG
    if (!optionalParent.isEmpty() && !homeTrial)
        appendLog("批量选流", QStringLiteral("本批未启用逐条目选流试用；使用原下载路径（隔离 legacy 目录）。"));
    if (homeTrial)
    {
        qApp->setProperty("r08PublicBatchRoot", trialRoot);
        if (regularTrial)
        {
#ifdef Q_OS_WIN
            qApp->setProperty("r08RegularPublishDestination", QVariant::fromValue(regularDestination));
#endif
            qApp->setProperty("r08RegularHomePublish", true);
            qApp->setProperty("r08HomeTrialPublish", true);
        }
        const bool stagedPublish = qApp->property("r08HomeTrialPublish").toBool();
        qApp->setProperty("r08PublicBatchShared", !stagedPublish);
        const bool existingTarget = qApp->property("r08ExistingDestination").isValid();
        appendLog("批量选流", (existingTarget ? QStringLiteral("试用暂存目录：%1；成品保存在试用父目录的 existing 子目录。") :
            stagedPublish ? QStringLiteral("无覆盖保存试用目录：%1；成品保存在 final 子目录。") :
            QStringLiteral("逐条目选流试用目录：%1")).arg(trialRoot));
    }
#endif
    m_batchImportedCookieRevision = importedCookieRevision;
    m_batchFirefoxAuthorized = firefoxAuthorized;
    m_batchAnonymous = anonymous;
    m_batchDispatchGate.begin();
    updateDownloadControls();
    startNextBatchItem();
    // Preparation failure after begin belongs to the execution queue, not staging.
    return true;
}

// ============================================================
// 启动队列中的下一个链接
// ============================================================

void YtdlpGuiRelease_2_0::scheduleNextBatchItem(int delayMs)
{
    if (!m_batchQueue.batchMode()) return;
    updateDownloadControls();
    const auto ticket = m_batchDispatchGate.schedule(m_batchQueue.index());
    if (!ticket) return;
    QTimer::singleShot(delayMs, this, [this, ticket = *ticket]
    {
        if (!m_batchQueue.batchMode() || !m_batchDispatchGate.consume(ticket, m_batchQueue.index())) return;
        startNextBatchItem();
    });
}

void YtdlpGuiRelease_2_0::startNextBatchItem()
{
    if (!m_batchQueue.batchMode() || m_batchQueue.index() < 0 || downloadSlotOccupied() ||
        !m_batchSelectionId.isNull())
        return;

    if (m_batchQueue.exhausted())
    {
        finishBatch();
        return;
    }

    DownloadOptions options;
    auto request = m_batchQueue.currentPreparedRequest();
    if (!request)
    {
        options = readCommonDownloadOptions();
        options.url = m_batchQueue.currentUrl();
        if (m_batchAnonymous)
        {
            options.cookieBrowser.clear();
            if (!YtDlpAdapter::supportsBatchVideoAudioSelection(options))
            {
                failBatchVideoAudioSelection(QStringLiteral("匿名批次的单视频条件已变化。"));
                return;
            }
            startBatchVideoAudioSelection(options, m_qualityBox ? m_qualityBox->currentData().toInt() : 0, std::nullopt);
            return;
        }
        const bool hasImportedCookie = !m_cookieFile.isEmpty() && QFileInfo(m_cookieFile).isFile();
        using Login = YtDlpAdapter::BatchVideoAudioLogin;
        const auto login = YtDlpAdapter::batchVideoAudioLogin(options, hasImportedCookie);
        const int maxHeight = m_qualityBox ? m_qualityBox->currentData().toInt() : 0;
#ifndef NDEBUG
        if (publicBatchProfile() || !m_homeTrialBatchRoot.isEmpty())
        {
            const auto root = publicBatchRoot();
            const auto optionalParent = optionalPublishParent();
            if (!optionalParent.isEmpty() && (!optionalPublishDirectoryValid(options.outputDirectory) ||
                root != m_homeTrialBatchRoot || QFileInfo(root).canonicalPath() != optionalParent ||
                !YtDlpAdapter::canOfferOptionalPlaylistPublish(options, {{options.url, std::nullopt}}, !m_cookieFile.isEmpty())))
            {
                failBatchVideoAudioSelection(QStringLiteral("逐条目试用条件或暂存目录已变化；本条不会回退到原路径。"));
                return;
            }
            const bool regularTrial = qApp->property("r08RegularHomePublish").toBool();
            const bool credentialPresent = regularTrial
                ? YtDlpAdapter::hasTrialCredentialEvidence(m_cookieFile, m_cookieTempFile, m_cookieTempDir)
                : !m_cookieFile.isEmpty();
            if (root.isEmpty() || ((!homeTrialParent().isEmpty() || regularTrial) && root != m_homeTrialBatchRoot) ||
                (regularTrial && (QFileInfo(root).canonicalPath() != YtDlpAdapter::regularHomePublishParent(regularPublishTempRoot(), options.outputDirectory) ||
                    !YtDlpAdapter::scanPlaylistOutput(root, root) ||
                    !YtDlpAdapter::canOfferOptionalPlaylistPublish(options, {{options.url, std::nullopt}}, credentialPresent, regularPublishFieldTrial()))) ||
                !acceptsPublicBatchOptions(options) || credentialPresent ||
                !YtDlpAdapter::isPublicPlaylistPreviewUrl(options.url))
            {
                failBatchVideoAudioSelection(QStringLiteral("不再符合匿名公开列表测试参数。"));
                return;
            }
            const QDir directory(root);
            const auto folder = QStringLiteral("链接-%1").arg(m_batchQueue.index() + 1);
            if (qApp->property("r08PublicBatchShared").toBool())
                options.outputDirectory = root;
            else
            {
                if (!directory.mkdir(folder))
                {
                    failBatchVideoAudioSelection(QStringLiteral("未能新建独立测试目录；不会复用已有文件夹。"));
                    return;
                }
                options.outputDirectory = directory.filePath(folder);
            }
            options.formatExpression = QString::fromLatin1(YtDlpAdapter::PublicBatchTransferMarker) + QString::number(maxHeight);
            if (const auto prepared = YtDlpAdapter::captureDownloadRequest(options))
                launchBatchRequest(*prepared);
            else
                failBatchVideoAudioSelection(QStringLiteral("无法冻结公开列表下载请求。"));
            return;
        }
        const auto optionalParent = optionalPublishParent();
        if (!optionalParent.isEmpty() && !optionalPublishDirectoryValid(options.outputDirectory))
        {
            failBatchVideoAudioSelection(QStringLiteral("原路径的隔离保存目录已变化；本条未启动。"));
            return;
        }
        if (!qApp->property("r08OfflineBatchTransferRoot").toString().isEmpty() &&
            (!options.allowPlaylist || options.playlistLimit != 2 || options.mode != DownloadMode::VideoOnly ||
             !options.cookieBrowser.isEmpty() || hasImportedCookie || !YtDlpAdapter::isOfflineBatchTransferUrl(options.url)))
        {
            failBatchVideoAudioSelection(QStringLiteral("本地文件样例只支持匿名、仅视频、列表上限 2 的指定链接。"));
            return;
        }
#endif
        if (m_batchFirefoxAuthorized)
        {
            if (login != Login::Firefox || !YtDlpAdapter::validBatchVideoAudioUrl(options.url, true))
            {
                failBatchVideoAudioSelection(QStringLiteral("Firefox 登录来源或 HTTPS 链接不再符合本批授权。"));
                return;
            }
            options.formatExpression = QStringLiteral("-"); // Bound to the engine's interactive R08 path only.
            if (const auto interactive = YtDlpAdapter::captureDownloadRequest(options))
                launchBatchRequest(*interactive, false, maxHeight);
            else
                failBatchVideoAudioSelection(QStringLiteral("无法冻结 Firefox 选流请求。"));
            return;
        }
        if (m_batchImportedCookieRevision && login != Login::Imported)
        {
            failBatchVideoAudioSelection(QStringLiteral("已导入 Cookie 不再符合本批授权。"));
            return;
        }
        if (m_batchImportedCookieRevision || login == Login::Anonymous)
        {
            startBatchVideoAudioSelection(options, maxHeight, m_batchImportedCookieRevision);
            return;
        }
        if (login == Login::Imported || login == Login::Firefox)
        {
            failBatchVideoAudioSelection(QStringLiteral("当前登录来源未获得本批选流授权。"));
            return;
        }
        options.formatExpression = buildBatchSelector();
#ifndef NDEBUG
        const auto transferRoot = qApp->property("r08OfflineBatchTransferRoot").toString();
        if (!transferRoot.isEmpty())
        {
            if (!options.allowPlaylist || options.playlistLimit != 2 || options.mode != DownloadMode::VideoOnly ||
                !options.cookieBrowser.isEmpty() || hasImportedCookie || options.embedThumbnail || options.embedMetadata ||
                options.writeSubtitles || options.writeAutoSubtitles || !YtDlpAdapter::isOfflineBatchTransferUrl(options.url))
            {
                failBatchVideoAudioSelection(QStringLiteral("本地文件样例只支持匿名、仅视频、列表上限 2 的指定链接。"));
                return;
            }
            const QDir root(transferRoot);
            const auto folder = QStringLiteral("链接-%1").arg(m_batchQueue.index() + 1);
            if (!root.mkdir(folder))
            {
                failBatchVideoAudioSelection(QStringLiteral("未能新建独立样例目录；不会复用已有文件夹。"));
                return;
            }
            options.outputDirectory = root.filePath(folder);
            options.formatExpression = QLatin1StringView(YtDlpAdapter::OfflineBatchTransferMarker);
        }
        else if (!qApp->property("r08OfflineDataDir").toString().isEmpty() &&
            options.allowPlaylist && options.playlistLimit == 2 && options.mode == DownloadMode::VideoOnly &&
            options.cookieBrowser.isEmpty() && !hasImportedCookie &&
            YtDlpAdapter::isOfflineInteractivePlaylistUrl(options.url))
            options.formatExpression = QLatin1StringView(YtDlpAdapter::OfflinePlaylistMarker);
#endif
        request = YtDlpAdapter::captureDownloadRequest(options);
    }
    if (!request)
    {
        m_batchQueue.settleFailure();
        QMessageBox::warning(this, "下载请求无效", "无法冻结本项目的下载参数，本项目未启动。");
        scheduleNextBatchItem(100);
        return;
    }
    launchBatchRequest(*request);
}

void YtdlpGuiRelease_2_0::failBatchVideoAudioSelection(const QString& reason)
{
    cleanupTempCookieFile(); // No running inspection here; terminal delivery has confirmed exit.
    appendLog("批量选流", QStringLiteral("第 %1 项：%2 未启动下载。").arg(m_batchQueue.index() + 1).arg(reason), "WARN");
    m_downloadStatusLabel->setText("状态：当前项选流失败");
    m_batchQueue.settleFailure();
    scheduleNextBatchItem(100);
}

void YtdlpGuiRelease_2_0::startBatchVideoAudioSelection(DownloadOptions options, int maxHeight,
    std::optional<quint64> importedCookieRevision)
{
    using Check = YtDlpAdapter::SingleInspectionCheck;
    if (!YtDlpAdapter::validBatchVideoAudioUrl(options.url, importedCookieRevision.has_value()) ||
        !m_ytdlpEngine || !m_ytdlpEngine->isAvailable())
    {
        failBatchVideoAudioSelection(importedCookieRevision
            ? QStringLiteral("登录选流仅接受不含账户信息的 HTTPS 链接，且需要 yt-dlp。")
            : QStringLiteral("链接不是受支持的 HTTP(S) 输入，或未找到 yt-dlp。"));
        return;
    }
    QString inspectionCookie;
    if (importedCookieRevision)
    {
        QString reason;
        if (*importedCookieRevision != m_importedCookieRevision || !QFileInfo(m_cookieFile).isFile() ||
            !prepareCookieForTask(reason) || !QFileInfo(m_cookieTempFile).isFile())
        {
            failBatchVideoAudioSelection(QStringLiteral("已导入 Cookie 已变更、不可用或无法准备临时文件。"));
            return;
        }
        inspectionCookie = m_cookieTempFile;
        options.cookieBrowser.clear();
    }
    if (!m_batchSelection) m_batchSelection = new Check(m_ytdlpEngine->executablePath(), this);
    m_batchSelectionId = QUuid::createUuid();
    m_batchSelectionCancelling = false;
    const int index = m_batchQueue.index();
    if (!m_batchSelection->startWithMetadata(m_batchSelectionId, options.url, 30000,
        [this, index, options, maxHeight, importedCookieRevision, inspectionCookie](QUuid id, Check::Outcome outcome, const VideoInfo& info) {
            if (id != m_batchSelectionId) return;
            m_batchSelectionId = {};
            if (!m_batchQueue.batchMode() || m_batchQueue.index() != index || m_batchQueue.currentUrl() != options.url)
                return;
            if (m_batchSelectionCancelling || outcome == Check::Outcome::Cancelled)
            {
                m_batchSelectionCancelling = false;
                cleanupTempCookieFile();
                finishBatchCancellation();
                return;
            }
            if (outcome != Check::Outcome::Parsed)
            {
                failBatchVideoAudioSelection(outcome == Check::Outcome::TimedOut
                    ? QStringLiteral("逐链接解析超时。") : QStringLiteral("未能解析出普通单视频格式。"));
                return;
            }
            const auto selected = YtDlpAdapter::resolveBatchVideoAudioSelection(options, info, maxHeight);
            if (importedCookieRevision && (inspectionCookie != m_cookieTempFile ||
                *importedCookieRevision != m_importedCookieRevision || !QFileInfo(inspectionCookie).isFile()))
            {
                failBatchVideoAudioSelection(QStringLiteral("解析与下载的登录上下文不再匹配。"));
                return;
            }
            const auto request = selected ? YtDlpAdapter::captureDownloadRequest(*selected, importedCookieRevision) : std::nullopt;
            if (!request)
            {
                failBatchVideoAudioSelection(options.mode == DownloadMode::AudioOnly ? QStringLiteral("没有可确认的音轨。") :
                    options.mode == DownloadMode::VideoOnly ? QStringLiteral("画质范围内没有可确认的视频流。") :
                    QStringLiteral("没有可确认的音视频组合。"));
                return;
            }
            QString streamSummary;
            if (options.mode == DownloadMode::VideoOnly)
            {
                const auto stream = std::find_if(info.formats.cbegin(), info.formats.cend(), [&](const VideoFormat& f) {
                    return f.formatId == selected->formatId;
                });
                streamSummary = stream != info.formats.cend() && FormatSelectionPolicy::streamKind(*stream) == FormatSelectionPolicy::StreamKind::Muxed
                    ? QStringLiteral("合一流，保留原音轨") : QStringLiteral("纯视频流，不配音轨");
            }
            else streamSummary = selected->audioFormatId.isEmpty() ? QStringLiteral("自带音轨")
                : QStringLiteral("独立音轨 ID %1").arg(selected->audioFormatId);
            if (options.mode == DownloadMode::AudioOnly)
                appendLog("批量选流", QStringLiteral("第 %1 项：音频来源 ID %2；提取音频。").arg(index + 1).arg(selected->audioFormatId), "INFO");
            else
                appendLog("批量选流", QStringLiteral("第 %1 项：视频 ID %2；%3。").arg(index + 1)
                    .arg(selected->formatId, streamSummary), "INFO");
            if (importedCookieRevision)
                appendLog("批量选流", QStringLiteral("第 %1 项：下载沿用本项解析的临时 Cookie，不读取浏览器。").arg(index + 1), "INFO");
            launchBatchRequest(*request, true, std::nullopt, &info);
        }, inspectionCookie))
    {
        m_batchSelectionId = {};
        failBatchVideoAudioSelection(QStringLiteral("无法登记逐链接解析。"));
        return;
    }
    appendLog("批量选流", (importedCookieRevision
        ? QStringLiteral("第 %1 项：使用已导入 Cookie 解析本链接。")
        : QStringLiteral("第 %1 项：开始解析本链接，不使用登录来源。")).arg(index + 1), "INFO");
    m_downloadStatusLabel->setText("状态：正在逐链接选流…");
    updateDownloadControls();
}

void YtdlpGuiRelease_2_0::launchBatchRequest(const DownloadRequests::DownloadRequest& request, bool reuseInspectionLogin,
    std::optional<int> firefoxMaxHeight, const VideoInfo* inspection)
{
    DownloadOptions options;
    QString cookieError;

    if (firefoxMaxHeight && (QFileInfo(m_cookieFile).isFile() || !m_batchFirefoxAuthorized))
    {
        failBatchVideoAudioSelection(QStringLiteral("Firefox 登录授权不再适用。"));
        return;
    }
    if (!prepareDownloadRequest(request, options, cookieError, reuseInspectionLogin, firefoxMaxHeight.has_value()))
    {
        if (reuseInspectionLogin || firefoxMaxHeight)
        {
            failBatchVideoAudioSelection(cookieError);
            return;
        }
        m_batchQueue.settleFailure();

        QMessageBox::warning(
            this,
            "无法准备 Cookie",
            cookieError
        );

        scheduleNextBatchItem(100);

        return;
    }

    showDownloadOutputFolder(options.outputDirectory);

    statusBar()->showMessage(
        QString("批量下载：第 %1/%2 个")
        .arg(m_batchQueue.index() + 1)
        .arg(m_batchQueue.total())
    );

    updateDownloadControls();

#ifndef NDEBUG
    if (inspection && !firefoxMaxHeight && !options.allowPlaylist && !isDedicatedR08Batch() &&
        qApp->property("g4RegularBatchHistory").toBool())
    {
        const auto key = YtDlpAdapter::playlistVideoKey(QJsonObject{
            {"extractor_key", inspection->extractorKey}, {"id", inspection->id}});
        QSettings historySettings(QSettings::defaultFormat(), QSettings::UserScope,
            QStringLiteral("MediaDownloader-x64-debug"), QStringLiteral("BatchHistory"));
        historySettings.setFallbacksEnabled(false);
        historySettings.sync();
        const auto diagnostic = [this](const QString& reason) {
            appendLog("跨批归档诊断", QStringLiteral("第 %1 项：%2。")
                .arg(m_batchQueue.index() + 1).arg(reason), "DEBUG");
        };
        if (historySettings.status() != QSettings::NoError)
            diagnostic(QStringLiteral("历史开关不可读"));
        else if (historySettings.value("enabled", true).toBool())
        {
            if (!key)
                diagnostic(QStringLiteral("解析未提供有效媒体身份"));
            else
            {
                using Lookup = BatchHistory::ArchiveLookup;
                QString recordedRequest;
                switch (BatchHistory::lookupArchive(qApp->property("g4BatchHistoryDirectory").toString(),
                    options.outputDirectory, *key, &recordedRequest))
                {
                case Lookup::Match:
                {
                    const auto currentRequest = YtDlpAdapter::archiveRequestEvidence(options);
                    const auto comparison = recordedRequest.isEmpty() || currentRequest.isEmpty()
                        ? QStringLiteral("请求证据不足，无法确认")
                        : recordedRequest == currentRequest ? QStringLiteral("记录请求一致") : QStringLiteral("记录请求不同");
                    appendLog("跨批归档", QStringLiteral("第 %1 项：同一保存目录有历史媒体记录；%2。未核验成品内容，仍按原流程下载。")
                        .arg(m_batchQueue.index() + 1).arg(comparison), "INFO");
                    break;
                }
                case Lookup::HistoryUnavailable: diagnostic(QStringLiteral("历史不可读")); break;
                case Lookup::ScopeNotRecorded: diagnostic(QStringLiteral("当前保存目录无归档证据")); break;
                case Lookup::MediaNotRecorded: diagnostic(QStringLiteral("同目录归档中未匹配解析身份")); break;
                case Lookup::FileUnverified: diagnostic(QStringLiteral("历史文件未通过属性复核")); break;
                }
            }
        }
    }
#else
    Q_UNUSED(inspection);
#endif
    launchPreparedDownload(options, firefoxMaxHeight);
}

// ============================================================
// 批量下载收尾
// ============================================================

void YtdlpGuiRelease_2_0::finishBatch()
{
    QString outcomes = batchOutcomeSummary(m_batchQueue) + batchReportedPathSummary(m_batchQueue);
#ifndef NDEBUG
    if (m_batchArchivePreview.distinct() > 0)
        outcomes += QStringLiteral("\n\n本批归档预览：不同媒体 %1 个，重复出现 %2 次（均按原流程执行）。")
            .arg(m_batchArchivePreview.distinct()).arg(m_batchArchivePreview.duplicates());
#endif
    const int total = m_batchQueue.total();
    const int succeeded = m_batchQueue.succeeded();
    const int failed = m_batchQueue.failed();
    if (!isDedicatedR08Batch() && m_recentBatchResult.capture(m_batchQueue))
    {
        if (m_recentBatchResultButton) m_recentBatchResultButton->setEnabled(true);
#ifndef NDEBUG
        const bool regularHistory = qApp->property("g4RegularBatchHistory").toBool();
        QSettings historySettings(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("MediaDownloader-x64-debug"), QStringLiteral("BatchHistory"));
        historySettings.setFallbacksEnabled(false);
        if (regularHistory) historySettings.sync();
        if (m_batchHistoryTable && (!regularHistory || (historySettings.status() == QSettings::NoError &&
            historySettings.value("enabled", true).toBool())))
        {
            BatchHistory::Entry entry{succeeded, failed, {}};
            if (qApp->property("g4RegularBatchHistory").toBool() && total <= BatchHistory::MaxDetailRows)
                entry.rows = m_recentBatchResult.rows();
            const auto directory = qApp->property("g4BatchHistoryDirectory").toString();
            const auto preview = regularHistory
                ? BatchHistory::appendWithPreview(directory, entry, m_crossBatchArchive, 250)
                : BatchHistory::PreviewResult{BatchHistory::append(directory, entry, 250), {}};
            const auto& result = preview.write;
            if (preview.matches)
                outcomes += QStringLiteral("\n\n跨批归档预览：同一保存目录命中历史媒体 %1 个（仅提示，不自动跳过）。")
                    .arg(*preview.matches);
            else if (regularHistory && result.status != BatchHistory::Status::Ok && m_batchArchivePreview.distinct() > 0)
                outcomes += QStringLiteral("\n\n跨批归档预览：批次历史未写入，未显示匹配结果。");
            m_batchHistoryWriteNotice.clear();
            if (result.status == BatchHistory::Status::Busy)
                m_batchHistoryWriteNotice = QStringLiteral("另一个实例正在写入历史；本批次未写入历史。");
            else if (result.status != BatchHistory::Status::Ok)
                m_batchHistoryWriteNotice = QStringLiteral("本批次未写入历史。");
            refreshBatchHistory();
        }
#endif
    }

#ifndef NDEBUG
    m_batchArchivePreview = {};
    m_crossBatchArchive = {};
#endif
    m_batchQueue.end();
    m_batchDispatchGate.end();
    m_batchImportedCookieRevision.reset();
    m_batchFirefoxAuthorized = false;
    m_batchAnonymous = false;
#ifndef NDEBUG
    if (!m_homeTrialBatchRoot.isEmpty())
    {
        m_homeTrialBatchRoot.clear();
        qApp->setProperty("r08PublicBatchRoot", {});
        qApp->setProperty("r08PublicBatchShared", {});
        if (qApp->property("r08RegularHomePublish").toBool())
        {
            qApp->setProperty("r08RegularHomePublish", {});
            qApp->setProperty("r08RegularPublishDestination", {});
            qApp->setProperty("r08HomeTrialPublish", {});
        }
    }
#endif

    updateDownloadControls();

    statusBar()->showMessage(
        QString("批量下载结束：成功 %1，失败 %2")
        .arg(succeeded)
        .arg(failed)
    );

    QMessageBox::information(
        this,
        "批量下载结束",
        QString("共 %1 个链接：\n成功 %2 个，失败 %3 个。")
        .arg(total)
        .arg(succeeded)
        .arg(failed) + outcomes
    );
}

// ============================================================
// 开始下载（单个任务）
// ============================================================

bool YtdlpGuiRelease_2_0::prepareSelectedOptions(DownloadOptions& options)
{
    if (!m_downloadEngine)
        return false;

    if (downloadSlotOccupied() || m_batchQueue.running())
        return false;

    if (inspectionBusy())
        return false;

    if (!m_hasVideoInfo)
    {
        QMessageBox::information(
            this, "提示", "请先解析视频。"
        );
        return false;
    }

    const VideoFormat* selected =
        formatById(m_videoInfo, m_selectedFormatId);

    if (!selected)
    {
        QMessageBox::warning(
            this, "格式选择",
            "没有找到当前选中的 Format ID。"
        );
        return false;
    }

    if (requiresOriginalAudio() && !FormatSelectionPolicy::isVisible(*selected,
        {ModeStartupDefault::audioOnly, 0, 0, true, m_videoInfo.extractor}))
    {
        QMessageBox::warning(this, "无法确认原声音轨", "当前格式没有可识别的原声标记，本次未准备下载。");
        return false;
    }

    const QString url = inspectedDownloadUrl(m_videoInfo.webpageUrl, m_inspectionInputUrl);

    if (url.isEmpty())
    {
        QMessageBox::warning(
            this, "链接错误", "视频链接为空。"
        );
        return false;
    }

    if (m_downloadDirectory.isEmpty())
    {
        m_downloadDirectory =
            QStandardPaths::writableLocation(
                QStandardPaths::DownloadLocation
            );
    }

    if (m_downloadDirectory.isEmpty())
    {
        m_downloadDirectory =
            QFileDialog::getExistingDirectory(
                this, "选择下载目录"
            );

        if (m_downloadDirectory.isEmpty())
            return false;
    }

    options = readCommonDownloadOptions();

    options.url = m_displayedPendingParse >= 0 ? m_inspectionInputUrl : url;
    if (m_displayedPendingParse >= 0)
    {
        options.allowPlaylist = false;
        options.playlistLimit = 0;
    }

    // 字幕语言会作为 --sub-langs 的参数值传给 yt-dlp，
    // 这里只允许语言标签常用字符，避免把选项误当参数。
    if (!DownloadOptionValidation::isValidSubtitleLanguages(options.subtitleLanguages))
    {
        QMessageBox::warning(
            this,
            "字幕语言无效",
            "字幕语言只允许字母、数字、点、星号、逗号和连字符。\n"
            "例如：zh.*,en.*"
        );

        return false;
    }

    const auto plans = options.mode == DownloadMode::VideoAndAudio
        ? currentVideoAudioPlans(m_videoInfo, m_containerBox) : FormatSelectionPolicy::VideoAudioPlans{};
    auto prepared = YtDlpAdapter::prepareExactFormat(options.mode, *selected, {}, &plans);
    if (options.mode == DownloadMode::VideoAndAudio && options.allowPlaylist)
    {
        QMessageBox::warning(this, "精确音视频组合仅限单视频", "请关闭「下载整个播放列表 / 频道」。");
        return false;
    }
    if (prepared.status == YtDlpAdapter::ExactPreparationStatus::NoVideoAudioPlan && m_manualFormatSelection &&
        YtDlpAdapter::prepareUnknownVideoAudioAttempt(m_videoInfo.formats, *selected, false).status ==
            YtDlpAdapter::ExactPreparationStatus::UnknownConsentNeeded)
    {
        const auto formatId = selected->formatId;
        const auto inspection = m_inspectionLogSequence;
        const auto row = m_displayedPendingParse;
        const auto cookieRevision = m_inspectionCookieRevision;
        if (QMessageBox::question(this, "音轨未确认",
            QStringLiteral("无法确认 Format ID %1 是否含音轨。保存后，执行时会只请求这一格式，"
                "可能没有声音。\n\n仍要将此格式保存到待执行任务吗？").arg(formatId),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
        if (inspection != m_inspectionLogSequence || row != m_displayedPendingParse ||
            cookieRevision != m_inspectionCookieRevision || !m_manualFormatSelection ||
            m_selectedFormatId != formatId || inspectionBusy() || downloadSlotOccupied() || m_batchQueue.running() ||
            ModeStartupDefault::currentCode(m_modeBox) != ModeStartupDefault::videoAndAudio ||
            (row < 0 && m_playlistCheck->isChecked())) return false;
        const auto* current = formatById(m_videoInfo, formatId);
        if (!current) return false;
        prepared = YtDlpAdapter::prepareUnknownVideoAudioAttempt(m_videoInfo.formats, *current, true);
        options.mergeAudioVideo = false;
    }
    if (prepared.status == YtDlpAdapter::ExactPreparationStatus::NoVideoAudioPlan)
    {
        QMessageBox::warning(this, "没有可确认的音视频组合", "请改选含音轨的格式，或调整合并输出容器。");
        return false;
    }
    options.formatId = prepared.formatId;
    options.audioFormatId = prepared.audioFormatId;
    options.streamEvidence = prepared.evidence;
    if (options.mode == DownloadMode::AudioOnly)
    {
        if (prepared.status == YtDlpAdapter::ExactPreparationStatus::AudioMismatch)
        {
            QMessageBox::warning(
                this,
                "音频格式不匹配",
                "当前选中的格式没有明确的音频流。\n"
                "请切换到「仅音频」，并选择音频格式。"
            );
            return false;
        }

    }
    else if (options.mode == DownloadMode::VideoOnly)
    {
        if (prepared.status == YtDlpAdapter::ExactPreparationStatus::VideoMismatch)
        {
            QMessageBox::warning(
                this, "视频格式不匹配",
                "当前选中的格式不是已识别的视频流。"
            );
            return false;
        }

        if (prepared.status == YtDlpAdapter::ExactPreparationStatus::MuxedVideoNotice)
        {
            QMessageBox::information(
                this,
                "完整音视频格式",
                "你选择的是「仅视频」，但当前 Format ID "
                "本身已经包含音轨。\n\n"
                "这个阶段会下载原始格式，不会自动去除音轨。"
            );
        }
    }

    return true;
}

void YtdlpGuiRelease_2_0::addSelectedToPending()
{
    if (m_displayedPendingParse < 0 && m_playlistCheck && m_playlistCheck->isChecked())
    {
        QMessageBox::information(this, "精确格式仅限单视频", "请关闭播放列表后再添加精确格式，避免把本视频ID用于其他视频。");
        return;
    }
    const int row = m_displayedPendingParse;
    DownloadOptions options;
    if (!prepareSelectedOptions(options)) return;
    const auto request = YtDlpAdapter::captureDownloadRequest(options, m_inspectionCookieRevision);
    if (request && !matchesCurrentExactCookie(*request))
    {
        QMessageBox::warning(this, "精确格式需要重新解析", exactCookieMismatchMessage());
        return;
    }
    const bool applied = request && (row >= 0
        ? m_pendingBatchPanel->setExact(row, *request)
        : m_pendingBatchPanel->appendExact(*request));
    if (!applied)
        QMessageBox::warning(this, "未保存精确格式", "当前请求无法应用，已有项目保持不变。");
    else if (row >= 0)
        statusBar()->showMessage(QStringLiteral("已将所选格式应用到待执行第 %1 项").arg(row + 1), 4000);
}

// ============================================================
// 用户点击取消下载
//
// 先停止下载进程，不立即显示确认窗口。
// 等待下载引擎报告进程已停止。
// ============================================================

void YtdlpGuiRelease_2_0::cancelCurrentDownload()
{
    if (!m_batchSelectionId.isNull())
    {
        if (m_batchSelectionCancelling) return;
        // No modal event loop: a terminal result already queued must not launch a download.
        m_batchSelectionCancelling = true;
        m_batchSelection->cancel(m_batchSelectionId);
        m_downloadStatusLabel->setText("状态：正在停止逐链接解析…");
        updateDownloadControls();
        return;
    }
    if (!m_downloadEngine ||
        !m_downloadEngine->isRunning())
    {
        return;
    }

    // 防止用户重复点击
    m_cancelDownloadButton->setEnabled(false);

#ifndef NDEBUG
    if (publicBatchProfile() || offlinePublishProfile())
    {
        const auto identity = m_downloadSignalFence.identity();
        if (QMessageBox::question(this, offlinePublishProfile() ? QStringLiteral("取消离线保存样例") : QStringLiteral("取消公开列表测试"), "结束本批并保留已有文件？此测试不提供续传。",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes ||
            identity.expired() || !m_downloadEngine->isRunning())
        {
            updateDownloadControls();
            return;
        }
    }
#endif

    // 更新界面状态
    m_downloadStatusLabel->setText(
        "状态：正在停止下载..."
    );

    // 请求停止下载进程
    // 停止完成后，下载引擎会发送
    // downloadStoppedForDecision() 信号
    m_downloadEngine->stopForDecision();
}

// ============================================================
// 下载进程停止后，询问用户如何处理
// ============================================================

void YtdlpGuiRelease_2_0::
handleDownloadStoppedForDecision()
{
    if (!m_downloadEngine)
    {
        return;
    }

#ifndef NDEBUG
    if (publicBatchProfile() || offlinePublishProfile())
    {
        // The isolated test engine never opens a populated directory for resume.
        m_downloadEngine->confirmStoppedDownloadCancellation();
        return;
    }
#endif
    QMessageBox dialog(this);

    dialog.setIcon(QMessageBox::Question);
    dialog.setWindowTitle("下载已停止");

    dialog.setText(
        "当前 yt-dlp 下载进程已停止。\n\n"
        "请选择下一步操作："
    );

    dialog.setInformativeText(
        "继续下载：尝试从已有数据续传。\n"
        "确认取消：结束当前任务并保留已下载文件。\n\n"
        "本次操作不会删除任何文件。"
    );

    // 继续下载按钮
    QPushButton* resumeButton =
        dialog.addButton(
            "继续下载",
            QMessageBox::AcceptRole
        );

    // 确认取消按钮
    QPushButton* cancelButton =
        dialog.addButton(
            "确认取消（保留文件）",
            QMessageBox::RejectRole
        );

    // 默认选择确认取消
    dialog.setDefaultButton(cancelButton);
    dialog.setEscapeButton(cancelButton);

    // A modal loop can dispatch other callbacks. Do not act on a replacement
    // engine if this decision's sender was retired while the dialog was open.
    const auto decisionIdentity = m_downloadSignalFence.identity();
    dialog.exec();
    if (decisionIdentity.expired())
        return;

    if (dialog.clickedButton() == resumeButton)
    {
        // 尝试从保留的文件续传
        m_downloadEngine->resumeStoppedDownload();
    }
    else
    {
        // 确认取消，但不删除文件
        m_downloadEngine
            ->confirmStoppedDownloadCancellation();
    }

    updateDownloadControls();
}

void YtdlpGuiRelease_2_0::handleDownloadStarted()
{
    // 注意：这里不能删除临时 Cookie 文件。
    // 进程刚创建时 yt-dlp 可能还没读取 --cookies，
    // 过早删除（或写零覆盖）会导致登录态失效、字幕下载失败。
    // 出现进度也不代表 Cookie 文件不再使用；收尾阶段仍可能读写。
    // 正常任务在结束、失败或确认取消后清理，窗口析构时先销毁引擎。

    m_downloadStatusLabel->setText("状态：正在下载");

    updateDownloadControls();

    statusBar()->showMessage(
        "yt-dlp 下载进程已启动"
    );
}

void YtdlpGuiRelease_2_0::handleDownloadStateChanged(
    DownloadState state)
{
    switch (state)
    {
    case DownloadState::Idle:
        m_downloadStatusLabel->setText("状态：空闲");
        break;

    case DownloadState::Preparing:
        m_downloadStatusLabel->setText("状态：准备中");
        break;

    case DownloadState::Downloading:
        m_downloadStatusLabel->setText("状态：正在下载");
        break;

    case DownloadState::PostProcessing:
        m_downloadStatusLabel->setText(
            "状态：正在合并或后处理"
        );
        break;

    case DownloadState::Completed:
        m_downloadStatusLabel->setText("状态：已完成");
        break;

    case DownloadState::Failed:
        m_downloadStatusLabel->setText("状态：下载失败");
        break;

    case DownloadState::Cancelled:
        m_downloadStatusLabel->setText("状态：已取消");
        break;

    case DownloadState::StoppingForDecision:
        m_downloadStatusLabel->setText(
            "状态：正在停止下载..."
        );
        break;

    case DownloadState::AwaitingDecision:
        m_downloadStatusLabel->setText(
            "状态：等待用户决定"
        );
        break;

    }

    updateDownloadControls();
}

void YtdlpGuiRelease_2_0::handleDownloadProgress(
    const DownloadProgress& progress)
{
    // 注意：这里不能删除临时 Cookie 文件。
    // 实测把删除提前到"出现下载进度"时，B 站字幕阶段仍会失败
    // （yt-dlp 在收尾阶段可能还需要重新读取 Cookie 文件）。
    // 删除统一放在任务结束、失败、取消与析构时进行。

    auto currentVideo = YtDlpAdapter::currentVideoText(progress.currentTitle,
        m_batchQueue.batchMode() ? m_batchQueue.index() + 1 : 0,
        m_batchQueue.batchMode() ? m_batchQueue.total() : 0,
        progress.currentPlaylistIndex);
    if (!progress.offlinePlaylistAttribution.isEmpty())
        currentVideo += QStringLiteral("\n") + progress.offlinePlaylistAttribution;
    m_currentVideoLabel->setText(currentVideo);
    m_currentVideoLabel->setToolTip("<qt>" + m_currentVideoLabel->text().toHtmlEscaped() + "</qt>");
    if (m_queueOverview)
        m_queueOverview->updateCurrentTitle(m_batchQueue, progress.currentTitle);

    if (auto* panel = findChild<QWidget*>(QStringLiteral("workbenchExecutionPanel")))
        static_cast<CurrentQueuePanel*>(panel)->setWorkbenchProgress(m_batchQueue.index(),
            progress.state == DownloadState::Downloading && progress.percentage >= 0
                ? static_cast<int>(std::clamp(progress.percentage, 0.0, 100.0)) : -1,
            formatSpeed(progress.speedBytesPerSecond));

    // The execution row only reports transfer progress while downloading.
    if (progress.state == DownloadState::PostProcessing)
    {
        m_downloadSpeedLabel->setText("速度：--");
        m_downloadEtaLabel->setText("剩余时间：未知");

        if (!progress.statusText.isEmpty())
        {
            m_downloadStatusLabel->setText(
                "状态：" + progress.statusText
            );
        }

        return;
    }

    m_downloadSpeedLabel->setText(
        "速度：" +
        formatSpeed(progress.speedBytesPerSecond)
    );
    if (auto* speed = findChild<QLabel*>(QStringLiteral("workbenchSidebarSpeed")))
        speed->setText(m_downloadSpeedLabel->text());

    m_downloadEtaLabel->setText(
        "剩余时间：" +
        formatEta(progress.etaSeconds)
    );

    if (progress.state == DownloadState::Downloading && progress.percentage >= 0)
    {
        const int percent = static_cast<int>(std::clamp(progress.percentage, 0.0, 100.0));
        m_downloadStatusLabel->setText(QStringLiteral("状态：下载中 %1%").arg(percent));
    }
    else if (!progress.statusText.isEmpty())
    {
        m_downloadStatusLabel->setText(
            "状态：" + progress.statusText
        );
    }
}

bool YtdlpGuiRelease_2_0::isDedicatedR08Batch() const
{
#ifndef NDEBUG
    return publicBatchProfile() || !m_homeTrialBatchRoot.isEmpty() ||
        !qApp->property("r08OfflineBatchTransferRoot").toString().isEmpty();
#else
    return false;
#endif
}

std::optional<BatchDownloadQueue::PathReports> YtdlpGuiRelease_2_0::batchPathReports() const
{
    if (isDedicatedR08Batch()) return std::nullopt;
    auto paths = m_downloadEngine->reportedOutputPaths();
    auto observation = LocalOutputObservation::inspect(
        m_downloadEngine->currentOptions().outputDirectory, paths);
    return BatchDownloadQueue::PathReports{std::move(paths),
        m_downloadEngine->outputPathReportsTruncated(), std::move(observation)};
}

void YtdlpGuiRelease_2_0::handleDownloadFinished(
    const QString& outputFile)
{
    // Settle before cleanup, counters or modal dialogs. Duplicates of any
    // terminal kind must not clean or advance this operation a second time.
    if (!m_downloadEngine || !m_downloadCompletionGate.consume())
        return;
    cleanupTempCookieFile();

    // 批量模式：不逐个弹窗，直接进入下一个。
    if (m_batchQueue.batchMode())
    {
        auto reports = batchPathReports();
#ifndef NDEBUG
        if (reports)
            if (const auto key = m_downloadEngine->archiveObservation().eligible(
                    reports->paths, reports->localStatus, reports->truncated))
            {
                m_batchArchivePreview.record(*key);
                const auto& options = m_downloadEngine->currentOptions();
                m_crossBatchArchive.record(*key, options.outputDirectory, reports->paths.first(),
                    YtDlpAdapter::archiveRequestEvidence(options));
            }
#endif
        m_batchQueue.settleSuccess(std::move(reports));

        m_downloadStatusLabel->setText(
            QString("状态：第 %1/%2 个已完成")
            .arg(m_batchQueue.index())
            .arg(m_batchQueue.total())
        );

        scheduleNextBatchItem(300);

        return;
    }

    if (m_batchQueue.running())
    {
        m_batchQueue.settleSuccess();
        m_batchQueue.end();
    }
    updateDownloadControls();

    m_downloadStatusLabel->setText("状态：下载完成");
    m_downloadSpeedLabel->setText("速度：--");
    m_downloadEtaLabel->setText("剩余时间：0:00");

    QString message = "下载任务已完成。";

    if (!outputFile.isEmpty())
    {
        message += "\n\n文件位置：\n" + outputFile;
    }
    else
    {
        message +=
            "\n\nyt-dlp 未报告最终文件路径，"
            "请检查下载目录。";
    }

    statusBar()->showMessage("下载完成");

    QMessageBox::information(
        this,
        QString::fromUtf8("下载完成"),
        message
    );
}

void YtdlpGuiRelease_2_0::handleDownloadFailed(
    const QString& error)
{
    if (!m_downloadEngine || !m_downloadCompletionGate.consume())
        return;
    cleanupTempCookieFile();
    appendLog("下载", "下载任务失败；错误详情已脱敏，已有文件按原流程保留。", "ERROR");
    // Recent output has already been streamed into the panel; keep its replay
    // in the failure dialog, not again in the live log.
    appendLog("下载", error.section("\n\n最近输出：\n", 0, 0), "ERROR");

    // 批量模式：记录失败并继续下一个，不逐个弹窗。
    if (m_batchQueue.batchMode())
    {
        m_batchQueue.settleFailure(batchPathReports());

        m_downloadStatusLabel->setText(
            QString("状态：第 %1/%2 个失败，继续下一个")
            .arg(m_batchQueue.index())
            .arg(m_batchQueue.total())
        );

        scheduleNextBatchItem(300);

        return;
    }

    if (m_batchQueue.running())
    {
        m_batchQueue.settleFailure();
        m_batchQueue.end();
    }
    updateDownloadControls();

    m_downloadStatusLabel->setText("状态：下载失败");
    m_downloadSpeedLabel->setText("速度：--");

    statusBar()->showMessage("下载失败");

    QMessageBox::warning(
        this, "下载失败", error
    );
}

void YtdlpGuiRelease_2_0::handleDownloadCancelled()
{
    if (!m_downloadEngine || !m_downloadCompletionGate.consume())
        return;
    cleanupTempCookieFile();

    if (m_batchQueue.batchMode())
    {
        finishBatchCancellation();
        return;
    }

    m_batchQueue.end(); // Cancellation discards unsettled state; never count it as failure.
    updateDownloadControls();

    m_downloadStatusLabel->setText("状态：下载已取消");
    m_downloadSpeedLabel->setText("速度：--");
    m_downloadEtaLabel->setText("剩余时间：--");

    statusBar()->showMessage("下载已取消");
}

void YtdlpGuiRelease_2_0::finishBatchCancellation()
{
    const QString summary = batchCancellationSummary(m_batchQueue);
#ifndef NDEBUG
    m_batchArchivePreview = {};
    m_crossBatchArchive = {};
#endif
    m_batchQueue.end();
    m_batchDispatchGate.end();
    m_batchImportedCookieRevision.reset();
    m_batchFirefoxAuthorized = false;
    m_batchAnonymous = false;
#ifndef NDEBUG
    if (!m_homeTrialBatchRoot.isEmpty())
    {
        m_homeTrialBatchRoot.clear();
        qApp->setProperty("r08PublicBatchRoot", {});
        qApp->setProperty("r08PublicBatchShared", {});
        if (qApp->property("r08RegularHomePublish").toBool())
        {
            qApp->setProperty("r08RegularHomePublish", {});
            qApp->setProperty("r08RegularPublishDestination", {});
            qApp->setProperty("r08HomeTrialPublish", {});
        }
    }
#endif
    updateDownloadControls();
    m_downloadStatusLabel->setText("状态：批量下载已取消");
    statusBar()->showMessage("批量下载已取消");
    QMessageBox::information(this, "批量下载已取消", summary);
}

void YtdlpGuiRelease_2_0::handleDownloadLog(
    const QString& message)
{
    appendLog("下载", message);
    qInfo() << "[下载]" << LogSanitizer::sanitize(message);
}

void YtdlpGuiRelease_2_0::handleDownloadDiagnostic(
    const QString& message)
{
    appendLog("下载诊断", message);
    qDebug() << "[下载诊断]" << LogSanitizer::sanitize(message);
}

void YtdlpGuiRelease_2_0::showDownloadOutputFolder(const QString& path)
{
    if (m_downloadPathLabel)
    {
        m_downloadPathLabel->setText(QStringLiteral("保存目录：") + path);
        m_downloadPathLabel->setToolTip("<qt>" + m_downloadPathLabel->text().toHtmlEscaped() + "</qt>");
    }
    if (auto* button = findChild<QPushButton*>(QStringLiteral("openHomeOutputFolder")))
    {
        button->setProperty("outputPath", path);
        button->setEnabled(OpenOutputFolder::available(path));
    }
}

void YtdlpGuiRelease_2_0::updateDownloadControls()
{
    if (m_queueOverview)
    {
        QString state = QStringLiteral("当前项：等待启动");
        if (!m_batchSelectionId.isNull())
            state = m_batchSelectionCancelling ? QStringLiteral("停止解析中") : QStringLiteral("逐链接选流中");
        else if (m_downloadEngine && downloadSlotOccupied())
        {
            switch (m_downloadEngine->state())
            {
            case DownloadState::Preparing: state = QStringLiteral("准备中"); break;
            case DownloadState::Downloading: state = QStringLiteral("下载中"); break;
            case DownloadState::PostProcessing: state = QStringLiteral("处理步骤中"); break;
            case DownloadState::StoppingForDecision: state = QStringLiteral("停止中"); break;
            case DownloadState::AwaitingDecision: state = QStringLiteral("等待用户决定"); break;
            default: state = QStringLiteral("当前项"); break;
            }
        }
        if (state != QStringLiteral("下载中"))
            if (auto* panel = findChild<QWidget*>(QStringLiteral("workbenchExecutionPanel")))
                static_cast<CurrentQueuePanel*>(panel)->setWorkbenchProgress(-1, -1, {});
        m_queueOverview->refresh(m_batchQueue, state);
        m_queueOverviewLabel->setText(m_queueOverview->summary());
    }
    const bool downloading =
        m_batchQueue.running() ||
        downloadSlotOccupied();

    const bool parsing = inspectionBusy();
    if (auto* indicator = findChild<QLabel*>(QStringLiteral("workbenchSidebarState")))
        indicator->setText(downloading ? QStringLiteral("● 任务执行中") :
            parsing ? QStringLiteral("● 正在解析") : QStringLiteral("● 等待开始"));
    if (!downloading)
        if (auto* speed = findChild<QLabel*>(QStringLiteral("workbenchSidebarSpeed"))) speed->setText(QStringLiteral("速度：--"));
    if (m_sessionDownloadDirectoryButton)
        m_sessionDownloadDirectoryButton->setEnabled(!downloading && !parsing);
    if (!downloading && m_hasSessionDownloadDirectory)
        showDownloadOutputFolder(m_downloadDirectory);
#if !defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE)
    if (auto* trial = findChild<QPushButton*>(QStringLiteral("openRegularCandidateTrial")))
        trial->setEnabled(!downloading && !parsing);
#endif
    bool allowInspection = true;
#ifndef NDEBUG
    allowInspection = !regularPublishFieldTrial();
#endif

    if (m_cookieClearButton)
        m_cookieClearButton->setEnabled(canClearSavedCookie());
    if (m_parseWithCookieButton)
        m_parseWithCookieButton->setEnabled(allowInspection && !downloading && !parsing);

    if (m_pendingBatchPanel)
        m_pendingBatchPanel->setExecutionBusy(downloading || parsing);

    bool hasSelection = m_hasVideoInfo && !m_selectedFormatId.isEmpty();
    if (hasSelection && ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::videoAndAudio)
    {
        const auto* selected = m_manualFormatSelection ? formatById(m_videoInfo, m_selectedFormatId) : nullptr;
        hasSelection = currentVideoAudioPlans(m_videoInfo, m_containerBox).contains(m_selectedFormatId) ||
            (selected && FormatSelectionPolicy::canTryUnknownVideoAudio(m_videoInfo.formats, *selected));
    }

    if (m_addExactButton)
        m_addExactButton->setEnabled(hasSelection && !downloading && !parsing &&
            (m_displayedPendingParse >= 0 || !(m_playlistCheck && m_playlistCheck->isChecked())));
    if (m_cancelDownloadButton)
    {
        m_cancelDownloadButton->setEnabled((!m_batchSelectionId.isNull() && !m_batchSelectionCancelling) ||
            (m_downloadEngine && m_downloadEngine->isRunning() &&
             m_downloadEngine->state() != DownloadState::StoppingForDecision &&
             m_downloadEngine->state() != DownloadState::AwaitingDecision));
    }

    if (m_parseButton)
    {
        m_parseButton->setEnabled(
            allowInspection && !downloading && !parsing
        );
    }

    if (m_batchButton)
    {
        m_batchButton->setEnabled(
            !downloading && !parsing
        );
    }

    if (m_urlInput)
        m_urlInput->setEnabled(!downloading);

    if (m_qualityBox)
        m_qualityBox->setEnabled(!downloading);

    if (m_fpsBox)
        ParsedFpsFilter::updateEnabled(*m_fpsBox, m_hasVideoInfo, downloading || parsing);

    if (m_modeBox)
        m_modeBox->setEnabled(!downloading);
    if (m_requireOriginalAudioCheck)
        m_requireOriginalAudioCheck->setEnabled(!downloading &&
            ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::audioOnly);

    if (m_containerBox)
        m_containerBox->setEnabled(!downloading);

    if (m_subtitlesCheck)
        m_subtitlesCheck->setEnabled(!downloading);

    if (m_autoSubtitlesCheck)
        m_autoSubtitlesCheck->setEnabled(!downloading);

    if (m_subtitleLangsEdit)
        m_subtitleLangsEdit->setEnabled(!downloading);

    if (m_excludeLiveChatCheck)
        m_excludeLiveChatCheck->setEnabled(!downloading);

    if (m_subtitlePresetBox)
        m_subtitlePresetBox->setEnabled(!downloading);

    if (m_embedThumbnailCheck)
        m_embedThumbnailCheck->setEnabled(!downloading);

    if (m_embedMetadataCheck)
        m_embedMetadataCheck->setEnabled(!downloading);

    if (m_playlistCheck)
        m_playlistCheck->setEnabled(!downloading);

    if (m_playlistLimitSpin)
    {
        m_playlistLimitSpin->setEnabled(
            !downloading &&
            m_playlistCheck &&
            m_playlistCheck->isChecked()
        );
    }

    if (m_formatsTable)
        m_formatsTable->setEnabled(!downloading);

    if (m_autoSelectButton)
        m_autoSelectButton->setEnabled(!downloading);
}

// ============================================================
// 首页
// ============================================================

QWidget* YtdlpGuiRelease_2_0::createHomePage()
{
    auto* content = new QWidget;
    content->setObjectName("homeContent");

    auto* bodyLayout = new QVBoxLayout(content);
    bodyLayout->setContentsMargins(WorkbenchPageInset, WorkbenchPageTop, WorkbenchPageInset, 16);
    bodyLayout->setSpacing(8);
    bodyLayout->setSizeConstraint(QLayout::SetMinimumSize);
    auto* taskBlock = new QWidget(content);
    taskBlock->setObjectName("workbenchTaskBlock");
    auto* layout = new QVBoxLayout(taskBlock);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    bodyLayout->addWidget(taskBlock);

    auto* pageHeader = new QWidget(taskBlock);
    pageHeader->setObjectName("workbenchPageHeader");
    pageHeader->setFixedHeight(74);
    auto* titleRow = new QHBoxLayout(pageHeader);
    titleRow->setContentsMargins(0, 0, 0, 16);
    auto* titleText = new QVBoxLayout;
    titleText->setSpacing(2);
    titleText->addWidget(pageTitle("下载任务"));
    auto* subtitle = new QLabel(QStringLiteral("在同一工作台准备点播与播放列表，并查看串行下载进度。"));
    subtitle->setObjectName("workbenchSubtitle");
    subtitle->setWordWrap(true);
    titleText->addWidget(subtitle);
    titleRow->addLayout(titleText, 1);
    auto* addLinks = primaryButton(QStringLiteral("＋ 添加链接"));
    addLinks->setObjectName("workbenchAddLinks");
    addLinks->setProperty("workbenchPrimary", true);
    addLinks->setFixedSize(205, 38);
    addLinks->setAccessibleName(QStringLiteral("添加链接"));
    titleRow->addWidget(addLinks, 0, Qt::AlignTop);
    layout->addWidget(pageHeader);

#ifndef NDEBUG
    const auto expansionFixture = homeExpansionFixture();
    if (!expansionFixture.isEmpty())
    {
        addLinks->hide();
        layout->addWidget(mutedLabel(qApp->property("r08HomePublicCandidateDownload").toBool()
            ? QStringLiteral("仅试用公开合集的勾选下载；常规解析、下载及设置已停用。")
            : qApp->property("r08HomePublicMetadata").toBool()
            ? QStringLiteral("仅展开公开列表元数据；常规解析、下载及设置已停用。")
            : QStringLiteral("仅用合成数据确认勾选快照；常规解析、下载及设置已停用。")));
    }
#endif

    // ========================================================
    // 视频链接
    // ========================================================

    auto* linkDialog = new QDialog(this);
    linkDialog->setObjectName("workbenchLinkDialog");
    linkDialog->setWindowTitle(QStringLiteral("添加链接"));
    linkDialog->setWindowModality(Qt::WindowModal);
    linkDialog->resize(640, 280);
    auto* dialogLayout = new QVBoxLayout(linkDialog);
    auto* inputCard = createCard();
    dialogLayout->addWidget(inputCard);
    auto* inputLayout = new QVBoxLayout(inputCard);

    inputCard->setObjectName("homeLinkBlock");
    inputLayout->setContentsMargins(12, 10, 12, 10);
    inputLayout->setSpacing(8);

    auto* inputHeader = new QHBoxLayout;
    inputHeader->addWidget(sectionTitle("视频链接"), 1);
    m_parseButton = secondaryButton("解析视频");
    m_parseWithCookieButton = secondaryButton("使用已导入 Cookie 解析…");
    inputHeader->addWidget(m_parseButton);
    inputHeader->addWidget(m_parseWithCookieButton);
    inputLayout->addLayout(inputHeader);
    inputLayout->addWidget(mutedLabel("粘贴视频链接，每行一条。点击「添加待执行」加入队列。"));

    m_urlInput = new UrlInputEdit;
    m_urlInput->setMinimumHeight(112);
    inputLayout->addWidget(m_urlInput);
    inputLayout->addSpacing(8);

    auto* inputRow = new QHBoxLayout;
    inputRow->setSpacing(8);
    m_batchButton = primaryButton("添加待执行");
    for (auto* button : {m_batchButton, m_parseButton, m_parseWithCookieButton}) button->setMinimumHeight(32);
    m_batchButton->setStyleSheet(QString{});
    inputRow->addWidget(m_batchButton);
    auto* clearLinks = secondaryButton(QStringLiteral("清空框内视频链接"));
    clearLinks->setObjectName("workbenchClearLinks");
    inputRow->addWidget(clearLinks);
    connect(clearLinks, &QPushButton::clicked, m_urlInput, &QPlainTextEdit::clear);
    inputLayout->addLayout(inputRow);
    m_parseButton->setToolTip(QStringLiteral("普通解析不使用软件保存的 Cookie，也不读取浏览器。"));
    m_parseWithCookieButton->setToolTip(QStringLiteral("需确认，只在本次解析中使用已保存的 Cookie，不读取浏览器。"));
    inputRow->addStretch();
    auto* homeInputSummary = mutedLabel(QString());
    homeInputSummary->setTextFormat(Qt::PlainText);
    auto* inputMeta = new QHBoxLayout;
    inputMeta->addWidget(homeInputSummary, 1);
    inputLayout->addLayout(inputMeta);
    const auto refreshInputSummary = [this, homeInputSummary]() {
        const auto input = parseHomeUrlInput(m_urlInput->text());
        homeInputSummary->setText(homeUrlInputSummary(input.urls.size(), input.ignoredTokens));
    };
    connect(m_urlInput, &QPlainTextEdit::textChanged, homeInputSummary, refreshInputSummary);
    refreshInputSummary();

#ifndef NDEBUG
    if (!expansionFixture.isEmpty())
    {
        auto* trialCard = createCard();
        auto* trialLayout = new QVBoxLayout(trialCard);
        trialLayout->setContentsMargins(18, 16, 18, 16);
        const bool publicMetadata = qApp->property("r08HomePublicMetadata").toBool();
        trialLayout->addWidget(sectionTitle(publicMetadata ? QStringLiteral("公开播放列表展开（Debug 试用）")
            : QStringLiteral("离线播放列表展开（Debug 试用）")));
        using Mode = OfflinePlaylistExpansionPanel::Mode;
        const bool candidates = qApp->property("r08HomeCandidateFixture").toBool();
        const auto mode = qApp->property("r08HomePublicCandidateDownload").toBool() ? Mode::PublicCandidateDownload : publicMetadata ? Mode::PublicMetadata : qApp->property("r08HomeCandidateDownload").toBool() ? Mode::CandidateDownload
            : candidates ? Mode::CandidateFixture : Mode::Fixture;
        auto* panel = new OfflinePlaylistExpansionPanel(expansionFixture, trialCard, mode);
        panel->setMinimumHeight(publicMetadata || candidates ? 490 : 440);
        trialLayout->addWidget(panel);
        layout->addWidget(trialCard);
    }
#endif
#if defined(Q_OS_WIN) && (!defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE))
    const auto normalCandidate = qApp->property("r08NormalCandidateProgram").toString();
    const bool normalEntry = !normalCandidate.isEmpty();
    const auto regularCandidate = normalEntry ? normalCandidate : qApp->property("r08RegularCandidateFixture").toString();
    if (!regularCandidate.isEmpty())
    {
        const bool publicTrial = normalEntry || qApp->property("r08RegularCandidatePublic").toBool();
        const auto title = normalEntry ? QStringLiteral("B 站公开合集勾选下载") :
            publicTrial ? QStringLiteral("公开合集勾选下载（Debug 试用）") : QStringLiteral("合集勾选下载（离线试用）");
        auto* openTrial = secondaryButton(title + QStringLiteral("…"));
        openTrial->setObjectName("openRegularCandidateTrial");
        inputMeta->addWidget(openTrial, 0, Qt::AlignVCenter);
        openTrial->setMinimumHeight(28);
        connect(openTrial, &QPushButton::clicked, this, [this, regularCandidate, publicTrial, normalEntry, title] {
            if (inspectionBusy() || downloadSlotOccupied() || m_batchQueue.running()) return;
            if (normalEntry && !PublicCandidateTransfer::separatedOutput(
                qApp->property("r08CandidateOutputParent").toString(), m_downloadDirectory))
            {
                QMessageBox::warning(this, title, QStringLiteral("测试输出目录不可用，或与普通保存目录重叠。未联网，也不会改写普通保存目录。"));
                return;
            }
            const QFileInfo helper(regularCandidate);
            if (publicTrial ? !PublicCandidateTransfer::programReady(regularCandidate) :
                (!helper.isFile() || !helper.isExecutable() || helper.isSymLink())) return;
            // Keep normal UI commands out while the private trial is open.
            QDialog dialog(this);
            dialog.setWindowTitle(title);
            dialog.resize(850, 580);
            auto* trialLayout = new QVBoxLayout(&dialog);
            trialLayout->addWidget(new OfflinePlaylistExpansionPanel(regularCandidate, &dialog,
                publicTrial ? OfflinePlaylistExpansionPanel::Mode::PublicCandidateDownload :
                    OfflinePlaylistExpansionPanel::Mode::CandidateDownload));
            dialog.exec();
        });
    }
#endif
    // ========================================================
    // 下载参数
    // ========================================================

    auto* optionsCard = createCard();
    auto* optionsLayout = new QVBoxLayout(optionsCard);

    optionsCard->setObjectName("homeOptionsBlock");
    optionsLayout->setContentsMargins(21, 10, 21, 10);
    optionsLayout->setSpacing(6);
    auto* rulesRow = new QHBoxLayout;
    rulesRow->setContentsMargins(0, 0, 0, 0);
    rulesRow->setSpacing(8);
    optionsLayout->addLayout(rulesRow);
    auto* optionToggles = new HomeToolbarLayout;
    rulesRow->addLayout(optionToggles, 1);
    auto* rulesTitle = new QLabel(QStringLiteral("本次默认规则"));
    rulesTitle->setObjectName("workbenchRulesTitle");
    optionToggles->addWidget(rulesTitle);
    const auto parameterGroup = [](const QString& title, QComboBox*& combo) {
        auto* group = new QWidget;
        auto* row = new QHBoxLayout(group);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(5);
        auto* label = mutedLabel(title);
        label->setWordWrap(false);
        combo = new HomeParameterCombo;
        combo->setObjectName("homeParameterCombo");
        combo->setAccessibleName(title);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        combo->setFixedHeight(30);
        label->setBuddy(combo);
        row->addWidget(label);
        row->addWidget(combo);
        return group;
    };
    auto* qualityWidget = parameterGroup("视频画质", m_qualityBox);
    m_qualityBox->setToolTip(QStringLiteral("视频画质（最大分辨率）"));
    m_qualityBox->addItem("最高画质（自动选择）", 0);
    m_qualityBox->addItem("最高 2160P（4K）", 2160);
    m_qualityBox->addItem("最高 1440P（2K）", 1440);
    m_qualityBox->addItem("最高 1080P", 1080);
    m_qualityBox->addItem("最高 720P", 720);
    m_qualityBox->addItem("最高 480P", 480);

    auto* advancedSection = new CollapsibleSection(QStringLiteral("高级选项"), optionsCard);
    auto* advancedLayout = new QVBoxLayout(advancedSection->content());
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    advancedLayout->setSpacing(15);
    advancedLayout->setSizeConstraint(QLayout::SetMinimumSize);
    advancedSection->layout()->setSizeConstraint(QLayout::SetMinimumSize);
    advancedSection->content()->setObjectName("workbenchAdvancedContent");
    advancedLayout->addWidget(optionWidget("FPS 帧率（仅当前解析）", m_fpsBox, {}));
    ParsedFpsFilter::reset(*m_fpsBox);
    auto* fpsScopeHint = mutedLabel("帧率档位来自当前解析结果。重新解析时优先使用启动设置中的帧率，没有该档位则用自动；不限制批量自动下载。");
    fpsScopeHint->setWordWrap(true);
    advancedLayout->addWidget(fpsScopeHint);

    auto* containerWidget = parameterGroup("合并输出容器", m_containerBox);
    m_containerBox->addItem("MP4", QStringLiteral("mp4"));
    m_containerBox->addItem("MKV", QStringLiteral("mkv"));
    m_containerBox->addItem("WebM", QStringLiteral("webm"));

    auto* modeWidget = parameterGroup("下载类型", m_modeBox);
    m_modeBox->addItem("视频和音频", ModeStartupDefault::videoAndAudio);
    m_modeBox->addItem("仅视频", ModeStartupDefault::videoOnly);
    m_modeBox->addItem("仅音频", ModeStartupDefault::audioOnly);
    m_requireOriginalAudioCheck = new QCheckBox("只选有原声标记的音轨", modeWidget);
    m_requireOriginalAudioCheck->setToolTip("仅用于当前解析的「仅音频」选择。只识别 YouTube 提取器的明确原声标记；不影响自动规则下载。");
    optionToggles->addWidget(qualityWidget);
    optionToggles->addWidget(containerWidget);
    optionToggles->addWidget(modeWidget);
    auto* subtitleRule = new QLabel(QStringLiteral("字幕：不下载"));
    subtitleRule->setObjectName("workbenchSubtitleRule");
    subtitleRule->setMinimumWidth(110);
    optionToggles->addWidget(subtitleRule);
    auto* playlistRule = new QLabel;
    playlistRule->setObjectName("workbenchPlaylistRule");
    optionToggles->addWidget(playlistRule);
    advancedLayout->insertWidget(0, m_requireOriginalAudioCheck);

    // ========================================================
    // 字幕选项
    //
    // 默认不勾选，不改变原有下载行为。
    // ========================================================

    auto* subtitleWidget = new QWidget;
    auto* subtitleLayout = new QVBoxLayout(subtitleWidget);

    subtitleLayout->setContentsMargins(0, 0, 0, 5);
    subtitleLayout->setSpacing(10);

    subtitleLayout->addWidget(mutedLabel("字幕"));

    auto* subtitleRow = new QHBoxLayout;
    subtitleRow->setSpacing(16);

    m_subtitlesCheck = new QCheckBox("下载字幕");
    m_autoSubtitlesCheck = new QCheckBox("下载自动生成字幕");
    m_excludeLiveChatCheck = new QCheckBox("排除弹幕");

    subtitleRow->addWidget(m_subtitlesCheck);
    subtitleRow->addWidget(m_autoSubtitlesCheck);
    subtitleRow->addWidget(m_excludeLiveChatCheck);
    subtitleRow->addStretch();

    subtitleLayout->addLayout(subtitleRow);

    auto* subtitleLangRow = new QHBoxLayout;
    subtitleLangRow->setSpacing(12);

    m_subtitleLangsEdit = new QLineEdit;
    m_subtitleLangsEdit->setMinimumHeight(50);
    m_subtitleLangsEdit->setPlaceholderText(
        "字幕语言代码：zh-Hans、zh-CN、en-US；留空=默认，all=全部"
    );

    m_subtitlePresetBox = new QComboBox;

    // 每一项都用 itemData 保存真正的语言代码，
    // 避免"显示文本"和"代码列表"两处不一致。
    m_subtitlePresetBox->addItem("常用语言…", QString());
    m_subtitlePresetBox->addItem("简体中文 zh-Hans", QStringLiteral("zh-Hans"));
    m_subtitlePresetBox->addItem("简体中文 zh-CN", QStringLiteral("zh-CN"));
    m_subtitlePresetBox->addItem("简体中文（AI）ai-zh", QStringLiteral("ai-zh"));
    m_subtitlePresetBox->addItem("繁体中文 zh-Hant", QStringLiteral("zh-Hant"));
    m_subtitlePresetBox->addItem("繁体中文 zh-HK", QStringLiteral("zh-HK"));
    m_subtitlePresetBox->addItem("繁体中文 zh-TW", QStringLiteral("zh-TW"));
    m_subtitlePresetBox->addItem("英文 en-US", QStringLiteral("en-US"));
    m_subtitlePresetBox->addItem("英文 en", QStringLiteral("en"));
    m_subtitlePresetBox->addItem("日文 ja", QStringLiteral("ja"));
    m_subtitlePresetBox->addItem("韩文 ko", QStringLiteral("ko"));
    m_subtitlePresetBox->addItem("俄文 ru", QStringLiteral("ru"));
    m_subtitlePresetBox->addItem("德文 de-DE", QStringLiteral("de-DE"));
    m_subtitlePresetBox->addItem("法文 fr-FR", QStringLiteral("fr-FR"));
    m_subtitlePresetBox->addItem("西班牙文 es-ES", QStringLiteral("es-ES"));
    m_subtitlePresetBox->addItem("葡萄牙文 pt-BR", QStringLiteral("pt-BR"));
    m_subtitlePresetBox->addItem("意大利文 it", QStringLiteral("it"));
    m_subtitlePresetBox->addItem("阿拉伯文 ar", QStringLiteral("ar"));
    m_subtitlePresetBox->addItem("泰文 th", QStringLiteral("th"));
    m_subtitlePresetBox->addItem("越南文 vi", QStringLiteral("vi"));
    m_subtitlePresetBox->addItem("印尼文 id", QStringLiteral("id"));
    m_subtitlePresetBox->addItem("土耳其文 tr", QStringLiteral("tr"));
    m_subtitlePresetBox->addItem("波兰文 pl", QStringLiteral("pl"));
    m_subtitlePresetBox->addItem("荷兰文 nl", QStringLiteral("nl"));
    m_subtitlePresetBox->addItem("乌克兰文 uk", QStringLiteral("uk"));
    m_subtitlePresetBox->addItem("印地文 hi", QStringLiteral("hi"));
    m_subtitlePresetBox->addItem("全部 all", QStringLiteral("all"));
    m_subtitlePresetBox->addItem("全部（排除弹幕）", QStringLiteral("all,-danmaku"));
    m_subtitlePresetBox->addItem("中文（全部变体）", QStringLiteral("zh.*"));

    m_subtitlePresetBox->setFixedHeight(50);
    m_subtitlePresetBox->setMinimumWidth(220);

    subtitleLangRow->addWidget(m_subtitleLangsEdit, 1);
    subtitleLangRow->addWidget(m_subtitlePresetBox);

    subtitleLayout->addLayout(subtitleLangRow);

    subtitleLayout->addWidget(
        mutedLabel(
            "提示：语言按正则匹配，zh.* 会同时下载 zh-CN / zh-Hans / "
            "zh-Hant / zh-HK 等多条；只要一条就填精确代码，如 zh-Hans。"
        )
    );

    subtitleLayout->addSpacing(4);

    advancedLayout->addWidget(subtitleWidget);

    // ========================================================
    // 后处理选项：封面与元数据
    // ========================================================

    auto* postWidget = new QWidget;
    auto* postLayout = new QVBoxLayout(postWidget);

    postLayout->setContentsMargins(0, 0, 0, 5);
    postLayout->setSpacing(10);

    postLayout->addWidget(mutedLabel("后处理"));

    auto* postRow = new QHBoxLayout;
    postRow->setSpacing(16);

    m_embedThumbnailCheck = new QCheckBox("嵌入封面");
    m_embedThumbnailCheck->setToolTip(
        "把视频缩略图嵌入媒体文件（需要 FFmpeg）"
    );

    m_embedMetadataCheck = new QCheckBox("写入元数据");
    m_embedMetadataCheck->setToolTip(
        "把标题、上传者、简介等写入媒体文件"
    );

    postRow->addWidget(m_embedThumbnailCheck);
    postRow->addWidget(m_embedMetadataCheck);
    postRow->addStretch();

    postLayout->addLayout(postRow);

    advancedLayout->addWidget(postWidget);

    // ========================================================
    // 播放列表 / 频道
    // ========================================================

    auto* playlistWidget = new QWidget;
    auto* playlistLayout = new QVBoxLayout(playlistWidget);

    playlistLayout->setContentsMargins(0, 0, 0, 5);
    playlistLayout->setSpacing(10);

    playlistLayout->addWidget(mutedLabel("播放列表 / 频道"));

    auto* playlistRow = new QHBoxLayout;
    playlistRow->setSpacing(12);

    m_playlistCheck = new QCheckBox("下载整个播放列表 / 频道");
    m_playlistCheck->setToolTip(
        "关闭时只下载链接指向的单个视频"
    );

    m_playlistLimitSpin = new QSpinBox;
    m_playlistLimitSpin->setRange(PlaylistStartupDefault::minLimit, PlaylistStartupDefault::maxLimit);
    m_playlistLimitSpin->setSpecialValueText("全部");
    m_playlistLimitSpin->setFixedHeight(44);
    m_playlistLimitSpin->setMinimumWidth(110);
    m_playlistLimitSpin->setEnabled(false);

    playlistRow->addWidget(m_playlistCheck);
    playlistRow->addWidget(mutedLabel("最多"));
    playlistRow->addWidget(m_playlistLimitSpin);
    playlistRow->addWidget(mutedLabel("个"));
    playlistRow->addStretch();

    playlistLayout->addLayout(playlistRow);

    advancedLayout->addWidget(playlistWidget);


    advancedSection->toggleButton()->setToolTip(QStringLiteral("收起不重置参数；隐藏选项仍按当前设置生效。"));
    advancedSection->toggleButton()->setMinimumHeight(28);

    advancedSection->placeToggleIn(rulesRow, Qt::AlignTop);
    advancedSection->toggleButton()->setObjectName("workbenchAdvanced");
    m_fpsBox->setObjectName("workbenchParsedFps");
    m_playlistCheck->setObjectName("workbenchPlaylistCheck");
    m_playlistLimitSpin->setObjectName("workbenchPlaylistLimit");
    const auto updatePlaylistRule = [this, playlistRule] {
        playlistRule->setText(!m_playlistCheck->isChecked() ? QStringLiteral("列表：关闭")
            : m_playlistLimitSpin->value() == 0 ? QStringLiteral("列表：全部")
            : QStringLiteral("列表：最多 %1 项").arg(m_playlistLimitSpin->value()));
    };
    connect(m_playlistCheck, &QCheckBox::toggled, playlistRule, updatePlaylistRule);
    connect(m_playlistLimitSpin, &QSpinBox::valueChanged, playlistRule, updatePlaylistRule);
    updatePlaylistRule();
    const auto updateSubtitleRule = [this, subtitleRule] {
        const auto langs = m_subtitleLangsEdit->text().trimmed();
        const auto text = !m_subtitlesCheck->isChecked() && !m_autoSubtitlesCheck->isChecked()
            ? QStringLiteral("字幕：不下载")
            : QStringLiteral("字幕：%1").arg(langs.isEmpty() ? QStringLiteral("默认语言") : langs);
        subtitleRule->setText(text.size() > 22 ? text.left(21) + QChar(0x2026) : text);
        subtitleRule->setToolTip(text.toHtmlEscaped().prepend(QStringLiteral("<qt>")).append(QStringLiteral("</qt>")));
    };
    subtitleRule->setTextFormat(Qt::PlainText);
    connect(m_subtitlesCheck, &QCheckBox::toggled, subtitleRule, updateSubtitleRule);
    connect(m_autoSubtitlesCheck, &QCheckBox::toggled, subtitleRule, updateSubtitleRule);
    connect(m_subtitleLangsEdit, &QLineEdit::textChanged, subtitleRule, updateSubtitleRule);
    updateSubtitleRule();

    auto* recommendationHint = mutedLabel(
        "当前单视频「视频和音频」仅推荐可确认的组合：分辨率 → 帧率组 → 视频编码 → 同组视频码率。"
        "待执行的单视频自动项逐链接选流；已导入 Cookie 或 Firefox 登录须在本批确认框授权。"
        "「仅视频」优先纯视频；「仅音频」优先独立音轨。其他浏览器、播放列表仍按原规则。当前解析的 FPS 和原声筛选不带入批量。"
    );
    recommendationHint->setWordWrap(true);
    advancedLayout->addWidget(recommendationHint);
    advancedSection->toggleButton()->setFixedHeight(30);
    optionsCard->setMinimumHeight(88);
    optionsCard->setProperty("compactHome", true);

    auto* pendingSection = new QWidget;
    auto* pendingLayout = new QVBoxLayout(pendingSection);
    pendingLayout->setContentsMargins(0, 0, 0, 0);
    m_pendingBatchPanel = new PendingBatchPanel(pendingSection, true);
    m_pendingBatchPanel->useWorkbenchSpace();
    pendingLayout->addWidget(m_pendingBatchPanel);
#ifndef NDEBUG
    if (!publicBatchProfile() && !offlinePublishProfile() && !regularPublishFieldTrial())
#endif
        m_pendingBatchPanel->requestCheck = [this](int row, const QString&) { startPendingParsing({row}); };
    m_pendingBatchPanel->cancelCheck = [this] {
        if (m_pendingBatchPanel->selectedRow() == m_activePendingParse &&
            m_pendingCheck && m_pendingCheck->cancel(m_pendingCheckId))
            m_pendingBatchPanel->setActiveInspection(m_activePendingParse, false);
    };
    m_pendingBatchPanel->requestStart = [this](const QList<PendingDownloadItem>& items) {
        qsizetype exact = 0;
        for (const auto& item : items) if (item.exactRequest) ++exact;
        const auto revision = m_importedCookieRevision;
        using Login = YtDlpAdapter::BatchVideoAudioLogin;
        const auto options = readCommonDownloadOptions();
        const auto login = YtDlpAdapter::batchVideoAudioLogin(options, QFileInfo(m_cookieFile).isFile());
        const auto playlistLimit = options.allowPlaylist ? std::optional<int>{options.playlistLimit} : std::nullopt;
        bool publicBatchTest = false, homeTrial = false, optionalTrial = false, fieldTrial = false;
#ifndef NDEBUG
        optionalTrial = !optionalPublishParent().isEmpty() &&
            YtDlpAdapter::canOfferOptionalPlaylistPublish(options, items, !m_cookieFile.isEmpty());
        homeTrial = !homeTrialParent().isEmpty();
        publicBatchTest = !homeTrial && !publicBatchRoot().isEmpty();
        fieldTrial = regularPublishFieldTrial();
#ifdef Q_OS_WIN
        if (regularPublishProfile() && optionalPublishParent().isEmpty() && !publicBatchProfile() && !offlinePublishProfile() && m_downloadEngine)
            optionalTrial = YtDlpAdapter::canOfferOptionalPlaylistPublish(options, items,
                YtDlpAdapter::hasTrialCredentialEvidence(m_cookieFile, m_cookieTempFile, m_cookieTempDir), fieldTrial) &&
                YtDlpAdapter::isLocalTrialTool(QCoreApplication::applicationDirPath(), m_downloadEngine->executablePath()) &&
                !YtDlpAdapter::regularHomePublishParent(regularPublishTempRoot(), options.outputDirectory).isEmpty();
#endif
        if ((publicBatchTest || homeTrial) && (exact || items.size() > 2 || !acceptsPublicBatchOptions(options) ||
            !m_cookieFile.isEmpty() || std::any_of(items.cbegin(), items.cend(), [](const PendingDownloadItem& item) {
                return !YtDlpAdapter::isPublicPlaylistPreviewUrl(item.url);
            })))
        {
            QMessageBox::warning(this, "公开列表测试未启动", "仅接受 1 至 2 条公开 HTTPS 自动链接：匿名、仅视频、开启列表选项，且不启用字幕、封面或元数据。");
            return false;
        }
#endif
        if (fieldTrial && !optionalTrial)
        {
            QMessageBox::warning(this, "真实样例试用未启动", "仅接受一条公开 HTTPS 自动链接、仅视频、开启列表且最多 2 项，不启用字幕、封面或元数据，并要求同目录工具和有效隔离目录。未联网，待执行项目仍保留。");
            return false;
        }
        BatchInputConfirmation dialog(items.size(), -1, this, exact, login == Login::Imported, login == Login::Firefox,
            playlistLimit, publicBatchTest, publicBatchTest && qApp->property("r08PublicBatchShared").toBool(), homeTrial || fieldTrial,
            optionalTrial || (homeTrial && qApp->property("r08HomeTrialPublish").toBool()),
            homeTrial && qApp->property("r08ExistingDestination").isValid(), optionalTrial,
            optionalTrial && qApp->property("r08OptionalPublishParent").toString().isEmpty(), fieldTrial);
        if (dialog.exec() != QDialog::Accepted || (publicBatchTest && !dialog.usePublicBatchTest()) ||
            ((homeTrial || fieldTrial) && !dialog.useHomeTrial())) return false;
        return startBatchDownload(items, dialog.useImportedCookie() ? std::optional<quint64>{revision} : std::nullopt,
            dialog.useFirefox(), dialog.useHomeTrial(), dialog.useAnonymous());
    };

    m_pendingBatchPanel->confirmAutomatic = [this]() {
        return QMessageBox::question(this, "恢复自动规则",
            "仅将当前高亮的精确项目恢复为自动规则。\n"
            "该项添加时冻结的格式、模式、容器、目录及字幕/后处理设置将被丢弃；轮到该项执行时读取当前设置。\n"
            "其他项目、下载勾选和顺序保持不变。本操作不开始下载、不删除文件。\n是否继续？",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    };

    m_queueOverview = new CurrentQueueOverview(this);
    m_queueOverview->refresh(m_batchQueue, QStringLiteral("当前项"));
    connect(addLinks, &QPushButton::clicked, linkDialog, [this, linkDialog] {
        linkDialog->open();
        m_urlInput->setFocus();
    });
    layout->addWidget(optionsCard);

    auto* views = new QStackedWidget(content);
    views->setObjectName("workbenchQueueViews");
    views->addWidget(pendingSection);
    auto* executionSection = createDownloadPage();
    views->addWidget(executionSection);
    auto* queueTabs = new QWidget(content);
    queueTabs->setObjectName("workbenchQueueTabs");
    auto* queueTabsLayout = new QHBoxLayout(queueTabs);
    queueTabsLayout->setContentsMargins(0, 0, 0, 0);
    queueTabsLayout->setSpacing(8);
    queueTabs->setMinimumHeight(61);
    auto* viewButtons = new QWidget(queueTabs);
    auto* viewButtonsLayout = new QHBoxLayout(viewButtons);
    viewButtonsLayout->setContentsMargins(0, 0, 0, 0);
    viewButtonsLayout->setSpacing(6);
    const auto addQueueTab = [viewButtons, viewButtonsLayout, views](const QString& text, const char* name, int index) {
        auto* button = new QPushButton(text, viewButtons);
        button->setObjectName(name);
        button->setCheckable(true);
        button->setAutoExclusive(true);
        button->setChecked(index == 0);
        button->setFixedHeight(34);
        viewButtonsLayout->addWidget(button);
        QObject::connect(button, &QPushButton::clicked, views, [views, index] { views->setCurrentIndex(index); });
        return button;
    };
    addQueueTab(QStringLiteral("待执行"), "workbenchPendingTab", 0);
    auto* executionTab = addQueueTab(QStringLiteral("当前执行"), "workbenchExecutionTab", 1);
    queueTabsLayout->addWidget(viewButtons);
    auto* executionPanel = static_cast<CurrentQueuePanel*>(executionSection->findChild<QWidget*>(QStringLiteral("workbenchExecutionPanel")));
    auto* statusFilter = executionPanel->statusFilter();
    auto* visibleCount = executionPanel->visibleCount();
    queueTabsLayout->addWidget(m_pendingBatchPanel->summary);
    queueTabsLayout->addWidget(statusFilter);
    queueTabsLayout->addWidget(visibleCount);
    queueTabsLayout->addStretch(1);
    auto* search = new QLineEdit(queueTabs);
    search->setObjectName("workbenchTaskSearch");
    search->setPlaceholderText(QStringLiteral("搜索任务 / 来源…"));
    search->setAccessibleName(QStringLiteral("搜索任务或来源"));
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(120);
    search->setMaximumWidth(211);
    search->setFixedHeight(34);
    queueTabsLayout->addWidget(search, 1);
    connect(search, &QLineEdit::textChanged, m_pendingBatchPanel, &PendingBatchPanel::setWorkbenchSearch);
    connect(search, &QLineEdit::textChanged, executionPanel, &CurrentQueuePanel::setWorkbenchSearch);
    auto* pendingMenu = new QToolButton(queueTabs);
    pendingMenu->setObjectName("workbenchBatchMenu");
    pendingMenu->setText(QStringLiteral("批量操作"));
    pendingMenu->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    pendingMenu->setLayoutDirection(Qt::RightToLeft);
    QPixmap chevron(24, 24);
    chevron.setDevicePixelRatio(2);
    chevron.fill(Qt::transparent);
    {
        QPainter painter(&chevron);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#2563eb"), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPolygonF points{QPointF(3, 4.5), QPointF(6, 7.5), QPointF(9, 4.5)};
        painter.drawPolyline(points);
    }
    pendingMenu->setIcon(QIcon(chevron));
    pendingMenu->setIconSize(QSize(12, 12));
    pendingMenu->setFixedHeight(34);
    pendingMenu->setPopupMode(QToolButton::InstantPopup);
    auto* actions = new QMenu(pendingMenu);
    const auto addActionFor = [actions](QPushButton* button) {
        auto* action = actions->addAction(button->text(), button, &QPushButton::click);
        action->setEnabled(button->isEnabled());
        return action;
    };
    auto* removeAction = addActionFor(m_pendingBatchPanel->removeButton);
    auto* clearAction = addActionFor(m_pendingBatchPanel->clearButton);
    actions->addAction(QStringLiteral("切换全部下载勾选"), m_pendingBatchPanel,
        [this] { m_pendingBatchPanel->toggleAllChecked(); });
    auto* parseAction = actions->addAction(QStringLiteral("解析所选视频"), this, [this] {
        if (m_pendingBatchPanel->requestCheck) startPendingParsing(m_pendingBatchPanel->checkedRows());
    });
    connect(actions, &QMenu::aboutToShow, this, [this, removeAction, clearAction, parseAction] {
        parseAction->setEnabled(m_pendingBatchPanel->requestCheck && !inspectionBusy() &&
            !m_batchQueue.running() && !downloadSlotOccupied() && !m_pendingBatchPanel->checkedRows().isEmpty());
        removeAction->setEnabled(m_pendingBatchPanel->removeButton->isEnabled());
        clearAction->setEnabled(m_pendingBatchPanel->clearButton->isEnabled());
    });
    pendingMenu->setMenu(actions);
    m_pendingBatchPanel->removeButton->hide();
    m_pendingBatchPanel->clearButton->hide();
    queueTabsLayout->addWidget(pendingMenu);
    queueTabsLayout->addWidget(m_recentBatchResultButton);
    const auto refreshQueueToolbar = [this, pendingMenu, statusFilter, visibleCount](int index) {
        const bool pending = index == 0;
        m_pendingBatchPanel->summary->setVisible(pending);
        pendingMenu->setVisible(pending);
        statusFilter->setVisible(!pending);
        visibleCount->setVisible(!pending);
        m_recentBatchResultButton->setVisible(!pending);
    };
    connect(views, &QStackedWidget::currentChanged, queueTabs, refreshQueueToolbar);
    refreshQueueToolbar(0);
    layout->addWidget(queueTabs);
    layout->addWidget(views, 1);
    connect(m_queueOverview, &QAbstractItemModel::modelReset, executionTab, [this, executionTab] {
        if (m_queueOverview->rowCount() > 0) executionTab->click();
    });

    // ========================================================
    // 视频信息
    // ========================================================

    auto* videoCard = createCard();
    m_homeVideoCard = videoCard;
    videoCard->hide();
    auto* videoLayout = new QVBoxLayout(videoCard);

    videoLayout->setContentsMargins(24, 20, 24, 22);
    videoLayout->setSpacing(13);

    videoLayout->addWidget(sectionTitle("视频信息"));

    m_videoTitleLabel = new QLabel("尚未解析视频");
    m_videoTitleLabel->setObjectName("videoTitle");
    m_videoTitleLabel->setWordWrap(true);

    videoLayout->addWidget(m_videoTitleLabel);

    auto* meta = new QGridLayout;
    meta->setHorizontalSpacing(25);
    meta->setVerticalSpacing(10);

    m_videoUploaderLabel = mutedLabel("上传者：--");
    m_videoDurationLabel = mutedLabel("时长：--");
    m_videoStatusLabel = mutedLabel("媒体类型：--");

    meta->addWidget(m_videoUploaderLabel, 0, 0);
    meta->addWidget(m_videoDurationLabel, 0, 1);
    meta->addWidget(m_videoStatusLabel, 1, 0, 1, 2);

    videoLayout->addLayout(meta);

    m_thumbnailLabel = mutedLabel("封面：等待解析");
    videoLayout->addWidget(m_thumbnailLabel);

    bodyLayout->addWidget(videoCard);

    // ========================================================
    // 专业格式表格
    // ========================================================

    auto* formatsCard = new QWidget(content);
    auto* formatsLayout = new QVBoxLayout(formatsCard);

    formatsLayout->setContentsMargins(0, 0, 0, 0);
    formatsLayout->setSpacing(12);

    m_selectedFormatLabel = mutedLabel("当前格式：尚未选择");
    m_selectedFormatLabel->setObjectName("selectedFormatLabel");
    auto* formatsSection = new ParsedFormatSection(m_selectedFormatLabel, formatsCard, true);
    auto* formatsContent = new QVBoxLayout(formatsSection->content());
    formatsContent->setContentsMargins(0, 0, 0, 0);
    formatsContent->setSpacing(12);
    auto* formatsHeader = new QHBoxLayout;

    m_autoSelectButton =
        secondaryButton("自动选择最佳格式");

    formatsHeader->addWidget(m_autoSelectButton);
    m_addExactButton = secondaryButton("添加当前精确格式");
    formatsHeader->addWidget(m_addExactButton);
    formatsHeader->addStretch();
    connect(m_addExactButton, &QPushButton::clicked, this, &YtdlpGuiRelease_2_0::addSelectedToPending);
    formatsContent->addLayout(formatsHeader);

    m_formatsTable = new QTableWidget(0, 16);
    m_formatsTable->setObjectName("formatsTable");

    m_formatsTable->setHorizontalHeaderLabels({
        "Format ID", "分辨率", "FPS", "TBR",
        "VBR", "ABR", "视频编码", "音频编码",
        "采样率", "声道", "HDR", "协议",
        "语言", "格式说明", "容器", "大小"
        });

    m_formatsTable->horizontalHeader()
        ->setSectionResizeMode(
            QHeaderView::ResizeToContents
        );

    m_formatsTable->horizontalHeader()
        ->setStretchLastSection(false);

    m_formatsTable->horizontalHeader()
        ->setMinimumSectionSize(65);

    m_formatsTable->verticalHeader()->setVisible(false);

    m_formatsTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    m_formatsTable->setSelectionBehavior(
        QAbstractItemView::SelectRows
    );

    m_formatsTable->setSelectionMode(
        QAbstractItemView::SingleSelection
    );

    m_formatsTable->setHorizontalScrollMode(
        QAbstractItemView::ScrollPerPixel
    );

    m_formatsTable->setVerticalScrollMode(
        QAbstractItemView::ScrollPerPixel
    );

    m_formatsTable->setMinimumHeight(240);
    m_formatsTable->setWordWrap(false);
    m_formatsTable->setShowGrid(false);

    formatsContent->addWidget(m_formatsTable);

    formatsContent->addWidget(
        mutedLabel(
            "浅蓝：完整音视频；白色：纯视频；"
            "浅灰：纯音频；浅黄：类型待确认。"
        )
    );
    formatsLayout->addWidget(formatsSection);

    bodyLayout->addWidget(formatsCard);
    bodyLayout->addStretch();

    // ========================================================
    // 下载控制卡片
    // ========================================================

    auto* downloadCard = createCard();
    downloadCard->setObjectName("homeFixedBar");
    auto* buttons = new QHBoxLayout(downloadCard);
    buttons->setContentsMargins(25, 10, 25, 10);
    buttons->setSpacing(12);
    downloadCard->setProperty("compactHome", true);

    m_cancelDownloadButton = secondaryButton("取消下载");
    m_cancelDownloadButton->setEnabled(false);
    m_cancelDownloadButton->setMinimumSize(100, 36);
    m_cancelDownloadButton->setProperty("homeDownloadAction", true);
    m_pendingBatchPanel->startButton->setMinimumHeight(36);
    buttons->addWidget(m_pendingBatchPanel->startButton);
    buttons->addWidget(m_cancelDownloadButton);
    buttons->addStretch();
    m_downloadPathLabel =
        new HomeElidedLabel(QStringLiteral("保存目录：等待设置"));

    auto* outputFolderRow = new QWidget(optionsCard);
    auto* outputFolderLayout = new QHBoxLayout(outputFolderRow);
    outputFolderLayout->setContentsMargins(0, 0, 0, 0);
    auto* openFolder = secondaryButton(QStringLiteral("打开文件夹"));
    openFolder->setObjectName("openHomeOutputFolder");
    openFolder->setMinimumHeight(30);
    openFolder->setEnabled(false);
    m_downloadPathLabel->setTextFormat(Qt::PlainText);
    m_downloadPathLabel->setObjectName("homeOutputPath");
    outputFolderLayout->addWidget(m_downloadPathLabel, 1);
    bool allowSessionDirectory = qApp->property("r08NoArgsDefaultOutput").toString().isEmpty();
#ifndef NDEBUG
    allowSessionDirectory = allowSessionDirectory && !publicBatchProfile() && !offlinePublishProfile() &&
        optionalPublishParent().isEmpty() && homeTrialParent().isEmpty() && !regularPublishFieldTrial() &&
        !qApp->property("r08RegularPublishFixture").toBool() &&
        !qApp->property("r08RegularCandidatePublic").toBool() &&
        qApp->property("r08OfflineBatchTransferRoot").toString().isEmpty();
#endif
    if (allowSessionDirectory)
    {
        m_sessionDownloadDirectoryButton = secondaryButton(QStringLiteral("设置临时保存目录…"));
        m_sessionDownloadDirectoryButton->setObjectName("setSessionDownloadDirectory");
        m_sessionDownloadDirectoryButton->setMinimumHeight(30);
        m_sessionDownloadDirectoryButton->setToolTip(QStringLiteral("只在本次启动期间生效。已暂存的精确格式项目使用各自保存的目录。"));
        outputFolderLayout->addWidget(m_sessionDownloadDirectoryButton);
        connect(m_sessionDownloadDirectoryButton, &QPushButton::clicked, this, [this] {
            const auto busy = [this] { return m_batchQueue.running() || downloadSlotOccupied() || inspectionBusy(); };
            if (busy()) return;
            const auto directory = QFileDialog::getExistingDirectory(
                this, QStringLiteral("设置临时保存目录"), m_downloadDirectory);
            if (directory.isEmpty() || busy()) return;

            m_downloadDirectory = directory;
            m_hasSessionDownloadDirectory = true;
            showDownloadOutputFolder(m_downloadDirectory);
            statusBar()->showMessage(QStringLiteral("临时保存目录已设置，本次启动期间有效。"), 5000);
        });
    }
    outputFolderLayout->addWidget(openFolder);
    optionsLayout->addWidget(outputFolderRow);
    optionsLayout->addWidget(advancedSection);
    connect(openFolder, &QPushButton::clicked, this, [this, openFolder] {
        OpenOutputFolder::open(this, openFolder->property("outputPath").toString());
    });

    // ========================================================
    // 按钮与选择事件
    // ========================================================

#ifndef NDEBUG
    if (!expansionFixture.isEmpty())
    {
        for (QWidget* control : QList<QWidget*>{inputCard, optionsCard, pendingSection, formatsCard, downloadCard})
            control->setEnabled(false);
        outputFolderRow->hide();
        downloadCard->hide(); // Leave more room for the inline tables in the scroll viewport.
        return new HomeDownloadWorkspace(content, downloadCard);
    }
#endif
    connect(
        m_parseButton,
        &QPushButton::clicked,
        this,
        [this, linkDialog]() { startVideoInspection(); if (inspectionBusy()) linkDialog->accept(); }
    );
    connect(m_parseWithCookieButton, &QPushButton::clicked, this,
            [this, linkDialog]() { startVideoInspection(true); if (inspectionBusy()) linkDialog->accept(); });

    m_urlInput->inspectRequested = [this, linkDialog]() { startVideoInspection(); if (inspectionBusy()) linkDialog->accept(); };

    // Add only: no process, configuration read or credential preparation here.
    connect(
        m_batchButton,
        &QPushButton::clicked,
        this,
        [this, linkDialog]()
        {
            if (m_batchQueue.running() || downloadSlotOccupied() ||
                inspectionBusy())
            {
                QMessageBox::information(
                    this,
                    "下载进行中",
                    "请等待当前任务结束后再开始批量下载。"
                );

                return;
            }

            const auto input = parseHomeUrlInput(m_urlInput->text());
            if (input.urls.isEmpty())
            {
                QMessageBox::information(this, "没有可添加链接", "请在「添加链接」中输入以 http:// 或 https:// 开头的链接。仅前缀筛选，不保证可下载。");
                return;
            }
            if (m_pendingBatchPanel->append(input.urls))
                linkDialog->accept();
            else
                QMessageBox::information(linkDialog, "未添加", "当前无法添加，请等待当前操作结束；已有待执行链接保持不变。");
        }
    );

    connect(
        m_qualityBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int) { applyFormatFilters(); }
    );

    connect(
        m_fpsBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int) { applyFormatFilters(); }
    );

    connect(
        m_modeBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int) { applyFormatFilters(); updateDownloadControls(); }
    );
    connect(m_requireOriginalAudioCheck, &QCheckBox::toggled, this, [this](bool) {
        applyFormatFilters();
    });

    connect(m_containerBox, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!m_hasVideoInfo || ModeStartupDefault::currentCode(m_modeBox) != ModeStartupDefault::videoAndAudio) return;
        if (m_manualFormatSelection) updateSelectedFormatInfo();
        else selectBestFormat();
    });




    // 勾选只影响当前会话；关闭时保留数量，但不允许编辑。
    connect(m_playlistCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_playlistLimitSpin->setEnabled(checked && m_playlistCheck->isEnabled());
        if (m_hasVideoInfo && ModeStartupDefault::currentCode(m_modeBox) == ModeStartupDefault::videoAndAudio)
            updateSelectedFormatInfo();
        else
            updateDownloadControls();
    });

    // 常用语言预设：只把代码填进输入框，之后仍可手工修改。
    connect(
        m_subtitlePresetBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int)
        {
            if (!m_subtitleLangsEdit || !m_subtitlePresetBox)
                return;

            const QString code =
                m_subtitlePresetBox->currentData().toString();

            if (code.isEmpty())
                return;

            m_subtitleLangsEdit->setText(code);
        }
    );

    connect(
        m_autoSelectButton,
        &QPushButton::clicked,
        this,
        &YtdlpGuiRelease_2_0::selectBestFormat
    );

    connect(
        m_formatsTable,
        &QTableWidget::itemSelectionChanged,
        this,
        &YtdlpGuiRelease_2_0::handleFormatSelectionChanged
    );

    connect(
        m_cancelDownloadButton,
        &QPushButton::clicked,
        this,
        &YtdlpGuiRelease_2_0::cancelCurrentDownload
    );

    // ========================================================
    // 首页滚动
    // ========================================================

    auto* workbench = new HomeDownloadWorkspace(content, downloadCard);
    // Keep the disclosure reachable below the cards, but let the large layout use the target card height.
    workbench->keepTaskBlockHeight(taskBlock, WorkbenchPageTop + 38);
    connect(formatsSection->toggleButton(), &QToolButton::toggled, workbench, [workbench, formatsSection](bool expanded) {
        // A queued scroll exposes the format actions once the disclosure geometry has updated.
        if (expanded) QTimer::singleShot(0, workbench, [workbench, formatsSection] {
            if (formatsSection->toggleButton()->isChecked())
                workbench->scroll->ensureWidgetVisible(formatsSection->toggleButton(), 0, 24);
        });
    });
    m_pendingBatchPanel->onSelection = [this](int row) { showPendingFormats(row); };
    connect(m_pendingBatchPanel->formatButton, &QPushButton::clicked, workbench, [workbench, formatsSection] {
        formatsSection->toggleButton()->setChecked(true);
        QTimer::singleShot(0, workbench, [workbench, formatsSection] {
            workbench->scroll->ensureWidgetVisible(formatsSection->toggleButton(), 0, 24);
        });
    });
    connect(views, &QStackedWidget::currentChanged, workbench, [this, formatsCard](int index) {
        formatsCard->setVisible(index == 0);
        m_homeVideoCard->setVisible(index == 0 && m_hasVideoInfo);
    });
    return workbench;
}

// ============================================================
// 下载任务页
// ============================================================

QWidget* YtdlpGuiRelease_2_0::createDownloadPage()
{
    auto* scroll = new QScrollArea;
    scroll->setObjectName("taskScrollArea");
    scroll->viewport()->setObjectName("taskViewport");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* page = new QWidget;
    page->setObjectName("taskContent");
    auto* layout = new QVBoxLayout(page);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    // The workbench owns the shared toolbar and bottom status strip; the view owns only the cards.
    m_queueOverviewLabel = new HomeElidedLabel(m_queueOverview->summary());
    m_queueOverviewLabel->setParent(page);
    m_queueOverviewLabel->setObjectName("taskQueueSummary");
    m_queueOverviewLabel->setTextFormat(Qt::PlainText);
    m_recentBatchResultButton = secondaryButton(QStringLiteral("查看最近批次结果…"));
    m_recentBatchResultButton->setObjectName("recentBatchResultButton");
    m_recentBatchResultButton->setFixedHeight(34);
    m_recentBatchResultButton->setEnabled(false);
    auto* progressMeta = new QHBoxLayout;
    progressMeta->setSpacing(12);
    m_downloadStatusLabel = mutedLabel("状态：等待开始");
    m_downloadStatusLabel->setObjectName("downloadStatusLabel");
    m_downloadStatusLabel->setTextFormat(Qt::PlainText);
    m_currentVideoLabel = new HomeElidedLabel(QStringLiteral("当前视频：等待开始"));
    m_currentVideoLabel->setObjectName("downloadCurrentVideoLabel");
    m_currentVideoLabel->setTextFormat(Qt::PlainText);
    m_downloadSpeedLabel = mutedLabel("速度：--");
    m_downloadEtaLabel = mutedLabel("剩余时间：--");
    layout->addWidget(m_queueOverviewLabel);
    progressMeta->addWidget(m_downloadStatusLabel);
    progressMeta->addWidget(m_currentVideoLabel, 1);
    progressMeta->addWidget(m_downloadSpeedLabel);
    progressMeta->addWidget(m_downloadEtaLabel);
    layout->addLayout(progressMeta);
    auto* panel = new CurrentQueuePanel(m_queueOverview, page, QStringLiteral("任务详情"), true);
    panel->setObjectName("workbenchExecutionPanel");
    layout->addWidget(panel, 1);

    connect(m_recentBatchResultButton, &QPushButton::clicked, this, [this] {
        showBatchResultDetails(m_recentBatchResult.rows(),
            QStringLiteral("最近批次结果（本次会话 #%1）").arg(m_recentBatchResult.sequence()),
            QStringLiteral("recentBatchResultTable"));
    });
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    scroll->setWidget(page);
    return scroll;
}

void YtdlpGuiRelease_2_0::showBatchResultDetails(const QList<RecentBatchResult::Row>& source,
    const QString& title, const QString& tableName)
{
        const auto rows = source;
        if (rows.isEmpty()) return;
        QDialog dialog(this);
        dialog.setWindowTitle(title);
        dialog.resize(790, 420);
        auto* content = new QVBoxLayout(&dialog);
        auto* table = new QTableWidget(static_cast<int>(rows.size()), 6, &dialog);
        table->setObjectName(tableName);
        table->setHorizontalHeaderLabels({QStringLiteral("输入序号"), QStringLiteral("结果"),
            QStringLiteral("路径报告"), QStringLiteral("找到"), QStringLiteral("未找到"), QStringLiteral("未核对")});
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        for (int i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows.at(i);
            const auto cell = [&](int column, const QString& text) { table->setItem(i, column, new QTableWidgetItem(text)); };
            cell(0, QString::number(i + 1));
            cell(1, row.outcome == BatchDownloadQueue::Outcome::Succeeded ? QStringLiteral("成功") : QStringLiteral("失败"));
            cell(2, row.reports ? QString::number(*row.reports) + (row.truncated ? QStringLiteral("（超限）") : QString{}) : QStringLiteral("未采集"));
            cell(3, row.reports ? QString::number(row.present) : QStringLiteral("—"));
            cell(4, row.reports ? QString::number(row.notFound) : QStringLiteral("—"));
            cell(5, row.reports ? QString::number(row.notChecked) : QStringLiteral("—"));
        }
        content->addWidget(table);
        content->addWidget(mutedLabel(QStringLiteral("状态取自链接结算时。找到不代表本次新建。")));
        auto* close = secondaryButton(QStringLiteral("关闭"));
        content->addWidget(close, 0, Qt::AlignRight);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.exec();
}

// ============================================================
// 历史记录页
// ============================================================

#ifndef NDEBUG
void YtdlpGuiRelease_2_0::setBatchHistoryEnabled(bool enabled)
{
    QSettings settings(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("MediaDownloader-x64-debug"), QStringLiteral("BatchHistory"));
    settings.setFallbacksEnabled(false);
    settings.setValue("enabled", enabled);
    settings.sync();
    if (settings.status() != QSettings::NoError)
        QMessageBox::warning(this, QStringLiteral("历史记录设置"), QStringLiteral("无法保存历史记录开关。"));
    refreshBatchHistory();
}

void YtdlpGuiRelease_2_0::deleteSelectedBatchHistory()
{
    const auto selection = m_batchHistoryTable->selectionModel()->selectedRows();
    if (selection.isEmpty() || m_batchHistoryRevision.isEmpty()) return;
    const int row = selection.constFirst().row();
    const auto revision = m_batchHistoryRevision;
    if (QMessageBox::question(this, QStringLiteral("删除所选历史记录"),
        QStringLiteral("确定删除所选的这一条批次历史记录吗？已下载的文件会保留。"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;

    const auto result = BatchHistory::remove(qApp->property("g4BatchHistoryDirectory").toString(), row, revision, 250);
    refreshBatchHistory();
    if (result.status != BatchHistory::Status::Ok)
        QMessageBox::warning(this, QStringLiteral("未删除历史记录"), result.status == BatchHistory::Status::Changed
            ? QStringLiteral("历史已变化。请重新选择要删除的记录。")
            : QStringLiteral("历史暂时无法写入，请稍后重试。"));
}

void YtdlpGuiRelease_2_0::refreshBatchHistory()
{
    const auto result = BatchHistory::read(qApp->property("g4BatchHistoryDirectory").toString());
    m_batchHistoryTable->clearSelection();
    m_batchHistoryTable->setCurrentItem(nullptr);
    m_batchHistoryDetails.clear();
    m_batchHistoryRevision = result.revision;
    if (m_batchHistoryDetailsButton) m_batchHistoryDetailsButton->setEnabled(false);
    if (m_batchHistoryDeleteButton) m_batchHistoryDeleteButton->setEnabled(false);
    bool settingsFailed = false;
    if (m_batchHistoryEnabled)
    {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope, QStringLiteral("MediaDownloader-x64-debug"), QStringLiteral("BatchHistory"));
        settings.setFallbacksEnabled(false);
        settings.sync();
        settingsFailed = settings.status() != QSettings::NoError;
        const QSignalBlocker blocker(m_batchHistoryEnabled);
        m_batchHistoryEnabled->setChecked(!settingsFailed && settings.value("enabled", true).toBool());
    }
    m_batchHistoryTable->setRowCount(result.entries.size());
    for (int i = 0; i < result.entries.size(); ++i)
    {
        const auto entry = result.entries.at(result.entries.size() - 1 - i);
        m_batchHistoryTable->setItem(i, 0, new QTableWidgetItem(QString::number(entry.succeeded)));
        m_batchHistoryTable->setItem(i, 1, new QTableWidgetItem(QString::number(entry.failed)));
        m_batchHistoryDetails.append(entry.rows);
        if (m_batchHistoryDetailsButton)
            m_batchHistoryTable->setItem(i, 2, new QTableWidgetItem(entry.rows.isEmpty()
                ? QStringLiteral("仅摘要") : QStringLiteral("可查看")));
    }
    QString status;
    switch (result.status)
    {
    case BatchHistory::Status::Invalid: status = QStringLiteral("历史数据损坏，已保留原记录。"); break;
    case BatchHistory::Status::Unsupported: status = QStringLiteral("历史版本不受支持，已保留原记录。"); break;
    case BatchHistory::Status::IoError: status = QStringLiteral("无法读取批次历史。"); break;
    case BatchHistory::Status::Busy: status = QStringLiteral("批次历史正忙。"); break;
    case BatchHistory::Status::Changed: break;
    case BatchHistory::Status::Ok:
        if (result.entries.isEmpty()) status = QStringLiteral("暂无批次记录。");
        break;
    }
    if (settingsFailed) status = QStringLiteral("无法读取历史记录开关。") + u' ' + status;
    if (!m_batchHistoryWriteNotice.isEmpty()) status = m_batchHistoryWriteNotice + u' ' + status;
    m_batchHistoryStatus->setText(status.trimmed());
    m_batchHistoryStatus->setVisible(!status.isEmpty());
    if (m_batchHistoryCount)
    {
        const bool readable = result.status == BatchHistory::Status::Ok;
        m_batchHistoryCount->setText(readable ? QStringLiteral("%1 条记录 · 最新优先").arg(result.entries.size()) : QString{});
        m_batchHistoryCount->setVisible(readable);
    }
}
#endif

QWidget* YtdlpGuiRelease_2_0::createHistoryPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);

    layout->setContentsMargins(WorkbenchPageInset, WorkbenchPageTop, WorkbenchPageInset, 12);
    layout->setSpacing(18);

    layout->addWidget(pageTitle("历史记录"));
    layout->setSpacing(12);

#ifndef NDEBUG
    if (qApp->property("g4RegularBatchHistory").toBool() || !qApp->property("g4BatchHistoryDirectory").toString().isEmpty())
    {
        const bool showDetails = qApp->property("g4RegularBatchHistory").toBool();
        layout->setSpacing(12);
        layout->addWidget(mutedLabel(showDetails
            ? QStringLiteral("查看最近 %1 批的链接结算。历史记录不代表下载文件仍存在。").arg(BatchHistory::MaxRecords)
            : QStringLiteral("查看已保存批次的链接结算。")));

        auto* controlsCard = createCard();
        controlsCard->setObjectName("g4HistoryControlsCard");
        auto* historyControls = new QHBoxLayout(controlsCard);
        historyControls->setContentsMargins(14, 8, 14, 8);
        historyControls->setSpacing(12);
        layout->addWidget(controlsCard);

        class HistoryPanels final : public QWidget
        {
        public:
            HistoryPanels() : panels(new QVBoxLayout(this)) {}
            QBoxLayout* const panels;

        protected:
            void resizeEvent(QResizeEvent* event) override
            {
                QWidget::resizeEvent(event);
                panels->setDirection(width() >= 800 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
            }
        };
        auto* panels = new HistoryPanels;
        panels->setObjectName("g4HistoryPanels");
        panels->panels->setContentsMargins(0, 0, 0, 0);
        panels->panels->setSpacing(12);
        layout->addWidget(panels, 1);

        auto* listCard = createCard();
        listCard->setObjectName("g4HistoryListCard");
        auto* listLayout = new QVBoxLayout(listCard);
        listLayout->setContentsMargins(14, 10, 14, 10);
        listLayout->setSpacing(8);
        panels->panels->addWidget(listCard, 2);
        auto* heading = new QHBoxLayout;
        heading->addWidget(sectionTitle(QStringLiteral("批次记录")));
        heading->addStretch();
        m_batchHistoryCount = mutedLabel(QString{});
        m_batchHistoryCount->setObjectName("g4HistoryCount");
        m_batchHistoryCount->setWordWrap(false);
        heading->addWidget(m_batchHistoryCount);
        listLayout->addLayout(heading);

        m_batchHistoryStatus = mutedLabel(QString{});
        m_batchHistoryStatus->setObjectName("g4HistoryStatus");
        listLayout->addWidget(m_batchHistoryStatus);
        m_batchHistoryTable = new QTableWidget(0, showDetails ? 3 : 2, listCard);
        m_batchHistoryTable->setObjectName("g4HistoryTable");
        QStringList headers{QStringLiteral("成功链接"), QStringLiteral("失败链接")};
        if (showDetails) headers.append(QStringLiteral("详情"));
        m_batchHistoryTable->setHorizontalHeaderLabels(headers);
        m_batchHistoryTable->verticalHeader()->hide();
        m_batchHistoryTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_batchHistoryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_batchHistoryTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_batchHistoryTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_batchHistoryTable->setAlternatingRowColors(true);
        listLayout->addWidget(m_batchHistoryTable, 1);

        auto* detailCard = createCard();
        detailCard->setObjectName("g4HistoryDetailCard");
        auto* detailLayout = new QVBoxLayout(detailCard);
        detailLayout->setContentsMargins(14, 10, 14, 10);
        detailLayout->setSpacing(8);
        panels->panels->addWidget(detailCard, 3);
        detailLayout->addWidget(sectionTitle(QStringLiteral("批次详情")));
        const auto noSelection = QStringLiteral("选择一条批次记录以查看详情。");
        auto* detailSummary = mutedLabel(noSelection);
        detailSummary->setObjectName("g4HistoryDetailSummary");
        detailLayout->addWidget(detailSummary);
        QTableWidget* inlineDetails = nullptr;
        if (showDetails)
        {
            inlineDetails = new QTableWidget(0, 6, detailCard);
            inlineDetails->setObjectName("g4HistoryInlineDetailsTable");
            inlineDetails->setHorizontalHeaderLabels({QStringLiteral("序号"), QStringLiteral("结果"),
                QStringLiteral("路径报告"), QStringLiteral("找到"), QStringLiteral("未找到"), QStringLiteral("未核对")});
            inlineDetails->verticalHeader()->hide();
            inlineDetails->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
            inlineDetails->setEditTriggers(QAbstractItemView::NoEditTriggers);
            inlineDetails->setSelectionMode(QAbstractItemView::NoSelection);
            inlineDetails->setAlternatingRowColors(true);
            inlineDetails->setToolTip(QStringLiteral("状态取自链接结算时。找到不代表本次新建。"));
            inlineDetails->hide();
            detailLayout->addWidget(inlineDetails, 1);
        }
        auto* detailSpace = new QWidget(detailCard);
        detailLayout->addWidget(detailSpace, 1);

        const auto selectedRow = [this] {
            const auto selection = m_batchHistoryTable->selectionModel()->selectedRows();
            return selection.isEmpty() ? -1 : selection.constFirst().row();
        };
        connect(m_batchHistoryTable, &QTableWidget::itemSelectionChanged, this,
            [this, selectedRow, detailSummary, inlineDetails, detailSpace, noSelection] {
                const int row = selectedRow();
                const bool selected = row >= 0 && row < m_batchHistoryDetails.size();
                const bool hasDetails = selected && inlineDetails && !m_batchHistoryDetails.at(row).isEmpty();
                if (m_batchHistoryDetailsButton) m_batchHistoryDetailsButton->setEnabled(hasDetails);
                if (m_batchHistoryDeleteButton) m_batchHistoryDeleteButton->setEnabled(selected && !m_batchHistoryRevision.isEmpty());
                if (selected)
                {
                    auto text = QStringLiteral("成功 %1 · 失败 %2")
                        .arg(m_batchHistoryTable->item(row, 0)->text(), m_batchHistoryTable->item(row, 1)->text());
                    if (!hasDetails) text += QStringLiteral(" · 仅摘要");
                    detailSummary->setText(text);
                }
                else detailSummary->setText(noSelection);
                if (inlineDetails)
                {
                    inlineDetails->setRowCount(0);
                    if (hasDetails)
                    {
                        const auto& rows = m_batchHistoryDetails.at(row);
                        inlineDetails->setRowCount(static_cast<int>(rows.size()));
                        for (int i = 0; i < rows.size(); ++i)
                        {
                            const auto& record = rows.at(i);
                            const auto cell = [inlineDetails, i](int column, const QString& text) {
                                inlineDetails->setItem(i, column, new QTableWidgetItem(text));
                            };
                            cell(0, QString::number(i + 1));
                            cell(1, record.outcome == BatchDownloadQueue::Outcome::Succeeded ? QStringLiteral("成功") : QStringLiteral("失败"));
                            cell(2, record.reports ? QString::number(*record.reports) + (record.truncated ? QStringLiteral("（超限）") : QString{}) : QStringLiteral("未采集"));
                            cell(3, record.reports ? QString::number(record.present) : QStringLiteral("—"));
                            cell(4, record.reports ? QString::number(record.notFound) : QStringLiteral("—"));
                            cell(5, record.reports ? QString::number(record.notChecked) : QStringLiteral("—"));
                        }
                    }
                    inlineDetails->setVisible(hasDetails);
                }
                detailSpace->setVisible(!hasDetails);
            });

        auto* refresh = secondaryButton(QStringLiteral("刷新历史"));
        refresh->setObjectName("g4RefreshHistory");
        refresh->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
        historyControls->addWidget(refresh);
        connect(refresh, &QPushButton::clicked, this, &YtdlpGuiRelease_2_0::refreshBatchHistory);
        if (showDetails)
        {
            m_batchHistoryDetailsButton = secondaryButton(QStringLiteral("查看批次详情…"));
            m_batchHistoryDetailsButton->setObjectName("g4HistoryDetailsButton");
            m_batchHistoryEnabled = new QCheckBox(QStringLiteral("保存批次历史"), page);
            m_batchHistoryEnabled->setObjectName("g4HistoryEnabled");
            m_batchHistoryEnabled->setToolTip(QStringLiteral("关闭后暂停保存新批次和跨批预览。已有记录仍可查看或删除。"));
            m_batchHistoryDeleteButton = secondaryButton(QStringLiteral("删除所选历史记录…"));
            m_batchHistoryDeleteButton->setObjectName("g4HistoryDeleteButton");
            historyControls->addWidget(m_batchHistoryEnabled);
            auto* actions = new QHBoxLayout;
            actions->setSpacing(12);
            auto* hint = mutedLabel(QStringLiteral("删除记录不会删除下载文件。"));
            detailLayout->addWidget(hint);
            actions->addWidget(m_batchHistoryDetailsButton);
            actions->addWidget(m_batchHistoryDeleteButton);
            actions->addStretch();
            detailLayout->addLayout(actions);
            connect(m_batchHistoryEnabled, &QCheckBox::toggled, this, &YtdlpGuiRelease_2_0::setBatchHistoryEnabled);
            connect(m_batchHistoryDeleteButton, &QPushButton::clicked, this, &YtdlpGuiRelease_2_0::deleteSelectedBatchHistory);
            connect(m_batchHistoryDetailsButton, &QPushButton::clicked, this, [this, selectedRow] {
                const int row = selectedRow();
                if (row >= 0 && row < m_batchHistoryDetails.size())
                    showBatchResultDetails(m_batchHistoryDetails.at(row), QStringLiteral("批次历史详情"),
                        QStringLiteral("g4HistoryDetailsTable"));
            });
        }
        historyControls->addStretch();
        refreshBatchHistory();
        return page;
    }
#endif
    layout->addWidget(
        mutedLabel(
            "下载历史保存和文件管理将在后续版本实现。"
        )
    );

    layout->addStretch();
    return page;
}

// ============================================================
// 设置页
// ============================================================

QWidget* YtdlpGuiRelease_2_0::createSettingsPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setSizeConstraint(QLayout::SetMinimumSize);

    layout->setContentsMargins(WorkbenchPageInset, WorkbenchPageTop, WorkbenchPageInset, 12);
    layout->setSpacing(12);

    auto* environmentCard = createCard();
    environmentCard->setObjectName("settingsEnvironmentCard");
    auto* environmentLayout =
        new QVBoxLayout(environmentCard);

    environmentLayout->setContentsMargins(
        24, 22, 24, 22
    );

    environmentLayout->setSpacing(14);

    environmentLayout->addWidget(
        sectionTitle("运行环境")
    );

    auto* environmentInfo = new QGridLayout;
    environmentInfo->setHorizontalSpacing(16);
    environmentInfo->setVerticalSpacing(8);
    environmentInfo->setColumnStretch(0, 1);
    environmentInfo->setColumnStretch(1, 1);
    environmentInfo->addWidget(mutedLabel("Qt Framework：6.8.3"), 0, 0);
    environmentInfo->addWidget(mutedLabel("下载引擎：yt-dlp"), 0, 1);
    environmentInfo->addWidget(mutedLabel("音视频合并：FFmpeg"), 1, 0);
    environmentInfo->addWidget(mutedLabel("字体：Noto Sans SC"), 1, 1);
    environmentLayout->addLayout(environmentInfo);
    environmentLayout->addWidget(mutedLabel(
        "网络与代理：本程序不单独设置代理。解析和下载启动 yt-dlp 时都保留继承的代理环境变量；"
        "实际连接由 yt-dlp 决定，本页不检测或显示代理地址。"));

    auto* pathCard = createCard();
    auto* pathLayout = new QVBoxLayout(pathCard);

    pathLayout->setContentsMargins(24, 22, 24, 22);
    pathLayout->setSpacing(14);

    pathLayout->addWidget(
        sectionTitle("默认下载目录")
    );
    pathLayout->addWidget(mutedLabel("选择后直接保存为默认目录；工作台已设置的本次保存目录不变。"));

    auto* row = new QHBoxLayout;

    auto* pathInput = new QLineEdit;
    pathInput->setObjectName("settingsDownloadDirectory");
    pathInput->setMinimumHeight(48);
    pathInput->setReadOnly(true);

    auto* browseButton =
        secondaryButton("选择目录");

    row->addWidget(pathInput, 1);
    row->addWidget(browseButton);

    pathLayout->addLayout(row);

    pathCard->setObjectName("settingsDirectoryCard");
    layout->addWidget(pathCard);

    auto* startupCard = createCard();
    startupCard->setObjectName("settingsStartupCard");
    auto* startupLayout = new QVBoxLayout(startupCard);
    startupLayout->setContentsMargins(24, 22, 24, 22);
    startupLayout->setSpacing(12);
    startupLayout->addWidget(sectionTitle("启动默认设置"));
    auto* startupHint = mutedLabel("保存后于下次启动时应用；当前工作台参数和已暂存项目保持原值。");
    startupHint->setWordWrap(true);
    startupLayout->addWidget(startupHint);

    auto* mediaColumn = new QWidget;
    auto* outputColumn = new QWidget;
    const auto makeColumn = [](QWidget* widget) {
        auto* column = new QVBoxLayout(widget);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(12);
        return column;
    };
    auto* mediaDefaults = makeColumn(mediaColumn);
    auto* outputDefaults = makeColumn(outputColumn);
    mediaDefaults->addWidget(sectionTitle("媒体格式"));

    // Use the same choices as the session controls, but keep separate widget state.
    auto* startupChoices = new QVBoxLayout;
    startupChoices->setSpacing(4);
    mediaDefaults->addLayout(startupChoices);
    const auto addStartupChoice = [startupChoices](const QComboBox& source, const char* name) {
        QComboBox* choice = nullptr;
        auto* row = new QHBoxLayout;
        auto* label = mutedLabel(source.accessibleName());
        label->setMinimumWidth(88);
        choice = new QComboBox;
        choice->setMinimumHeight(36);
        label->setBuddy(choice);
        row->addWidget(label);
        row->addWidget(choice, 1);
        startupChoices->addLayout(row);
        choice->setObjectName(name);
        choice->setAccessibleName(source.accessibleName());
        for (int i = 0; i < source.count(); ++i)
            choice->addItem(source.itemText(i), source.itemData(i));
        return choice;
    };
    auto* startupMode = addStartupChoice(*m_modeBox, "startupMode");
    auto* startupQuality = addStartupChoice(*m_qualityBox, "startupQuality");
    auto* startupContainer = addStartupChoice(*m_containerBox, "startupContainer");

    auto* fpsDefaults = new QVBoxLayout;
    fpsDefaults->setSpacing(4);
    fpsDefaults->addWidget(sectionTitle("解析筛选"));
    QComboBox* startupFps = nullptr;
    const auto fpsTitle = QStringLiteral("默认帧率（仅当前解析）");
    fpsDefaults->addWidget(optionWidget(fpsTitle, startupFps, {}));
    auto* fpsHint = mutedLabel("只筛选当前解析结果，不影响批量下载。");
    fpsHint->setWordWrap(true);
    fpsDefaults->addWidget(fpsHint);
    startupFps->setObjectName("startupParsedFps");
    startupFps->setAccessibleName(fpsTitle);
    startupFps->setToolTip(QStringLiteral("解析后优先使用所选档位；没有该档位则用自动。不限制批量自动下载。"));
    for (const int rate : ParsedFpsFilter::startupRates)
        startupFps->addItem(rate > 0 ? QStringLiteral("%1 FPS").arg(rate) : QStringLiteral("自动"), rate);
    mediaDefaults->addLayout(fpsDefaults);

    auto* subtitleDefaults = new QVBoxLayout;
    auto* processingDefaults = new QVBoxLayout;
    subtitleDefaults->setSpacing(6);
    processingDefaults->setSpacing(6);
    mediaDefaults->addLayout(subtitleDefaults);
    outputDefaults->addLayout(processingDefaults);
    const auto addStartupCheck = [](QVBoxLayout* group, const QCheckBox& source, const char* name) {
        auto* check = new QCheckBox(source.text());
        check->setObjectName(name);
        group->addWidget(check);
        return check;
    };
    subtitleDefaults->addWidget(sectionTitle("字幕"));
    auto* startupSubtitles = addStartupCheck(subtitleDefaults, *m_subtitlesCheck, "startupSubtitles");
    auto* startupAutoSubtitles = addStartupCheck(subtitleDefaults, *m_autoSubtitlesCheck, "startupAutoSubtitles");
    auto* startupExcludeChat = addStartupCheck(subtitleDefaults, *m_excludeLiveChatCheck, "startupExcludeChat");
    auto* startupLanguages = new QLineEdit;
    startupLanguages->setObjectName("startupSubtitleLanguages");
    startupLanguages->setAccessibleName(QStringLiteral("字幕语言代码"));
    startupLanguages->setPlaceholderText(m_subtitleLangsEdit->placeholderText());
    startupLanguages->setMinimumHeight(36);
    subtitleDefaults->addWidget(startupLanguages);
    processingDefaults->addWidget(sectionTitle("播放列表 / 频道"));
    auto* startupPlaylist = addStartupCheck(processingDefaults, *m_playlistCheck, "startupPlaylist");
    auto* startupLimit = new QSpinBox;
    startupLimit->setObjectName("startupPlaylistLimit");
    startupLimit->setAccessibleName(QStringLiteral("播放列表数量上限"));
    startupLimit->setRange(PlaylistStartupDefault::minLimit, PlaylistStartupDefault::maxLimit);
    startupLimit->setSpecialValueText(QStringLiteral("全部"));
    startupLimit->setPrefix(QStringLiteral("最多 "));
    startupLimit->setSuffix(QStringLiteral(" 个"));
    startupLimit->setMinimumWidth(120);
    processingDefaults->addWidget(startupLimit, 0, Qt::AlignLeft);

    auto* postDefaults = new QVBoxLayout;
    postDefaults->setSpacing(6);
    postDefaults->addWidget(sectionTitle("后处理"));
    auto* startupThumbnail = addStartupCheck(postDefaults, *m_embedThumbnailCheck, "startupThumbnail");
    auto* startupMetadata = addStartupCheck(postDefaults, *m_embedMetadataCheck, "startupMetadata");
    outputDefaults->addLayout(postDefaults);
    startupLayout->addWidget(new HomeSetupRow(mediaColumn, outputColumn, startupCard, 780));
    connect(startupPlaylist, &QCheckBox::toggled, startupLimit, &QWidget::setEnabled);

    const QSettings defaults;
    ModeStartupDefault::restore(defaults, *startupMode);
    QualityStartupDefault::restore(defaults, *startupQuality);
    ContainerStartupDefault::restore(defaults, *startupContainer);
    startupFps->setCurrentIndex(startupFps->findData(ParsedFpsFilter::loadStartupRate(defaults)));
    const auto subtitles = SubtitleStartupDefault::load(defaults);
    startupSubtitles->setChecked(subtitles.subtitles);
    startupAutoSubtitles->setChecked(subtitles.autoSubtitles);
    startupExcludeChat->setChecked(subtitles.excludeLiveChat);
    startupLanguages->setText(subtitles.languages);
    const auto post = PostProcessingStartupDefault::load(defaults);
    startupThumbnail->setChecked(post.embedThumbnail);
    startupMetadata->setChecked(post.embedMetadata);
    const auto playlist = PlaylistStartupDefault::load(defaults);
    startupPlaylist->setChecked(playlist.allowPlaylist);
    startupLimit->setValue(playlist.playlistLimit);
    startupLimit->setEnabled(playlist.allowPlaylist);

    auto* saveStartup = secondaryButton("保存启动默认设置");
    saveStartup->setObjectName("saveStartupDefaults");
    saveStartup->setProperty("workbenchPrimary", true);
    startupLayout->addWidget(saveStartup, 0, Qt::AlignRight);
    connect(saveStartup, &QPushButton::clicked, this,
        [this, startupMode, startupQuality, startupContainer, startupSubtitles, startupAutoSubtitles,
         startupExcludeChat, startupLanguages, startupThumbnail, startupMetadata, startupPlaylist, startupLimit, startupFps] {
            QSettings settings;
            ModeStartupDefault::stage(settings, *startupMode);
            QualityStartupDefault::stage(settings, *startupQuality);
            ContainerStartupDefault::stage(settings, *startupContainer);
            SubtitleStartupDefault::stage(settings, {startupSubtitles->isChecked(), startupAutoSubtitles->isChecked(),
                startupExcludeChat->isChecked(), startupLanguages->text()});
            PostProcessingStartupDefault::stage(settings, {startupThumbnail->isChecked(), startupMetadata->isChecked()});
            PlaylistStartupDefault::stage(settings, {startupPlaylist->isChecked(), startupLimit->value()});
            settings.setValue(ParsedFpsFilter::startupKey, startupFps->currentData().toInt());
            settings.sync();
            if (settings.status() == QSettings::NoError)
                statusBar()->showMessage(QStringLiteral("已保存启动默认设置，下次启动时生效。"), 5000);
            else
                QMessageBox::warning(this, "无法保存启动默认设置", "未能确认保存成功。请检查应用设置存储是否可写后重试。");
        });
    layout->addWidget(startupCard);

    // ========================================================
    // Cookie / 登录
    // ========================================================

    auto* cookieCard = createCard();
    cookieCard->setObjectName("settingsLoginCard");
    auto* cookieLayout = new QVBoxLayout(cookieCard);

    cookieLayout->setContentsMargins(24, 22, 24, 22);
    cookieLayout->setSpacing(14);

    cookieLayout->addWidget(sectionTitle("Cookie / 登录"));

    m_cookiePathInput = new QLineEdit;
    m_cookiePathInput->setObjectName("settingsCookieStatus");
    m_cookiePathInput->setAccessibleName(QStringLiteral("Cookie 状态"));
    m_cookiePathInput->setMinimumHeight(48);
    m_cookiePathInput->setReadOnly(true);
    m_cookiePathInput->setPlaceholderText("尚未保存 Cookie");
    cookieLayout->addWidget(m_cookiePathInput);

    cookieLayout->addWidget(
        mutedLabel(
            "⚠ Cookie 等同于该网站的登录状态，泄露等于账号被他人使用；"
            "建议使用专用小号，不要在公共或共享电脑上导入。\n"
            "程序会在本机保护这份信息，但无法防御以你身份运行的其它程序。"
            "不再需要时请点「清除并删除」。\n"
            "只有主动点击导入或按 Ctrl+Alt+C 才会尝试导入；"
            "导入前会显示风险确认，除非已选择以后不再提示。"
        )
    );

    auto* cookieRow = new QHBoxLayout;
    cookieRow->setSpacing(12);

    auto* cookieBrowseButton = secondaryButton("从文件导入…");
    m_cookieClearButton = secondaryButton("清除并删除");
    m_cookieClearButton->setToolTip("请在当前解析或下载任务结束后清除已保存的 Cookie。");

    cookieRow->addWidget(cookieBrowseButton);
    cookieRow->addWidget(m_cookieClearButton);
    cookieRow->addStretch();

    cookieLayout->addLayout(cookieRow);
    cookieLayout->addWidget(mutedLabel("导入和清除不需要点「保存启动默认设置」。清除本机 Cookie 不会撤销网站会话。"));

    auto* cookieBrowserRow = new QHBoxLayout;
    cookieBrowserRow->setSpacing(12);

    cookieBrowserRow->addWidget(mutedLabel("从浏览器读取（仅下载）"));

    m_cookieBrowserBox = new QComboBox;
    m_cookieBrowserBox->addItems(
        { "不使用", "Firefox", "Edge", "Chrome" }
    );
    m_cookieBrowserBox->setFixedHeight(44);
    m_cookieBrowserBox->setMinimumWidth(180);

    cookieBrowserRow->addWidget(m_cookieBrowserBox);
    cookieBrowserRow->addStretch();

    cookieLayout->addLayout(cookieBrowserRow);
    auto* downloadLoginHint = mutedLabel(
        "下载优先使用已导入的 Cookie。没有已保存的 Cookie 时，下载才会尝试读取所选浏览器；"
        "选「不使用」只关闭浏览器来源，不会停用已导入的 Cookie。"
        "已保存的 Cookie 无法准备时，本次任务会停止准备，不会改用浏览器。");
    downloadLoginHint->setWordWrap(true);
    cookieLayout->addWidget(downloadLoginHint);

    // --------------------------------------------------------
    // 一键导入：把剪贴板里的 Cookie 加密保存
    // --------------------------------------------------------

    auto* cookieImportRow = new QHBoxLayout;
    cookieImportRow->setSpacing(12);

    cookieImportRow->addWidget(mutedLabel("Cookie 域名"));

    m_cookieDomainEdit = new QLineEdit;
    m_cookieDomainEdit->setMinimumHeight(44);
    m_cookieDomainEdit->setMinimumWidth(220);
    m_cookieDomainEdit->setPlaceholderText(".bilibili.com");

    auto* cookieImportButton =
        secondaryButton("从剪贴板导入");

    cookieImportRow->addWidget(m_cookieDomainEdit);
    cookieImportRow->addWidget(cookieImportButton);
    cookieImportRow->addStretch();

    cookieLayout->addLayout(cookieImportRow);

    m_cookieHintLabel = mutedLabel(QString());

    cookieLayout->addWidget(m_cookieHintLabel);

    layout->addWidget(cookieCard);
    layout->addWidget(environmentCard);

    // 全窗口快捷键：复制完成后按 Ctrl+Alt+C 即可导入。
    auto* cookieShortcut =
        new QShortcut(QKeySequence("Ctrl+Alt+C"), this);

    cookieShortcut->setContext(Qt::WindowShortcut);
#ifndef NDEBUG
    if (regularPublishFieldTrial()) cookieShortcut->setEnabled(false);
#endif

    connect(
        cookieShortcut,
        &QShortcut::activated,
        cookieImportButton,
        &QPushButton::click
    );

    updateCookieHint();

    connect(
        browseButton,
        &QPushButton::clicked,
        this,
        [this, pathInput]()
        {
            if (m_batchQueue.running() || downloadSlotOccupied())
            {
                QMessageBox::information(
                    this, "下载进行中",
                    "请在当前下载结束后修改保存目录。"
                );
                return;
            }

            const QString dir =
                QFileDialog::getExistingDirectory(
                    this,
                    "选择默认下载目录",
                    m_defaultDownloadDirectory
                );

            if (dir.isEmpty())
                return;

            if (m_batchQueue.running() || downloadSlotOccupied()) return;

            QSettings settings;
            settings.setValue("download/directory", dir);
            settings.sync();
            if (settings.status() != QSettings::NoError)
            {
                QMessageBox::warning(this, "无法保存默认下载目录", "未能确认保存成功，请重试。");
                return;
            }

            m_defaultDownloadDirectory = dir;
            pathInput->setText(dir);
            if (!m_hasSessionDownloadDirectory)
            {
                m_downloadDirectory = dir;
                showDownloadOutputFolder(dir);
            }
        }
    );

    pathInput->setPlaceholderText(
        "默认使用 Windows 下载文件夹"
    );

    // ========================================================
    // Cookie / 登录控件
    // ========================================================

    connect(
        cookieBrowseButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            if (!confirmCookieImport())
                return;

            const QString file =
                QFileDialog::getOpenFileName(
                    this,
                    "从文件导入 Cookie",
                    QString(),
                    "Cookie 文件 (*.txt);;所有文件 (*.*)"
                );

            if (file.isEmpty())
                return;

            QFile source(file);

            if (!source.open(QIODevice::ReadOnly))
            {
                QMessageBox::warning(
                    this,
                    "无法读取",
                    "无法读取文件：" + file
                );

                return;
            }

            const QByteArray content = source.readAll();

            source.close();

            if (!writeProtectedCookieFile(m_cookieFile, content))
            {
                QMessageBox::warning(
                    this,
                    "无法保存 Cookie",
                    "保存失败。请检查本机应用数据目录的写入权限。"
                );

                return;
            }

            markCookieImported();

            updateCookieStatusText();
            saveSettings();
            updateCookieHint();

            QMessageBox::information(
                this,
                "Cookie 已保存",
                "已保存到本机，无需手动管理。\n"
                "请勿分享你的登录信息；不再需要时点「清除并删除」。\n"
                "原文件未被删除，也不会再被程序引用。"
            );
        }
    );

    connect(
        m_cookieClearButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            if (!canClearSavedCookie())
                return;

            // 使用自定义中文按钮，避免依赖 Qt 翻译文件。
            QMessageBox box(this);

            box.setIcon(QMessageBox::Question);
            box.setWindowTitle("删除已保存的 Cookie");
            box.setText(
                "将删除本机保存的 Cookie。\n"
                "确认继续？（不会影响任何下载文件）"
            );

            QPushButton* deleteButton =
                box.addButton(
                    "删除",
                    QMessageBox::DestructiveRole
                );

            QPushButton* cancelButton =
                box.addButton(
                    "取消",
                    QMessageBox::RejectRole
                );

            box.setDefaultButton(cancelButton);
            box.setEscapeButton(cancelButton);

            box.exec();

            // The modal dialog runs an event loop; check occupancy again before any IO.
            if (box.clickedButton() != deleteButton || !canClearSavedCookie())
                return;

            ++m_importedCookieRevision;
            if (!m_cookieFile.isEmpty())
                wipeAndRemoveFile(m_cookieFile);

            {
                QSettings settings;
                settings.remove("cookies/importedAt");
            }

            m_cookieExpired = false;

            cleanupTempCookieFile();
            updateCookieStatusText();
            saveSettings();
            updateCookieHint();
        }
    );

    connect(
        m_cookieBrowserBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        [this](int) { saveSettings(); }
    );

    connect(
        m_cookieDomainEdit,
        &QLineEdit::editingFinished,
        this,
        [this]() { saveSettings(); }
    );

    // 一键导入：剪贴板 Cookie → 加密保存
    connect(
        cookieImportButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            if (!confirmCookieImport())
                return;

            const QString header =
                QGuiApplication::clipboard()->text().trimmed();

            if (header.isEmpty())
            {
                QMessageBox::warning(
                    this,
                    "剪贴板为空",
                    "请先在浏览器中复制 Cookie 值，再点击该按钮。"
                );

                return;
            }

            QString domain = m_cookieDomainEdit
                ? m_cookieDomainEdit->text().trimmed()
                : QString();

            // 域名框里若不是合法域名（常见于把登录信息误粘进来），
            // 立即清空，避免凭证停留在界面上，并改用链接推断。
            if (!domain.isEmpty() &&
                !isPlausibleCookieDomain(domain))
            {
                domain.clear();

                if (m_cookieDomainEdit)
                    m_cookieDomainEdit->clear();
            }

            // 依次尝试：首页链接 → 上次成功解析的视频链接。
            if (domain.isEmpty())
            {
                QString sourceUrl = m_urlInput
                    ? m_urlInput->text().trimmed()
                    : QString();

                if (!sourceUrl.isEmpty() && singleUrlInput(sourceUrl).isEmpty())
                {
                    QMessageBox::information(this, "请明确Cookie域名", "首页有多个链接，不能据此推导Cookie所属站点。\n请在域名框明确填写所属站点后再主动导入。");
                    return;
                }
                if (sourceUrl.isEmpty())
                    sourceUrl = m_videoInfo.webpageUrl;

                QString host = QUrl(sourceUrl).host();

                if (host.startsWith("www."))
                    host.remove(0, 4);

                if (!host.isEmpty())
                    domain = "." + host;
            }

            // 仍然无法推断时，弹一个预填 B 站域名的输入框。
            if (domain.isEmpty())
            {
                bool accepted = false;

                const QString input = QInputDialog::getText(
                    this,
                    "填写 Cookie 域名",
                    "这些 Cookie 属于哪个站点？\n"
                    "例如：.bilibili.com",
                    QLineEdit::Normal,
                    ".bilibili.com",
                    &accepted
                );

                if (!accepted)
                    return;

                domain = input.trimmed();
            }

            if (!domain.isEmpty() &&
                !isPlausibleCookieDomain(domain))
            {
                QMessageBox::warning(
                    this,
                    "域名格式不正确",
                    "这里需要填站点域名，例如 .bilibili.com。\n\n"
                    "登录信息请先复制到剪贴板，再点「从剪贴板导入」"
                    "（或按 Ctrl+Alt+C）。"
                );

                return;
            }

            if (domain.isEmpty())
            {
                QMessageBox::warning(
                    this,
                    "缺少域名",
                    "请先在「Cookie 域名」中填写域名，"
                    "例如 .bilibili.com。"
                );

                return;
            }

            const QString content =
                cookiesHeaderToNetscape(
                    prepareCookieHeader(header),
                    domain
                );

            if (content.isEmpty())
            {
                QMessageBox::warning(
                    this,
                    "无法解析 Cookie",
                    "剪贴板内容中没有找到 name=value 形式的 Cookie。"
                );

                return;
            }

            if (!writeProtectedCookieFile(
                m_cookieFile,
                content.toUtf8()))
            {
                QMessageBox::warning(
                    this,
                    "无法保存 Cookie",
                    "保存失败。请检查本机应用数据目录的写入权限。"
                );

                return;
            }

            if (m_cookieDomainEdit)
                m_cookieDomainEdit->setText(domain);

            markCookieImported();

            updateCookieStatusText();
            saveSettings();
            updateCookieHint();

            QMessageBox::information(
                this,
                "Cookie 已导入",
                "已保存到本机，无需手动管理。\n"
                "请勿分享你的登录信息；不再需要时点「清除并删除」。"
            );
        }
    );

    layout->addStretch();

    // 设置项较多，包进滚动区域，避免窗口较小时底部被裁切。
    page->setObjectName("contentPage");

    auto* scroll = new QScrollArea;
    scroll->setObjectName("settingsScrollArea");

    scroll->setWidget(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    scroll->setHorizontalScrollBarPolicy(
        Qt::ScrollBarAlwaysOff
    );

    scroll->setVerticalScrollBarPolicy(
        Qt::ScrollBarAsNeeded
    );

    auto* settings = new QWidget;
    settings->setObjectName("contentPage");
    auto* settingsLayout = new QVBoxLayout(settings);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    settingsLayout->setSpacing(0);
    auto* settingsHeading = new QVBoxLayout;
    settingsHeading->setContentsMargins(WorkbenchPageInset, WorkbenchPageTop, WorkbenchPageInset, 8);
    settingsHeading->setSpacing(4);
    settingsHeading->addWidget(pageTitle("软件设置"));
    settingsHeading->addWidget(mutedLabel("管理保存目录、启动默认值和登录设置。"));
    settingsLayout->addLayout(settingsHeading);

    auto* shortcutBand = new QHBoxLayout;
    shortcutBand->setContentsMargins(WorkbenchPageInset, 0, WorkbenchPageInset, 0);
    auto* shortcuts = createCard();
    shortcuts->setObjectName("settingsQuickNav");
    auto* shortcutLayout = new QHBoxLayout(shortcuts);
    shortcutLayout->setContentsMargins(10, 4, 10, 4);
    shortcutLayout->setSpacing(8);
    const QList<QWidget*> categoryCards{pathCard, startupCard, cookieCard, environmentCard};
    const auto addCategory = [scroll, shortcuts, shortcutLayout, categoryCards](
        QWidget* target, const QString& text, const char* name) {
        auto* button = secondaryButton(text);
        button->setObjectName(name);
        button->setParent(shortcuts);
        button->setMinimumHeight(36);
        button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        button->setCheckable(true);
        button->setAutoExclusive(true);
        shortcutLayout->addWidget(button);
        QObject::connect(button, &QPushButton::toggled, scroll, [scroll, categoryCards, target](bool checked) {
            if (!checked) return;
            for (auto* card : categoryCards) card->setVisible(card == target);
            scroll->verticalScrollBar()->setValue(0);
        });
        return button;
    };
    auto* directoryCategory = addCategory(pathCard, QStringLiteral("默认下载目录"), "settingsJumpDirectory");
    addCategory(startupCard, QStringLiteral("启动默认设置"), "settingsJumpStartup");
    addCategory(cookieCard, QStringLiteral("Cookie / 登录"), "settingsJumpLogin");
    addCategory(environmentCard, QStringLiteral("运行环境"), "settingsJumpEnvironment");
    directoryCategory->setChecked(true);
    shortcutLayout->addStretch();
    shortcutBand->addWidget(shortcuts);
    settingsLayout->addLayout(shortcutBand);
    settingsLayout->addWidget(scroll, 1);

    // The settings widgets are created before the constructor initializes the directory.
    connect(m_pages, &QStackedWidget::currentChanged, settings, [this, settings, pathInput](int index) {
        if (m_pages->widget(index) != settings) return;
        pathInput->setText(m_defaultDownloadDirectory);
        updateCookieHint();
    });
    return settings;
}

// ============================================================
// Fluent 浅色样式
// ============================================================

void YtdlpGuiRelease_2_0::initializeStyle()
{
    setStyleSheet(R"(
        QMainWindow {
            background-color: #F6F8FC;
        }

        QWidget {
            color: #202938;
        }

        QWidget#centralRoot,
        QWidget#contentPage,
        QWidget#pageContainer,
        QWidget#homeContent,
        QScrollArea#homeScrollArea,
        QScrollArea#settingsScrollArea, QScrollArea#taskScrollArea, QWidget#taskContent, QWidget#taskViewport {
            background-color: #F6F8FC;
        }

        QLabel {
            background-color: transparent;
            border: none;
        }

        QLabel#brand { color: #172B45; font-size: 13pt; font-weight: 700; }
        QLabel#workbenchMark { background: #2563EB; color: white; border-radius: 7px; font-size: 14pt; font-weight: 700; }
        QLabel#workspaceNavHeading { color: #526176; font-size: 9pt; font-weight: 600; padding-left: 10px; }

        QFrame#workbenchSidebar { background: white; border-right: 1px solid #DCE3EE; }

        QLabel#pageTitle {
            color: #172B45;
            font-size: 16pt;
            font-weight: 700;
        }

        QLabel#sectionTitle {
            color: #25364B;
            font-size: 12pt;
            font-weight: 600;
        }

        QLabel#mutedText, QLabel#g4HistoryStatus, QLabel#g4HistoryCount,
        QLabel#taskQueueVisibleCount, QLabel#taskQueueEmptyHint,
        QLabel#downloadStatusLabel,
        QLabel#downloadCurrentVideoLabel {
            color: #46566B;
            font-size: 10pt;
            font-weight: 500;
        }

        QLabel#videoTitle {
            color: #172B45;
            font-size: 13pt;
            font-weight: 600;
        }

        QLabel#selectedFormatLabel {
            color: #155DA5;
            font-size: 10pt;
            font-weight: 600;
        }

        QFrame#workbenchHeader, QFrame#homeFixedBar { background: #FFFFFF; border: none; }
        QFrame#workbenchHeader { border-bottom: 1px solid #DFE6EF; }
        QFrame#homeFixedBar { border-top: 1px solid #DFE6EF; }
        QComboBox#homeParameterCombo { padding-right: 24px; }
        QComboBox#homeParameterCombo::drop-down { width: 20px; }
        QComboBox#homeParameterCombo::down-arrow { image: none; }
        QListWidget#navigation {
            background: #FFFFFF;
            border: 0;
            border-radius: 8px;
            outline: none;
            padding: 0;
        }

        QListWidget#navigation::item {
            background-color: transparent;
            color: #35465D;
            border: 1px solid transparent;
            border-radius: 9px;
            padding: 10px 15px;
            margin: 2px;
        }

        QListWidget#navigation::item:selected {
            background-color: #E7EFFF;
            color: #1B4EBC;
            border: 1px solid #D2DFFF;
            font-weight: 600;
        }

        QListWidget#navigation::item:selected:focus {
            border-color: #628AB8;
        }

        QListWidget#navigation::item:hover:!selected {
            background-color: #E1EAF5;
        }

        QFrame#contentCard, QFrame#taskQueueCard, QFrame#taskDetailCard,
        QFrame#g4HistoryControlsCard, QFrame#g4HistoryListCard, QFrame#g4HistoryDetailCard, QFrame#settingsQuickNav,
        QFrame#homeLinkBlock, QFrame#homeOptionsBlock, QFrame#settingsDirectoryCard, QFrame#settingsStartupCard,
        QFrame#settingsLoginCard, QFrame#settingsEnvironmentCard {
            background-color: #FFFFFF;
            border: 1px solid #E0E7F0;
            border-radius: 12px;
        }

        QLineEdit, QPlainTextEdit#urlInputEdit {
            background-color: #FFFFFF;
            color: #202938;
            border: 1px solid #CDD8E6;
            border-radius: 8px;
            padding: 9px 12px;
            font-size: 10pt;
        }

        QLineEdit:focus, QPlainTextEdit#urlInputEdit:focus {
            border-color: #4388D6;
        }

        QComboBox {
            background-color: #FFFFFF;
            color: #26374C;
            border: 1px solid #CDD8E6;
            border-radius: 8px;
            padding: 6px 12px;
            font-size: 10pt;
        }

        QComboBox:hover {
            border-color: #8FB3DD;
        }

        QComboBox::drop-down {
            border: none;
            width: 32px;
        }

        QComboBox QAbstractItemView {
            background-color: #FFFFFF;
            color: #26374C;
            selection-background-color: #DCEBFF;
            selection-color: #1769AA;
        }

        QPushButton {
            background-color: #EDF3FA;
            color: #245783;
            border: 1px solid #DCE5EF;
            border-radius: 8px;
            padding: 10px 18px;
            font-weight: 600;
        }

        QPushButton:enabled:hover { background-color: #EAF1FF; }
        QPushButton:focus, QComboBox:focus, QSpinBox:focus { border: 1px solid #2563EB; }
        QPushButton:disabled {
            background-color: #F0F3F8;
            color: #596675;
            border-color: #DCE3EE;
        }
        QPushButton#primaryButton:enabled, QPushButton[workbenchPrimary="true"]:enabled {
            background-color: #2563EB;
            color: white;
            border-color: #1D4ED8;
            font-weight: 700;
        }
        QPushButton#primaryButton:enabled:hover, QPushButton[workbenchPrimary="true"]:enabled:hover { background-color: #1D4ED8; }
        QPushButton#primaryButton:enabled:focus, QPushButton[workbenchPrimary="true"]:enabled:focus { border-color: #172B57; }
        QPushButton#primaryButton:enabled:pressed, QPushButton[workbenchPrimary="true"]:enabled:pressed { background-color: #1E40AF; }
        QPushButton#openRuntimeLogButton { padding: 5px 12px; }
        QWidget#settingsQuickNav QPushButton {
            padding: 5px 14px; font-weight: 700; text-align: center;
        }
        QPushButton#openRuntimeLogButton { text-align: left; background: white; }
        QPushButton#openRuntimeLogButton:enabled:hover { background: #EAF1FF; }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:checked,
        QWidget#settingsQuickNav QPushButton:checked {
            background: #E7EFFF; color: #1B4EBC; border-color: #B8CCF9; font-weight: 700;
        }

        QWidget#homeContent QPushButton, QFrame[compactHome="true"] QPushButton {
            background: #FFFFFF; color: #26374C; border: 1px solid #CDD8E6;
            border-radius: 5px; padding: 4px 10px;
        }
        QWidget#homeContent QPushButton#workbenchAddLinks:enabled,
        QWidget#homeContent QPushButton#primaryButton:enabled, QFrame[compactHome="true"] QPushButton#primaryButton:enabled {
            background: #2563EB; color: white; border-color: #1D4ED8; font-weight: 700;
        }
        QWidget#homeContent QPushButton#workbenchAddLinks:enabled:hover,
        QWidget#homeContent QPushButton#primaryButton:enabled:hover, QFrame[compactHome="true"] QPushButton#primaryButton:enabled:hover {
            background: #1D4ED8;
        }
        QWidget#homeContent QPushButton#workbenchAddLinks:enabled:focus,
        QWidget#homeContent QPushButton#primaryButton:enabled:focus, QFrame[compactHome="true"] QPushButton#primaryButton:enabled:focus {
            border-color: #172B57;
        }
        QWidget#homeContent QPushButton:disabled, QFrame[compactHome="true"] QPushButton:disabled {
            background: #E9EDF2; color: #596675; border-color: #D5DEE8;
        }
        QFrame#homeFixedBar QPushButton[homeDownloadAction="true"] {
            padding: 3px 8px;
        }
        QWidget#homeContent QPushButton:focus, QFrame[compactHome="true"] QPushButton:focus {
            border-color: #4388D6;
        }
        QWidget#homeContent QToolButton {
            text-align: left; border: 1px solid #CDD8E6; border-radius: 5px; padding: 3px 8px;
        }
        QWidget#homeContent QToolButton:focus { border-color: #2563EB; }
        QWidget#homeContent QPushButton#openRegularCandidateTrial,
        QWidget#homeContent QPushButton#openHomeOutputFolder,
        QWidget#homeContent QPushButton#setSessionDownloadDirectory { padding: 2px 8px; }
        QWidget#homeContent QHeaderView::section { padding: 4px 7px; }
        QWidget#homeContent QTableWidget { border-radius: 0; }
        QFrame#g4HistoryDetailCard QPushButton#g4HistoryDeleteButton:enabled { color: #9C3743; }
        QPushButton#g4HistoryDeleteButton:enabled:hover { background: #FFF0F2; }
        QLabel#taskExecutionDetail { color: #334762; font-size: 10pt; }
        QLabel#workbenchFooterHint { color: #526176; font-size: 9pt; }
        QLabel#workbenchPendingDetail { color: #334762; font-size: 10pt; }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:enabled {
            background: transparent; border: 1px solid transparent; color: #526176;
        }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:enabled:hover { background: #EEF3FC; }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:checked:enabled {
            background: #E8F0FF; color: #1B4EBC; border-color: #C7D8FB;
        }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:enabled:focus { border-color: #527BCB; }
        QWidget#workbenchPageHeader QLabel#pageTitle { color: #27374E; font-size: 22px; }
        QLabel#workbenchSubtitle { color: #718096; font-size: 14px; }
        QLabel#workbenchRulesTitle { color: #27374E; font-size: 14px; font-weight: 700; }
        QLabel#workbenchSubtitleRule, QLabel#workbenchPlaylistRule, QLabel#homeOutputPath, QLabel#taskQueueSummary {
            color: #526581; font-size: 12px;
        }
        QFrame#homeOptionsBlock { border-color: #E2E9F3; border-radius: 10px; }
        QFrame#homeOptionsBlock QComboBox#homeParameterCombo {
            background: #EDF3FF; border: 1px solid transparent; color: #2563EB; border-radius: 6px;
            padding-top: 2px; padding-bottom: 2px; padding-left: 9px;
        }
        QFrame#homeOptionsBlock QComboBox#homeParameterCombo:focus { border-color: #2563EB; }
        QWidget#homeContent QToolButton#workbenchAdvanced,
        QWidget#homeContent QToolButton#workbenchBatchMenu {
            background: transparent; border: 1px solid transparent; color: #2563EB;
            padding: 4px 10px; font-size: 14px;
        }
        QWidget#homeContent QToolButton#workbenchAdvanced:focus,
        QWidget#homeContent QToolButton#workbenchBatchMenu:focus { border-color: #2563EB; }
        QToolButton#workbenchBatchMenu::menu-indicator { image: none; width: 0; }
        QWidget#homeContent QLineEdit#workbenchTaskSearch {
            padding: 3px 9px; border-color: #DCE4EF; border-radius: 6px; font-size: 13px;
        }
        QWidget#homeContent QLineEdit#workbenchTaskSearch:focus { border-color: #2563EB; }
        QWidget#homeContent QWidget#workbenchQueueTabs QPushButton:checked:enabled {
            background: transparent; color: #2563EB; border-color: transparent; border-bottom-color: #2563EB;
            border-radius: 0;
        }
        QFrame#workbenchSidebarSummary { background: #F6F8FC; border: none; border-radius: 8px; }
        QLabel#workbenchSidebarState { color: #148B69; font-size: 14px; }
        QLabel#workbenchSidebarPolicy, QLabel#workbenchSidebarSpeed { color: #60728D; font-size: 12px; }
        QPushButton#openRuntimeLogButton { border-color: transparent; min-height: 30px; }

        QTableView {
            background-color: #FFFFFF;
            alternate-background-color: #F8FAFD;
            color: #26374E;
            gridline-color: #E8EDF5;
            border: 1px solid #DCE3EE;
            border-radius: 7px;
            selection-background-color: #E7EFFF;
            selection-color: #1B4EBC;
            font-size: 10pt;
        }
        QTableView:focus { border-color: #527BCB; }

        QTableWidget#formatsTable::item {
            padding: 9px 8px;
            border-bottom: 1px solid #EDF1F6;
        }

        QHeaderView::section {
            background-color: #F0F4F9;
            color: #52657D;
            border: none;
            border-bottom: 1px solid #E0E7F0;
            padding: 11px 9px;
            font-size: 10pt;
            font-weight: 600;
        }

        QScrollBar:vertical {
            background: transparent;
            width: 9px;
        }

        QScrollBar::handle:vertical {
            background: #CBD6E3;
            border-radius: 4px;
            min-height: 30px;
        }

        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical {
            height: 0;
        }

        QScrollBar:horizontal {
            background: transparent;
            height: 10px;
        }

        QScrollBar::handle:horizontal {
            background: #CBD6E3;
            border-radius: 4px;
            min-width: 35px;
        }

        QScrollBar::add-line:horizontal,
        QScrollBar::sub-line:horizontal {
            width: 0;
        }

        QStatusBar {
            background-color: #F6F8FC;
            color: #526176;
            border-top: 1px solid #DFE6EF;
            font-size: 9pt;
        }

        QToolTip {
            background-color: #FFFFFF;
            color: #26374C;
            border: 1px solid #DCE5EF;
            padding: 6px;
        }
    )");
}

// ============================================================
// 程序入口
// ============================================================

#ifndef R08_HOME_EXPANSION_TEST_DRIVER
int main(int argc, char* argv[])
{
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough
    );

    QApplication app(argc, argv);

    app.setApplicationName("YtdlpGuiRelease_2.0");
    app.setApplicationVersion(APP_VERSION);
    app.setOrganizationName("MediaDownloader");
#ifdef R08_RELEASE_CANDIDATE
    if (app.arguments().size() != 1) return 1;
    const QDir candidateDir(app.applicationDirPath());
    const auto marker = QFileInfo(candidateDir.filePath("r08-candidate.permission"));
    const auto profile = candidateDir.filePath("profile");
    const auto ordinary = candidateDir.filePath("ordinary-output");
    const auto output = candidateDir.filePath("candidate-output");
    const auto tool = candidateDir.filePath("yt-dlp.exe");
    if (!marker.isFile() || marker.isSymLink() || !PublicCandidateTransfer::programReady(tool) ||
        !YtDlpAdapter::scanPlaylistOutput(profile, profile) || !YtDlpAdapter::scanPlaylistOutput(ordinary, ordinary) ||
        !PublicCandidateTransfer::separatedOutput(output, ordinary)) return 1;
    app.setOrganizationName("MediaDownloaderR08Candidate");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QDir(profile).filePath("settings"));
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, QDir(profile).filePath("settings-system"));
    app.setProperty("r08OfflineDataDir", QDir(profile).filePath("profile-data"));
    app.setProperty("r08NoArgsDefaultOutput", ordinary);
    app.setProperty("r08NormalCandidateProgram", tool);
    app.setProperty("r08CandidateOutputParent", output);
#endif
    if (app.arguments().contains(QStringLiteral("--r08-offline-expand")))
    {
#ifndef NDEBUG
        if (app.arguments().size() != 2) return 1;
        const auto fixture = offlineExpansionFixtureProgram();
        if (fixture.isEmpty()) return 1;
        OfflinePlaylistExpansionWindow sample(fixture);
        sample.show();
        return app.exec(); // Never construct the normal window or load its settings.
#else
        return 1;
#endif
    }
    const bool regularCandidatePublic = app.arguments().contains(QStringLiteral("--r08-regular-candidate-public"));
    const bool regularCandidateFixture = regularCandidatePublic || app.arguments().contains(QStringLiteral("--r08-regular-candidate-fixture"));
#ifdef NDEBUG
    if (regularCandidateFixture) return 1;
#else
    if (regularCandidateFixture && app.arguments().size() != 2) return 1;
#endif
    const bool publicMetadata = app.arguments().contains(QStringLiteral("--r08-home-expand-public"));
    const bool publicCandidateDownload = app.arguments().contains(QStringLiteral("--r08-home-bilibili-candidate-download"));
    const bool candidateDownload = app.arguments().contains(QStringLiteral("--r08-home-candidate-download"));
    const bool candidateFixture = candidateDownload || app.arguments().contains(QStringLiteral("--r08-home-candidates"));
    const bool homeExpansion = publicMetadata || publicCandidateDownload || candidateFixture || app.arguments().contains(QStringLiteral("--r08-home-expand"));
    if (homeExpansion)
    {
#ifndef NDEBUG
        if (app.arguments().size() != 2) return 1;
        QString program;
        if (publicMetadata || publicCandidateDownload)
        {
            const QDir dir(app.applicationDirPath());
            const QFileInfo marker(dir.filePath(publicCandidateDownload ? "public-candidate.permission" : "public-metadata.permission"));
            program = dir.filePath("yt-dlp.exe");
            if (publicCandidateDownload ? !PublicCandidateTransfer::localProgram(dir.absolutePath(), program) :
                (!marker.isFile() || marker.isSymLink() || !YtDlpAdapter::isLocalTrialTool(dir.absolutePath(), program))) return 1;
        }
        else program = offlineExpansionFixtureProgram();
        if (program.isEmpty()) return 1;
        app.setProperty("r08HomeExpansionFixture", program);
        app.setProperty("r08HomePublicMetadata", publicMetadata || publicCandidateDownload);
        app.setProperty("r08HomePublicCandidateDownload", publicCandidateDownload);
#ifdef Q_OS_WIN
        if (candidateDownload || publicCandidateDownload)
        {
            const QDir dir(app.applicationDirPath());
            const auto output = dir.filePath("output");
            if (!YtDlpAdapter::isEmptyPlaylistTestDirectory(output) ||
                !YtDlpAdapter::scanPlaylistOutput(output, output)) return 1;
            app.setProperty("r08CandidateOutputParent", output);
        }
#else
        if (candidateDownload || publicCandidateDownload) return 1;
#endif
        app.setProperty("r08HomeCandidateFixture", candidateFixture);
        app.setProperty("r08HomeCandidateDownload", candidateDownload);
#else
        return 1;
#endif
    }
#ifndef NDEBUG
    // Opt-in only: separate QSettings and AppLocalDataLocation from the daily app.
    // Never migrate or clear the user's normal application profile for a test.
    const bool offlinePublish = app.arguments().contains(QStringLiteral("--r08-offline-batch-publish"));
    const bool batchTransfer = offlinePublish || app.arguments().contains(QStringLiteral("--r08-offline-batch-transfer"));
    const bool offlinePlaylist = batchTransfer || app.arguments().contains(QStringLiteral("--r08-offline-playlist"));
    const bool sharedPublicBatch = app.arguments().contains(QStringLiteral("--r08-public-batch-shared"));
    const bool existingPublish = app.arguments().contains(QStringLiteral("--r08-home-existing-publish"));
    const bool homeTrialPublish = existingPublish || app.arguments().contains(QStringLiteral("--r08-home-batch-publish"));
    const bool homeTrial = homeTrialPublish || app.arguments().contains(QStringLiteral("--r08-home-batch-trial"));
    const bool optionalPublish = app.arguments().contains(QStringLiteral("--r08-home-optional-publish"));
    const bool publicBatch = optionalPublish || homeTrial || sharedPublicBatch || app.arguments().contains(QStringLiteral("--r08-public-batch-transfer"));
    if (publicBatch)
    {
        if (offlinePlaylist || app.arguments().size() != 2) return 1;
        const QDir dir(app.applicationDirPath());
        const QFileInfo output(dir.filePath("output"));
        const auto root = output.canonicalFilePath();
        const QFileInfo marker(dir.filePath("output/public-batch-test.permission"));
        const QFileInfo tool(dir.filePath("yt-dlp.exe"));
        if (root.isEmpty() || output.isSymLink() || output.isJunction() || !marker.isFile() || marker.isSymLink() ||
            QDir(root).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System).size() != ((existingPublish || optionalPublish) ? 2 : 1) ||
            !tool.isFile() || tool.isSymLink() || QFileInfo::exists(dir.filePath("settings")) ||
            QFileInfo::exists(dir.filePath("profile-data")))
            return 1;
        if (existingPublish)
        {
#ifdef Q_OS_WIN
            using Publish = YtDlpAdapter::OfflinePlaylistPublish;
            const Publish::ExistingDestinationLease destination = std::make_shared<Publish::ExistingDestination>(root);
            const QFileInfo sentinel(QDir(destination->targetPath()).filePath("r08-keep.txt"));
            if (!destination->valid() || !sentinel.isFile() || sentinel.isSymLink()) return 1;
            app.setProperty("r08ExistingDestination", QVariant::fromValue(destination));
#else
            return 1;
#endif
        }
        app.setOrganizationName(QStringLiteral("MediaDownloaderR08PublicBatch"));
        app.setApplicationName(QStringLiteral("PublicBatchTest"));
        auto settingsOutput = root;
        if (optionalPublish)
        {
#ifdef Q_OS_WIN
            using Publish = YtDlpAdapter::OfflinePlaylistPublish;
            const Publish::ExistingDestinationLease lease = std::make_shared<Publish::ExistingDestination>(
                root, Publish::ExistingDestination::Child::Legacy);
            const auto legacy = lease->targetPath();
            if (!YtDlpAdapter::isPublicBatchOutput(root, legacy) || QFileInfo(legacy).canonicalFilePath() != legacy ||
                !YtDlpAdapter::isEmptyPlaylistTestDirectory(legacy) || !lease->valid()) return 1;
            app.setProperty("r08OptionalPublishParent", root);
            app.setProperty("r08OptionalLegacyDirectory", QVariant::fromValue(lease));
            app.setProperty("r08HomeTrialPublish", true);
            settingsOutput = legacy;
#else
            return 1;
#endif
        }
        else if (homeTrial)
        {
            app.setProperty("r08HomeTrialParent", root);
            app.setProperty("r08HomeTrialPublish", homeTrialPublish);
        }
        else
        {
            app.setProperty("r08PublicBatchRoot", root);
            app.setProperty("r08PublicBatchShared", sharedPublicBatch);
        }
        app.setProperty("r08OfflineDataDir", dir.filePath("profile-data")); // Local cookie storage override; no import in this mode.
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.filePath("settings"));
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dir.filePath("settings-system"));
        QSettings settings;
        settings.setValue("download/directory", settingsOutput);
        settings.sync();
        if (settings.status() != QSettings::NoError) return 1;
    }
    else if (offlinePlaylist)
    {
        const QDir dir(QCoreApplication::applicationDirPath());
        if (!QFileInfo(dir.filePath("yt-dlp.exe")).isFile() ||
            !QFileInfo(dir.filePath("output/controlled-test.permission")).isFile())
        {
            QMessageBox::critical(nullptr, "离线样例未启动", "请使用离线验证启动脚本，受控工具或样例目录缺失。");
            return 1;
        }
        if (offlinePublish)
        {
            const auto root = QFileInfo(dir.filePath("output")).canonicalFilePath();
            const QFileInfo target(QDir(root).filePath("final"));
            const QFileInfo marker(dir.filePath("output/controlled-test.permission"));
            const QFileInfo tool(dir.filePath("yt-dlp.exe"));
            if (app.arguments().size() != 2 || root.isEmpty() || QFileInfo(dir.filePath("output")).isSymLink() ||
                QFileInfo(dir.filePath("output")).isJunction() || !target.isDir() || target.isSymLink() || target.isJunction() ||
                target.canonicalPath() != root || marker.isSymLink() || tool.isSymLink() ||
                QFileInfo::exists(dir.filePath("settings")) || QFileInfo::exists(dir.filePath("profile-data"))) return 1;
            app.setProperty("r08OfflinePublish", true);
        }
        app.setOrganizationName(QStringLiteral("MediaDownloaderR08Offline"));
        app.setApplicationName(QStringLiteral("PlaylistFixture"));
        app.setProperty("r08OfflineDataDir", dir.filePath("profile-data"));
        if (batchTransfer)
            app.setProperty("r08OfflineBatchTransferRoot", QFileInfo(dir.filePath("output")).canonicalFilePath());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.filePath("settings"));
        if (offlinePublish) QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dir.filePath("settings-system"));
        QSettings settings;
        settings.setValue("download/directory", dir.filePath("output"));
        settings.sync();
        if (settings.status() != QSettings::NoError)
            return 1;
    }
    else if (regularCandidateFixture ||
        app.arguments().contains(QStringLiteral("--r08-regular-publish-fixture")) ||
        app.arguments().contains(QStringLiteral("--r08-regular-publish-field")))
    {
        const bool field = app.arguments().contains(QStringLiteral("--r08-regular-publish-field"));
        const QDir dir(app.applicationDirPath());
        const auto legacy = dir.filePath("legacy");
        const auto temp = dir.filePath("trial-temp");
        const auto permission = dir.filePath(field ? "regular-field.permission" : "regular-fixture.permission");
        if (app.arguments().size() != 2 || !QFileInfo(permission).isFile() || QFileInfo(permission).isSymLink() ||
            !YtDlpAdapter::isLocalTrialTool(dir.absolutePath(), dir.filePath("yt-dlp.exe")) ||
            !YtDlpAdapter::isEmptyPlaylistTestDirectory(legacy) || !YtDlpAdapter::isEmptyPlaylistTestDirectory(temp) ||
            QFileInfo(legacy).canonicalFilePath() != legacy || QFileInfo(temp).canonicalFilePath() != temp ||
            QFileInfo::exists(dir.filePath("settings")) || QFileInfo::exists(dir.filePath("settings-system")) ||
            QFileInfo::exists(dir.filePath("profile-data"))) return 1;
        if (regularCandidateFixture)
        {
#ifdef Q_OS_WIN
            const auto helper = regularCandidatePublic ? dir.filePath("public-tool/yt-dlp.exe") : offlineExpansionFixtureProgram();
            const auto output = dir.filePath("candidate-output");
            if ((regularCandidatePublic ? !PublicCandidateTransfer::localProgram(dir.filePath("public-tool"), helper) : helper.isEmpty()) ||
                !YtDlpAdapter::isEmptyPlaylistTestDirectory(output) ||
                !YtDlpAdapter::scanPlaylistOutput(output, output)) return 1;
            app.setProperty("r08RegularCandidateFixture", helper);
            app.setProperty("r08RegularCandidatePublic", regularCandidatePublic);
            app.setProperty("r08CandidateOutputParent", output);
#else
            return 1;
#endif
        }
        app.setOrganizationName(field ? QStringLiteral("MediaDownloaderR08RegularField") : QStringLiteral("MediaDownloaderR08RegularFixture"));
        app.setApplicationName(QStringLiteral("RegularPublishTest"));
        app.setProperty("r08RegularPublishFixture", true);
        app.setProperty("r08RegularPublishFieldTrial", field);
        app.setProperty("r08RegularPublishFixtureTemp", temp);
        app.setProperty("r08OfflineDataDir", dir.filePath("profile-data"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.filePath("settings"));
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dir.filePath("settings-system"));
        QSettings settings;
        settings.setFallbacksEnabled(false);
        settings.setValue("download/directory", legacy);
        settings.sync();
        if (settings.status() != QSettings::NoError) return 1;
    }
    else if (app.arguments().contains(QStringLiteral("--isolated-r08-profile")))
        app.setApplicationName(QStringLiteral("YtdlpGuiRelease_2.0_R08_Test"));
#ifdef R08_HOME_OUTPUT_ROOT
    else if (app.arguments().size() == 1)
    {
        const QDir dir(app.applicationDirPath());
        // An optional, app-local profile for desktop verification of the actual no-argument route.
        const QFileInfo profile(dir.filePath("r08-debug-profile"));
        if (profile.exists() || profile.isSymLink() || profile.isJunction())
        {
            const auto path = profile.absoluteFilePath();
            const auto ordinary = dir.filePath("ordinary-output");
            if (!YtDlpAdapter::scanPlaylistOutput(path, path) || !YtDlpAdapter::scanPlaylistOutput(ordinary, ordinary)) return 1;
            app.setProperty("r08NoArgsDefaultOutput", ordinary);
            app.setOrganizationName("MediaDownloaderR08NoArgsDebug");
            app.setProperty("r08OfflineDataDir", QDir(path).filePath("profile-data"));
            QSettings::setDefaultFormat(QSettings::IniFormat);
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QDir(path).filePath("settings"));
            QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, QDir(path).filePath("settings-system"));
            const auto history = QDir(path).filePath("g4-history-trial");
            const QFileInfo historyInfo(history);
            if (historyInfo.exists() || historyInfo.isSymLink() || historyInfo.isJunction())
            {
                if (!BatchHistory::ordinaryDirectory(history)) return 1;
                app.setProperty("g4BatchHistoryDirectory", history);
            }
        }
        else
        {
            app.setProperty("g4RegularBatchHistory", true);
            app.setProperty("g4BatchHistoryDirectory", BatchHistory::regularDebugDirectory(
                QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)));
        }
        const auto tool = dir.filePath("yt-dlp.exe");
        const auto output = QString::fromUtf8(R08_HOME_OUTPUT_ROOT);
        if (PublicCandidateTransfer::programReady(tool) && YtDlpAdapter::scanPlaylistOutput(output, output))
        {
            app.setProperty("r08NormalCandidateProgram", tool);
            app.setProperty("r08CandidateOutputParent", output);
        }
    }
#endif
#endif

    // ========================================================
    // 加载 Qt 自带的中文翻译
    //
    // 只影响 Qt 内置文字：消息框标准按钮（是/否/确定/取消）、
    // 输入框右键菜单（剪切/复制/粘贴/全选）等。
    // ========================================================

    auto* qtTranslator = new QTranslator(&app);

    const QStringList translationNames = {
        QStringLiteral("qtbase_zh_CN"),
        QStringLiteral("qt_zh_CN")
    };

    const QStringList translationDirs = {
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
        QDir(QCoreApplication::applicationDirPath())
            .filePath("translations")
    };

    bool translatorLoaded = false;

    for (const QString& name : translationNames)
    {
        if (translatorLoaded)
            break;

        for (const QString& dir : translationDirs)
        {
            if (dir.isEmpty())
                continue;

            if (qtTranslator->load(name, dir))
            {
                app.installTranslator(qtTranslator);

                translatorLoaded = true;
                break;
            }
        }
    }

    if (!translatorLoaded)
    {
        qWarning() << "Qt Chinese translation could not be loaded.";
    }

    const QString fontFamily = loadApplicationFont();

    QFont font(fontFamily);
    font.setPointSizeF(10.0);
    font.setWeight(QFont::Medium);
    font.setStyleHint(QFont::SansSerif);
    font.setHintingPreference(QFont::PreferFullHinting);
    font.setStyleStrategy(QFont::PreferAntialias);

    app.setFont(font);

    YtdlpGuiRelease_2_0 window;
#ifdef R08_RELEASE_CANDIDATE
    window.setWindowTitle(QStringLiteral("Media Downloader | R08 发布候选"));
#endif
#ifndef NDEBUG
    if (!app.property("g4RegularBatchHistory").toBool() && !app.property("g4BatchHistoryDirectory").toString().isEmpty())
        window.setWindowTitle(QStringLiteral("Media Downloader | G4 批次历史试用"));
    else if (homeExpansion)
        window.setWindowTitle(publicCandidateDownload ? QStringLiteral("Media Downloader — R08 公开合集勾选下载") : publicMetadata ? QStringLiteral("Media Downloader — R08 首页公开列表元数据")
            : candidateDownload ? QStringLiteral("Media Downloader — R08 首页离线候选下载")
            : candidateFixture ? QStringLiteral("Media Downloader — R08 首页离线执行候选")
            : QStringLiteral("Media Downloader — R08 首页离线列表展开"));
    else if (regularPublishFieldTrial())
        window.setWindowTitle(QStringLiteral("Media Downloader — R08 常规首页真实样例试用"));
    else if (regularCandidateFixture)
        window.setWindowTitle(regularCandidatePublic ? QStringLiteral("Media Downloader — R08 常规首页公开合集试用") :
            QStringLiteral("Media Downloader — R08 常规首页合集离线试用"));
    else if (app.property("r08RegularPublishFixture").toBool())
        window.setWindowTitle(QStringLiteral("Media Downloader — R08 常规首页离线试用"));
    else if (optionalPublish)
        window.setWindowTitle(QStringLiteral("Media Downloader — R08 首页按批可选试用"));
    else if (existingPublish)
        window.setWindowTitle(QStringLiteral("Media Downloader — R08 已有内容目录保存试用"));
    else if (homeTrial)
        window.setWindowTitle(homeTrialPublish ? QStringLiteral("Media Downloader — R08 首页无覆盖保存试用") :
            QStringLiteral("Media Downloader — R08 首页逐条目选流试用"));
    else if (publicBatch)
        window.setWindowTitle(sharedPublicBatch ? QStringLiteral("Media Downloader — R08 同名文件跳过测试") :
            QStringLiteral("Media Downloader — R08 公开列表批次下载测试"));
    else if (offlinePublish)
        window.setWindowTitle(QStringLiteral("Media Downloader — R08 离线无覆盖保存样例"));
    else if (offlinePlaylist)
        window.setWindowTitle(batchTransfer ? QStringLiteral("Media Downloader — R08 离线批次文件样例") :
            QStringLiteral("Media Downloader — R08 离线样例"));
#endif
    window.show();

    return app.exec();
}
#endif // R08_HOME_EXPANSION_TEST_DRIVER
