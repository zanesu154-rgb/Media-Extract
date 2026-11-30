#pragma once
#include "../../../core/LogSanitizer.h"
#include "PlaylistAttribution.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonObject>
#include <optional>

namespace YtDlpAdapter
{
    inline constexpr auto VideoTitlePrefix = "MD_VIDEO_TITLE:";
    inline QString videoTitlePrintTemplate(bool allowPlaylist = false, bool offlineAttribution = false)
    {
        // JSON quoting keeps embedded newlines, pipes and quotes in one record.
        if (allowPlaylist && offlineAttribution)
            return QStringLiteral("before_dl:MD_VIDEO_TITLE:%(.{title,playlist_index,extractor_key,id})j");
        if (allowPlaylist)
            return QStringLiteral("before_dl:MD_VIDEO_TITLE:%(.{title,playlist_index})j");
        return QStringLiteral("before_dl:MD_VIDEO_TITLE:%(title)j");
    }

    struct CurrentVideoMetadata
    {
        QString title;
        int playlistIndex = 0; // Unknown; not an occurrence key or a count.
        std::optional<PlaylistVideoKey> videoKey;
    };

    inline std::optional<CurrentVideoMetadata> parseCurrentVideoRecord(const QString& line, bool allowPlaylist = false,
        QJsonValue* offlineCandidates = nullptr)
    {
        if (offlineCandidates) *offlineCandidates = QJsonValue{};
        if (!line.startsWith(VideoTitlePrefix) || line.size() > 32768)
            return std::nullopt;
        QJsonParseError error;
        const auto json = QJsonDocument::fromJson(
            (QStringLiteral("[") + line.mid(QString(VideoTitlePrefix).size()) + "]").toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !json.isArray() || json.array().size() != 1)
            return std::nullopt;
        const auto value = json.array().at(0);
        if (!value.isString() && !(allowPlaylist && value.isObject()))
            return std::nullopt;
        const auto metadata = value.toObject();
        const int position = metadata.value(QStringLiteral("playlist_index")).toInt();
        if (offlineCandidates && position > 0)
            *offlineCandidates = metadata.value(QStringLiteral("fixture_formats"));
        // Display boundary only: never use the result for file names or requests.
        QString title = value.isString() ? value.toString() : metadata.value(QStringLiteral("title")).toString();
        for (auto& ch : title)
            if (ch.category() == QChar::Other_Control || ch.category() == QChar::Other_Format ||
                ch == QChar::LineSeparator || ch == QChar::ParagraphSeparator)
                ch = QChar(' ');
        title = LogSanitizer::sanitize(title.simplified()).left(2048);
        return CurrentVideoMetadata{title, position > 0 ? position : 0, playlistVideoKey(metadata)};
    }

    inline std::optional<QString> parseVideoTitleRecord(const QString& line)
    {
        if (const auto metadata = parseCurrentVideoRecord(line))
            return metadata->title;
        return std::nullopt;
    }

    inline QString currentVideoText(const QString& title, int inputNumber, int inputTotal, int playlistIndex = 0)
    {
        const auto prefix = inputTotal > 0
            ? QStringLiteral("本批次输入链接 %1/%2 · ").arg(inputNumber).arg(inputTotal)
            : QStringLiteral("本次下载 · ");
        const auto position = playlistIndex > 0
            ? QStringLiteral("列表位置 %1 · ").arg(playlistIndex) : QString{};
        return prefix + position + (title.isEmpty() ? QStringLiteral("正在获取视频信息…") : title);
    }
}
