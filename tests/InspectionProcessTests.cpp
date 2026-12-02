#include "../core/YtDlpEngine.h"
#include "../src/infrastructure/ytdlp/SingleInspectionCheck.h"
#include "../src/infrastructure/ytdlp/BatchVideoAudioSelection.h"
#include "../src/infrastructure/ytdlp/DownloadRequestCapture.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <iostream>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.contains("--dump-single-json")) {
        if (qgetenv("PYTHONIOENCODING") != "utf-8" || qgetenv("PYTHONUTF8") != "1" ||
            qgetenv("MD_TEST_CHILD_INHERIT") != "fixture") return 93;
        if (!args.contains("--ignore-config") || !args.contains("--skip-download") ||
            args.contains("--cookies-from-browser") || args.value(args.size()-2) != "--") return 90;
        const int c = args.indexOf("--cookies");
        const auto mode = args.last().section(u'/', -1);
        if (mode == "check-network" || mode == "check-tail" || mode == "check-conflict" ||
            mode == "check-forbidden" || mode == "check-formats") {
            if (c >= 0) return 92;
            if (mode == "check-network")
                std::cerr << "ERROR: [generic] Unable to download webpage: [Errno 11001] getaddrinfo failed\n";
            else if (mode == "check-tail")
                std::cerr << QByteArray(20 * 1024, 'x').constData()
                          << "\nERROR: Unable to download webpage: [WinError 10061] No connection could be made\n";
            else if (mode == "check-conflict")
                std::cerr << "ERROR: Connection reset; login required\n";
            else if (mode == "check-forbidden")
                std::cerr << "WARNING: Authentication required by another request\nERROR: HTTP Error 403: Forbidden\n";
            else
                std::cerr << "ERROR: [Fixture] Requested format is not available\n";
            return 23;
        }
        if (args.last().endsWith("ordinary")) {
            if (c >= 0) return 92;
            std::cout << "{\"title\":\"Controlled \xE6\xA0\x87\xE9\xA2\x98\","
                         "\"formats\":[{\"format_id\":\"1\",\"vcodec\":\"av1\",\"acodec\":\"none\"}]}";
            return 0;
        }
        if (args.last().endsWith("batch-one") || args.last().endsWith("batch-two")) {
            if (c >= 0 || !args.contains("--no-playlist")) return 92;
            if (args.last().endsWith("batch-one"))
                std::cout << R"({"title":"Controlled batch item","formats":[{"format_id":"v-avc","height":1080,"fps":30.3,"vcodec":"avc1","acodec":"none","vbr":900}, {"format_id":"v-av1","height":1080,"fps":29.4,"vcodec":"av01","acodec":"none","vbr":200}, {"format_id":"audio-one","vcodec":"none","acodec":"mp4a"}]})";
            else
                std::cout << R"({"title":"Controlled batch item","formats":[{"format_id":"native-two","height":720,"fps":30,"vcodec":"avc1","acodec":"mp4a"}]})";
            return 0;
        }
        if (args.last().endsWith("check-hold") || args.last().endsWith("check-empty")) {
            if (c >= 0) return 92;
            if (args.last().endsWith("check-hold")) QThread::sleep(15);
            std::cout << R"({"title":"Controlled empty","formats":[]})";
            return 0;
        }
        if (args.last().endsWith("check-list")) {
            if (c >= 0) return 92;
            std::cout << R"({"_type":"playlist","title":"Controlled list","entries":[],"formats":[{"format_id":"1","vcodec":"av1"}]})";
            return 0;
        }
        QFile fixture(args.value(c + 1));
        if (c < 0 || !fixture.open(QIODevice::ReadOnly) || fixture.readAll() != "fictional-only") return 91;
        if (mode == "check-login") {
            std::cerr << "Unlabeled credential fixture-only-passphrase " << args.value(c + 1).toStdString()
                      << "\nERROR: [youtube] Sign in to confirm your age\n";
            return 23;
        }
        if (args.last().endsWith("authenticated-list")) {
            std::cout << R"({"_type":"playlist","title":"Controlled list","entries":[],"formats":[{"format_id":"1","vcodec":"av1"}]})";
            return 0;
        }
        if (args.last().endsWith("authenticated-video")) {
            std::cout << R"({"title":"Controlled login","formats":[{"format_id":"signed-one","height":720,"vcodec":"avc1","acodec":"aac"}]})";
            return 0;
        }
        if (args.last().endsWith("hold")) {
            std::cout << "ready" << std::flush;
            QThread::sleep(15);
            return 0;
        }
        if (args.last().endsWith("failure")) {
            std::cerr << "fictional-only " << args.value(c + 1).toStdString();
            return 23;
        }
        std::cout << R"({"title":"Controlled sample","formats":[{"format_id":"1","vcodec":"av1","acodec":"none"}]})";
        return 0;
    }
    if (!qputenv("PYTHONIOENCODING", "cp936") || !qputenv("PYTHONUTF8", "0") ||
        !qputenv("MD_TEST_CHILD_INHERIT", "fixture")) return 4;
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    int failures = 0;
    const auto check = [&](bool ok, const char* text) { if (!ok) { ++failures; std::cerr << text << '\n'; } };
    const QString path = dir.filePath("fictional cookie.txt");
    const QString broken = dir.filePath("broken executable.exe");
    for (const QString& mode : {QString("success"), QString("failure"), QString("failed-start"), QString("hold")}) {
        QFile fixture(path);
        if (!fixture.open(QIODevice::WriteOnly | QIODevice::NewOnly) || fixture.write("fictional-only") != 14) return 2;
        fixture.close();
        const bool failedStart = mode == "failed-start";
        if (failedStart) {
            QFile bad(broken);
            if (!bad.open(QIODevice::WriteOnly | QIODevice::NewOnly) || bad.write("not an executable") != 17) return 3;
        }
        YtDlpEngine engine(nullptr, failedStart ? broken : app.applicationFilePath());
        QEventLoop loop;
        QString log, error;
        int starts = 0, terminals = 0;
        bool success = false;
        const auto terminal = [&] {
            ++terminals;
            check(!engine.isRunning(), "terminal must follow process exit");
            if (terminals == 1)
                check(fixture.exists() && fixture.remove(), "fixture must remain until terminal cleanup");
            else
                check(!fixture.exists(), "ordinary inspection must not recreate the fixture");
            loop.quit();
        };
        QObject::connect(&engine, &YtDlpEngine::inspectionStarted, [&] { ++starts; });
        QObject::connect(&engine, &YtDlpEngine::inspectionFinished, [&](const VideoInfo& info) {
            success = info.title == (starts == 2 ? QStringLiteral("Controlled \u6807\u9898")
                                                 : QStringLiteral("Controlled sample"));
            terminal();
        });
        QObject::connect(&engine, &YtDlpEngine::inspectionFailed, [&](const QString& message) { error = message; terminal(); });
        QObject::connect(&engine, &YtDlpEngine::diagnosticMessage, [&](const QString& message) { log += message + '\n'; });
        engine.inspect("https://example.invalid/" + mode, path);
        if (mode == "hold") {
            auto* process = engine.findChild<QProcess*>();
            check(process && process->waitForReadyRead(3000), "helper opened fixture before shutdown");
            engine.inspect("https://example.invalid/replacement");
            check(starts == 1 && terminals == 0 && fixture.exists(), "busy rejection must not settle active request");
            check(engine.stopAndWait() && !engine.isRunning(), "shutdown must confirm stop");
            check(terminals == 0 && fixture.remove(), "shutdown is silent and permits subsequent cleanup");
        } else {
            if (!terminals) {
                QTimer::singleShot(4000, &loop, &QEventLoop::quit);
                loop.exec();
            }
            check(starts == 1 && terminals == 1, "expected exactly one terminal");
            check(success == (mode == "success"), "unexpected inspection result");
            if (mode == "failure") check(error.contains("23"), "failure must retain exit code");
            if (failedStart) check(!error.isEmpty() && !error.contains(broken), "startup failure must hide path");
        }
        check(log.contains("--cookies") && !log.contains(path) && !log.contains("fictional-only") &&
              !error.contains(path) && !error.contains("fictional-only"), "credential path or stderr exposed");
        if (mode == "success") {
            log.clear();
            success = false;
            engine.inspect("https://example.invalid/ordinary");
            if (terminals == 1) {
                QTimer::singleShot(4000, &loop, &QEventLoop::quit);
                loop.exec();
            }
            check(starts == 2 && terminals == 2 && success && !log.contains("--cookies"),
                  "following ordinary inspection must not inherit credentials");
        }
    }
    using Adapter = YtDlpAdapter::SingleInspectionCheck;
    using Outcome = Adapter::Outcome;
    Adapter adapter(app.applicationFilePath());
    const auto run = [&](const QString& mode, Outcome expected, int timeout, bool cancel) {
        const auto id = QUuid::createUuid();
        const auto other = QUuid::createUuid();
        const auto url = QStringLiteral("https://example.invalid/") + mode;
        QEventLoop loop;
        int deliveries = 0;
        const auto done = [&](QUuid owner, Outcome outcome) {
            ++deliveries;
            check(owner == id && outcome == expected, "precheck must settle the original request with the expected outcome");
            loop.quit();
        };
        const auto unexpected = [](QUuid, Outcome) { qFatal("Replacement request unexpectedly settled"); };
        check(adapter.start(id, url, timeout, done), "isolated precheck must start");
        check(!adapter.start(other, url, timeout, unexpected) && !adapter.cancel(other), "another request cannot replace or cancel the owner");
        if (cancel) {
            check(adapter.cancel(id) && !adapter.cancel(id), "only the first matching cancel is accepted");
            check(!adapter.start(other, url, timeout, unexpected), "slot stays occupied until delivery");
        }
        check(deliveries == 0, "delivery is deferred");
        QTimer::singleShot(4000, &loop, &QEventLoop::quit);
        loop.exec();
        if (deliveries != 1) qFatal("Expected one precheck terminal within test deadline");
    };
    run("check-hold", Outcome::Cancelled, 3000, true);
    run("check-hold", Outcome::TimedOut, 200, false);
    run("ordinary", Outcome::Parsed, 3000, false);
    run("check-empty", Outcome::Unconfirmed, 3000, false);
    run("check-list", Outcome::Unconfirmed, 3000, false);
    run("check-error", Outcome::Unconfirmed, 3000, false);
    run("ordinary", Outcome::Parsed, 3000, false);
    {
        QFile fixture(path);
        if (!fixture.open(QIODevice::WriteOnly | QIODevice::NewOnly) || fixture.write("fictional-only") != 14) return 6;
        fixture.close();
        QString log;
        Adapter diagnosed(app.applicationFilePath(), nullptr, [&](const QString& line) { log += line + u'\n'; });
        const auto verifyDiagnosis = [&](const QString& mode, Outcome expectedOutcome, InspectionFailure expectedReason,
                                         int timeout = 3000, bool cancel = false, const QString& jar = {}) {
            const auto id = QUuid::createUuid();
            int deliveries = 0;
            QEventLoop loop;
            check(diagnosed.startWithDiagnostic(id, "https://example.invalid/" + mode, timeout,
                [&](QUuid owner, Outcome outcome, const VideoInfo& info, InspectionFailure reason) {
                    ++deliveries;
                    check(owner == id && outcome == expectedOutcome && reason == expectedReason,
                        qPrintable("Wrong failure category for " + mode));
                    check(info.formats.isEmpty(), "failure or stop must not deliver usable metadata");
                    loop.quit();
                }, jar), "diagnosed inspection starts");
            if (cancel) check(diagnosed.cancel(id), "diagnosed stop accepted");
            QTimer::singleShot(4000, &loop, &QEventLoop::quit);
            loop.exec();
            if (deliveries != 1) qFatal("Diagnosed inspection did not settle exactly once");
        };
        using Failure = InspectionFailure;
        verifyDiagnosis("check-network", Outcome::Unconfirmed, Failure::Network);
        verifyDiagnosis("check-tail", Outcome::Unconfirmed, Failure::Network);
        verifyDiagnosis("check-login", Outcome::Unconfirmed, Failure::LoginRequired, 3000, false, path);
        verifyDiagnosis("check-formats", Outcome::Unconfirmed, Failure::NoFormats);
        verifyDiagnosis("check-empty", Outcome::Unconfirmed, Failure::NoFormats);
        verifyDiagnosis("check-conflict", Outcome::Unconfirmed, Failure::Unconfirmed);
        verifyDiagnosis("check-forbidden", Outcome::Unconfirmed, Failure::Unconfirmed);
        verifyDiagnosis("check-hold", Outcome::TimedOut, Failure::Network, 200);
        verifyDiagnosis("check-hold", Outcome::Cancelled, Failure::Unconfirmed, 3000, true);
        check(log.contains("--cookies") && !log.contains("fixture-only-passphrase") && !log.contains(path),
            "borrowed Cookie stderr and path are absent from inspection diagnostics");
        check(fixture.remove(), "diagnostic caller retains ownership of the fixture");
    }
    using namespace YtDlpAdapter;
    DownloadOptions options;
    options.mode = DownloadMode::VideoAndAudio;
    options.container = "mp4";
    options.outputDirectory = dir.path();
    options.allowPlaylist = false;
    using Login = BatchVideoAudioLogin;
    auto firefox = options; firefox.cookieBrowser = "firefox";
    check(batchVideoAudioLogin(options, false) == Login::Anonymous &&
          batchVideoAudioLogin(options, true) == Login::Imported &&
          batchVideoAudioLogin(firefox, false) == Login::Firefox &&
          batchVideoAudioLogin(firefox, true) == Login::Imported,
          "login routing separates anonymous, imported and Firefox, with imported taking priority");
    auto legacy = options; legacy.cookieBrowser = "chrome";
    check(batchVideoAudioLogin(legacy, false) == Login::LegacyBrowser, "Chrome remains outside the shared login dispatch");
    legacy = options; legacy.allowPlaylist = true;
    check(batchVideoAudioLogin(legacy, false) == Login::NotApplicable, "playlist retains legacy dispatch");
    legacy = options; legacy.mode = DownloadMode::AudioOnly;
    check(batchVideoAudioLogin(legacy, false) == Login::Anonymous, "AudioOnly enters unified single-video dispatch");
    legacy = options; legacy.formatId = "staged";
    check(batchVideoAudioLogin(legacy, false) == Login::NotApplicable, "exact selection cannot be replaced");
    check(!validBatchVideoAudioUrl("file:///sample") && !validBatchVideoAudioUrl("https://user@example.invalid/watch"),
          "unsupported and credential-bearing links do not enter the inspector");
    for (const bool first : {true, false}) {
        options.url = first ? "https://example.invalid/batch-one" : "https://example.invalid/batch-two";
        const auto id = QUuid::createUuid();
        QEventLoop loop;
        bool delivered = false;
        check(adapter.startWithMetadata(id, options.url, 3000, [&](QUuid owner, Outcome outcome, const VideoInfo& info) {
            delivered = true;
            check(owner == id && outcome == Outcome::Parsed, "parsed metadata belongs to this dispatch");
            const auto selected = resolveVideoAudioSelection(options, info, 1080);
            const auto request = selected ? captureDownloadRequest(*selected) : std::nullopt;
            // Feed the exact same parsed candidate set to every supported login route.
            for (const auto login : {Login::Anonymous, Login::Imported, Login::Firefox}) {
                auto input = options;
                if (login == Login::Firefox) input.cookieBrowser = "firefox";
                check(batchVideoAudioLogin(input, login == Login::Imported) == login,
                      "fixture must enter the requested login route");
                const auto plan = resolveVideoAudioSelection(input, info, 1080);
                check(plan && selected && plan->formatId == selected->formatId &&
                      plan->audioFormatId == selected->audioFormatId &&
                      plan->streamEvidence == selected->streamEvidence &&
                      plan->mergeAudioVideo == selected->mergeAudioVideo && plan->formatExpression.isEmpty() &&
                      plan->cookieBrowser == input.cookieBrowser,
                      "anonymous, imported and Firefox must choose the same exact streams without changing login");
                check(!resolveVideoAudioSelection(input, info, 480), "height limit fails closed for each login source");
                if (first) {
                    input.container = "webm";
                    check(!resolveVideoAudioSelection(input, info, 1080),
                          "incompatible audio fails closed for each login source");
                }
            }
            for (const auto login : {Login::Anonymous, Login::Imported, Login::Firefox}) {
                auto input = options;
                input.mode = DownloadMode::VideoOnly;
                if (login == Login::Firefox) input.cookieBrowser = "firefox";
                const auto plan = resolveVideoAudioSelection(input, info, 1080);
                check(batchVideoAudioLogin(input, login == Login::Imported) == login && plan &&
                      (first ? plan->formatId.startsWith("v-") : plan->formatId == "native-two") &&
                      plan->audioFormatId.isEmpty() && !plan->mergeAudioVideo && plan->formatExpression.isEmpty(),
                      "VideoOnly chooses a pure stream or unchanged muxed fallback across logins");
                check(!resolveVideoAudioSelection(input, info, 480), "VideoOnly does not exceed the cap on fallback");
                input.mode = DownloadMode::AudioOnly;
                const auto audio = resolveVideoAudioSelection(input, info, 480);
                const auto audioRequest = audio ? captureDownloadRequest(*audio) : std::nullopt;
                check(batchVideoAudioLogin(input, login == Login::Imported) == login && audioRequest &&
                      audio->audioFormatId == (first ? "audio-one" : "native-two") && audio->formatId.isEmpty() &&
                      !audio->mergeAudioVideo && audio->formatExpression.isEmpty() &&
                      toDownloadOptions(*audioRequest).audioFormatId == audio->audioFormatId,
                      "AudioOnly selects the independent or muxed audio source and ignores video height");
                VideoInfo videoWithoutAudio = info;
                for (auto& f : videoWithoutAudio.formats) { f.audioCodec = "none"; f.hasAudio = false; }
                check(!resolveVideoAudioSelection(input, videoWithoutAudio, 0), "AudioOnly does not fall back to unknown audio");
            }
            check(request && request->url() == options.url, "resolve and bind current URL only");
            if (request) {
                const auto launch = toDownloadOptions(*request);
                const auto selector = VideoAudioSelector::build(launch.formatId, launch.audioFormatId,
                    launch.mergeAudioVideo, launch.streamEvidence);
                check(selector == (first ? "v-av1+audio-one" : "native-two") &&
                    launch.mergeAudioVideo == first && launch.formatExpression.isEmpty() && !launch.allowPlaylist &&
                    launch.cookieFile.isEmpty() && launch.cookieBrowser.isEmpty(), "per-link exact plan without fallback or stale IDs");
            }
            loop.quit();
        }), "process accepts per-link request");
        QTimer::singleShot(4000, &loop, &QEventLoop::quit);
        loop.exec();
        if (!delivered) qFatal("Per-link metadata delivery did not settle");
    }
    check(validBatchVideoAudioUrl("https://example.invalid/watch", true) &&
          !validBatchVideoAudioUrl("http://example.invalid/watch", true), "imported Cookie requires HTTPS input");
    {
        QFile fixture(path);
        if (!fixture.open(QIODevice::WriteOnly | QIODevice::NewOnly) || fixture.write("fictional-only") != 14) return 6;
        fixture.close();
        for (const auto& mode : {QStringLiteral("authenticated-video"), QStringLiteral("authenticated-list"), QStringLiteral("authenticated-hold")}) {
            const auto id = QUuid::createUuid();
            options.url = QStringLiteral("https://example.invalid/") + mode;
            const bool video = mode.endsWith("video");
            const bool hold = mode.endsWith("hold");
            QEventLoop loop;
            bool delivered = false;
            check(adapter.startWithMetadata(id, options.url, hold ? 200 : 3000, [&](QUuid owner, Outcome outcome, const VideoInfo& info) {
                delivered = true;
                check(owner == id && outcome == (video ? Outcome::Parsed : hold ? Outcome::TimedOut : Outcome::Unconfirmed),
                      "credentialed inspection keeps strict single-video outcomes");
                check(fixture.exists(), "inspection must not remove the caller-owned file");
                if (video) {
                    check(batchVideoAudioLogin(options, true) == Login::Imported,
                          "fictional imported Cookie dispatch uses the shared policy");
                    const auto selected = resolveVideoAudioSelection(options, info, 1080);
                    const auto request = selected ? captureDownloadRequest(*selected, 7) : std::nullopt;
                    check(request && exactCookieContextMatches(*request, 7, true) &&
                          !exactCookieContextMatches(*request, 8, true) && !exactCookieContextMatches(*request, 7, false),
                          "handoff binds the confirmed revision and rejects a changed or missing source");
                } else check(info.formats.isEmpty(), "rejected metadata cannot generate a selector");
                loop.quit();
            }, path), "credentialed adapter borrows the fictional file");
            QTimer::singleShot(4000, &loop, &QEventLoop::quit);
            loop.exec();
            if (!delivered) qFatal("Credentialed terminal did not settle");
        }
        check(fixture.remove(), "caller may remove fixture after terminal");
        run("ordinary", Outcome::Parsed, 3000, false);
    }
    return failures ? 1 : 0;
}
