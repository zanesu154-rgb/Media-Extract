#pragma once

#include "OfflinePlaylistExpansionProcess.h"
#include <QRegularExpression>

// Debug trial accepts only explicit YouTube playlists and Bilibili space collections.
namespace PublicPlaylistExpansion
{
    inline constexpr int maxPosition = 5;
    inline constexpr qsizetype outputLimit = 256 * 1024;

    inline QString playlistId(const QString& url)
    {
        static const QRegularExpression pattern(QStringLiteral(
            R"(\Ahttps://(?:www\.)?youtube\.com/playlist\?list=([A-Za-z0-9_-]{2,128})\z)"));
        const auto match = pattern.match(url);
        return match.hasMatch() ? match.captured(1) : QString{};
    }

    inline QString canonicalUrl(const QString& input)
    {
        const auto id = playlistId(input.trimmed());
        return id.isEmpty() ? QString{} : QStringLiteral("https://www.youtube.com/playlist?list=") + id;
    }

    inline QString collectionId(const QString& url)
    {
        static const QRegularExpression pattern(QStringLiteral(
            R"(\Ahttps://space\.bilibili\.com/([1-9][0-9]{0,18})/lists/([1-9][0-9]{0,18})\?type=season\z)"));
        const auto match = pattern.match(url);
        return match.hasMatch() ? match.captured(1) + u'_' + match.captured(2) : QString{};
    }

    inline OfflinePlaylistExpansion::ParsedOutput parse(const OfflinePlaylistExpansion::Request& request,
        const QByteArray& output, const QList<QJsonObject>* positionFrames = nullptr)
    {
        using OfflinePlaylistExpansion::OutputIssue;
        const auto reject = [](OutputIssue issue) { return OfflinePlaylistExpansion::ParsedOutput{std::nullopt, issue}; };
        const auto collection = collectionId(request.url);
        const bool bili = !collection.isEmpty();
        const auto id = bili ? collection : playlistId(request.url);
        if (id.isEmpty()) return reject(OutputIssue::Request);
        if (output.size() > outputLimit) return reject(OutputIssue::Size);
        const auto document = QJsonDocument::fromJson(output);
        if (!document.isObject()) return reject(OutputIssue::Json);
        const auto object = document.object();
        if (object.value("_type").toString() != "playlist") return reject(OutputIssue::RootKind);
        if (object.value("extractor_key").toString() != QLatin1StringView(bili ? "BilibiliCollectionList" : "YoutubeTab"))
            return reject(OutputIssue::RootExtractor);
        if (object.value("id").toString() != id) return reject(OutputIssue::ParentId);
        const auto reportedUrl = object.value("webpage_url").toString();
        const auto reportedId = bili ? collectionId(reportedUrl) : playlistId(reportedUrl);
        if (reportedId != id) return reject(OutputIssue::ParentUrl);
        const auto entries = object.value("entries").toArray();
        if (entries.isEmpty() || entries.size() > maxPosition) return reject(OutputIssue::Entries);

        OfflinePlaylistExpansion::Parent parent{request.url, request.label, {}};
        int previous = 0;
        qsizetype frameIndex = 0;
        for (const auto& value : entries)
        {
            if (value.isNull()) continue; // Positions are taken from yt-dlp, never inferred from array offsets.
            const auto row = value.toObject();
            const auto inlineIndex = row.value("playlist_index");
            int position = inlineIndex.toInt();
            if (bili && positionFrames)
            {
                if (frameIndex >= positionFrames->size()) return reject(OutputIssue::Position);
                const auto& frame = positionFrames->at(frameIndex++);
                if (frame.value("playlist_id").toString() != id) return reject(OutputIssue::ParentId);
                if (collectionId(frame.value("playlist_webpage_url").toString()) != id) return reject(OutputIssue::ParentUrl);
                if (frame.value("id") != row.value("id") || frame.value("ie_key") != row.value("ie_key") ||
                    frame.value("url") != row.value("url")) return reject(OutputIssue::Position);
                position = frame.value("playlist_index").toInt();
                if (!inlineIndex.isUndefined() && inlineIndex.toInt() != position) return reject(OutputIssue::Position);
            }
            const auto videoExtractor = QLatin1StringView(bili ? "BiliBili" : "Youtube");
            if (row.value("_type").toString() != "url" || row.value("ie_key").toString() != videoExtractor)
                return reject(OutputIssue::EntryKind);
            if (position <= previous || position > maxPosition) return reject(OutputIssue::Position);
            const auto video = YtDlpAdapter::playlistVideoKey(QJsonObject{{"extractor_key", QString(videoExtractor)}, {"id", row.value("id")}});
            static const QRegularExpression youtubeId(QStringLiteral(R"(\A[A-Za-z0-9_-]{11}\z)"));
            static const QRegularExpression bvid(QStringLiteral(R"(\ABV[A-Za-z0-9]{10}\z)"));
            if (!video || !(bili ? bvid : youtubeId).match(video->id).hasMatch()) return reject(OutputIssue::VideoId);
            if (bili && row.value("url").toString() != QStringLiteral("https://www.bilibili.com/video/") + video->id)
                return reject(OutputIssue::VideoUrl);
            QString title = row.value("title").toString().left(256);
            for (auto& ch : title)
                if (ch.category() == QChar::Other_Control || ch.category() == QChar::Other_Format) ch = u' ';
            title = title.simplified();
            if (title.isEmpty()) title = QStringLiteral("（未提供标题）");
            previous = position;
            parent.entries.append({position, *video, title});
        }
        if (positionFrames && frameIndex != positionFrames->size()) return reject(OutputIssue::Position);
        if (parent.entries.isEmpty()) return reject(OutputIssue::Entries);
        return {std::move(parent)};
    }

    inline OfflinePlaylistExpansion::ParsedOutput parseCollectionStream(const OfflinePlaylistExpansion::Request& request,
        const QByteArray& output)
    {
        using OfflinePlaylistExpansion::OutputIssue;
        if (output.size() > outputLimit) return {std::nullopt, OutputIssue::Size};
        auto lines = output.trimmed().split('\n');
        const auto root = lines.takeLast();
        QList<QJsonObject> frames;
        for (const auto& line : lines)
        {
            constexpr auto prefix = "R08-POS ";
            if (!line.startsWith(prefix) || frames.size() == maxPosition)
                return {std::nullopt, OutputIssue::Position};
            const auto frame = QJsonDocument::fromJson(line.sliced(8));
            if (!frame.isObject()) return {std::nullopt, OutputIssue::Position};
            frames.append(frame.object());
        }
        return parse(request, root, &frames);
    }

    inline std::optional<OfflinePlaylistExpansion::ExpansionJob> job(const QString& input)
    {
        const auto trimmed = input.trimmed();
        const auto collection = collectionId(trimmed);
        const bool bili = !collection.isEmpty();
        const auto url = bili ? trimmed : canonicalUrl(trimmed);
        if (url.isEmpty()) return std::nullopt;
        OfflinePlaylistExpansion::ExpansionJob result{{url, bili ? QStringLiteral("B站合集 ") + collection : playlistId(url)},
            {"--ignore-config", "--no-plugin-dirs", "--no-cache-dir", "--no-cookies", "--no-cookies-from-browser",
             "--no-js-runtimes", "--no-remote-components", "--no-mark-watched", "--proxy", QString{},
             "--use-extractors", QString::fromLatin1(bili ? "BilibiliCollectionList" : "youtube:tab"), "--yes-playlist", "--flat-playlist", "--playlist-items", ":5",
             "--abort-on-error", "--socket-timeout", "10", "--extractor-retries", "0",
             "--no-progress", "--simulate", "--skip-download", "--dump-single-json", "--", url},
            [](const auto& request, const auto& output) { return parse(request, output); }, 30000, outputLimit};
        if (bili)
        {
            // Flat --print uses the enriched copy rather than the raw playlist entry.
            result.arguments.insert(result.arguments.size() - 2, QStringLiteral("--print"));
            result.arguments.insert(result.arguments.size() - 2,
                QStringLiteral("video:R08-POS %(.{playlist_id,playlist_webpage_url,playlist_index,id,ie_key,url})j"));
            result.parse = parseCollectionStream;
        }
        return result;
    }
}
