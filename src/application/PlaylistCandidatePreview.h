#pragma once

#include "OfflinePlaylistExpansion.h"
#include <QHash>
#include <QRegularExpression>
#include <optional>

namespace PlaylistCandidatePreview
{
    // A preview value, not an executable request. Retains source occurrence even
    // when several rows identify the same single-video URL.
    struct Candidate
    {
        OfflinePlaylistExpansion::Occurrence source;
        QString videoUrl;
    };

    inline std::optional<QList<Candidate>> fromConfirmed(const QList<OfflinePlaylistExpansion::Occurrence>& snapshot)
    {
        if (snapshot.isEmpty()) return std::nullopt;
        static const QRegularExpression collection(QStringLiteral(R"(\Ahttps://space\.bilibili\.com/[1-9][0-9]{0,18}/lists/[1-9][0-9]{0,18}\?type=season\z)"));
        static const QRegularExpression bvid(QStringLiteral(R"(\ABV[A-Za-z0-9]{10}\z)"));
        QHash<QString, int> positions;
        QList<Candidate> candidates;
        for (const auto& row : snapshot)
        {
            if (!collection.match(row.parentUrl).hasMatch() || row.entry.sourcePosition <= positions.value(row.parentUrl) ||
                row.entry.video.extractor != QStringLiteral("BiliBili") || !bvid.match(row.entry.video.id).hasMatch())
                return std::nullopt;
            positions.insert(row.parentUrl, row.entry.sourcePosition);
            candidates.append({row, QStringLiteral("https://www.bilibili.com/video/") + row.entry.video.id});
        }
        return candidates;
    }
}
