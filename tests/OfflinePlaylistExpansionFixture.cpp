#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

// Dedicated synthetic process. Public-looking URLs below are inert argument data only.
int main(int argc, char** argv)
{
    const QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    const auto diagnosis = QRegularExpression(R"(\Ahttps://example\.invalid/issue9-(network|login|formats|unknown)\z)").match(args.last());
    if (diagnosis.hasMatch())
    {
        if (!args.contains("--ignore-config") || !args.contains("--dump-single-json") ||
            !args.contains("--skip-download") || !args.contains("--no-playlist") ||
            args.contains("--cookies-from-browser")) return 2;
        const auto mode = diagnosis.captured(1);
        const int cookie = args.indexOf("--cookies");
        if (cookie >= 0)
        {
            const auto cookiePath = args.value(cookie + 1).toUtf8();
            QFile jar(args.value(cookie + 1));
            if (!jar.open(QIODevice::ReadOnly) || jar.readAll() != "issue3-fictional-jar") return 3;
            std::fprintf(stderr, "fixture-borrowed-path %s\n", cookiePath.constData());
        }
        std::fputs("Unlabeled value issue9-fictional-passphrase\nCookie: session=issue9-fictional-cookie\n", stderr);
        if (mode == "network") std::fputs("ERROR: [generic] Unable to download webpage: Connection refused\n", stderr);
        if (mode == "login") std::fputs("ERROR: [Fixture] This video is private\n", stderr);
        if (mode == "formats") std::fputs("ERROR: [Fixture] No video formats found\n", stderr);
        if (mode == "unknown") std::fputs("ERROR: [Fixture] HTTP Error 403: Forbidden\n", stderr);
        return 23;
    }
    const auto issue5 = QRegularExpression(R"(\Ahttps://example\.invalid/issue5-(acfun-single|acfun-mixed|known)\z)").match(args.last());
    if (issue5.hasMatch())
    {
        if (!args.contains("--ignore-config") || !args.contains("--dump-single-json") ||
            !args.contains("--skip-download") || !args.contains("--no-playlist") ||
            args.contains("--cookies") || args.contains("--cookies-from-browser")) return 2;
        const QString id = issue5.captured(1);
        const bool known = id == QStringLiteral("known");
        const QJsonArray formats = known
            ? QJsonArray{QJsonObject{{"format_id", "known-av"}, {"ext", "mp4"}, {"width", 1280},
                {"height", 720}, {"vcodec", "avc1"}, {"acodec", "mp4a"}}}
            : QJsonArray{
                QJsonObject{{"format_id", "2"}, {"protocol", "m3u8_native"}, {"ext", "mp4"},
                    {"width", 720}, {"height", 1280}, {"fps", 30}, {"tbr", 2000}},
                QJsonObject{{"format_id", "3"}, {"protocol", "m3u8_native"}, {"ext", "mp4"},
                    {"width", 1080}, {"height", 1920}, {"fps", 30}, {"tbr", 3230}},
                QJsonObject{{"format_id", "4"}, {"protocol", "m3u8_native"}, {"ext", "mp4"},
                    {"width", 1080}, {"height", 1920}, {"fps", 30}, {"tbr", 5710}}};
        const QJsonObject video{{"title", id}, {"id", id}, {"extractor_key", known ? "Fixture" : "AcFunVideo"},
            {"formats", formats}};
        std::puts(QJsonDocument(video).toJson(QJsonDocument::Compact).constData());
        return 0;
    }
    const auto loginTask = QRegularExpression(R"(\Ahttps://example\.invalid/issue3-(first|second|slow)\z)").match(args.last());
    if (loginTask.hasMatch())
    {
        if (!args.contains("--dump-single-json") || !args.contains("--skip-download") ||
            !args.contains("--no-playlist") || args.contains("--cookies-from-browser")) return 2;
        const auto id = loginTask.captured(1);
        const int cookie = args.indexOf("--cookies");
        if (cookie >= 0)
        {
            QFile jar(args.value(cookie + 1));
            if (!jar.open(QIODevice::ReadOnly) || jar.readAll() != "issue3-fictional-jar") return 3;
        }
        if (id == "slow")
        {
            QTimer::singleShot(10000, &app, &QCoreApplication::quit);
            return app.exec();
        }
        const auto formatId = (cookie >= 0 ? QStringLiteral("cookie-") : QStringLiteral("anonymous-")) + id;
        const QJsonObject format{{"format_id", formatId}, {"height", 480}, {"vcodec", "avc1"},
            {"acodec", "none"}, {"ext", "mp4"}};
        const QJsonObject video{{"title", id}, {"id", id}, {"extractor_key", "Fixture"}, {"formats", QJsonArray{format}}};
        std::puts(QJsonDocument(video).toJson(QJsonDocument::Compact).constData());
        return 0;
    }
    const auto task = QRegularExpression(R"(\Ahttps://example\.invalid/issue1-(slow|first|second|failure|unchecked)\z)").match(args.last());
    if (task.hasMatch())
    {
        if (!args.contains("--dump-single-json") || !args.contains("--skip-download") ||
            !args.contains("--no-playlist") || args.contains("--cookies") || args.contains("--cookies-from-browser")) return 2;
        const auto id = task.captured(1);
        if (id == "failure" || id == "unchecked") return 3;
        if (id == "slow")
        {
            QTimer::singleShot(10000, &app, &QCoreApplication::quit);
            return app.exec();
        }
        const QJsonObject format{{"format_id", id}, {"height", 480}, {"vcodec", "avc1"},
            {"acodec", "none"}, {"ext", "mp4"}};
        const QJsonObject video{{"title", id}, {"id", id}, {"extractor_key", "Fixture"}, {"formats", QJsonArray{format}}};
        std::puts(QJsonDocument(video).toJson(QJsonDocument::Compact).constData());
        return 0;
    }
    if (args.last() == "https://example.invalid/r07-anonymous" || args.last() == "https://example.invalid/g4-archive-repeat")
    {
        if (!args.contains("--ignore-config") || !args.contains("--dump-single-json") ||
            !args.contains("--skip-download") || !args.contains("--no-playlist") ||
            args.contains("--cookies") || args.contains("--cookies-from-browser")) return 2;
        std::puts(R"({"title":"Anonymous fixture","extractor":"unrelated-display-name","extractor_key":"Fixture","id":"same-video","formats":[{"format_id":"r07-video","height":480,"vcodec":"avc1","acodec":"none","ext":"mp4"}]})");
        return 0;
    }
    const auto dispatch = QRegularExpression(R"(\Ahttps://example\.invalid/r08-candidate-(456|458)-(1|3)\z)").match(args.last());
    if (dispatch.hasMatch())
    {
        const int pathIndex = args.indexOf("-P");
        if (pathIndex < 0 || args.count("-P") != 1 || !args.contains("--no-playlist") ||
            !args.contains("--no-overwrites") || args.contains("--force-overwrites") || args.contains("--cookies") ||
            args.contains("--cookies-from-browser") || !args.contains("after_move:MD_OUTPUT:%(filepath)s")) return 2;
        const QFileInfo stage(args.value(pathIndex + 1));
        const QDir output(stage.absoluteFilePath());
        if (!stage.isAbsolute() || !stage.isDir() || stage.isSymLink() || stage.isJunction() ||
            !stage.dir().dirName().startsWith("MediaDownloader-R08-candidates-") || !stage.fileName().startsWith("attempt-") ||
            !output.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) return 2;
        const QByteArray identity = dispatch.captured(1).toLatin1() + '/' + dispatch.captured(2).toLatin1();
        QFile marker(output.filePath("dispatched.txt"));
        if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly) || marker.write(identity) != identity.size() || !marker.flush()) return 3;
        marker.close();
        QTimer::singleShot(2500, &app, [&] {
            const auto path = output.filePath("Synthetic [BV1234567890].mp4");
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(identity) != identity.size() || !file.flush())
            { QCoreApplication::exit(4); return; }
            file.close();
            const auto line = "MD_OUTPUT:" + path.toUtf8() + '\n';
            if (std::fwrite(line.constData(), 1, line.size(), stdout) != size_t(line.size()) || std::fflush(stdout) != 0)
            { QCoreApplication::exit(4); return; }
            QCoreApplication::exit(0);
        });
        return app.exec();
    }
    if (args.last().startsWith("https://www.bilibili.com/video/"))
    {
        const auto id = args.last().section(u'/', -1);
        if (id != "BV1234567890" && id != "BV0000000002") return 2;
        const auto stage = args.value(args.indexOf("-P") + 1);
        const QStringList expected{"--ignore-config", "--no-plugin-dirs", "--no-cache-dir", "--no-cookies", "--no-cookies-from-browser",
            "--no-js-runtimes", "--no-remote-components", "--no-mark-watched", "--proxy", QString{},
            "--encoding", "utf-8", "--use-extractors", "^BiliBili$", "--no-playlist", "--playlist-items", "1",
            "--match-filters", QStringLiteral("id = %1 & !is_live & !playlist_id").arg(id),
            "--abort-on-error", "--no-continue", "--no-overwrites", "--no-mtime", "--fixup", "never",
            "--socket-timeout", "10", "--retries", "0", "--extractor-retries", "0", "--no-progress", "--no-simulate", "--print",
            "after_move:R08-FILE %(.{id,extractor_key,ext,filepath})j", "-P", stage, "-o", "%(title).180B [%(id)s].%(ext)s",
            "-f", "bestvideo[protocol=https][ext=mp4][height<=480]/best[protocol=https][ext=mp4][height<=480]", "--", args.last()};
        const QDir directory(stage);
        if (args.sliced(1) != expected || !directory.isAbsolute() || directory.absolutePath() != QDir::currentPath() ||
            !directory.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) return 2;
        QFile marker(directory.filePath("dispatched.txt"));
        if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly) || marker.write(id.toLatin1()) != id.size()) return 3;
        marker.close();
        QTimer::singleShot(700, &app, [&] {
            const auto path = directory.filePath(QStringLiteral("试用片段 [%1].mp4").arg(id));
            QFile file(path);
            const auto bytes = id.toLatin1();
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(bytes) != bytes.size() || !file.flush())
            { QCoreApplication::exit(4); return; }
            file.close();
            const auto frame = "R08-FILE " + QJsonDocument(QJsonObject{{"id", id}, {"extractor_key", "BiliBili"}, {"ext", "mp4"}, {"filepath", path}}).toJson(QJsonDocument::Compact) + '\n';
            std::fwrite(frame.constData(), 1, size_t(frame.size()), stdout);
            std::fflush(stdout);
            QCoreApplication::exit(0);
        });
        return app.exec();
    }
    if (args.size() != 2)
    {
        const auto url = args.last();
        const bool wrongParent = url == "https://space.bilibili.com/123/lists/457?type=season";
        const bool secondCollection = url == "https://space.bilibili.com/123/lists/458?type=season";
        const bool selectedTrial = url == "https://space.bilibili.com/123/lists/459?type=season";
        const bool bili = selectedTrial || secondCollection || wrongParent || url == "https://space.bilibili.com/123/lists/456?type=season";
        const QStringList exactPrefix{"--ignore-config", "--no-plugin-dirs", "--no-cache-dir", "--no-cookies", "--no-cookies-from-browser",
            "--no-js-runtimes", "--no-remote-components", "--no-mark-watched", "--proxy", QString{},
            "--use-extractors", QString::fromLatin1(bili ? "BilibiliCollectionList" : "youtube:tab"), "--yes-playlist", "--flat-playlist", "--playlist-items", ":5",
            "--abort-on-error", "--socket-timeout", "10", "--extractor-retries", "0",
            "--no-progress", "--simulate", "--skip-download", "--dump-single-json"};
        auto expected = exactPrefix;
        if (bili) expected << "--print" << "video:R08-POS %(.{playlist_id,playlist_webpage_url,playlist_index,id,ie_key,url})j";
        expected << "--";
        if (args.size() != expected.size() + 2 || args.sliced(1, expected.size()) != expected) return 2;
        if (!bili && url != "https://www.youtube.com/playlist?list=PLsynthetic" &&
            url != "https://www.youtube.com/playlist?list=PLmismatch" &&
            url != "https://www.youtube.com/playlist?list=PLfailed") return 2;
        const auto row = [bili, selectedTrial](int position, const QString& title) {
            const QString bv = selectedTrial && position != 1 ? (position == 3 ? "BV0000000003" : "BV0000000002") : "BV1234567890";
            QJsonObject result{{"_type", "url"}, {"ie_key", bili ? "BiliBili" : "Youtube"}, {"id", bili ? bv : QStringLiteral("abcdefghijk")},
                {"playlist_index", position}};
            if (bili)
            {
                result.remove("playlist_index"); // The flat root can return the unenriched entry.
                result.insert("url", QStringLiteral("https://www.bilibili.com/video/") + bv);
            }
            else result.insert("title", title);
            return result;
        };
        const auto id = bili ? QStringLiteral("123_") + url.section(u'/', -1).section(u'?', 0, 0) : url.section(u'=', 1);
        QByteArray frames;
        if (bili)
            for (int position : (selectedTrial ? QList<int>{1, 3, 5} : QList<int>{1, 3}))
            {
                auto frame = row(position, {});
                frame.insert("playlist_index", position);
                frame.insert("playlist_id", id);
                frame.insert("playlist_webpage_url", url);
                frames += "R08-POS " + QJsonDocument(frame).toJson(QJsonDocument::Compact) + '\n';
            }
        auto entries = QJsonArray{row(1, QStringLiteral("第一项")), QJsonValue(QJsonValue::Null), row(3, QStringLiteral("同一视频再次出现"))};
        if (selectedTrial) entries.append(row(5, QStringLiteral("末项")));
        const auto bytes = frames + QJsonDocument(QJsonObject{{"_type", "playlist"}, {"extractor_key", bili ? "BilibiliCollectionList" : "YoutubeTab"},
            {"webpage_url", url}, {"id", wrongParent || id == "PLmismatch" ? QStringLiteral("fixture-private-value") : id},
            {"entries", entries}}).toJson(QJsonDocument::Compact);
        const auto length = static_cast<size_t>(bytes.size());
        if (std::fwrite(bytes.constData(), 1, length, stdout) != length || std::fflush(stdout) != 0) return 4;
        return id == "PLfailed" ? 3 : 0;
    }
    const auto url = args.at(1);
    const auto entry = [](int position, const char* id, const QString& title) {
        return QJsonObject{{"playlist_index", position}, {"extractor_key", "Fixture"}, {"id", id}, {"title", title}};
    };
    const auto repeat = QStringLiteral("重复视频 X");
    QJsonArray entries;
    QString reportedParent = url;
    int exitCode = 0;
    if (url == "https://example.invalid/playlist-a")
        entries = {entry(1, "video-x", repeat), entry(3, "video-a", QStringLiteral("列表 A 的独有视频")), entry(5, "video-x", repeat)};
    else if (url == "https://example.invalid/playlist-b")
        entries = {entry(1, "video-x", repeat), entry(4, "video-b", QStringLiteral("列表 B 的独有视频"))};
    else if (url == "https://example.invalid/playlist-c")
    {
        entries = {entry(2, "video-c", QStringLiteral("不应显示：进程失败"))};
        exitCode = 3; // Even a complete document must not be admitted on failure.
    }
    else if (url == "https://example.invalid/playlist-d")
    {
        reportedParent = "https://example.invalid/playlist-a";
        entries = {entry(6, "video-d", QStringLiteral("不应显示：归属不符"))};
    }
    else return 2;

    const auto bytes = QJsonDocument(QJsonObject{{"parent_url", reportedParent}, {"entries", entries}}).toJson(QJsonDocument::Compact);
    const auto length = static_cast<size_t>(bytes.size());
    if (std::fwrite(bytes.constData(), 1, length, stdout) != length || std::fflush(stdout) != 0) return 4;
    return exitCode;
}
