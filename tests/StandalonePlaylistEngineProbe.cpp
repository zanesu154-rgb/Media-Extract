#include "../core/YtDlpDownloadEngine.h"
#include "../src/infrastructure/ytdlp/OfflinePlaylistEngineGate.h"
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <array>
#include <iostream>
#include <stdexcept>

static void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
#ifdef NDEBUG
    throw std::runtime_error("Debug only");
#else
    require(app.arguments() == QStringList{app.applicationFilePath(), "--synthetic-only"} ||
            app.arguments().mid(1) == QStringList{"--synthetic-only"}, "explicit synthetic-only flag required");
    require(QFile::exists(QDir(app.applicationDirPath()).filePath("yt-dlp.exe")), "stage trusted tool next to probe");
    QTemporaryDir root;
    require(root.isValid(), "temporary directory failed");
    app.setProperty("r08OfflineDataDir", root.path());
    app.setProperty("r08StandalonePlaylistProbe", true);
    const auto item = [](const QString& id, const QString& source = QStringLiteral("https://example.invalid/never-fetch.mp4"),
                         const QString& title = QStringLiteral("Same synthetic title")) {
        QJsonArray formats;
        if (!id.isEmpty()) formats.append(QJsonObject{{"format_id", id}, {"ext", "mp4"}, {"height", 720},
            {"vcodec", "avc1"}, {"acodec", "none"}, {"url", source}});
        return QJsonObject{{"_type", "video"}, {"id", "same"}, {"title", title},
            {"extractor", "generic"}, {"extractor_key", "Generic"}, {"formats", formats}};
    };
    YtDlpDownloadEngine engine;
    int run = 0;
    for (const auto [transfer, fail, download] : std::array<std::array<bool, 3>, 7>{{
             {false, false, false}, {false, true, false}, {false, false, false}, {true, true, false},
             {true, false, false}, {true, true, true}, {true, false, true}}})
    {
        app.setProperty("r08PublicPlaylistDownload", download);
        app.setProperty("r08StandaloneLocalTransfer", transfer);
        const QString name = QString::number(++run);
        require(QDir(root.path()).mkdir(name), "run directory failed");
        const QDir dir(root.filePath(name));
        { QFile marker(dir.filePath("controlled-test.permission")); require(marker.open(QIODevice::WriteOnly), "run marker failed"); }
        const QByteArray firstBytes("synthetic first\0payload\r\n", 25);
        const QByteArray secondBytes("synthetic second payload\n");
        const auto local = [&dir](const QString& filename, const QByteArray& bytes) {
            QFile file(dir.filePath(filename));
            require(file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write(bytes) == bytes.size() && file.flush(), "local source write failed");
            return QUrl::fromLocalFile(file.fileName()).toString(QUrl::FullyEncoded);
        };
        const QString secondId = fail ? QString{} : QStringLiteral("302");
        const QJsonArray entries = transfer ? QJsonArray{
            item("301", local("source-a.mp4", firstBytes), "First"),
            item(secondId, local("source-b.mp4", secondBytes), "Second")}
            : QJsonArray{item("301"), item(secondId)};
        const QJsonObject playlist{{"_type", "playlist"}, {"id", "local-list"}, {"title", "Synthetic"},
            {"extractor", "generic"}, {"extractor_key", "Generic"}, {"entries", entries}};
        {
            QFile input(dir.filePath("synthetic-playlist.json"));
            const auto data = QJsonDocument(playlist).toJson();
            require(input.open(QIODevice::WriteOnly | QIODevice::Truncate) && input.write(data) == data.size(), "fixture write failed");
        }
        if (download) require(QDir(dir.path()).mkdir("outputs"), "output folder creation failed");
        const QDir outputs(download ? dir.filePath("outputs") : dir.path());
        const QString prefix = download ? QStringLiteral("列表实下载选流：位置") : QStringLiteral("离线列表选流：位置");
        const auto confirmation = [&prefix](int position, const QString& id) {
            return prefix + QStringLiteral(" %1 已确认格式 %2。").arg(position).arg(id);
        };
        QEventLoop loop;
        int finished = 0, failed = 0;
        QString error, output;
        QStringList confirmations;
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFinished, &loop, [&](const QString& path) { ++finished; output = path; loop.quit(); });
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFailed, &loop, [&](const QString& text) { ++failed; error = text; loop.quit(); });
        QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &loop, [&](const QString& text) {
            if (text.startsWith(prefix)) confirmations.append(text);
        });
        DownloadOptions options;
        options.mode = DownloadMode::VideoOnly;
        options.allowPlaylist = true;
        options.playlistLimit = 2;
        options.outputDirectory = outputs.path();
        options.url = download ? QStringLiteral("https://example.com/synthetic") : QStringLiteral("https://example.invalid/r08-interactive-list");
        options.formatExpression = QLatin1StringView(download ? YtDlpAdapter::PublicPlaylistDownloadMarker : YtDlpAdapter::OfflinePlaylistMarker);
        QTimer::singleShot(25000, &loop, &QEventLoop::quit);
        engine.startDownload(options);
        if (!finished && !failed) loop.exec();
        if (fail)
        {
            require(finished == 0 && failed == 1 && error.contains(QStringLiteral("退出代码：1")), "empty second item must fail once with yt-dlp exit 1");
            require(confirmations == QStringList{confirmation(1, "301")}, "only the first item may be confirmed");
        }
        else
        {
            require(finished == 1 && failed == 0, "synthetic run must finish once");
            require(transfer ? QDir::cleanPath(output) == outputs.filePath(download ? QStringLiteral("项-2.mp4") : QStringLiteral("Second [same].mp4")) : output.isEmpty(),
                "unexpected reported output");
            require(confirmations == QStringList{confirmation(1, "301"), confirmation(2, "302")},
                "expected exact independent confirmations");
        }
        QStringList expected{"controlled-test.permission", "synthetic-playlist.json"};
        if (transfer)
        {
            const auto verify = [&dir](const QString& filename, const QByteArray& bytes) {
                QFile file(dir.filePath(filename));
                require(file.open(QIODevice::ReadOnly) && file.readAll() == bytes, "output bytes mismatch");
            };
            const QString first = download ? QStringLiteral("项-1.mp4") : QStringLiteral("First [same].mp4");
            const QString second = download ? QStringLiteral("项-2.mp4") : QStringLiteral("Second [same].mp4");
            expected << "source-a.mp4" << "source-b.mp4";
            QStringList expectedOutputs{first};
            if (!fail) expectedOutputs << second;
            else require(error.contains(QStringLiteral("媒体文件已生成")), "partial output was not recognized");
            verify(download ? "outputs/" + first : first, firstBytes);
            if (!fail) verify(download ? "outputs/" + second : second, secondBytes);
            if (download)
            {
                expected << "outputs";
                auto files = outputs.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
                files.sort();
                expectedOutputs.sort();
                require(files == expectedOutputs, "unexpected download output set");
            }
            else expected.append(expectedOutputs);
            std::cout << (fail ? "PASS: first file preserved despite link failure" : "PASS: both local files match input bytes") << '\n';
        }
        auto actual = dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        actual.sort();
        expected.sort();
        require(actual == expected, "unexpected fixture output");
        std::cout << (fail ? "PASS: empty candidate exits after one confirmation" : "PASS: unique confirmations 301 and 302") << '\n';
    }
    return 0;
#endif
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
