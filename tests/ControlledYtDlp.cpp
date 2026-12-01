// Test-only local process. No network, credentials, shell or child processes.
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>
#include <QTimer>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

namespace
{
    constexpr auto OfflineListUrl = "https://example.invalid/r08-offline-list";
    constexpr auto OfflineSecondListUrl = "https://example.invalid/r08-offline-second-list";
    constexpr auto OfflineSingleUrl = "https://example.invalid/r08-offline-single";
    constexpr auto InteractiveListUrl = "https://example.invalid/r08-interactive-list";
    constexpr auto InteractiveAbortUrl = "https://example.invalid/r08-interactive-abort";
    constexpr auto InteractiveNextUrl = "https://example.invalid/r08-interactive-next";
    constexpr auto TransferListUrl = "https://example.invalid/r08-transfer-list";
    constexpr auto TransferAbortUrl = "https://example.invalid/r08-transfer-abort";
    constexpr auto TransferNextUrl = "https://example.invalid/r08-transfer-next";

    bool isFreshTransferDirectory(const QDir& directory)
    {
        const QFileInfo output(directory.absolutePath());
        if (!output.isDir() || output.isSymLink() || output.isJunction())
            return false;
        const QFileInfo shared(directory.filePath("public-batch-test.permission"));
        if (shared.isFile() && !shared.isSymLink()) return true;
        if (!directory.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
            return false;
        const QFileInfo marker(output.dir().filePath("controlled-test.permission"));
        const QFileInfo publicMarker(output.dir().filePath("public-batch-test.permission"));
        return (marker.isFile() && !marker.isSymLink()) || (publicMarker.isFile() && !publicMarker.isSymLink());
    }

    bool emitTransferFile(const QDir& directory, int index, int formatId, bool strict, bool standalone,
                          const QString& publishCase)
    {
        auto name = strict ? QStringLiteral("Fixture %1 [video%1].mp4").arg(index) :
            QStringLiteral("项-%1.mp4").arg(index);
        if (publishCase == "name") name = QStringLiteral("Wrong video [foreign].mp4");
        if (publishCase == "extension") name = QStringLiteral("Fixture %1 [video%1].webm").arg(index);
        if (publishCase == "unicode") name = QStringLiteral("中文 ［作品］ %1 [video%1].mp4").arg(index);
        const auto path = directory.absoluteFilePath(name);
        // These bytes are deliberately not media. The format ID makes each chosen item identifiable.
        const QByteArray bytes = QByteArrayLiteral("r08-transfer-") + QByteArray::number(formatId);
        QFile file(path);
        const QFileInfo existing(path);
        const bool shared = QFileInfo(directory.filePath("public-batch-test.permission")).isFile();
        if (!strict || !shared || !existing.isFile() || existing.isSymLink())
        {
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
                file.write(bytes) != bytes.size() || !file.flush()) return false;
            file.close();
        }

        QJsonObject frame{{QStringLiteral("playlist_index"), index},
                          {QStringLiteral("filepath"), path}};
        if (strict) frame.insert("id", publishCase == "frame" ? QStringLiteral("foreign") : QStringLiteral("video%1").arg(index));
        if (standalone) frame.insert("playlist_index", QJsonValue::Null);
        if (publishCase == "position") frame.insert("playlist_index", index + 1);
        std::cout << "MD_LIST_FILE:" << QJsonDocument(frame).toJson(QJsonDocument::Compact).toStdString()
                  << std::endl;
        return true;
    }

    int runInteractiveFixture(const QStringList& args, const QString& url, const QDir* transferDirectory = nullptr,
                              bool strict = false, bool overLimit = false, int rangeCase = 0,
                              const QString& publishCase = {})
    {
        const auto limit = args.indexOf("--playlist-items");
        const auto format = args.indexOf("-f");
        const QString expected = rangeCase == 1 ? "1-1" : rangeCase == 2 ? "1-5" : "1-2";
        const bool correctLimit = rangeCase == 3 ? limit < 0 :
            args.count("--playlist-items") == 1 && args.value(limit + 1) == expected;
        if (!correctLimit ||
            args.count("-f") != 1 || args.value(format + 1) != "-" ||
            !args.contains("--abort-on-error") || args.contains("--no-playlist"))
            return 89;
        for (const auto& arg : args)
        {
            const auto option = arg.section('=', 0, 0);
            if (option == "--cookies" || option == "--cookies-from-browser" ||
                option == "-u" || option == "--username" || option == "-p" || option == "--password" ||
                option == "-n" || option == "--netrc" || option == "--netrc-location" ||
                option == "--netrc-cmd" || option == "--video-password")
                return 89;
        }

        if (transferDirectory && (!args.contains("--no-simulate") || !args.contains("--no-overwrites") ||
                                  args.contains("--simulate") || args.contains("--force-overwrites")))
            return 89;

        if (strict && (args.value(args.indexOf("-o") + 1) != "%(title).180B [%(id)s].%(ext)s" ||
            !args.contains("after_move:MD_LIST_FILE:%(.{id,playlist_index,filepath})j"))) return 89;
        const bool fast = qgetenv("R08_FAST_FIXTURE") == "1";
        const bool standalone = rangeCase == 4;
        const int count = rangeCase == 3 ? 3 : (rangeCase == 1 || standalone) ? 1 :
            (url == InteractiveListUrl || url == TransferListUrl || url == TransferNextUrl) ? 2 : 1;
        for (int index = 1; index <= count; ++index)
        {
            const int id = url == InteractiveNextUrl ? 303 : (url == TransferNextUrl ? 302 : 300) + index;
            auto formatId = std::to_string(id);
            const auto identity = std::string("\"id\":\"") + (strict ? "video" + std::to_string(index) : "same") +
                (standalone ? R"(","playlist_id":null,"playlist_index":null)" :
                    R"(","playlist_id":"fixture-list","playlist_index":)" + std::to_string(index));
            std::cout << "MD_LIST_CANDIDATES:[{" << identity
                      << R"(,"_type":"video","extractor_key":"Fixture"},0,0,[{"format_id":")" << formatId
                      << R"(","ext":"mp4","vcodec":"avc1","height":)" << (overLimit && index == 2 ? 1080 : 720)
                      << ",\"acodec\":\"" << (strict && index == 2 ? "aac" : "none") << "\"}";
            if (strict)
                std::cout << R"(,{"format_id":"900","ext":"mp4","height":1080,"vcodec":"avc1","acodec":"none"})";
            std::cout << "]]" << std::endl;

            std::string selection;
            if (!std::getline(std::cin, selection)) return 97;
            if (!selection.empty() && selection.back() == '\r') selection.pop_back();
            // Both items offer a higher pure-video stream. Unrestricted quality
            // can select it; capped regression cases assert the lower ID or a rejection.
            if (strict && selection == "all[format_id~='^900$']")
                formatId = "900";
            else if (selection != "all[format_id~='^" + formatId + "$']") return 98;

            const auto emitSelected = [&] {
                std::cout << "MD_LIST_SELECTED:{" << identity << R"(,"format_id":")" << formatId << "\"}";
            };
            const bool finalWithoutNewline = !transferDirectory && fast && index == count;
            if (!finalWithoutNewline)
            {
                emitSelected();
                std::cout << '\n';
            }
            std::cout << R"(MD_VIDEO_TITLE:{"title":"Interactive )" << formatId << R"(","extractor_key":"Fixture",)"
                      << identity << "}\nMD_PROGRESS:" << (index == 1 ? 25 : 55)
                      << "|100|200|NA|50|2|avc1|none|fixture" << std::endl;
            if (finalWithoutNewline)
            {
                // Leave the final acknowledgement to be read on EOF in automated tests.
                emitSelected();
                std::cout << std::flush;
            }
            if (transferDirectory && !emitTransferFile(*transferDirectory, index, std::stoi(formatId), strict, standalone, publishCase)) return 99;
            if (!fast) std::this_thread::sleep_for(std::chrono::milliseconds(2500));
        }
        return (url == InteractiveAbortUrl || url == TransferAbortUrl) ? 7 : 0;
    }

    int runPlaylistFixture(QCoreApplication& app, const QStringList& args, const QString& url)
    {
        const auto limit = args.indexOf("--playlist-items");
        const auto format = args.indexOf("-f");
        if (args.contains("--cookies") || args.contains("--cookies-from-browser") ||
            args.contains("--no-playlist") || limit < 0 || args.value(limit + 1) != "1-2" ||
            (format >= 0 && args.value(format + 1) == "-") ||
            !args.contains("before_dl:MD_VIDEO_TITLE:%(.{title,playlist_index,extractor_key,id})j"))
            return 89;

        const auto emitItem = [](const char* frame, int percent) {
            std::cout << frame << '\n' << "MD_PROGRESS:" << percent
                      << "|100|200|NA|50|2|avc1|aac|fixture" << std::endl;
        };
        if (url == OfflineListUrl || url == OfflineSecondListUrl)
        {
            const bool first = url == OfflineListUrl;
            emitItem(R"(MD_VIDEO_TITLE:{"title":"Offline shared","playlist_index":1,"extractor_key":"Fixture","id":"shared","fixture_formats":[{"format_id":"301","ext":"mp4","vcodec":"avc1","acodec":"none","height":1080}]})", 25);
            QTimer::singleShot(4500, &app, [emitItem, first] {
                emitItem(first ? R"(MD_VIDEO_TITLE:{"title":"Offline shared","playlist_index":2,"extractor_key":"Fixture","id":"shared","fixture_formats":[{"format_id":"302","ext":"mp4","vcodec":"avc1","acodec":"none","height":720}]})"
                               : R"(MD_VIDEO_TITLE:{"title":"Offline shared","playlist_index":2,"extractor_key":"Fixture","fixture_formats":[]})", 55);
            });
            QTimer::singleShot(9000, &app, &QCoreApplication::quit);
        }
        else
        {
            emitItem(R"(MD_VIDEO_TITLE:{"title":"Offline B"})", 70);
            QTimer::singleShot(3500, &app, &QCoreApplication::quit);
        }
        return app.exec();
    }

    int runFirefoxFixture(const QStringList& args, const QDir& dir, const QString& scenario)
    {
        // Verify the process being exercised is explicitly the in-process selector path,
        // without a cookie file or a production FFmpeg invocation.
        const bool videoOnly = scenario == "video-only";
        const bool audioOnly = scenario == "audio-only";
        if (args.contains("--merge-output-format") != (!videoOnly && !audioOnly) ||
            args.contains("--extract-audio") != audioOnly || args.contains("--ffmpeg-location") != audioOnly ||
            (audioOnly && (args.indexOf("--audio-format") < 0 || args.value(args.indexOf("--audio-format") + 1) != "best"))) return 95;
        const int source = args.indexOf("--cookies-from-browser");
        const int selector = args.indexOf("-f");
        if (args.count("--cookies-from-browser") != 1 || source < 0 || args.value(source + 1) != "firefox" ||
            args.contains("--cookies") || selector < 0 || args.value(selector + 1) != "-" ||
            !args.contains("--no-playlist") || !args.contains("--no-simulate") ||
            !args.contains("--no-cache-dir") || !args.contains("--no-plugin-dirs"))
            return 95;
        for (const auto& prefix : {QStringLiteral("pre_process:MD_FIREFOX_CANDIDATES:"),
                                   QStringLiteral("video:MD_FIREFOX_SELECTED:")})
        {
            bool found = false;
            for (qsizetype i = 0; i + 1 < args.size(); ++i)
                found = found || (args.at(i) == "--print" && args.at(i + 1).startsWith(prefix));
            if (!found) return 96;
        }

        // Send two valid combined formats. The test configures a 1080p cap,
        // making the lower resolution the only possible exact answer.
        const char* resultType = scenario == "playlist" ? "playlist" : "video";
        QFile protocolReady(dir.filePath("protocol.ready"));
        if (!protocolReady.open(QIODevice::WriteOnly)) return 100;
        protocolReady.close();
        if (scenario == "browser-error")
        {
            std::cerr << "ERROR: Could not find Firefox cookies in FICTIONAL_PRIVATE_PATH" << std::flush;
            return 1;
        }
        std::cout << R"(MD_FIREFOX_CANDIDATES:[{"id":"synthetic","_type":")" << resultType
                  << R"(","live_status":"not_live","is_live":false},0,0,[{"format_id":"fictional-high","ext":"mp4","width":3840,"height":2160,"vcodec":"h264","acodec":"aac"},{"format_id":"fictional-combined","ext":"mp4","width":1920,"height":1080,"vcodec":"h264","acodec":"aac"})"
                  << (videoOnly ? R"(,{"format_id":"30280","ext":"mp4","width":1280,"height":720,"vcodec":"h264","acodec":"none"})" : "")
                  << (audioOnly ? R"(,{"format_id":"251","ext":"webm","vcodec":"none","acodec":"opus"})" : "")
                  << "]]" << std::endl;
        std::string selection;
        if (!std::getline(std::cin, selection))
            return 97;
        if (!selection.empty() && selection.back() == '\r') selection.pop_back();
        if (selection != (audioOnly ? "all[format_id~='^251$']" : videoOnly ? "all[format_id~='^30280$']" : "all[format_id~='^fictional-combined$']") ||
            std::cin.peek() != std::char_traits<char>::eof())
            return 98;

        QFile answer(dir.filePath("selection.answer"));
        const QByteArray payload = QByteArray::fromStdString(selection);
        if (!answer.open(QIODevice::WriteOnly) || answer.write(payload) != payload.size() || !answer.flush())
            return 99;
        answer.close();
        // Zero exit without an acknowledgement must fail, not look like a completed download.
        if (scenario == "selected" || videoOnly || audioOnly)
            std::cout << "MD_FIREFOX_SELECTED:\"" << (audioOnly ? "251" : videoOnly ? "30280" : "fictional-combined") << '"' << std::endl;
        if (scenario == "format-error")
        {
            std::cerr << "ERROR: FICTIONAL_PRIVATE_PATH: Requested format is not available" << std::flush;
            return 1;
        }
        return 0;
    }
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    const int p = args.indexOf("-P");
    // Fail closed unless explicitly passed one of our test-only URLs and a permitted directory.
    const QString url = args.constLast();
    const auto issue5 = QRegularExpression(R"(\Ahttps://example\.invalid/issue5-(acfun-single|acfun-mixed|known)\z)").match(url);
    if (issue5.hasMatch())
    {
        const QString id = issue5.captured(1);
        const QString format = id == QStringLiteral("known") ? QStringLiteral("known-av") : QStringLiteral("4");
        const int selector = args.indexOf("-f");
        if (p < 0 || selector < 0 || args.value(selector + 1) != format ||
            !args.contains("--no-playlist") || !args.contains("--ignore-config") ||
            args.contains("--merge-output-format") || args.contains("--cookies") || args.contains("--cookies-from-browser")) return 89;
        const QDir output(args.value(p + 1));
        const QFileInfo directory(output.absolutePath());
        if (directory.fileName() != "legacy" || !directory.isDir() || directory.isSymLink() || directory.isJunction() ||
            !directory.dir().exists("regular-fixture.permission")) return 91;
        const auto path = output.filePath(QStringLiteral("issue5-%1.mp4").arg(id));
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(format.toLatin1()) != format.size()) return 99;
        file.close();
        std::cout << "MD_OUTPUT:" << path.toUtf8().constData() << std::endl;
        return 0;
    }
    if (url == "https://example.invalid/r07-anonymous" || url == "https://example.invalid/g4-archive-repeat")
    {
        if (p < 0 || !args.contains("--ignore-config") || !args.contains("--no-playlist") ||
            args.contains("--cookies") || args.contains("--cookies-from-browser") ||
            args.value(args.indexOf("-f") + 1) != "r07-video") return 89;
        const QDir output(args.value(p + 1));
        if (!QFileInfo(output.filePath("r07-fixture.permission")).isFile()) return 91;
        if (!args.contains("after_move:MD_ARCHIVE_PREVIEW:%(.{extractor_key,id,filepath})j")) return 89;
        const auto path = output.filePath(url.endsWith("g4-archive-repeat") ? "archive-repeat.mp4" : "anonymous.mp4");
        QFile file(path);
        if (file.exists())
        {
            if (!file.open(QIODevice::ReadOnly) || file.read(8) != "fixture") return 99;
        }
        else if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write("fixture") != 7) return 99;
        file.close();
        std::cout << "MD_OUTPUT:" << path.toUtf8().constData() << std::endl;
        const auto archive = QJsonDocument(QJsonObject{{"extractor_key", "Fixture"},
            {"id", "same-video"}, {"filepath", path}}).toJson(QJsonDocument::Compact);
        std::cout << "MD_ARCHIVE_PREVIEW:" << archive.constData() << std::endl;
        return 0;
    }
    // Reserved .test hostname is consumed locally; this executable never resolves it.
    const bool overLimit = url == "https://playlist.example.test/over-limit";
    const int rangeCase = url == "https://playlist.example.test/one" ? 1 :
        url == "https://playlist.example.test/short" ? 2 : url == "https://playlist.example.test/all" ? 3 :
        url == "https://playlist.example.test/single" ? 4 : 0;
    const auto publishPrefix = QStringLiteral("https://playlist.example.test/publish-");
    const auto publishCase = url.startsWith(publishPrefix) ? url.mid(publishPrefix.size()) : QString{};
    const bool publish = publishCase == "name" || publishCase == "extension" || publishCase == "frame" ||
        publishCase == "position" || publishCase == "unicode";
    const bool strict = publish || overLimit || rangeCase != 0 || url == "https://playlist.example.test/fixture";
    const QString transferUrl = strict ? QString::fromLatin1(TransferListUrl) : url;
    const bool partial = url == "https://playlist.example.test/g4-partial" && qEnvironmentVariableIsSet("R08_CANDIDATE_COEXISTENCE");
    if ((url == "https://playlist.example.test/fixture" || partial) &&
        args.value(args.indexOf("-f") + 1) == "bestvideo/best")
    {
        if (args.count("-P") != 1 || p + 1 >= args.size() - 1 || args.contains("--cookies") || args.contains("--cookies-from-browser") ||
            args.contains("--force-overwrites") || !args.contains("after_move:MD_OUTPUT:%(filepath)s")) return 89;
        const QDir output(QDir(args.at(p + 1)).absolutePath());
        const QFileInfo legacy(output.absolutePath());
        const QFileInfo regularMarker(legacy.dir().filePath("regular-fixture.permission"));
        if (legacy.fileName() != "legacy" || (!isFreshTransferDirectory(output) &&
            !(regularMarker.isFile() && !regularMarker.isSymLink() && legacy.isDir() && !legacy.isSymLink() &&
              !legacy.isJunction() && (partial ? output.exists("Legacy [video1].mp4") :
                  output.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))))) return 91;
        // Give coexistence checks a stable observation window, never for the real tool.
        if (qEnvironmentVariableIsSet("R08_CANDIDATE_COEXISTENCE"))
        {
            if (!partial && qEnvironmentVariableIsSet("MD_HOME_LAYOUT_CAPTURE"))
            {
                std::cout << "MD_VIDEO_TITLE:{\"title\":\"Mountain trail - workbench sample\",\"playlist_index\":1}\n";
                std::cout << "MD_PROGRESS:42.0%|4200000|10000000|10000000|5452595|2" << std::endl;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(900));
        }
        const auto path = output.filePath(partial ? "Partial [video3].mp4" : "Legacy [video1].mp4");
        QFile file(path);
        const auto data = QByteArrayLiteral("r08-legacy-transfer");
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(data) != data.size()) return 99;
        file.close();
        std::cout << "MD_OUTPUT:" << path.toUtf8().constData() << std::endl;
        if (qEnvironmentVariableIsSet("R08_CANDIDATE_COEXISTENCE"))
        {
            if (partial) return 1;
            const auto secondPath = output.filePath("Legacy [video2].mp4");
            QFile second(secondPath);
            if (!second.open(QIODevice::WriteOnly | QIODevice::NewOnly) || second.write(data) != data.size()) return 99;
            second.close();
            std::cout << "MD_OUTPUT:" << path.toUtf8().constData() << std::endl;
            std::cerr << "MD_OUTPUT:untrusted-stderr.mp4" << std::endl;
            // Exercise the final stdout line drained on process exit.
            std::cout << "MD_OUTPUT:" << secondPath.toUtf8().constData() << std::flush;
        }

        return 0;
    }
    if (transferUrl == TransferListUrl || transferUrl == TransferAbortUrl || transferUrl == TransferNextUrl)
    {
        if (args.count("-P") != 1 || p + 1 >= args.size() - 1 || args.at(p + 1).isEmpty())
            return 91;
        const QDir directory(QDir(args.at(p + 1)).absolutePath());
        if (!isFreshTransferDirectory(directory))
            return 91;
        return runInteractiveFixture(args, transferUrl, &directory, strict, overLimit, rangeCase, publishCase);
    }
    const bool interactive = url == InteractiveListUrl || url == InteractiveAbortUrl || url == InteractiveNextUrl;
    if (interactive || url == OfflineListUrl || url == OfflineSecondListUrl || url == OfflineSingleUrl)
    {
        if (p < 0 || p + 1 >= args.size() ||
            !QFile::exists(QDir(args[p + 1]).filePath("controlled-test.permission")))
            return 91;
        return interactive ? runInteractiveFixture(args, url) : runPlaylistFixture(app, args, url);
    }
    const auto prefix = QStringLiteral("https://example.invalid/controlled-firefox-");
    const QString scenario = url.startsWith(prefix) ? url.mid(prefix.size()) : QString{};
    if (p < 0 || p + 1 >= args.size() ||
        (url != "https://example.invalid/controlled-process" && scenario != "selected" &&
         scenario != "no-ack" && scenario != "playlist" && scenario != "browser-error" && scenario != "format-error" && scenario != "video-only" && scenario != "audio-only"))
        return 90;
    const QDir dir(args[p + 1]);
    if (!QFile::exists(dir.filePath("controlled-test.permission")))
        return 91;
    QFile pidFile(dir.filePath("helper.pid"));
    const auto pid = QByteArray::number(QCoreApplication::applicationPid());
    if (!pidFile.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        pidFile.write(pid) != pid.size() || !pidFile.flush())
        return 94;
    pidFile.close();
    QFile ready(dir.filePath("starts.count"));
    if (!ready.open(QIODevice::WriteOnly | QIODevice::Append) || ready.write("1") != 1 || !ready.flush())
        return 92;
    ready.close();
    if (!scenario.isEmpty()) return runFirefoxFixture(args, dir, scenario);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &app, [&]
    {
        if (QFile::exists(dir.filePath("finish.success"))) app.exit(0);
        if (QFile::exists(dir.filePath("finish.failure"))) app.exit(7);
    });
    poll.start(10);
    QTimer::singleShot(20000, &app, [&] { app.exit(93); });
    return app.exec();
}
