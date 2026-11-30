#include "../src/infrastructure/ytdlp/SingleDownloadExecution.h"
#include "../src/infrastructure/ytdlp/OfflinePlaylistEngineGate.h"
#include "../src/infrastructure/ytdlp/OptionalPlaylistPublish.h"
#include "../src/application/BatchDownloadQueue.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QThread>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <iostream>
#include <stdexcept>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef NDEBUG
#include "../src/infrastructure/ytdlp/OfflinePlaylistPublish.h"
#endif
#endif

using namespace DownloadRequests;
using YtDlpAdapter::SingleDownloadExecution;
using SessionItems::State;

static void touch(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) throw std::runtime_error("test marker creation failed");
}

template<class Predicate> static bool until(Predicate predicate)
{
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < 5000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
    return predicate();
}

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    // Must run beside the isolated helper, never fall back to a system yt-dlp.
    if (!QFileInfo::exists(QDir(app.applicationDirPath()).filePath("yt-dlp.exe")))
        throw std::runtime_error("isolated controlled helper missing");
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; }
    };
    const auto run = [&](bool cancel)
    {
        QTemporaryDir dir(QDir::tempPath() + "/dsh-controlled-download-XXXXXX");
        if (!dir.isValid()) throw std::runtime_error("test temporary directory failed");
        touch(dir.filePath("controlled-test.permission"));
        CommonOptions common;
        common.outputDirectory = dir.path();
        common.mode = Mode::VideoOnly;
        common.mergeAudioVideo = false; // No FFmpeg/FFprobe detection or execution.
        auto request = DownloadRequest::create("https://example.invalid/controlled-process", common,
            AutomaticSelection{"best"}).value();
        SingleDownloadExecution owner(request);
        const auto original = owner.token();
        check(owner.start(), "real QProcess invocation issued");
        if (!until([&] { return owner.snapshot().lifecycle.state() == State::Running &&
            QFileInfo(dir.filePath("starts.count")).size() == 1; }))
            throw std::runtime_error("controlled helper did not become ready");
        check(owner.snapshot().lifecycle.state() == State::Running, "real started signal routed");
        check(owner.stopForDecision(), "real stop request issued");
        check(!owner.resume(original), "continue while stopping rejected");
        if (!until([&] { return owner.snapshot().lifecycle.state() == State::AwaitingDecision; }))
            throw std::runtime_error("controlled stop completion timed out");
        check(owner.snapshot().lifecycle.occupiesExecutionSlot(), "stopped attempt retains occupancy");
        check(!owner.stopForDecision(), "duplicate stop rejected");
        if (cancel)
        {
            check(owner.confirmCancellation(original), "real engine confirmation accepted");
            check(owner.snapshot().lifecycle.state() == State::Cancelled, "confirmed cancel lifecycle routed");
            check(!owner.confirmCancellation(original) && !owner.resume(original), "cancel terminal once");
        }
        else
        {
            check(owner.resume(original), "continue issues new real process");
            const auto next = owner.token();
            check(next.session == original.session && next.attempt.item == original.attempt.item &&
                next.attempt.attempt.value == original.attempt.attempt.value + 1, "new attempt identity");
            if (!until([&] { return owner.snapshot().lifecycle.state() == State::Running &&
                QFileInfo(dir.filePath("starts.count")).size() == 2; }))
                throw std::runtime_error("continued helper did not become ready");
            check(!owner.resume(original) && !owner.confirmCancellation(original), "old decision token rejected");
            touch(dir.filePath("finish.success"));
            if (!until([&] { return owner.snapshot().lifecycle.state() == State::Succeeded; }))
                throw std::runtime_error("controlled completion timed out");
            check(owner.snapshot().lifecycle.state() == State::Succeeded, "real normal exit routes success");
            check(!owner.start() && !owner.stopForDecision(), "success refuses further start or stop");
        }
        owner.close();
        check(owner.isClosed(), "closed terminal owner");
    };
    run(true);
    run(false);
    {
        QTemporaryDir dir(QDir::tempPath() + "/dsh-controlled-download-XXXXXX");
        if (!dir.isValid()) throw std::runtime_error("failure test temporary directory failed");
        touch(dir.filePath("controlled-test.permission"));
        CommonOptions common;
        common.outputDirectory = dir.path();
        common.mode = Mode::VideoOnly;
        common.mergeAudioVideo = false;
        SingleDownloadExecution failed(DownloadRequest::create(
            "https://example.invalid/controlled-process", common, AutomaticSelection{"best"}).value());
        const auto original = failed.token();
        check(failed.start(), "failure process invoked");
        if (!until([&] { return failed.snapshot().lifecycle.state() == State::Running &&
            QFileInfo(dir.filePath("starts.count")).size() == 1; }))
            throw std::runtime_error("failure helper readiness timed out");
        touch(dir.filePath("finish.failure")); // Helper returns exit code 7, no requested stop.
        if (!until([&] { return failed.snapshot().lifecycle.state() == State::Failed; }))
            throw std::runtime_error("nonzero exit failure not observed");
        check(failed.snapshot().lifecycle.state() == State::Failed, "real nonzero exit routes failure");
        check(!failed.snapshot().lifecycle.occupiesExecutionSlot(), "nonzero failure releases occupancy");
        check(failed.token() == original, "failure retains attempt identity");
        check(!failed.start() && !failed.stopForDecision() && !failed.resume(original) &&
              !failed.confirmCancellation(original), "failed attempt refuses all controls");
        check(QFileInfo(dir.filePath("starts.count")).size() == 1, "failure does not automatically restart");
        failed.close();
        check(failed.isClosed() && failed.snapshot().lifecycle.state() == State::Failed,
              "close preserves real failure terminal");
    }
    // Observe the exact helper process handle, not PID reuse or global scans.
    const auto activeClose = [&](bool explicitClose)
    {
        QTemporaryDir dir(QDir::tempPath() + "/dsh-controlled-download-XXXXXX");
        if (!dir.isValid()) throw std::runtime_error("close test temporary directory failed");
        touch(dir.filePath("controlled-test.permission"));
        CommonOptions common;
        common.outputDirectory = dir.path();
        common.mode = Mode::VideoOnly;
        common.mergeAudioVideo = false;
        auto owner = std::make_unique<SingleDownloadExecution>(DownloadRequest::create(
            "https://example.invalid/controlled-process", common, AutomaticSelection{"best"}).value());
        check(owner->start(), "active close process invoked");
        if (!until([&] { return owner->snapshot().lifecycle.state() == State::Running &&
            QFileInfo(dir.filePath("starts.count")).size() == 1; }))
            throw std::runtime_error("active close helper readiness timed out");
        QFile pidFile(dir.filePath("helper.pid"));
        if (!pidFile.open(QIODevice::ReadOnly)) throw std::runtime_error("helper PID unavailable");
        bool ok = false;
        const auto pid = pidFile.readAll().toULong(&ok);
        if (!ok || pid == 0) throw std::runtime_error("invalid helper PID");
#ifdef Q_OS_WIN
        struct ProcessHandle
        {
            HANDLE value;
            ~ProcessHandle() { if (value) CloseHandle(value); }
        } process{OpenProcess(SYNCHRONIZE, FALSE, pid)};
        if (!process.value) throw std::runtime_error("cannot observe helper process");
        check(WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT, "helper alive before owner release");
        if (explicitClose)
        {
            const auto before = owner->token();
            owner->close();
            check(owner->isClosed(), "active close releases execution");
            check(owner->token() == before && owner->snapshot().lifecycle.state() == State::Running,
                  "active close retains identity and last state, no synthetic terminal");
            check(!owner->start() && !owner->stopForDecision() && !owner->resume(before) &&
                  !owner->confirmCancellation(before), "active closed owner refuses controls");
            owner->close();
            check(owner->isClosed(), "active close remains idempotent");
        }
        else
        {
            owner.reset();
        }
        check(WaitForSingleObject(process.value, 5000) == WAIT_OBJECT_0,
              "exact active helper exited after close or destructor");
#endif
    };
    activeClose(true);
    activeClose(false);

    // Drive the production downloader directly against the local controlled CLI, not Firefox.
    const auto firefoxSelection = [&](const QString& scenario, bool expectedSuccess, bool expectedAnswer)
    {
        QTemporaryDir dir(QDir::tempPath() + "/dsh-controlled-firefox-XXXXXX");
        if (!dir.isValid()) throw std::runtime_error("Firefox test temporary directory failed");
        touch(dir.filePath("controlled-test.permission"));
        int finished = 0, failed = 0, cancelled = 0;
        YtDlpDownloadEngine engine;
        const QString isolatedHelper = QDir(app.applicationDirPath()).filePath("yt-dlp.exe");
        if (!engine.isAvailable() || QFileInfo(engine.executablePath()) != QFileInfo(isolatedHelper))
            throw std::runtime_error("Firefox test refused a non-isolated yt-dlp");
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFinished, &engine, [&](const QString&) { ++finished; });
        QString error, detail;
        QObject::connect(&engine, &YtDlpDownloadEngine::diagnosticMessage, &engine, [&](const QString& message) {
            if (message.startsWith(QStringLiteral("[R08 临时诊断]"))) detail = message;
        });
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFailed, &engine, [&](const QString& message) { ++failed; error = message; });
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadCancelled, &engine, [&] { ++cancelled; });

        DownloadOptions options;
        options.url = "https://example.invalid/controlled-firefox-" + scenario;
        options.outputDirectory = dir.path();
        const bool videoOnly = scenario == "video-only";
        const bool audioOnly = scenario == "audio-only";
        options.mode = audioOnly ? DownloadMode::AudioOnly : videoOnly ? DownloadMode::VideoOnly : DownloadMode::VideoAndAudio;
        options.mergeAudioVideo = videoOnly; // Real UI default; VideoOnly must not require FFmpeg for merging.
        options.cookieBrowser = "firefox"; // A synthetic CLI parameter; the local helper only checks the string.
        options.formatExpression = "-";
        const QByteArray previousPath = qgetenv("PATH");
        if (audioOnly)
        {
            // The controlled downloader only inspects the FFmpeg argument, never invokes it.
            if (!QFile::copy(isolatedHelper, dir.filePath("ffmpeg.exe")))
                throw std::runtime_error("could not install temporary FFmpeg marker");
            qputenv("PATH", QDir::toNativeSeparators(dir.path()).toLocal8Bit() + ';' + previousPath);
        }
        engine.startDownload(options, 1080);
        if (audioOnly) qputenv("PATH", previousPath);
        if (!until([&] { return finished + failed + cancelled > 0; }))
            throw std::runtime_error("Firefox selection test did not reach a terminal signal");
        QCoreApplication::processEvents();
        check(finished == int(expectedSuccess) && failed == int(!expectedSuccess) && cancelled == 0,
              "Firefox test reached the expected terminal exactly once");
        check(engine.state() == (expectedSuccess ? DownloadState::Completed : DownloadState::Failed),
              "Firefox test reached expected engine state");
        check(QFileInfo(dir.filePath("starts.count")).size() == 1, "Firefox test started exactly one local process");
        check(QFileInfo::exists(dir.filePath("protocol.ready")), "Firefox helper accepted the controlled protocol arguments");
        if (scenario == "no-ack")
            check(error.contains(QStringLiteral("已提交格式选择，未收到确认")), "missing ack reports the handshake stage");
        if (scenario == "browser-error")
            check(error.contains(QStringLiteral("未收到候选格式")) &&
                  error.contains(QStringLiteral("Firefox 登录信息读取失败")) &&
                  !error.contains(QStringLiteral("FICTIONAL_PRIVATE_PATH")), "browser error classified without exposing raw data");
        if (scenario == "format-error")
        {
            check(error.contains(QStringLiteral("已提交格式选择，未收到确认")), "format error retains normal failure report");
#ifndef NDEBUG
            const auto args = app.arguments();
            if (args.contains(QStringLiteral("--isolated-r08-profile")) && args.contains(QStringLiteral("--r08-selection-diagnostics")))
                check(detail.contains(QStringLiteral("Requested format is not available")) &&
                      detail.contains(QStringLiteral("候选数=2")) && detail.contains(QStringLiteral("fictional-combined")) &&
                      !detail.contains(QStringLiteral("FICTIONAL_PRIVATE_PATH")), "opt-in error detail contains only approved fields");
            else
#endif
                check(detail.isEmpty(), "normal launch does not emit temporary diagnostics");
        }
        QFile answer(dir.filePath("selection.answer"));
        if (expectedAnswer)
        {
            check(answer.open(QIODevice::ReadOnly) && answer.readAll() == (audioOnly ? "all[format_id~='^251$']" : videoOnly ? "all[format_id~='^30280$']" : "all[format_id~='^fictional-combined$']"),
                  "Firefox process received the exact selection after applying the 1080p cap");
        }
        else
        {
            check(!answer.exists(), "Firefox process did not receive a selection for a playlist");
        }
    };
    firefoxSelection("selected", true, true);
    firefoxSelection("video-only", true, true);
    firefoxSelection("audio-only", true, true);
    firefoxSelection("no-ack", false, true);
    firefoxSelection("playlist", false, false);
    firefoxSelection("browser-error", false, false);
    firefoxSelection("format-error", false, true);
#ifndef NDEBUG
    {
        QTemporaryDir dir;
        if (!dir.isValid()) throw std::runtime_error("offline fixture directory unavailable");
        touch(dir.filePath("controlled-test.permission"));
        DownloadOptions options;
        options.mode = DownloadMode::VideoOnly;
        options.outputDirectory = dir.path();
        options.allowPlaylist = true;
        options.playlistLimit = 2;
        options.formatExpression = QLatin1StringView(YtDlpAdapter::OfflinePlaylistMarker);
        options.url = QStringLiteral("https://example.invalid/r08-interactive-list");
        YtDlpDownloadEngine engine;
        int finished = 0, failed = 0;
        QStringList confirmed;
        QString failure;
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFinished, &engine, [&](const QString&) { ++finished; });
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFailed, &engine, [&](const QString& text) { ++failed; failure = text; });
        QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &engine, [&](const QString& text) {
            if (text.startsWith(QStringLiteral("离线列表选流：位置")) ||
                text.startsWith(QStringLiteral("列表实下载选流：位置"))) confirmed.append(text);
        });
        engine.startDownload(options);
        check(failed == 1 && confirmed.isEmpty(), "interactive playlist requires offline profile");
        app.setProperty("r08OfflineDataDir", dir.path());
        qputenv("R08_FAST_FIXTURE", "1");
        engine.startDownload(options);
        check(until([&] { return finished + failed == 2; }), "two-item playlist reaches terminal state");
        check(finished == 1 && confirmed.size() == 2 && confirmed.value(0).contains("301") &&
              confirmed.value(1).contains("302"), "distinct selections confirmed including final partial line");
        confirmed.clear();
        options.url = QStringLiteral("https://example.invalid/r08-interactive-abort");
        engine.startDownload(options);
        check(until([&] { return finished + failed == 3; }), "abort fixture reaches terminal state");
        check(failed == 2 && confirmed.size() == 1 && failure.contains(QStringLiteral("退出代码：7")), "nonzero exit after first confirmation fails list");
        confirmed.clear();
        options.url = QStringLiteral("https://example.invalid/r08-interactive-next");
        engine.startDownload(options);
        check(until([&] { return finished + failed == 4; }), "next link reaches terminal state");
        check(finished == 2 && confirmed.size() == 1 && confirmed.value(0).contains("303"), "next link starts fresh");
        app.setProperty("r08OfflineBatchTransferRoot", QFileInfo(dir.path()).canonicalFilePath());
        BatchDownloadQueue queue;
        const QStringList urls{"https://example.invalid/r08-transfer-list", "https://example.invalid/r08-transfer-abort",
                               "https://example.invalid/r08-transfer-next"};
        check(queue.begin(urls), "begin local transfer queue");
        options.formatExpression = QLatin1StringView(YtDlpAdapter::OfflineBatchTransferMarker);
        for (int i = 0; i < 3; ++i)
        {
            const auto folder = QStringLiteral("link-%1").arg(i + 1);
            if (!QDir(dir.path()).mkdir(folder)) throw std::runtime_error("cannot create fixture output directory");
            options.url = queue.currentUrl();
            options.outputDirectory = dir.filePath(folder);
            const int before = finished + failed, beforeFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished + failed > before; })) throw std::runtime_error("local transfer did not settle");
            const bool linkFailed = failed != beforeFailed;
            check(finished + failed == before + 1 && linkFailed == (i == 1), "one terminal result per input link");
            check(linkFailed ? queue.settleFailure() : queue.settleSuccess(), "settle current link");
            const auto verify = [&](int index, int id) {
                QFile file(QDir(options.outputDirectory).filePath(QStringLiteral("项-%1.mp4").arg(index)));
                return file.open(QIODevice::ReadOnly) && file.readAll() == QByteArray("r08-transfer-") + QByteArray::number(id);
            };
            check(verify(1, i == 2 ? 303 : 301), "first file belongs to current link");
            check(i == 1 ? !QFile::exists(QDir(options.outputDirectory).filePath(QStringLiteral("项-2.mp4"))) :
                verify(2, i == 2 ? 304 : 302), "second file exists only for successful links");
            check(QDir(options.outputDirectory).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System).size() ==
                (i == 1 ? 1 : 2), "no extra fixture files");
        }
        check(queue.exhausted() && queue.succeeded() == 2 && queue.failed() == 1, "batch continues after partial failure");
#ifdef Q_OS_WIN
        const QDir root(QFileInfo(dir.path()).canonicalFilePath());
        if (!root.mkdir("final")) throw std::runtime_error("cannot create final fixture");
        app.setProperty("r08OfflinePublish", true);
        QStringList publishLogs;
        const auto publishLog = QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &engine,
            [&](const QString& text) { publishLogs.append(text); });
        const auto bytes = [](const QString& path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
        };
        const QDir final(root.filePath("final"));
        const auto first = QStringLiteral("项-1.mp4"), second = QStringLiteral("项-2.mp4");
        BatchDownloadQueue publishQueue;
        check(publishQueue.begin({urls.value(1), urls.value(2)}), "publish queue begins");
        for (int i = 0; i < 2; ++i)
        {
            const auto stage = QStringLiteral("publish-%1").arg(i);
            if (!root.mkdir(stage)) throw std::runtime_error("cannot create publish stage");
            options.url = publishQueue.currentUrl();
            options.outputDirectory = root.filePath(stage);
            publishLogs.clear();
            const int before = finished + failed, beforeFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished + failed != before; })) throw std::runtime_error("publish fixture did not settle");
            check(finished + failed == before + 1 && failed == beforeFailed + (i == 0), "partial publish does not mask link failure");
            check(i == 0 ? publishQueue.settleFailure() : publishQueue.settleSuccess(), "publish settles one link");
            check(bytes(final.filePath(first)) == "r08-transfer-301", "previous final bytes remain unchanged");
            check(publishLogs.join('\n').contains(i == 0 ? QStringLiteral("已保存 1，跳过同名 0，已确认但留在暂存 0") :
                QStringLiteral("已保存 1，跳过同名 1，已确认但留在暂存 1")), "publish counts are independent of link result");
            check(i == 0 ? !QFileInfo::exists(final.filePath(second)) :
                bytes(final.filePath(second)) == "r08-transfer-304" && bytes(QDir(options.outputDirectory).filePath(first)) == "r08-transfer-303",
                "next link keeps conflict in stage and publishes distinct result");
        }
        check(publishQueue.exhausted() && publishQueue.failed() == 1 && publishQueue.succeeded() == 1, "publish continues to next link");
        const QDir blocked(QDir(root.filePath("blocked-root")).absolutePath());
        if (!root.mkdir("blocked-root") || !blocked.mkdir("stage") || !blocked.mkdir("final") ||
            !QDir(blocked.filePath("final")).mkdir(first)) throw std::runtime_error("cannot create blocked fixture");
        touch(blocked.filePath("controlled-test.permission"));
        const auto sentinel = QDir(blocked.filePath("final")).filePath(first + "/keep.bin");
        touch(sentinel);
        app.setProperty("r08OfflineBatchTransferRoot", blocked.absolutePath());
        options.url = urls.first();
        options.outputDirectory = blocked.filePath("stage");
        const int beforeBlocked = finished + failed, beforeBlockedFailed = failed;
        engine.startDownload(options);
        const bool blockedDone = until([&] { return finished + failed != beforeBlocked; });
        check(blockedDone && failed == beforeBlockedFailed + 1 && failure.contains(QStringLiteral("位置 1 保存失败")) &&
            bytes(QDir(options.outputDirectory).filePath(first)) == "r08-transfer-301" &&
            bytes(QDir(options.outputDirectory).filePath(second)) == "r08-transfer-302" && QFileInfo::exists(sentinel) &&
            !QFileInfo::exists(QDir(blocked.filePath("final")).filePath(second)), "directory conflict fails without dropping staged files");
        app.setProperty("r08OfflineBatchTransferRoot", root.absolutePath());
        if (!root.mkdir("stopped")) throw std::runtime_error("cannot create stop stage");
        options.outputDirectory = root.filePath("stopped");
        qunsetenv("R08_FAST_FIXTURE");
        publishLogs.clear();
        engine.startDownload(options);
        const auto stagedFirst = QDir(options.outputDirectory).filePath(first);
        if (!until([&] { return publishLogs.join('\n').contains(QStringLiteral("位置 1：成品已确认，等待保存。")); }))
            throw std::runtime_error("stop fixture did not bind first source");
        engine.stopForDecision();
        check(until([&] { return engine.state() == DownloadState::AwaitingDecision; }), "publish attempt awaits cancellation");
        engine.confirmStoppedDownloadCancellation();
        check(engine.state() == DownloadState::Cancelled && bytes(stagedFirst) == "r08-transfer-301" &&
            publishLogs.join('\n').contains(QStringLiteral("已保存 0，跳过同名 0，已确认但留在暂存 1")),
            "stop does not publish a confirmed staged file");
        qputenv("R08_FAST_FIXTURE", "1");
        QObject::disconnect(publishLog);
        app.setProperty("r08OfflinePublish", {});
#endif
        app.setProperty("r08OfflineBatchTransferRoot", {});
        app.setProperty("r08OfflineDataDir", {});
        QTemporaryDir publicRoot(QDir::tempPath() + "/r08-public-batch-XXXXXX");
        if (!publicRoot.isValid() || !QDir(publicRoot.path()).mkdir("link-1"))
            throw std::runtime_error("cannot create public fixture output");
        options.formatExpression = QString::fromLatin1(YtDlpAdapter::PublicBatchTransferMarker) + QStringLiteral("720");
        options.url = QStringLiteral("https://playlist.example.test/fixture");
        options.outputDirectory = publicRoot.filePath("link-1");
        const int beforePublic = failed;
        engine.startDownload(options);
        check(failed == beforePublic + 1, "public batch marker rejected without explicit root");
        app.setProperty("r08PublicBatchRoot", QFileInfo(publicRoot.path()).canonicalFilePath());
        engine.startDownload(options);
        check(failed == beforePublic + 2, "public batch marker rejected without launcher permission");
        touch(publicRoot.filePath("public-batch-test.permission"));
        options.outputDirectory = dir.path();
        engine.startDownload(options);
        check(failed == beforePublic + 3, "public batch output outside staged root rejected");
        options.outputDirectory = publicRoot.filePath("link-1");
        options.cookieBrowser = QStringLiteral("firefox");
        engine.startDownload(options);
        check(failed == beforePublic + 4, "public batch browser login rejected");
        options.cookieBrowser.clear();
        const int beforeFinished = finished;
        confirmed.clear();
        engine.startDownload(options);
        check(until([&] { return finished > beforeFinished || failed > beforePublic + 4; }), "public batch reaches terminal state");
        check(finished == beforeFinished + 1 && failed == beforePublic + 4 && confirmed.size() == 2 &&
              confirmed.value(0).contains("301") && confirmed.value(1).contains("302"), "public batch uses own selection for each position");
        for (int index = 1; index <= 2; ++index)
        {
            QFile file(QDir(options.outputDirectory).filePath(QStringLiteral("Fixture %1 [video%1].mp4").arg(index)));
            check(file.open(QIODevice::ReadOnly) && file.readAll() == QByteArray("r08-transfer-") + QByteArray::number(300 + index),
                  "public batch output matches selection");
        }
        engine.startDownload(options);
        check(failed == beforePublic + 5, "public batch rejects reuse of populated output");
        BatchDownloadQueue cappedQueue;
        check(cappedQueue.begin({"https://playlist.example.test/over-limit", "https://playlist.example.test/fixture"}),
              "begin strict limit continuation queue");
        for (int i = 0; i < 2; ++i)
        {
            const auto folder = QStringLiteral("capped-%1").arg(i);
            if (!QDir(publicRoot.path()).mkdir(folder)) throw std::runtime_error("cannot create strict fixture directory");
            options.outputDirectory = publicRoot.filePath(folder);
            options.url = cappedQueue.currentUrl();
            confirmed.clear();
            const int terminal = finished + failed, priorFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished + failed > terminal; })) throw std::runtime_error("strict fixture did not settle");
            const bool linkFailed = failed != priorFailed;
            check(linkFailed == (i == 0), "over-height fallback fails only current input link");
            check(linkFailed ? cappedQueue.settleFailure() : cappedQueue.settleSuccess(), "settle strict input link");
            const QDir output(options.outputDirectory);
            check(confirmed.size() == (i == 0 ? 1 : 2) && QFileInfo::exists(output.filePath("Fixture 1 [video1].mp4")) &&
                QFileInfo::exists(output.filePath("Fixture 2 [video2].mp4")) == (i == 1), "strict output preserves completed files only");
            if (i == 0) check(failure.contains(QStringLiteral("位置 2 没有符合当前画质限制")), "strict cap failure explains rejected position");
        }
        check(cappedQueue.exhausted() && cappedQueue.failed() == 1 && cappedQueue.succeeded() == 1,
              "strict cap rejection preserves batch continuation");
#ifdef Q_OS_WIN
        const auto fixtureName = QStringLiteral("Fixture 1 [video1].mp4");
        const auto unicodeName = QStringLiteral("中文 ［作品］ 1 [video1].mp4");
        using YtDlpAdapter::matchesPlaylistPublishName;
        check(matchesPlaylistPublishName(unicodeName, "video1", "mp4") &&
              matchesPlaylistPublishName("title [old] [a_B-z].webm", "a_B-z", "webm"), "allow verified title and selected extension");
        for (const auto& bad : {QStringLiteral("../") + fixtureName, fixtureName + u':', fixtureName + u'.', fixtureName + u' ',
             fixtureName + ".part", QStringLiteral("title.mp4.part-Frag1 [video1].mp4"),
             QStringLiteral("CONIN$.piece [video1].mp4"), QStringLiteral("COM¹.piece [video1].mp4"),
             QStringLiteral(" [video1].mp4"), QString(250, u'a') + fixtureName, QString(QChar(0)) + fixtureName})
            check(!matchesPlaylistPublishName(bad, "video1", "mp4"), "reject nonportable or residual output name");
        check(!matchesPlaylistPublishName(fixtureName, "VIDEO1", "mp4") &&
              !matchesPlaylistPublishName(fixtureName, "video1", "webm") &&
              !matchesPlaylistPublishName("Title [video:1].mp4", "video:1", "mp4"), "do not guess ID sanitization or change the selected suffix");
        QTemporaryDir publishRoot(QDir::tempPath() + "/r08-home-publish-XXXXXX");
        const QDir trial(QFileInfo(publishRoot.path()).canonicalFilePath());
        if (!publishRoot.isValid() || !trial.mkdir("final")) throw std::runtime_error("cannot create strict publish destination");
        touch(trial.filePath("public-batch-test.permission"));
        app.setProperty("r08PublicBatchRoot", trial.absolutePath());
        app.setProperty("r08HomeTrialPublish", true);
        const QDir trialFinal(trial.filePath("final"));
        QStringList stagedLogs;
        const auto stagedConnection = QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &engine,
            [&](const QString& line) { stagedLogs.append(line); });
        const auto runStaged = [&](const QString& scenario, bool success) {
            if (!trial.mkdir(scenario)) throw std::runtime_error("cannot create strict publish stage");
            options.outputDirectory = trial.filePath(scenario);
            options.url = QStringLiteral("https://playlist.example.test/") + (scenario == "repeat" ? "fixture" : scenario);
            stagedLogs.clear();
            const int priorFinished = finished, priorFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished + failed != priorFinished + priorFailed; }))
                throw std::runtime_error("strict publish fixture did not settle");
            if (finished != priorFinished + int(success) || failed != priorFailed + int(!success) || stagedLogs.isEmpty())
                std::cout << scenario.toStdString() << ": " << failure.toStdString() << '\n' << stagedLogs.join('\n').toStdString() << '\n';
            check(finished == priorFinished + int(success) && failed == priorFailed + int(!success), "strict publish settles once");
            return QDir(options.outputDirectory);
        };
        runStaged("over-limit", false);
        check(bytes(trialFinal.filePath(fixtureName)) == "r08-transfer-301" &&
              stagedLogs.join('\n').contains(QStringLiteral("已保存 1，跳过同名 0")), "publish confirmed prefix before cap failure");
        const auto oldTime = QFileInfo(trialFinal.filePath(fixtureName)).lastModified();
        const auto repeatStage = runStaged("repeat", true);
        check(bytes(repeatStage.filePath(fixtureName)) == "r08-transfer-301" &&
              QFileInfo(trialFinal.filePath(fixtureName)).lastModified() == oldTime &&
              bytes(trialFinal.filePath("Fixture 2 [video2].mp4")) == "r08-transfer-302" &&
              stagedLogs.join('\n').contains(QStringLiteral("已保存 1，跳过同名 1，已确认但留在暂存 1")), "same-name preserves first output and later distinct file is published");
        runStaged("publish-unicode", true);
        check(bytes(trialFinal.filePath(unicodeName)) == "r08-transfer-301" &&
              bytes(trialFinal.filePath(QStringLiteral("中文 ［作品］ 2 [video2].mp4"))) == "r08-transfer-302",
              "Unicode output identity survives process and publish");
        const auto expectedFinal = trialFinal.entryList(QDir::Files);
        check(expectedFinal.size() == 4, "only the four expected files were published");
        for (const auto& scenario : {"publish-name", "publish-extension", "publish-frame", "publish-position"})
        {
            const auto rejected = runStaged(QString::fromLatin1(scenario), false);
            const auto reportedName = scenario == QByteArray("publish-name") ? QStringLiteral("Wrong video [foreign].mp4") :
                scenario == QByteArray("publish-extension") ? QStringLiteral("Fixture 1 [video1].webm") : fixtureName;
            check(bytes(rejected.filePath(reportedName)) == "r08-transfer-301" && trialFinal.entryList(QDir::Files) == expectedFinal &&
                  bytes(trialFinal.filePath(fixtureName)) == "r08-transfer-301" &&
                  !QFileInfo::exists(trialFinal.filePath("Wrong video [foreign].mp4")) &&
                  !QFileInfo::exists(trialFinal.filePath("Fixture 1 [video1].webm")) &&
                  stagedLogs.join('\n').contains(QStringLiteral("已保存 0，跳过同名 0")), "unmatched report stays in stage without touching final");
        }
        // Use a destination outside the batch root, already populated before admission.
        QTemporaryDir existingRoot(QDir::tempPath() + "/r08-existing-publish-XXXXXX");
        if (!existingRoot.isValid()) throw std::runtime_error("cannot create existing trial root");
        QDir parent(QFileInfo(existingRoot.path()).canonicalFilePath());
        if (!parent.mkdir("existing") || !parent.mkdir("batch")) throw std::runtime_error("cannot create existing trial layout");
        const QDir existing(parent.filePath("existing")), batch(parent.filePath("batch"));
        const auto seedExisting = [](const QString& path, const QByteArray& content) {
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(content) != content.size())
                throw std::runtime_error("cannot seed existing fixture");
        };
        const auto conflict = existing.filePath(fixtureName.toUpper());
        seedExisting(conflict, "old file");
        seedExisting(existing.filePath("r08-keep.txt"), "sentinel");
        seedExisting(existing.filePath("untouched.mp4.part"), "partial");
        const auto priorTime = QFileInfo(conflict).lastModified();
        touch(batch.filePath("public-batch-test.permission"));
        using Publish = YtDlpAdapter::OfflinePlaylistPublish;
        const Publish::ExistingDestinationLease lease = std::make_shared<Publish::ExistingDestination>(parent.absolutePath());
        check(lease->valid(), "existing destination lease pins original parent and target");
        {
            // Windows may allow a directory rename despite these share modes.
            // Either the rename is blocked, or an identically named replacement must be rejected.
            QTemporaryDir changeRoot(QDir::tempPath() + "/r08-destination-change-XXXXXX");
            QDir change(QFileInfo(changeRoot.path()).canonicalFilePath());
            if (!changeRoot.isValid() || !change.mkdir("existing") || !change.mkdir("batch") ||
                !QDir(change.filePath("batch")).mkdir("stage")) throw std::runtime_error("cannot create directory change fixture");
            const Publish::ExistingDestinationLease changeLease = std::make_shared<Publish::ExistingDestination>(change.absolutePath());
            const auto stagePath = change.filePath("batch/stage");
            const auto source = QDir(stagePath).filePath(fixtureName);
            seedExisting(source, "staged change fixture");
            Publish bound(change.filePath("batch"), stagePath, changeLease->targetPath(), changeLease);
            check(bound.valid() && bound.record(source, 1, "video1", "mp4"), "bind before directory rename attempt");
            const bool renamed = change.rename("existing", "moved");
            if (renamed && !change.mkdir("existing")) throw std::runtime_error("cannot install replacement directory");
            const auto result = bound.settle(renamed);
            check((renamed ? !changeLease->valid() && result.blockedPosition == 1 : changeLease->valid()) &&
                result.retained == 1 && result.published == 0 && bytes(source) == "staged change fixture" &&
                QDir(change.filePath("existing")).entryList(QDir::Files).isEmpty(),
                "renamed/replaced directory does not receive staged bytes");
        }
        app.setProperty("r08ExistingDestination", QVariant::fromValue(lease));
        app.setProperty("r08PublicBatchRoot", batch.absolutePath());
        const auto runExisting = [&](const QString& stage, bool success) {
            if (!batch.mkdir(stage)) throw std::runtime_error("cannot create existing trial stage");
            options.outputDirectory = batch.filePath(stage);
            options.url = QStringLiteral("https://playlist.example.test/fixture");
            stagedLogs.clear();
            const int beforeFinished = finished, beforeFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished + failed != beforeFinished + beforeFailed; }))
                throw std::runtime_error("existing destination fixture did not settle");
            check(finished == beforeFinished + int(success) && failed == beforeFailed + int(!success), "existing destination terminal state");
            return QDir(options.outputDirectory);
        };
        const auto existingStage = runExisting("first", true);
        check(bytes(conflict) == "old file" && QFileInfo(conflict).lastModified() == priorTime &&
              bytes(existingStage.filePath(fixtureName)) == "r08-transfer-301" &&
              bytes(existing.filePath("Fixture 2 [video2].mp4")) == "r08-transfer-302" &&
              stagedLogs.join('\n').contains(QStringLiteral("已保存 1，跳过同名 1，已确认但留在暂存 1")),
              "preexisting case-insensitive collision skips without replacing, while other output publishes");
        // Add an exact destination between recording a file and attempting the rename.
        if (!batch.mkdir("late")) throw std::runtime_error("cannot create late conflict stage");
        const auto lateName = QStringLiteral("Late [vid].mp4");
        const auto lateSource = QDir(batch.filePath("late")).filePath(lateName);
        seedExisting(lateSource, "staged");
        Publish late(batch.absolutePath(), batch.filePath("late"), existing.absolutePath(), lease);
        check(late.valid() && late.record(lateSource, 1, "vid", "mp4"), "bind source before external insertion");
        seedExisting(existing.filePath(lateName), "external insert");
        const auto lateResult = late.settle(true);
        check(lateResult.skipped == 1 && lateResult.retained == 1 && lateResult.published == 0 &&
              bytes(lateSource) == "staged" && bytes(existing.filePath(lateName)) == "external insert", "late conflict preserves both files");
        const auto beforeExisting = existing.entryList(QDir::Files);
        const auto repeatExisting = runExisting("next", true);
        check(existing.entryList(QDir::Files) == beforeExisting && bytes(repeatExisting.filePath(fixtureName)) == "r08-transfer-301" &&
              bytes(existing.filePath("r08-keep.txt")) == "sentinel" && bytes(existing.filePath("untouched.mp4.part")) == "partial",
              "next link never changes preexisting destination contents");
        app.setProperty("r08ExistingDestination", {});
        QObject::disconnect(stagedConnection);
        app.setProperty("r08HomeTrialPublish", {});
        app.setProperty("r08PublicBatchRoot", {});
        QTemporaryDir splitRoot(QDir::tempPath() + "/r08-optional-publish-XXXXXX");
        if (!splitRoot.isValid()) throw std::runtime_error("cannot create optional fixture root");
        const QDir split(QFileInfo(splitRoot.path()).canonicalFilePath());
        touch(split.filePath("public-batch-test.permission"));
        if (!split.mkdir("legacy")) throw std::runtime_error("cannot create legacy fixture directory");
        options.url = QStringLiteral("https://playlist.example.test/fixture");
        options.outputDirectory = split.filePath("legacy");
        // The desktop Ra2 instructions select unrestricted/automatic quality, not 720p.
        const auto regularSelector = QString::fromLatin1(YtDlpAdapter::PublicBatchTransferMarker) + u'0';
        options.formatExpression = QStringLiteral("bestvideo/best");
        confirmed.clear();
        const int normalSuccess = finished, normalFailure = failed;
        engine.startDownload(options);
        check(until([&] { return finished + failed != normalSuccess + normalFailure; }) &&
              finished == normalSuccess + 1 && failed == normalFailure && confirmed.isEmpty() &&
              bytes(split.filePath("legacy/Legacy [video1].mp4")) == "r08-legacy-transfer" &&
              split.entryList({"batch-*"}, QDir::Dirs | QDir::NoDotAndDotDot).isEmpty(), "unchecked path runs legacy selector without a trial directory");
        const auto missingCookie = split.filePath("reserved-cookie.dat");
        check(!YtDlpAdapter::hasTrialCredentialEvidence(missingCookie, {}, {}) &&
              YtDlpAdapter::hasTrialCredentialEvidence(missingCookie, {}, "leftover-temp"), "reserved filename differs from a pending credential cleanup");
        touch(missingCookie);
        check(YtDlpAdapter::hasTrialCredentialEvidence(missingCookie, {}, {}), "existing fictional credential blocks the trial without reading its contents");
        check(YtDlpAdapter::isLocalTrialTool(app.applicationDirPath(), QDir(app.applicationDirPath()).filePath("yt-dlp.exe")) &&
              !YtDlpAdapter::isLocalTrialTool(app.applicationDirPath(), split.filePath("other/yt-dlp.exe")), "only app-local fixture tool is eligible");
        check(YtDlpAdapter::createRegularHomePublishDirectory(split.absolutePath(), split.absolutePath()).isEmpty() &&
              YtDlpAdapter::createRegularHomePublishDirectory(split.filePath("legacy"), split.absolutePath()).isEmpty() &&
              YtDlpAdapter::createRegularHomePublishDirectory(split.absolutePath(), split.filePath("missing")).isEmpty(),
              "reject overlapping and unresolvable ordinary output before creating a trial");
        const auto trialPath = YtDlpAdapter::createRegularHomePublishDirectory(split.absolutePath(), split.filePath("legacy"));
        const QDir optionalBatch(trialPath);
        if (trialPath.isEmpty() || !optionalBatch.mkdir("stage"))
            throw std::runtime_error("cannot create optional publish layout");
        app.setProperty("r08HomeTrialPublish", true);
        app.setProperty("r08PublicBatchRoot", trialPath);
        options.outputDirectory = optionalBatch.filePath("stage");
        options.formatExpression = regularSelector;
        app.setProperty("r08RegularHomePublish", true);
        const int missingBindingFailed = failed;
        engine.startDownload(options);
        check(failed == missingBindingFailed + 1 && QDir(options.outputDirectory).isEmpty(), "regular trial requires authorized batch identity before writing");
        const Publish::ExistingDestinationLease finalLease = std::make_shared<Publish::ExistingDestination>(
            trialPath, Publish::ExistingDestination::Child::Final);
        app.setProperty("r08RegularPublishDestination", QVariant::fromValue(finalLease));
        const int optedSuccess = finished, optedFailure = failed;
        engine.startDownload(options);
        check(until([&] { return finished + failed != optedSuccess + optedFailure; }) &&
              finished == optedSuccess + 1 && failed == optedFailure && confirmed.size() == 2 &&
              confirmed.value(0).contains("900") && confirmed.value(1).contains("900") &&
              bytes(optionalBatch.filePath("final/Fixture 1 [video1].mp4")) == "r08-transfer-900" &&
              bytes(optionalBatch.filePath("final/Fixture 2 [video2].mp4")) == "r08-transfer-900" &&
              QDir(split.filePath("legacy")).entryList(QDir::Files) == QStringList{"Legacy [video1].mp4"},
              "opt-in publishes only to the separate trial destination");
        app.setProperty("r08RegularHomePublish", {});
        app.setProperty("r08RegularPublishDestination", {});
        options.formatExpression = QString::fromLatin1(YtDlpAdapter::PublicBatchTransferMarker) + QStringLiteral("720");
        app.setProperty("r08HomeTrialPublish", {});
        app.setProperty("r08PublicBatchRoot", QFileInfo(publicRoot.path()).canonicalFilePath());
#endif
        struct ScopeCase { const char* name; int limit; int count; };
        for (const auto& scope : {ScopeCase{"one", 1, 1}, ScopeCase{"short", 5, 2},
                                  ScopeCase{"all", 0, 3}, ScopeCase{"single", 2, 1}})
        {
            if (!QDir(publicRoot.path()).mkdir(QString::fromLatin1(scope.name))) throw std::runtime_error("cannot create scope fixture directory");
            options.outputDirectory = publicRoot.filePath(QString::fromLatin1(scope.name));
            options.url = QStringLiteral("https://playlist.example.test/") + QString::fromLatin1(scope.name);
            options.playlistLimit = scope.limit;
            confirmed.clear();
            const int priorFinished = finished, priorFailed = failed;
            engine.startDownload(options);
            if (!until([&] { return finished != priorFinished || failed != priorFailed; })) throw std::runtime_error("scope fixture did not settle");
            check(finished == priorFinished + 1 && failed == priorFailed && confirmed.size() == scope.count, scope.name);
            const QDir output(options.outputDirectory);
            check(output.entryList(QDir::Files | QDir::Hidden | QDir::System).size() == scope.count, "scope file count equals confirmed count");
            for (int index = 1; index <= scope.count; ++index)
            {
                QFile file(output.filePath(QStringLiteral("Fixture %1 [video%1].mp4").arg(index)));
                check(file.open(QIODevice::ReadOnly) && file.readAll() == QByteArray("r08-transfer-") + QByteArray::number(300 + index),
                    "scope file matches its own confirmed format");
            }
        }
        QTemporaryDir sharedRoot(QDir::tempPath() + "/r08-public-shared-XXXXXX");
        if (!sharedRoot.isValid()) throw std::runtime_error("cannot create shared fixture directory");
        touch(sharedRoot.filePath("public-batch-test.permission"));
        const auto seed = [&](const QString& name, const QByteArray& bytes) {
            QFile file(sharedRoot.filePath(name));
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) || file.write(bytes) != bytes.size())
                throw std::runtime_error("cannot seed shared fixture");
        };
        seed("Fixture 1 [video1].mp4", "old-contents");
        seed("unrelated.bin", "unrelated");
        seed("Other [unrelated].mp4.part", "unrelated-part");
        if (!QDir(sharedRoot.path()).mkdir("other-folder")) throw std::runtime_error("cannot create unrelated directory");
        seed("other-folder/keep.bin", "unrelated-child");
        app.setProperty("r08PublicBatchRoot", QFileInfo(sharedRoot.path()).canonicalFilePath());
        app.setProperty("r08PublicBatchShared", true);
        options.outputDirectory = QFileInfo(sharedRoot.path()).canonicalFilePath();
        options.playlistLimit = 2;
        const QString sharedUrl = QStringLiteral("https://playlist.example.test/fixture");
        BatchDownloadQueue sharedQueue;
        check(sharedQueue.begin({sharedUrl, sharedUrl}), "two links share the same destination");
        QStringList sharedLogs;
        const auto logConnection = QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &engine,
            [&](const QString& line) { sharedLogs.append(line); });
        for (int i = 0; i < 2; ++i)
        {
            options.url = sharedQueue.currentUrl();
            sharedLogs.clear();
            const int beforeSuccess = finished, beforeFailure = failed;
            engine.startDownload(options);
            if (!until([&] { return finished != beforeSuccess || failed != beforeFailure; })) throw std::runtime_error("shared fixture did not settle");
            check(finished == beforeSuccess + 1 && failed == beforeFailure, "shared link settles successfully once");
            check(sharedQueue.settleSuccess(), "shared link advances independently");
            check(sharedLogs.filter(QStringLiteral("已跳过同名文件")).size() == i + 1 &&
                sharedLogs.join('\n').contains(QStringLiteral("新下载 %1，跳过同名 %2").arg(1 - i).arg(i + 1)),
                "shared link logs new and skipped separately");
        }
        check(sharedQueue.exhausted() && sharedQueue.succeeded() == 2 && sharedQueue.failed() == 0, "shared batch counts links");
        for (const auto& expected : {qMakePair("Fixture 1 [video1].mp4", "old-contents"),
                                     qMakePair("Fixture 2 [video2].mp4", "r08-transfer-302"), qMakePair("unrelated.bin", "unrelated")})
        {
            QFile file(sharedRoot.filePath(QString::fromLatin1(expected.first)));
            check(file.open(QIODevice::ReadOnly) && file.readAll() == expected.second, "shared output bytes unchanged or newly written as expected");
        }
        seed("Old title [video2].mp4.part-Frag1", "preserve-fragment");
        BatchDownloadQueue residualQueue;
        check(residualQueue.begin({sharedUrl, QStringLiteral("https://playlist.example.test/single")}), "begin residue continuation queue");
        for (int i = 0; i < 2; ++i)
        {
            confirmed.clear();
            options.url = residualQueue.currentUrl();
            const int beforeSuccess = finished, beforeFailure = failed;
            engine.startDownload(options);
            if (!until([&] { return finished != beforeSuccess || failed != beforeFailure; })) throw std::runtime_error("residue fixture did not settle");
            if (i == 0)
            {
                check(failed == beforeFailure + 1 && finished == beforeSuccess && confirmed.size() == 1 &&
                    failure.contains(QStringLiteral("位置 2 存在无法核实来源的下载残留")), "matching fragment blocks before second selector answer");
                check(residualQueue.settleFailure(), "settle residue rejection once");
            }
            else
            {
                check(finished == beforeSuccess + 1 && failed == beforeFailure && confirmed.size() == 1, "unrelated residue does not block next link");
                check(residualQueue.settleSuccess(), "settle next link once");
            }
        }
        check(residualQueue.exhausted() && residualQueue.succeeded() == 1 && residualQueue.failed() == 1, "residue rejection continues batch");
        for (const auto& expected : {qMakePair("Old title [video2].mp4.part-Frag1", "preserve-fragment"),
                                     qMakePair("Other [unrelated].mp4.part", "unrelated-part"),
                                     qMakePair("other-folder/keep.bin", "unrelated-child")})
        {
            QFile file(sharedRoot.filePath(QString::fromLatin1(expected.first)));
            check(file.open(QIODevice::ReadOnly) && file.readAll() == expected.second, "residue or unrelated child preserved byte for byte");
        }
        // The scan distinguishes old files from same-looking directories and
        // refuses a redirect rather than treating its target as an old file.
        QTemporaryDir directoryProbe;
        if (!directoryProbe.isValid() || !QDir(directoryProbe.path()).mkdir("Title [same].mp4"))
            throw std::runtime_error("cannot create directory fixture");
        touch(directoryProbe.filePath("existing.mp4"));
        const auto directoryPath = QFileInfo(directoryProbe.path()).canonicalFilePath();
        QStringList directoryNames;
        check(YtDlpAdapter::scanPlaylistOutput(directoryPath, directoryPath, &directoryNames) &&
            directoryNames == QStringList{QStringLiteral("existing.mp4")}, "only existing files enter skip snapshot");
        check(!YtDlpAdapter::scanPlaylistOutput(directoryPath, options.outputDirectory), "changed output canonical path rejected");
#ifdef Q_OS_WIN
        const auto redirect = directoryProbe.filePath("redirect.lnk");
        check(QFile::link(directoryProbe.filePath("existing.mp4"), redirect) && QFileInfo(redirect).isSymLink() &&
            !YtDlpAdapter::scanPlaylistOutput(directoryPath, directoryPath), "direct Windows shortcut rejected by directory scan");
#endif
        // Stop a strict attempt before the helper completes. Refusing a resume
        // at the engine boundary keeps the isolated GUI restriction from being
        // the sole guard against relaunching interactive selection.
        const auto stopConnection = QObject::connect(&engine, &YtDlpDownloadEngine::downloadStarted, &engine,
            [&] { engine.stopForDecision(); });
        options.url = sharedUrl;
        engine.startDownload(options);
        check(until([&] { return engine.state() == DownloadState::AwaitingDecision; }), "strict attempt stops without settling the batch");
        QObject::disconnect(stopConnection);
        const int beforeResume = finished + failed;
        sharedLogs.clear();
        engine.resumeStoppedDownload();
        check(!engine.isRunning() && engine.state() == DownloadState::AwaitingDecision && finished + failed == beforeResume &&
            sharedLogs.join('\n').contains(QStringLiteral("不支持续传")), "strict resume is rejected without another attempt");
        engine.confirmStoppedDownloadCancellation();
        check(engine.state() == DownloadState::Cancelled && finished + failed == beforeResume, "strict stop can still cancel and preserve");
        QTemporaryDir trialParent;
        const auto trialParentPath = QFileInfo(trialParent.path()).canonicalFilePath();
        options.url = sharedUrl;
        QString previousTrial;
        for (int i = 0; i < 2; ++i)
        {
            const auto trial = YtDlpAdapter::createPublicBatchTrialDirectory(trialParentPath);
            if (trial.isEmpty()) throw std::runtime_error("cannot create trial batch directory");
            check(trial != previousTrial && QFileInfo(trial).canonicalPath() == trialParentPath &&
                YtDlpAdapter::isPublicBatchOutput(trial, trial, true), "each trial gets its own authorized directory");
            app.setProperty("r08PublicBatchRoot", trial);
            options.outputDirectory = trial;
            const int beforeSuccess = finished, beforeFailure = failed;
            engine.startDownload(options);
            check(until([&] { return finished != beforeSuccess || failed != beforeFailure; }) &&
                finished == beforeSuccess + 1 && failed == beforeFailure, "each new trial runs with no reused result");
            check(QFileInfo::exists(QDir(trial).filePath("Fixture 1 [video1].mp4")) &&
                (previousTrial.isEmpty() || QFileInfo::exists(QDir(previousTrial).filePath("Fixture 1 [video1].mp4"))),
                "previous trial and new trial both preserve outputs");
            previousTrial = trial;
        }
        QObject::disconnect(logConnection);
        app.setProperty("r08PublicBatchShared", {});
        app.setProperty("r08PublicBatchRoot", {});
        qunsetenv("R08_FAST_FIXTURE");
        app.setProperty("r08OfflineDataDir", {});
    }
#endif
    std::cout << "SingleDownloadProcess: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: " << error.what() << '\n';
    return 1;
}
