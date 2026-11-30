#pragma once

#include "PlaylistAttribution.h"
#include "../../domain/LocalOutputStatus.h"
#include <QDir>
#include <QJsonDocument>
#include <QSet>
#include <QStringList>

namespace YtDlpAdapter
{
    inline constexpr auto ArchivePrefix = "MD_ARCHIVE_PREVIEW:";
    inline constexpr auto ArchivePrint = "after_move:MD_ARCHIVE_PREVIEW:%(.{extractor_key,id,filepath})j";

    // One affirmative report per invocation. Ambiguous evidence stays ineligible.
    class ArchiveObservation
    {
    public:
        void observe(const QString& line)
        {
            if (m_seen)
            {
                m_key.reset();
                return;
            }
            m_seen = true;
            if (line.size() > 65536) return;
            const auto object = QJsonDocument::fromJson(line.mid(QLatin1StringView(ArchivePrefix).size()).toUtf8()).object();
            m_path = object.value("filepath").toString();
            if (!m_path.isEmpty()) m_key = playlistVideoKey(object);
        }

        std::optional<PlaylistVideoKey> eligible(const QStringList& paths,
            const QList<LocalOutputObservation::Status>& states, bool truncated) const
        {
            if (!m_key || truncated || paths.size() != 1 || states.size() != 1 ||
                states.first() != LocalOutputObservation::Status::Present ||
                QDir::fromNativeSeparators(paths.first()) != QDir::fromNativeSeparators(m_path)) return std::nullopt;
            return m_key;
        }

    private:
        bool m_seen = false;
        QString m_path;
        std::optional<PlaylistVideoKey> m_key;
    };

    class BatchArchivePreview
    {
    public:
        void record(const PlaylistVideoKey& key)
        {
            // The two validated components cannot contain the separator.
            const auto identity = key.extractor.toLower() + u'/' + key.id;
            if (m_seen.contains(identity)) ++m_duplicates;
            else m_seen.insert(identity);
        }

        qsizetype distinct() const { return m_seen.size(); }
        int duplicates() const { return m_duplicates; }

    private:
        QSet<QString> m_seen;
        int m_duplicates = 0;
    };
}
