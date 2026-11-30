#pragma once

#include <QJsonObject>
#include <QString>
#include <QUuid>
#include <optional>

namespace YtDlpAdapter
{
    struct PlaylistVideoKey
    {
        QString extractor;
        QString id;
        bool operator==(const PlaylistVideoKey&) const = default;
    };

    struct PlaylistOccurrenceKey
    {
        QUuid parentAttempt;
        quint64 observation;
        bool operator==(const PlaylistOccurrenceKey&) const = default;
    };

    enum class PlaylistVideoRelation { Unavailable, Unknown, Identified, SameAsPrevious };

    inline std::optional<PlaylistVideoKey> playlistVideoKey(const QJsonObject& fields)
    {
        const auto component = [&fields](const char* name) {
            const QString value = fields.value(QLatin1StringView(name)).toString();
            // Conservative ASCII tokens only; uncertain IDs stay unknown. Do not normalize IDs.
            if (value.isEmpty() || value.size() > 128)
                return QString{};
            for (const auto ch : value)
            {
                const auto u = ch.unicode();
                if (!((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
                      (u >= '0' && u <= '9') || u == '_' || u == '-' || u == '.'))
                    return QString{};
            }
            return value;
        };
        auto extractor = component("extractor_key");
        auto id = component("id");
        if (extractor.isEmpty() || id.isEmpty() || extractor == "NA" || id == "NA")
            return std::nullopt;
        return PlaylistVideoKey{extractor, id};
    }

    class PlaylistAttribution
    {
    public:
        void beginAttempt(const QUuid& parentAttempt)
        {
            m_parentAttempt = parentAttempt;
            m_observation = 0;
            m_previous.reset();
        }

        struct Observation
        {
            PlaylistOccurrenceKey occurrence;
            PlaylistVideoRelation relation;
        };

        std::optional<Observation> observe(int sourcePosition, const std::optional<PlaylistVideoKey>& video)
        {
            if (sourcePosition <= 0 || m_parentAttempt.isNull())
            {
                m_previous.reset();
                return std::nullopt;
            }
            const auto relation = !video ? PlaylistVideoRelation::Unknown :
                video == m_previous ? PlaylistVideoRelation::SameAsPrevious : PlaylistVideoRelation::Identified;
            m_previous = video;
            return Observation{{m_parentAttempt, ++m_observation}, relation};
        }

    private:
        QUuid m_parentAttempt;
        quint64 m_observation = 0; // Local receipt order, not source index or logical item count.
        std::optional<PlaylistVideoKey> m_previous;
    };

    inline QString offlineAttributionText(quint64 observation, PlaylistVideoRelation relation)
    {
        switch (relation)
        {
        case PlaylistVideoRelation::Unknown: return QStringLiteral("样例条目 %1：视频身份未确认").arg(observation);
        case PlaylistVideoRelation::Identified: return QStringLiteral("样例条目 %1：已识别视频").arg(observation);
        case PlaylistVideoRelation::SameAsPrevious: return QStringLiteral("样例条目 %1：同上一条的媒体视频").arg(observation);
        default: return {};
        }
    }
}
