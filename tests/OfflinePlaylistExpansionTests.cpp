#include "../src/presentation/OfflinePlaylistExpansionWindow.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    using namespace OfflinePlaylistExpansion;
    int failures = 0;
    const auto check = [&](bool ok, const char* what) { if (!ok) { ++failures; std::cerr << "FAIL: " << what << '\n'; } };
    if (app.arguments().size() != 2 || !QFileInfo(app.arguments().at(1)).isFile()) return 1;
    const auto fixture = app.arguments().at(1);
    const auto waitFor = [](const std::function<bool()>& ready) {
        QEventLoop loop;
        QTimer poll;
        QElapsedTimer deadline;
        deadline.start();
        QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
            if (ready() || deadline.elapsed() >= 10000) loop.quit();
        });
        poll.start(10);
        loop.exec();
        return ready();
    };
    const Request a{"https://example.invalid/playlist-a", QStringLiteral("列表 A")};
    const QByteArray valid = R"({"parent_url":"https://example.invalid/playlist-a","entries":[{"playlist_index":3,"extractor_key":"Fixture","id":"video-x","title":"X"}]})";
    check(parseParent(a, valid).has_value(), "valid document parses");
    check(!parseParent(a, valid.chopped(1)) && !parseParent(a, valid + "{}") &&
        !parseParent(a, valid + QByteArray(maxOutputBytes, ' ')), "truncated, trailing and oversized output rejected");
    for (const auto* position : {"0", "3.5", "\"3\"", "2147483648"})
        check(!parseParent(a, QByteArray(valid).replace("\"playlist_index\":3", QByteArray("\"playlist_index\":") + position)), "invalid position rejected");
    check(!parseParent(a, QByteArray(valid).replace("video-x", "NA")), "unknown identity rejected");
    check(!parseParent(a, QByteArray(valid).replace("]}", R"(,{"playlist_index":3,"extractor_key":"Fixture","id":"video-y","title":"Y"}]})")), "invalid later row discards entire document");

    std::optional<ExpansionResult> completed;
    ExpansionProcess process(fixture);
    process.start([&](ExpansionResult result) { completed = std::move(result); });
    if (!waitFor([&] { return completed.has_value(); })) { check(false, "helper ends within deadline"); return 1; }
    check(completed->rejected.size() == 2 && completed->rejected[0].label == QStringLiteral("列表 C") &&
        completed->rejected[0].reason == Failure::Exit && completed->rejected[1].label == QStringLiteral("列表 D") &&
        completed->rejected[1].reason == Failure::Output, "complete failing document and wrong-parent document rejected independently");
    auto parents = completed->parents;
    if (parents.size() != 2 || parents[0].entries.size() != 3 || parents[1].entries.size() != 2) return 1;
    const auto original = parents;
    Selection selection(parents);
    check(selection.valid() && selection.rows().size() == 5, "two parents expand into five occurrences");
    QList<bool> checks{false, true, true, true, false};
    const auto saved = selection.snapshot(checks);
    checks[1] = false;
    parents[0].entries[1].sourcePosition = 99;
    check(saved.size() == 3 && saved[0].parentUrl.endsWith("playlist-a") && saved[0].entry.sourcePosition == 3 &&
        saved[1].entry.sourcePosition == 5 && saved[2].parentUrl.endsWith("playlist-b") && saved[2].entry.sourcePosition == 1 &&
        saved[1].entry.video == saved[2].entry.video, "duplicate IDs stay distinct and snapshot owns original attribution");
    check(selection.snapshot({true}).isEmpty() && selection.snapshot(QList<bool>(5, false)).isEmpty(), "misaligned and empty masks produce no snapshot");
    auto invalid = original;
    invalid[1].entries[1].sourcePosition = 1;
    const Selection rejected(invalid);
    check(!rejected.valid() && rejected.rows().isEmpty(), "duplicate source position fails atomically");
    invalid = original;
    invalid[1].sourceUrl = invalid[0].sourceUrl;
    check(!Selection(invalid).valid(), "ambiguous parent fixture fails closed");

    QTemporaryDir emptyDir;
    if (!emptyDir.isValid()) return 1;
    std::optional<ExpansionResult> missing;
    ExpansionProcess missingProcess(emptyDir.filePath("missing.exe"));
    missingProcess.start([&](ExpansionResult result) { missing = std::move(result); });
    check(waitFor([&] { return missing.has_value(); }) && missing->parents.isEmpty() && missing->rejected.size() == 4 &&
        missing->rejected.last().reason == Failure::Start, "missing helper yields no selectable data or stuck attempts");

    OfflinePlaylistExpansionWindow window(fixture);
    auto* expand = window.findChild<QPushButton*>("expandPlaylistFixture");
    auto* confirm = window.findChild<QPushButton*>("confirmPlaylistSnapshot");
    auto* rows = window.findChild<QTableWidget*>("playlistFixtureRows");
    auto* snapshot = window.findChild<QTableWidget*>("playlistConfirmedRows");
    auto* status = window.findChild<QLabel*>("playlistExpansionStatus");
    if (!expand || !confirm || !rows || !snapshot || !status) return 1;
    check(rows->rowCount() == 0 && !confirm->isEnabled(), "confirmation unavailable before expansion");
    expand->click();
    check(rows->rowCount() == 0 && !confirm->isEnabled() && !expand->isEnabled(), "no partial rows while expansion runs");
    if (!waitFor([&] { return status->text().startsWith(QStringLiteral("展开结束")); }) || rows->rowCount() != 5)
    { check(false, "window receives exactly five admitted rows"); return 1; }
    check(!expand->isEnabled() && confirm->isEnabled() && snapshot->rowCount() == 0, "only successful expansion makes selection available");
    check(status->text().contains(QStringLiteral("列表 C：进程退出失败（未纳入）")) &&
        status->text().contains(QStringLiteral("列表 D：输出校验失败（未纳入）")), "both rejection reasons visible");
    const QStringList positions{"1", "3", "5", "1", "4"};
    const QStringList ids{"video-x", "video-a", "video-x", "video-x", "video-b"};
    for (int i = 0; i < 5; ++i)
        check(rows->item(i, 0)->checkState() == Qt::Checked &&
            rows->item(i, 1)->text() == (i < 3 ? QStringLiteral("列表 A") : QStringLiteral("列表 B")) &&
            rows->item(i, 2)->text() == positions[i] && rows->item(i, 4)->text() == ids[i], "source order, position and ID preserved");
    check(rows->item(0, 3)->text() == QStringLiteral("重复视频 X"), "UTF-8 title reaches the table");
    for (int i = 0; i < 5; ++i) rows->item(i, 0)->setCheckState(Qt::Unchecked);
    rows->selectRow(4);
    check(!confirm->isEnabled(), "highlight is not a checked row");
    for (int i : {3, 2, 1}) rows->item(i, 0)->setCheckState(Qt::Checked);
    const auto dismiss = [&](bool accept) {
        QTimer::singleShot(0, &window, [&, accept] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) { check(false, "preview is modal"); return; }
            (accept ? dialog->accept() : dialog->reject());
        });
        confirm->click();
    };
    dismiss(false);
    check(snapshot->rowCount() == 0 && rows->item(2, 0)->checkState() == Qt::Checked, "cancel leaves checks but does not confirm");
    dismiss(true);
    check(snapshot->rowCount() == 3 && snapshot->item(0, 1)->text() == "3" && snapshot->item(1, 1)->text() == "5" &&
        snapshot->item(2, 0)->text() == QStringLiteral("列表 B") && snapshot->item(2, 1)->text() == "1", "confirmed rows follow source order");
    rows->item(1, 0)->setCheckState(Qt::Unchecked);
    dismiss(false);
    check(snapshot->rowCount() == 3 && snapshot->item(0, 1)->text() == "3", "later edits and rejected preview keep prior snapshot");
    dismiss(true);
    check(snapshot->rowCount() == 2 && snapshot->item(0, 1)->text() == "5", "new confirmation replaces old snapshot");
    return failures ? 1 : 0;
}
