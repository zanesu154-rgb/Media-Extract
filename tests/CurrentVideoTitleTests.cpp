#include "../src/infrastructure/ytdlp/CurrentVideoTitle.h"
#include "../core/YtDlpDownloadEngine.h"
#include <QCoreApplication>
#include "../src/infrastructure/ytdlp/SelectedStreamSummary.h"
#include <iostream>

struct CurrentVideoTitleTestAccess
{
    static void line(YtDlpDownloadEngine& e, const QString& text) { e.processOutputLine(text); }
    static void running(YtDlpDownloadEngine& e, bool stopped = false)
    { e.m_running = true; e.m_decisionStopRequested = stopped; }
    static void reset(YtDlpDownloadEngine& e) { e.resetProgress(); }
    static QString title(const YtDlpDownloadEngine& e) { return e.m_progress.currentTitle; }
    static int playlistIndex(const YtDlpDownloadEngine& e) { return e.m_progress.currentPlaylistIndex; }
    static QString attribution(const YtDlpDownloadEngine& e) { return e.m_progress.offlinePlaylistAttribution; }
    static void beginAttempt(YtDlpDownloadEngine& e) { e.m_offlinePlaylistAttribution.beginAttempt(QUuid::createUuid()); }
    static void setVideoOnly(YtDlpDownloadEngine& e) { e.m_options.mode = DownloadMode::VideoOnly; }
    static QString effectiveFormatId(const YtDlpDownloadEngine& e) { return e.m_options.formatId; }
    static void enablePlaylist(YtDlpDownloadEngine& e) { e.m_options.allowPlaylist = true; }
    static QStringList args(const YtDlpDownloadEngine& e) { return e.buildArguments(e.m_options); }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL check " << checks << '\n'; } };
    using namespace YtDlpAdapter;
    check(videoTitlePrintTemplate() == "before_dl:MD_VIDEO_TITLE:%(title)j");
    check(videoTitlePrintTemplate(false, true) == videoTitlePrintTemplate());
    check(videoTitlePrintTemplate(true, true).contains("playlist_index,extractor_key,id"));
    const auto record = [](const QString& body) { return parseCurrentVideoRecord("MD_VIDEO_TITLE:" + body, true); };
    const auto shared = record(R"({"title":"same","playlist_index":1,"extractor_key":"Fixture","id":"shared"})");
    check(shared && shared->videoKey == PlaylistVideoKey{"Fixture", "shared"});
    for (const QString& bad : {QString{}, QString(R"(,"id":12)"), QString(R"(,"id":"NA")"),
                               QString(R"(,"id":"https://example.invalid/?token=fictional")")})
    {
        const auto missing = record(R"({"title":"same","playlist_index":2,"extractor_key":"Fixture")" + bad + "}");
        check(missing && missing->playlistIndex == 2 && !missing->videoKey);
    }
    PlaylistAttribution attribution;
    const auto firstParent = QUuid::createUuid();
    const auto secondParent = QUuid::createUuid();
    const std::optional<PlaylistVideoKey> video = PlaylistVideoKey{"Fixture", "shared"};
    check(!attribution.observe(1, video));
    attribution.beginAttempt(firstParent);
    const auto one = attribution.observe(1, video);
    const auto two = attribution.observe(2, video);
    check(one && one->occurrence == PlaylistOccurrenceKey{firstParent, 1} && one->relation == PlaylistVideoRelation::Identified);
    check(two && two->occurrence == PlaylistOccurrenceKey{firstParent, 2} && two->relation == PlaylistVideoRelation::SameAsPrevious);
    attribution.beginAttempt(secondParent);
    const auto next = attribution.observe(1, video);
    check(next && next->occurrence == PlaylistOccurrenceKey{secondParent, 1} && next->relation == PlaylistVideoRelation::Identified);
    const auto unknown = attribution.observe(2, std::nullopt);
    check(unknown && unknown->relation == PlaylistVideoRelation::Unknown && unknown->occurrence.observation == 2);
    check(attribution.observe(2, video)->relation == PlaylistVideoRelation::Identified);
    check(attribution.observe(2, PlaylistVideoKey{"Other", "shared"})->relation == PlaylistVideoRelation::Identified);
    check(!attribution.observe(0, video));
    check(attribution.observe(2, PlaylistVideoKey{"Other", "shared"})->relation == PlaylistVideoRelation::Identified);
    check(parseVideoTitleRecord("MD_VIDEO_TITLE:\"中文 | \\\"标题\\\"\\n下一行\"") == QStringLiteral("中文 | \"标题\" 下一行"));
    for (const auto& bad : {QString("ordinary title"), QString("MD_VIDEO_TITLE:NA"),
         QString("MD_VIDEO_TITLE:null"), QString("MD_VIDEO_TITLE:{}"), QString("MD_VIDEO_TITLE:1"),
         QString("MD_VIDEO_TITLE:\"a\",\"b\""), QString("MD_VIDEO_TITLE:\"broken")})
        check(!parseVideoTitleRecord(bad));
    const auto hiddenUrl = parseVideoTitleRecord("MD_VIDEO_TITLE:\"https://user:pass@example.invalid/?token=fictional\"").value_or(QString{});
    check(!hiddenUrl.isEmpty() && !hiddenUrl.contains("fictional") && !hiddenUrl.contains("user:pass"));
    check(!parseVideoTitleRecord("MD_VIDEO_TITLE:\"token=fictional\"")->contains("fictional"));
    check(parseVideoTitleRecord("MD_VIDEO_TITLE:\"<b>标题</b>\"") == "<b>标题</b>");
    check(parseVideoTitleRecord("MD_VIDEO_TITLE:\"a\\u202Eb\\t c\"") == "a b c");
    check(parseVideoTitleRecord("MD_VIDEO_TITLE:\"" + QString(3000, 'a') + "\"")->size() == 2048);
    check(!parseVideoTitleRecord("MD_VIDEO_TITLE:\"" + QString(33000, 'a') + "\""));
    check(currentVideoText({}, 2, 3) == QStringLiteral("本批次输入链接 2/3 · 正在获取视频信息…"));
    check(currentVideoText("标题", 0, 0) == QStringLiteral("本次下载 · 标题"));

    // Offline injection only: no process start, output-directory preparation or credentials.
    YtDlpDownloadEngine engine;
    int progress = 0, logs = 0;
    QObject::connect(&engine, &YtDlpDownloadEngine::progressChanged, [&](const DownloadProgress&) { ++progress; });
    QObject::connect(&engine, &YtDlpDownloadEngine::diagnosticMessage, [&](const QString&) { ++logs; });
    QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, [&](const QString&) { ++logs; });
    const auto args = CurrentVideoTitleTestAccess::args(engine);
    check(args.contains(videoTitlePrintTemplate()) && args.contains("--no-simulate"));
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"ignored\"");
    check(progress == 0);
    CurrentVideoTitleTestAccess::running(engine);
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"first\"");
    check(progress == 1 && CurrentVideoTitleTestAccess::title(engine) == "first");
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"second\"");
    check(CurrentVideoTitleTestAccess::title(engine) == "second");
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:invalid");
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty());
    const QString item = R"(MD_VIDEO_TITLE:{"title":"same","playlist_index":1})";
    CurrentVideoTitleTestAccess::line(engine, item);
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty() && CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    CurrentVideoTitleTestAccess::enablePlaylist(engine);
    const auto playlistTemplate = videoTitlePrintTemplate(true);
    check(playlistTemplate == "before_dl:MD_VIDEO_TITLE:%(.{title,playlist_index})j");
    check(CurrentVideoTitleTestAccess::args(engine).contains(playlistTemplate));
    CurrentVideoTitleTestAccess::line(engine, item);
    check(CurrentVideoTitleTestAccess::title(engine) == "same" && CurrentVideoTitleTestAccess::playlistIndex(engine) == 1);
    CurrentVideoTitleTestAccess::line(engine, QString(item).replace(":1}", ":3}"));
    check(CurrentVideoTitleTestAccess::title(engine) == "same" && CurrentVideoTitleTestAccess::playlistIndex(engine) == 3);
    check(currentVideoText("same", 2, 3, 3) == QStringLiteral("本批次输入链接 2/3 · 列表位置 3 · same"));
    for (const QString bad : {QString("\"2\""), QString("true"), QString("null"), QString("-1"),
                              QString("1.5"), QString("2147483648"), QString("0")})
    {
        CurrentVideoTitleTestAccess::line(engine, item);
        CurrentVideoTitleTestAccess::line(engine, QString(item).replace(":1}", ":" + bad + "}"));
        check(CurrentVideoTitleTestAccess::title(engine) == "same" && CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    }
    CurrentVideoTitleTestAccess::running(engine, true);
    CurrentVideoTitleTestAccess::line(engine, item);
    check(CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    CurrentVideoTitleTestAccess::running(engine);
    CurrentVideoTitleTestAccess::line(engine, item);
    CurrentVideoTitleTestAccess::line(engine, R"(MD_VIDEO_TITLE:{"title":"standalone"})");
    check(CurrentVideoTitleTestAccess::title(engine) == "standalone" && CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    CurrentVideoTitleTestAccess::line(engine, item);
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:invalid");
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty() && CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    CurrentVideoTitleTestAccess::line(engine, item);
    CurrentVideoTitleTestAccess::reset(engine);
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty() && CurrentVideoTitleTestAccess::playlistIndex(engine) == 0);
    check(logs == 0);
#ifndef NDEBUG
    const QString sharedFrame = R"(MD_VIDEO_TITLE:{"title":"same","playlist_index":1,"extractor_key":"Fixture","id":"shared"})";
    CurrentVideoTitleTestAccess::line(engine, sharedFrame);
    check(CurrentVideoTitleTestAccess::attribution(engine).isEmpty());
    app.setProperty("r08OfflineDataDir", QStringLiteral("synthetic-test"));
    check(CurrentVideoTitleTestAccess::args(engine).contains(videoTitlePrintTemplate(true, true)));
    CurrentVideoTitleTestAccess::beginAttempt(engine);
    CurrentVideoTitleTestAccess::line(engine, sharedFrame);
    const QString emptySelection = QStringLiteral("\n样例选流：无可用候选（未选择格式）");
    check(CurrentVideoTitleTestAccess::attribution(engine) == offlineAttributionText(1, PlaylistVideoRelation::Identified) + emptySelection);
    CurrentVideoTitleTestAccess::line(engine, QString(sharedFrame).replace("index\":1", "index\":2"));
    check(CurrentVideoTitleTestAccess::attribution(engine) == offlineAttributionText(2, PlaylistVideoRelation::SameAsPrevious) + emptySelection);
    CurrentVideoTitleTestAccess::reset(engine);
    check(CurrentVideoTitleTestAccess::attribution(engine).isEmpty());
    CurrentVideoTitleTestAccess::beginAttempt(engine);
    CurrentVideoTitleTestAccess::line(engine, sharedFrame);
    check(CurrentVideoTitleTestAccess::attribution(engine) == offlineAttributionText(1, PlaylistVideoRelation::Identified) + emptySelection);
    CurrentVideoTitleTestAccess::line(engine, R"(MD_VIDEO_TITLE:{"title":"same","playlist_index":2})");
    check(CurrentVideoTitleTestAccess::attribution(engine) == offlineAttributionText(2, PlaylistVideoRelation::Unknown) + emptySelection);
    CurrentVideoTitleTestAccess::setVideoOnly(engine);
    const QString firstCandidates = R"(MD_VIDEO_TITLE:{"title":"same","playlist_index":1,"extractor_key":"Fixture","id":"shared","fixture_formats":[{"format_id":"301","ext":"mp4","height":1080,"vcodec":"avc1","acodec":"none"}]})";
    CurrentVideoTitleTestAccess::line(engine, firstCandidates);
    check(CurrentVideoTitleTestAccess::attribution(engine).endsWith(QStringLiteral("样例选流：301")));
    CurrentVideoTitleTestAccess::line(engine, QString(firstCandidates).replace("301", "302").replace("index\":1", "index\":2"));
    check(CurrentVideoTitleTestAccess::attribution(engine).endsWith(QStringLiteral("样例选流：302")));
    for (const QString& candidateField : {QString{}, QStringLiteral(",\"fixture_formats\":[]"),
             QStringLiteral(",\"fixture_formats\":[false]"), QStringLiteral(",\"fixture_formats\":[{\"format_id\":\"best\"}]"),
             QStringLiteral(",\"fixture_formats\":[{\"format_id\":\"x\",\"acodec\":\"aac\",\"vcodec\":\"none\"}]")})
    {
        CurrentVideoTitleTestAccess::line(engine, firstCandidates);
        CurrentVideoTitleTestAccess::line(engine, QStringLiteral("MD_VIDEO_TITLE:{\"title\":\"same\",\"playlist_index\":2") + candidateField + u'}');
        check(CurrentVideoTitleTestAccess::attribution(engine).endsWith(emptySelection));
    }
    check(CurrentVideoTitleTestAccess::effectiveFormatId(engine).isEmpty());
    CurrentVideoTitleTestAccess::line(engine, R"(MD_VIDEO_TITLE:{"title":"standalone"})");
    check(CurrentVideoTitleTestAccess::attribution(engine).isEmpty() && logs == 0);
    app.setProperty("r08OfflineDataDir", {});
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:invalid");
#endif
    CurrentVideoTitleTestAccess::running(engine, true);
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"late\"");
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty());
    CurrentVideoTitleTestAccess::running(engine);
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"new\"");
    CurrentVideoTitleTestAccess::reset(engine);
    check(CurrentVideoTitleTestAccess::title(engine).isEmpty());
    QStringList fields{"1", "100", "200", "NA", "50", "2", "avc1", "none", "30120",
        "3840", "2160", "29.97", "12000.5", "NA", "12000.5"};
    const auto summary = selectedStreamSummary(fields);
    check(summary.contains("30120") && summary.contains("3840.000×2160.000"));
    check(summary.contains("vbr=12000.500 kb/s") && summary.contains(QStringLiteral("abr=未知")));
    check(summary.contains(QStringLiteral("非最终文件实测")));
    fields[8] = "https://example.invalid/?token=fictional";
    fields[12] = "token=fictional";
    check(!selectedStreamSummary(fields).contains("fictional"));
    for (const auto& invalid : {QString("nan"), QString("inf"), QString("-1"), QString("0"), QString("1e20")})
    {
        fields[12] = invalid;
        check(selectedStreamSummary(fields).contains(QStringLiteral("vbr=未知")));
    }
    check(selectedStreamSummary({"short"}).isEmpty());
    const auto templateArg = args.at(args.indexOf("--progress-template") + 1);
    check(templateArg.contains("%(info.vbr)s") && templateArg.contains("%(info.tbr)s"));
    CurrentVideoTitleTestAccess::running(engine);
    QStringList diagnostics;
    QObject::connect(&engine, &YtDlpDownloadEngine::diagnosticMessage,
        [&](const QString& text) { diagnostics.append(text); });
    const QString progressRecord = "MD_PROGRESS:1|100|200|NA|50|2|avc1|none|30120|3840|2160|29.97|12000.5|NA|12000.5";
    CurrentVideoTitleTestAccess::line(engine, progressRecord);
    CurrentVideoTitleTestAccess::line(engine, progressRecord);
    int summaries = 0;
    for (const auto& text : diagnostics) if (text.startsWith(QStringLiteral("实际选流数值"))) ++summaries;
    check(summaries == 1);
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, progressRecord + "");
    CurrentVideoTitleTestAccess::line(engine, QString(progressRecord).replace("12000.5", "13000.5"));
    check(diagnostics.size() == 1 && diagnostics.first().contains("13000.500"));
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"next video\"");
    CurrentVideoTitleTestAccess::line(engine, progressRecord);
    check(diagnostics.size() == 1 && diagnostics.first().contains("12000.500"));
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, "MD_PROGRESS:1|100|200|NA|50|2|avc1|none|30280");
    CurrentVideoTitleTestAccess::line(engine, "MD_PROGRESS:1|100|200|NA|50|2|none|mp4a|30280|NA|NA|NA|NA|192|192");
    check(diagnostics.size() == 2 && diagnostics.last().contains("abr=192.000"));
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"bounded\"");
    for (int i = 1; i <= 25; ++i)
        CurrentVideoTitleTestAccess::line(engine, QString(progressRecord).replace("12000.5", QString::number(i)));
    summaries = 0;
    int limits = 0;
    for (const auto& text : diagnostics)
    {
        if (text.startsWith(QStringLiteral("实际选流数值"))) ++summaries;
        if (text.contains(QStringLiteral("已达20组"))) ++limits;
    }
    check(summaries == 20 && limits == 1);
    QStringList codecFields{"1", "100", "200", "NA", "50", "2", "avc1.640028", "none", "30112",
        "1920", "1080", "29.97", "2515.995", "NA", "2515.995", "112"};
    check(selectedStreamSummary(codecFields).contains("vcodec=avc1/acodec="));
    check(selectedStreamSummary(codecFields).contains("quality=112.000"));
    codecFields[6] = "none"; codecFields[7] = "mp4a.40.2";
    check(selectedStreamSummary(codecFields).contains(QStringLiteral("宽×高=不适用×不适用；FPS=不适用")));
    check(selectedStreamSummary(codecFields).contains(QStringLiteral("vbr=不适用")));
    check(selectedStreamSummary(codecFields).contains(QStringLiteral("vcodec=无/acodec=mp4a")));
    codecFields[6] = "https://example.invalid/?token=fictional";
    codecFields[7] = "secret=fictional"; codecFields[15] = "token=fictional";
    check(!selectedStreamSummary(codecFields).contains("fictional"));
    check(selectedStreamSummary(codecFields).contains(QStringLiteral("quality=未知")));
    codecFields[15] = "0";
    check(selectedStreamSummary(codecFields).contains("quality=0.000"));
    codecFields.removeLast();
    check(selectedStreamSummary(codecFields).contains(QStringLiteral("quality=未知")));
    check(templateArg.contains("%(info.quality)s"));
    // Fictional site labels only; never start a tool or read saved credentials.
    QStringList tierFields{"1", "100", "200", "NA", "50", "2", "avc1", "none", "30112",
        "1920", "1080", "29.97", "2515.995", "NA", "2515.995", "112",
        "\"BiliBili\"", "\"1080P 高码率\"", "null"};
    const QStringList labels{QStringLiteral("360P 流畅"), QStringLiteral("480P 清晰"), QStringLiteral("720P 高清"),
        QStringLiteral("720P60 高帧率"), QStringLiteral("1080P 高清"), QStringLiteral("1080P+ 高码率"),
        QStringLiteral("1080P 高码率"), QStringLiteral("1080P60 高帧率"), QStringLiteral("4K 超清"),
        QStringLiteral("4K 超高清"), QStringLiteral("HDR 真彩"), QStringLiteral("杜比视界"), QStringLiteral("8K 超高清")};
    for (const auto& label : labels)
    {
        tierFields[17] = '"' + label + '"'; tierFields[18] = "null";
        check(selectedSiteTier(tierFields) == label);
        tierFields[18] = tierFields[17]; tierFields[17] = "null";
        check(selectedSiteTier(tierFields) == label);
        tierFields[17] = tierFields[18];
        check(selectedSiteTier(tierFields) == label);
    }
    tierFields[17] = "\"1080P 高码率\""; tierFields[18] = "\"4K 超清\"";
    check(selectedSiteTier(tierFields) == QStringLiteral("未知（字段冲突）"));
    tierFields[18] = "null";
    for (const auto& extractor : {QString("\"Youtube\""), QString("\"bilibili\""), QString("\"BiliBili \""), QString("null")})
    {
        tierFields[16] = extractor;
        check(selectedSiteTier(tierFields) == QStringLiteral("未知"));
    }
    tierFields[16] = "\"BiliBili\"";
    const QStringList badLabels{"NA", "null", "[]", "{}", "123", "true", "\"broken", "\"1080P 高码率\",\"extra\"",
        "\" 1080P 高码率\"", "\"1080P 高码率 \"", "\"prefix 1080P 高码率\"", "\"1080p 高码率\"",
        "\"1080P 高码率\\n\"", "\"1080P 高码率\\\"\"", "\"https://example.invalid/?token=FICTIONAL_TIER_SECRET\"",
        "\"token=FICTIONAL_TIER_SECRET\"", "\"1080P 高码率|token=FICTIONAL_TIER_SECRET\"", '"' + QString(300, 'x') + '"'};
    for (const auto& bad : badLabels)
    {
        tierFields[17] = bad;
        check(selectedSiteTier(tierFields) == QStringLiteral("未知"));
        check(!selectedStreamSummary(tierFields).contains("FICTIONAL_TIER_SECRET"));
    }
    tierFields[17] = "\"1080P 高码率\"";
    for (int size = 15; size <= 20; ++size)
    {
        auto partial = tierFields;
        while (partial.size() > size) partial.removeLast();
        while (partial.size() < size) partial.append("extra");
        check(selectedSiteTier(partial) == (size == 19 ? QStringLiteral("1080P 高码率") : QStringLiteral("未知")));
    }
    tierFields[6] = "none";
    check(selectedSiteTier(tierFields) == QStringLiteral("不适用"));
    tierFields[6] = "avc1";
    check(selectedStreamSummary(tierFields).contains(QStringLiteral("站点档位标签=1080P 高码率")));
    check(templateArg.endsWith("%(info.extractor_key)j|%(info.format)j|%(info.format_note)j"));
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, "MD_VIDEO_TITLE:\"tier change\"");
    const auto tierRecord = "MD_PROGRESS:" + tierFields.join('|');
    CurrentVideoTitleTestAccess::line(engine, tierRecord);
    CurrentVideoTitleTestAccess::line(engine, tierRecord);
    const auto tierSummaries = [&]() {
        QStringList result;
        for (const auto& text : diagnostics)
            if (text.startsWith(QStringLiteral("实际选流数值"))) result.append(text);
        return result;
    };
    check(tierSummaries().size() == 1 && tierSummaries().first().contains(QStringLiteral("站点档位标签=1080P 高码率")));
    CurrentVideoTitleTestAccess::line(engine, QString(tierRecord).replace("1080P 高码率", "1080P 高清"));
    check(tierSummaries().size() == 2 && tierSummaries().last().contains(QStringLiteral("站点档位标签=1080P 高清")));
    diagnostics.clear();
    CurrentVideoTitleTestAccess::line(engine, QString(tierRecord).replace("1080P 高码率", "1080P 高码率|token=FICTIONAL_TIER_SECRET"));
    check(diagnostics.size() == 1 && diagnostics.first().contains(QStringLiteral("站点档位标签=未知"))
        && !diagnostics.first().contains("FICTIONAL_TIER_SECRET"));
    std::cout << "CurrentVideoTitle: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
