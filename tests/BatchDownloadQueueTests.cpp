#include "../src/application/BatchDownloadQueue.h"
#include "../src/application/BatchOutcomeSummary.h"
#include "../src/application/RecentBatchResult.h"
#include "../src/infrastructure/BatchHistoryStore.h"
#include "../src/infrastructure/ytdlp/LocalOutputObservation.h"
#include <QFile>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QProcess>
#include <iostream>
#include <type_traits>
#include <utility>

static_assert(std::is_same_v<decltype(std::declval<const BatchDownloadQueue&>().currentUrl()), QString>,
              "currentUrl returns a value, not a reference into the queue");

namespace
{
    int checks = 0;
    int failures = 0;

    void check(bool condition, const char* name)
    {
        ++checks;
        if (!condition)
        {
            ++failures;
            std::cout << "FAIL: " << name << '\n';
        }
    }

    bool state(const BatchDownloadQueue& queue, bool running, int index, int total,
               int succeeded, int failed, const QString& currentUrl, bool exhausted)
    {
        return queue.running() == running && queue.index() == index &&
               queue.total() == total && queue.succeeded() == succeeded &&
               queue.failed() == failed && queue.currentUrl() == currentUrl &&
               queue.exhausted() == exhausted;
    }
    void testHistoryStore()
    {
        using BatchHistory::Status;
        QTemporaryDir directory;
        check(directory.isValid(), "history fixture root is available");
        if (!directory.isValid()) return;
        const auto root = QFileInfo(directory.path()).canonicalFilePath();
        QFile file(QDir(root).filePath("batch-history.json"));
        const auto replaceFixture = [&](const QByteArray& data) {
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
            const bool written = file.write(data) == data.size();
            file.close();
            return written;
        };
        const auto empty = BatchHistory::read(root);
        check(empty.status == Status::Ok && empty.entries.isEmpty() && !file.exists(), "empty read creates no file");
        for (int i = 1; i <= BatchHistory::MaxRecords + 1; ++i)
            check(BatchHistory::append(root, {i, 1}).status == Status::Ok, "bounded entry appended");
        const auto retained = BatchHistory::read(root);
        check(retained.status == Status::Ok && retained.entries.size() == BatchHistory::MaxRecords &&
              retained.entries.front().succeeded == 2 && retained.entries.back().succeeded == BatchHistory::MaxRecords + 1,
              "new read retains newest entries in order");
        {
            QLockFile occupied(QDir(root).filePath("batch-history.lock"));
            check(occupied.tryLock(0) && BatchHistory::append(root, {1, 0}).status == Status::Busy,
                  "locked history cannot be replaced");
        }
        check(BatchHistory::read(root).entries.size() == retained.entries.size(), "content readable after lock rejection");
        using Outcome = BatchDownloadQueue::Outcome;
        const BatchHistory::Entry detailed{1, 1, {{Outcome::Succeeded, 2, false, 1, 0, 1},
            {Outcome::Failed, std::nullopt}}};
        check(BatchHistory::append(root, detailed).status == Status::Ok, "details append to legacy history");
        const auto migrated = BatchHistory::read(root);
        check(migrated.status == Status::Ok && migrated.entries.size() == BatchHistory::MaxRecords &&
            migrated.entries.front().rows.isEmpty() && migrated.entries.back().rows.size() == 2 &&
            migrated.entries.back().rows.front().notChecked == 1 && !migrated.entries.back().rows.back().reports,
            "legacy summaries and ordered detail rows reload together");
        check(BatchHistory::append(root, {2, 0, detailed.rows}).status == Status::Invalid,
            "details cannot disagree with batch counts");
        const auto deleted = BatchHistory::remove(root, 0, migrated.revision);
        check(deleted.status == Status::Ok && deleted.version == 3 &&
            deleted.entries.size() == BatchHistory::MaxRecords - 1 && deleted.entries.back().rows.isEmpty(),
            "deletion removes only the selected newest-first row");
        check(BatchHistory::remove(root, 1, migrated.revision).status == Status::Changed,
            "deletion refuses stale selection after another writer changes history");
        const auto restored = BatchHistory::read(root);
        check(BatchHistory::append(root, {1, 0}).status == Status::Ok && BatchHistory::read(root).version == 3 &&
            BatchHistory::read(root).revision != restored.revision, "later writes retain and advance the revision");
        for (const auto& data : {QByteArray("{broken"), QByteArray("{\"version\":6,\"batches\":[]}"),
             QByteArray("{\"version\":2,\"batches\":[{\"succeeded\":1,\"failed\":0,\"details\":[[1,2,1,0,0,false]]}]}"),
             QByteArray("{\"version\":1,\"batches\":[{\"succeeded\":1,\"failed\":0,\"url\":\"private\"}]}"),
             QByteArray(BatchHistory::MaxBytes + 1, 'x')})
        {
            check(replaceFixture(data), "invalid fixture prepared");
            const auto expected = data.contains("\"version\":6") ? Status::Unsupported : Status::Invalid;
            check(BatchHistory::append(root, {1, 0}).status == expected, "invalid or unknown version is rejected");
            check(file.open(QIODevice::ReadOnly) && file.readAll() == data, "original bytes remain unchanged");
            file.close();
        }
        check(BatchHistory::append({}, {1, 0}).status == Status::IoError, "unavailable directory fails closed");

        const auto regular = BatchHistory::regularDebugDirectory(root);
        check(!regular.isEmpty() && regular != root && !QFileInfo::exists(regular) &&
            BatchHistory::read(regular).status == Status::Ok && !QFileInfo::exists(regular),
            "regular storage is separate and reading does not create it");
        QProcess a, b;
        const auto executable = QCoreApplication::applicationFilePath();
        a.start(executable, {"--append-history", regular, "3"});
        b.start(executable, {"--append-history", regular, "5"});
        const auto finished = [](QProcess& p) {
            return p.waitForFinished(8000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
        };
        const bool firstOk = finished(a);
        const bool secondOk = finished(b);
        const auto shared = BatchHistory::read(regular);
        check(firstOk && secondOk && shared.status == Status::Ok && shared.entries.size() == 2 &&
            shared.entries[0].succeeded + shared.entries[1].succeeded == 8 &&
            BatchHistory::read(root).status == Status::Invalid, "two processes append without lost updates or migration");
    }

#ifdef Q_OS_WIN
    void testCrossBatchArchive()
    {
        using BatchHistory::Status;
        QTemporaryDir fixture;
        if (!fixture.isValid()) { check(false, "archive fixture root is available"); return; }
        const QDir root(QFileInfo(fixture.path()).canonicalFilePath());
        const auto history = root.filePath("history");
        if (!root.mkdir("a") || !root.mkdir("b")) { check(false, "archive output directories are available"); return; }
        const auto makeFile = [](const QString& path, const QByteArray& content, QIODevice::OpenMode mode) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly | mode) && file.write(content) == content.size() && file.flush();
        };
        const auto a = root.filePath("a"), b = root.filePath("b");
        const auto oldPath = QDir(a).filePath("old.mp4"), newPath = QDir(a).filePath("new.mp4");
        const auto otherPath = QDir(b).filePath("old.mp4");
        if (!makeFile(oldPath, "old", QIODevice::NewOnly) || !makeFile(newPath, "new", QIODevice::NewOnly) ||
            !makeFile(otherPath, "old", QIODevice::NewOnly)) { check(false, "archive fixture files are available"); return; }
        CrossBatchArchive::Batch first, second, other, differentId;
        first.record({"Fixture", "PrivateId"}, a, oldPath);
        second.record({"fixture", "PrivateId"}, a, newPath);
        other.record({"fixture", "PrivateId"}, b, otherPath);
        differentId.record({"fixture", "privateid"}, a, newPath);
        check(BatchHistory::append(history, {1, 0}, 0, true).version == 3, "v3 summary prepared");
        const auto saved = BatchHistory::appendWithPreview(history, {1, 0}, first);
        const auto reloaded = BatchHistory::read(history);
        check(saved.write.status == Status::Ok && saved.matches == 0 && reloaded.version == 4 &&
            reloaded.entries.size() == 2 && reloaded.entries.first().archive.isEmpty() &&
            reloaded.entries.last().archive.size() == 1, "legacy summary retained; first batch cannot match itself");
        if (reloaded.entries.size() != 2 || reloaded.entries.last().archive.size() != 1) return;
        QFile bytes(QDir(history).filePath("batch-history.json"));
        check(bytes.open(QIODevice::ReadOnly), "archive JSON is readable");
        const auto json = bytes.readAll();
        bytes.close();
        check(!json.contains(a.toUtf8()) && !json.contains("PrivateId") && json.contains("old.mp4"),
            "archive persists a basename but not the raw directory or raw media ID");
        const auto records = reloaded.entries.last().archive;
        check(second.countMatches(second.current(), records + records) == 1 &&
            other.countMatches(other.current(), records) == 0 && differentId.countMatches(differentId.current(), records) == 0,
            "same scope and exact id match once; other scope and id case do not");
        using Lookup = BatchHistory::ArchiveLookup;
        QString oldRequest = "stale";
        check(BatchHistory::lookupArchive(history, "  " + a + "/.  ", {"fixture", "PrivateId"}, &oldRequest) == Lookup::Match &&
            oldRequest.isEmpty() &&
            BatchHistory::lookupArchive(history, b, {"fixture", "PrivateId"}) == Lookup::ScopeNotRecorded &&
            BatchHistory::lookupArchive(history, a, {"fixture", "privateid"}) == Lookup::MediaNotRecorded &&
            BatchHistory::lookupArchive({}, a, {"fixture", "PrivateId"}) == Lookup::HistoryUnavailable,
            "pre-download lookup normalizes directory and distinguishes unavailable evidence");
        check(makeFile(oldPath, "edited", QIODevice::Truncate) &&
            second.countMatches(second.current(), records) == 0 &&
            BatchHistory::lookupArchive(history, a, {"fixture", "PrivateId"}) == Lookup::FileUnverified,
            "changed file invalidates both settlement and pre-download evidence");
        check(QFile::rename(oldPath, QDir(a).filePath("renamed.mp4")) &&
            second.countMatches(second.current(), records) == 0, "missing original path does not match");
        check(makeFile(oldPath, "old", QIODevice::NewOnly) &&
            second.countMatches(second.current(), records) == 0, "replacement with original size does not match");
        const auto removed = BatchHistory::remove(history, 0, reloaded.revision);
        check(removed.status == Status::Ok && removed.entries.size() == 1 && removed.entries.first().archive.isEmpty() &&
            QFileInfo::exists(oldPath), "deleting history forgets its evidence without removing media");
        auto invalid = records.first();
        invalid.name = "../old.mp4";
        BatchHistory::Entry invalidEntry{1, 0};
        check(!BatchHistory::decodeArchive(QJsonArray{QJsonArray{invalid.scope, invalid.media, invalid.name, invalid.stamp}},
            invalidEntry), "persisted output paths cannot traverse directories");
    }
#endif
}

int main(int argc, char** argv)
{
    const QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 4 && args.at(1) == "--append-history")
    {
        const auto count = args.at(3).toInt();
        return BatchHistory::append(args.at(2), {count, 0}, 1500).status == BatchHistory::Status::Ok ? 0 : 1;
    }

    testHistoryStore();
#ifdef Q_OS_WIN
    testCrossBatchArchive();
#endif
    BatchDownloadQueue queue;
    check(state(queue, false, -1, 0, 0, 0, {}, false), "initial state is inactive and empty");
    check(!queue.settleSuccess() && !queue.settleFailure(), "inactive settlement rejected");
    check(!queue.begin({}), "empty initial batch rejected");
    check(state(queue, false, -1, 0, 0, 0, {}, false), "initial rejection changes nothing");
    queue.end();
    check(state(queue, false, -1, 0, 0, 0, {}, false), "end on initial queue is harmless");

    const QString first = QStringLiteral("https://example.invalid/first");
    const QString second = QStringLiteral("https://example.invalid/second");
    const QString third = QStringLiteral("https://example.invalid/third");
    check(queue.begin({QStringLiteral(" \t") + first + QStringLiteral("\r\n"), second, third}),
          "nonempty batch accepted");
    check(state(queue, true, 0, 3, 0, 0, first, false), "begin starts at zero and trims current URL");
    auto returnedUrl = queue.currentUrl();
    returnedUrl[0] = QChar('X');
    check(queue.currentUrl() == first, "mutating returned QString does not change current URL");
    check(!queue.begin({QStringLiteral("replacement")}) && !queue.begin({}), "running begin rejected");
    check(state(queue, true, 0, 3, 0, 0, first, false), "running rejection preserves original queue");
    check(queue.settleSuccess(), "first success accepted");
    check(state(queue, true, 1, 3, 1, 0, second, false), "success advances exactly one item");
    check(!queue.begin({third, first}), "partially settled reentry rejected");
    check(state(queue, true, 1, 3, 1, 0, second, false), "reentry preserves partial statistics and position");
    check(queue.settleFailure(), "second failure accepted");
    check(state(queue, true, 2, 3, 1, 1, third, false), "failure advances exactly one item");
    check(queue.settleSuccess(), "last success accepted");
    check(state(queue, true, 3, 3, 2, 1, {}, true), "exhaustion keeps running until explicit end");
    check(!queue.settleSuccess() && !queue.settleFailure(), "exhausted settlements rejected");
    check(!queue.begin({first}) && !queue.begin({}), "exhausted running queue still rejects begin");
    check(state(queue, true, 3, 3, 2, 1, {}, true), "exhausted rejections change nothing");
    queue.end();
    check(state(queue, false, -1, 0, 2, 1, {}, false), "end clears queue but preserves completed statistics");
    queue.end();
    check(!queue.settleSuccess() && !queue.settleFailure() && !queue.begin({}),
          "inactive settlements and empty restart rejected");
    check(state(queue, false, -1, 0, 2, 1, {}, false), "repeated end and rejections preserve statistics");

    check(queue.begin({first, second, third}), "new batch accepted after end");
    check(state(queue, true, 0, 3, 0, 0, first, false), "new begin resets both counters");
    check(queue.settleFailure() && queue.settleSuccess(), "partial batch has mixed results");
    queue.end();
    check(state(queue, false, -1, 0, 1, 1, {}, false), "cancel end discards unfinished items and preserves statistics");
    check(!queue.settleFailure() && !queue.settleSuccess(), "cancelled remainder cannot settle");

    check(queue.begin({first, first, first}), "duplicate URLs accepted without deduplication");
    for (int i = 0; i < 3; ++i)
    {
        check(state(queue, true, i, 3, i, 0, first, false), "duplicate URL retains its own queue position");
        check(queue.settleSuccess(), "each duplicate URL settles separately");
    }
    check(state(queue, true, 3, 3, 3, 0, {}, true), "all duplicate positions counted");
    queue.end();

    check(queue.begin({QString{}, QStringLiteral(" \t\r\n "), first, QStringLiteral("  ")}),
          "empty and whitespace-only items retained");
    check(state(queue, true, 0, 4, 0, 0, {}, false), "empty first item is current, not exhausted");
    check(queue.settleFailure(), "empty item can be settled");
    check(state(queue, true, 1, 4, 0, 1, {}, false), "whitespace-only item retains original position");
    check(queue.settleFailure(), "whitespace-only item can be settled");
    check(state(queue, true, 2, 4, 0, 2, first, false), "nonblank item remains after blank positions");
    check(queue.settleSuccess(), "nonblank item settles normally");
    check(state(queue, true, 3, 4, 1, 2, {}, false), "trailing blank item is not prematurely exhausted");
    check(queue.settleFailure(), "trailing blank item settles");
    check(state(queue, true, 4, 4, 1, 3, {}, true), "blank items count toward total and results");
    queue.end();

    QStringList callerUrls{QStringLiteral("  ") + first + QStringLiteral("  "), second};
    check(queue.begin(callerUrls), "caller-owned input accepted");
    callerUrls[0][2] = QChar('X');
    callerUrls[1] = third;
    callerUrls.append(QStringLiteral("extra"));
    check(state(queue, true, 0, 2, 0, 0, first, false), "caller string and list mutations cannot change snapshot");
    callerUrls.clear();
    check(queue.settleSuccess(), "snapshot remains usable after caller clears input");
    check(state(queue, true, 1, 2, 1, 0, second, false), "later input entry also captured by value");
    queue.end();

    // Repeatedly alternate full exhaustion with cancellation and success with failure.
    for (int round = 0; round < 2000; ++round)
    {
        const QStringList urls{first, QStringLiteral(" \t "), first, second, third, QString{}};
        check(queue.begin(urls), "stress round begins");
        check(state(queue, true, 0, 6, 0, 0, first, false), "stress round resets prior results");
        const int count = round % 2 == 0 ? 6 : 3;
        int succeeded = 0;
        int failed = 0;
        for (int i = 0; i < count; ++i)
        {
            check(state(queue, true, i, 6, succeeded, failed, urls.at(i).trimmed(), false),
                  "stress current position and statistics match model");
            if ((round + i) % 2 == 0)
            {
                check(queue.settleSuccess(), "stress success accepted");
                ++succeeded;
            }
            else
            {
                check(queue.settleFailure(), "stress failure accepted");
                ++failed;
            }
        }
        check(state(queue, true, count, 6, succeeded, failed,
                    count == 6 ? QString{} : urls.at(count).trimmed(), count == 6),
              "stress completed or cancelled position matches model");
        if (count == 6)
            check(!queue.settleSuccess() && !queue.settleFailure(), "stress exhausted settlements rejected");
        queue.end();
        check(state(queue, false, -1, 0, succeeded, failed, {}, false), "stress end retains only statistics");
        check(!queue.begin({}), "stress empty restart rejected");
        check(state(queue, false, -1, 0, succeeded, failed, {}, false), "stress rejection preserves prior results");
    }

    using Outcome = BatchDownloadQueue::Outcome;
    check(!queue.item(-1) && !queue.item(0), "inactive snapshots unavailable");
    check(queue.begin({first, first, QStringLiteral("  ")}), "snapshot batch begins");
    check(!queue.item(-1) && !queue.item(3), "snapshot bounds checked");
    auto saved = queue.item(0).value();
    check(saved.url == first && saved.outcome == Outcome::Unsettled, "current item initially unsettled");
    check(queue.item(1)->outcome == Outcome::Unsettled && queue.item(2)->url.isEmpty(),
        "duplicate and blank positions exposed separately");
    saved.url.clear();
    check(queue.item(0)->url == first, "snapshot mutation cannot change queue");
    check(queue.settleSuccess(), "snapshot success accepted");
    check(queue.item(0)->outcome == Outcome::Succeeded &&
        queue.item(1)->outcome == Outcome::Unsettled, "success belongs only to first duplicate");
    check(saved.outcome == Outcome::Unsettled, "old snapshot does not mutate on settlement");
    check(!queue.begin({third}) && queue.item(0)->outcome == Outcome::Succeeded,
        "rejected begin preserves outcomes");
    check(queue.settleFailure(), "snapshot failure accepted");
    check(queue.item(1)->outcome == Outcome::Failed &&
        queue.item(2)->outcome == Outcome::Unsettled, "failure belongs only to second duplicate");
    const auto retained = queue.item(1).value();
    check(queue.settleSuccess() && queue.exhausted(), "snapshot batch exhausted");
    check(queue.item(2)->outcome == Outcome::Succeeded && !queue.settleFailure(),
        "exhausted results remain readable until end");
    queue.end();
    check(!queue.item(0) && retained.outcome == Outcome::Failed && retained.url == first,
        "end clears live results without invalidating value snapshots");
    check(queue.begin({third}) && queue.item(0)->outcome == Outcome::Unsettled,
        "new batch cannot inherit old result");
    queue.end();
    check(!queue.item(0), "cancel clears unsettled snapshots without inventing result");

    check(queue.begin({first, second, first}), "summary batch begins");
    queue.settleFailure();
    queue.settleSuccess();
    queue.settleFailure();
    const auto summary = batchOutcomeSummary(queue);
    check(summary.contains(QStringLiteral("成功：2")) && summary.contains(QStringLiteral("失败：1、3")),
        "summary maps results to one-based input positions");
    check(!summary.contains(first) && !summary.contains(second), "summary contains no raw URLs");
    queue.end();
    QStringList many;
    for (int i = 0; i < 50; ++i) many.append(first);
    queue.begin(many);
    for (int i = 0; i < 50; ++i) queue.settleSuccess();
    const auto bounded = batchOutcomeSummary(queue);
    check(bounded.contains(QStringLiteral("另 30 项未列出")) &&
        !bounded.contains(QStringLiteral("、21")), "summary lists at most twenty per outcome");
    check(bounded.contains(QStringLiteral("失败：无")), "zero failures shown explicitly");
    queue.end();

    check(queue.begin({first, first, second, third}), "path-evidence batch begins");
    const QString reported = QStringLiteral("C:/test-only/path.mp4");
    using Reports = BatchDownloadQueue::PathReports;
    const auto secondPath = QStringLiteral("C:/test-only/second.mp4");
    const Reports success{{reported, secondPath}, false};
    check(queue.settleSuccess(success) && queue.settleSuccess(Reports{}) &&
          queue.settleFailure(Reports{{reported}, true}) && queue.settleSuccess(), "each outcome settles its own input position");
    check(queue.item(0)->pathReports->paths == success.paths &&
          queue.item(1)->pathReports->paths.isEmpty() &&
          queue.item(2)->outcome == Outcome::Failed && queue.item(2)->pathReports->truncated &&
          !queue.item(3)->pathReports,
          "duplicate links keep separate path evidence; missing differs from not collected");
    auto pathSnapshot = queue.item(0).value();
    pathSnapshot.pathReports->paths.clear();
    check(queue.item(0)->pathReports->paths == success.paths && !queue.settleSuccess(success),
          "captured path is a value and exhausted settlement cannot write another result");
    const auto paths = batchReportedPathSummary(queue);
    check(paths.contains(QStringLiteral("有报告 1 个，无报告 1 个")) &&
          paths.contains(QStringLiteral("成功链接记录路径 2 条")) &&
          paths.contains(QStringLiteral("失败链接中有 1 个报告过最终路径，记录 1 条")) && paths.contains(QStringLiteral("未完整记录")) &&
          !paths.contains(reported) && !paths.contains(first),
          "display counts evidence without exposing paths or URLs");
    RecentBatchResult recent;
    check(recent.capture(queue) && recent.sequence() == 1 && recent.rows().size() == 4,
          "completed batch is retained in input order");
    check(recent.rows().at(0).notChecked == 2 && recent.rows().at(1).reports == 0 &&
          recent.rows().at(2).outcome == Outcome::Failed && recent.rows().at(2).truncated &&
          !recent.rows().at(3).reports, "snapshot keeps counts and evidence state without raw paths");
    queue.end();
    check(queue.begin({first, second}) && queue.settleSuccess() && !recent.capture(queue),
          "unfinished batch cannot replace recent result");
    queue.end();
    check(queue.beginSingle(first) && queue.settleSuccess() && !recent.capture(queue) &&
          recent.sequence() == 1 && recent.rows().size() == 4, "single result cannot replace recent batch");
    queue.end();
    using LocalStatus = LocalOutputObservation::Status;
    check(queue.begin({third}) && queue.settleSuccess(Reports{{reported, secondPath}, false,
          {LocalStatus::Present, LocalStatus::NotFound}}) && recent.capture(queue),
          "later completed batch replaces the previous result");
    queue.end();
    check(recent.sequence() == 2 && recent.rows().size() == 1 && recent.rows().front().present == 1 &&
          recent.rows().front().notFound == 1 && recent.rows().front().notChecked == 0,
          "replacement survives queue release");
    queue.begin({first, first, second, third});
    queue.settleSuccess(success); queue.settleSuccess(Reports{});
    queue.settleFailure(Reports{{reported}, true}); queue.settleSuccess();

    queue.end();
    check(batchReportedPathSummary(queue).isEmpty() && queue.begin({first}) &&
          !queue.item(0)->pathReports, "new batch cannot inherit path evidence");
    queue.end();

#ifdef Q_OS_WIN
    {
        using Local = LocalOutputObservation::Status;
        QTemporaryDir temporary;
        check(temporary.isValid(), "temporary observation root created");
        if (temporary.isValid())
        {
            const QDir sandbox(temporary.path());
            check(sandbox.mkdir("output") && sandbox.mkdir("output-other"), "test roots created");
            const auto root = QFileInfo(sandbox.filePath("output")).canonicalFilePath();
            const QDir dir(root);
            if (root.isEmpty()) return 1;
            check(dir.mkdir("folder.mp4"), "directory named like media created");
            const auto existing = dir.filePath("existing & kept.mp4");
            QFile file(existing);
            check(file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write("unchanged") == 9, "pre-existing file seeded");
            file.close();
            const auto observations = LocalOutputObservation::inspect(root, {QDir::toNativeSeparators(existing),
                dir.filePath("missing.mp4"), dir.filePath("folder.mp4"), sandbox.filePath("output-other/file.mp4"),
                dir.filePath("../outside.mp4"), "relative.mp4", dir.filePath("NUL.mp4"), dir.filePath("existing & kept.mp4:stream")});
            check(observations == QList<Local>{Local::Present, Local::NotFound, Local::NotChecked, Local::NotChecked,
                Local::NotChecked, Local::NotChecked, Local::NotChecked, Local::NotChecked}, "only direct ordinary local files are inspected");
            check(LocalOutputObservation::inspect("//invalid.invalid/share", {existing}) == QList<Local>{Local::NotChecked},
                  "network root is rejected before inspection");
            check(file.open(QIODevice::ReadOnly) && file.readAll() == "unchanged", "observation does not modify existing content");
        }
    }
#endif


    check(batchCancellationSummary(queue).isEmpty(), "inactive queue has no cancellation summary");
    check(queue.begin({first, first, second, third}), "cancellation summary batch begins");
    const auto early = batchCancellationSummary(queue);
    check(early.contains(QStringLiteral("成功 0 个，失败 0 个")) &&
          early.contains(QStringLiteral("当前取消 1 个，未启动 3 个")), "first cancellation accounts for every position");
    check(early.contains(QStringLiteral("当前取消：1\n未启动：2～4")), "pending range is one-based");
    check(early.contains(QStringLiteral("成功：无\n失败：无")), "unsettled positions are not failed");
    check(!early.contains(first) && !early.contains(second), "cancellation summary contains no raw URLs");
    check(queue.index() == 0 && queue.item(0)->outcome == Outcome::Unsettled,
          "summary does not settle or advance current item");
    queue.settleSuccess();
    queue.settleFailure();
    const auto mixed = batchCancellationSummary(queue);
    check(mixed.contains(QStringLiteral("成功：1\n失败：2\n当前取消：3\n未启动：4")),
          "mixed results and duplicate positions remain separate");
    check(mixed.contains(QStringLiteral("当前取消 1 个，未启动 1 个")), "one pending item counted");
    queue.settleSuccess();
    const auto last = batchCancellationSummary(queue);
    check(last.contains(QStringLiteral("当前取消：4\n未启动：无")) &&
          last.contains(QStringLiteral("未启动 0 个")), "last cancellation has no pending positions");
    check(last.contains(QStringLiteral("取消不表示已删除下载文件")), "summary does not promise file deletion");
    queue.settleSuccess();
    check(batchCancellationSummary(queue).isEmpty(), "exhausted queue is not a current cancellation");
    queue.end();
    check(mixed.contains(QStringLiteral("当前取消：3")) && batchCancellationSummary(queue).isEmpty(),
          "captured text survives end without exposing stale live results");
    queue.begin(many);
    for (int i = 0; i < 25; ++i) queue.settleSuccess();
    for (int i = 0; i < 23; ++i) queue.settleFailure();
    const auto largeCancel = batchCancellationSummary(queue);
    check(largeCancel.contains(QStringLiteral("另 5 项未列出")) &&
          largeCancel.contains(QStringLiteral("另 3 项未列出")), "both settled outcome lists are bounded");
    check(largeCancel.contains(QStringLiteral("当前取消：49\n未启动：50")), "bounded output retains exact pending position");
    check(!largeCancel.contains(first), "large cancellation summary hides URLs");
    queue.end();
    queue.begin({third});
    check(batchCancellationSummary(queue).contains(QStringLiteral("成功：无\n失败：无\n当前取消：1\n未启动：无")),
          "new one-item batch cannot inherit cancelled batch results");
    queue.end();

    check(!queue.batchMode(), "inactive model has no batch presentation");
    check(queue.beginSingle(first), "single entry begins");
    check(queue.running() && !queue.batchMode() && queue.total() == 1 && queue.index() == 0 &&
          queue.currentUrl() == first, "single mode captures exactly one current item");
    check(!queue.begin({second}) && !queue.beginSingle(second) && !queue.batchMode(),
          "single active mode cannot be replaced by either entry");
    check(queue.settleSuccess() && queue.exhausted() && !queue.batchMode() && queue.succeeded() == 1,
          "single success settles without converting to batch");
    check(!queue.settleFailure(), "single exhaustion rejects duplicate settlement");
    queue.end();
    check(!queue.running() && !queue.batchMode() && !queue.item(0), "single end releases current item");
    check(queue.begin({first}) && queue.batchMode(), "one-link batch remains explicit batch mode");
    check(!queue.beginSingle(second) && queue.batchMode(), "batch cannot be overwritten by single");
    queue.end();
    check(queue.beginSingle(second) && !queue.batchMode() && queue.succeeded() == 0,
          "batch to single resets counters and presentation");
    check(queue.settleFailure() && queue.failed() == 1, "single preparation or engine failure settles");
    queue.end();
    check(queue.beginSingle(first), "single after failure accepted");
    queue.end();
    check(queue.succeeded() == 0 && queue.failed() == 0 && !queue.running(),
          "single cancellation ends without inventing failed outcome");
    check(queue.begin({first, second}) && queue.batchMode() && queue.total() == 2,
          "single cancellation allows next batch");
    queue.end();

    using namespace DownloadRequests;
    CommonOptions common;
    common.outputDirectory = QStringLiteral("fictional-output");
    const auto exact = DownloadRequest::create(first, common,
        ExactSelection{first, QStringLiteral("137"), QStringLiteral("140"),
            VideoAudioSelector::StreamEvidence::VideoOnly}).value();
    const auto automatic = DownloadRequest::create(second, common,
        AutomaticSelection{QStringLiteral("bestvideo+bestaudio/best")}).value();
    check(!queue.bindCurrentRequest(exact) && !queue.currentRequest(), "inactive request binding rejected");
    queue.beginSingle(first);
    check(!queue.bindCurrentRequest(automatic) && !queue.currentRequest(), "mismatched URL rejected without binding");
    check(queue.bindCurrentRequest(exact), "single exact request bound");
    const auto captured = queue.currentRequest().value();
    check(captured.url() == first && std::get<ExactSelection>(captured.selection()).formatId == "137" &&
          std::get<ExactSelection>(captured.selection()).audioFormatId == "140", "exact IDs stay attached to current item");
    check(!queue.bindCurrentRequest(exact) && !queue.bindCurrentRequest(automatic), "bound request cannot be replaced");
    auto modifiedOptions = captured.options();
    modifiedOptions.outputDirectory = QStringLiteral("changed");
    check(queue.currentRequest()->options().outputDirectory == common.outputDirectory,
          "returned configuration mutation cannot affect stored snapshot");
    check(queue.currentRequest()->url() == first && queue.index() == 0 &&
          queue.item(0)->outcome == BatchDownloadQueue::Outcome::Unsettled,
          "queries during stop decision preserve request and unsettled position");
    queue.settleSuccess();
    check(!queue.currentRequest() && !queue.bindCurrentRequest(exact), "single terminal settlement clears request");
    check(captured.url() == first, "captured value survives settlement");
    queue.end();
    queue.begin({first, second});
    check(!queue.currentRequest() && queue.bindCurrentRequest(exact), "batch binds first item independently");
    queue.settleFailure();
    check(!queue.currentRequest() && !queue.bindCurrentRequest(exact), "failure advance clears old request and rejects old URL");
    check(queue.bindCurrentRequest(automatic) &&
          std::get<AutomaticSelection>(queue.currentRequest()->selection()).expression == "bestvideo+bestaudio/best",
          "next item retains automatic selection semantics");
    queue.end();
    check(!queue.currentRequest(), "cancel end clears bound request");
    queue.begin({first, first});
    check(queue.bindCurrentRequest(exact), "duplicate first position binds");
    queue.settleSuccess();
    check(!queue.currentRequest() && queue.bindCurrentRequest(exact), "duplicate next position needs independent binding");
    queue.end();
    queue.beginSingle(first);
    check(!queue.currentRequest() && queue.bindCurrentRequest(exact), "new operation has no stale bound request");
    queue.end();

    std::cout << "BatchDownloadQueue: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
