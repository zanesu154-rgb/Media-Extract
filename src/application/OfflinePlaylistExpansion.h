#pragma once

#include "../infrastructure/ytdlp/PlaylistAttribution.h"
#include <QList>
#include <QSet>
#include <QString>

namespace OfflinePlaylistExpansion
{
    struct Entry
    {
        int sourcePosition;
        YtDlpAdapter::PlaylistVideoKey video;
        QString title;
    };

    struct Parent
    {
        QString sourceUrl;
        QString label;
        QList<Entry> entries;
    };

    struct Occurrence
    {
        QString parentUrl;
        QString parentLabel;
        Entry entry;
    };

    // Snapshot owns its values and follows source order, not highlight or click order.
    class Selection final
    {
    public:
        Selection() = default;
        explicit Selection(const QList<Parent>& parents)
        {
            QList<Occurrence> rows;
            QSet<QString> urls;
            for (const auto& parent : parents)
            {
                if (parent.sourceUrl.isEmpty() || urls.contains(parent.sourceUrl)) return;
                urls.insert(parent.sourceUrl);
                int last = 0;
                for (const auto& entry : parent.entries)
                {
                    if (entry.sourcePosition <= last) return;
                    last = entry.sourcePosition;
                    rows.append({parent.sourceUrl, parent.label, entry});
                }
            }
            m_rows.swap(rows);
            m_valid = !m_rows.isEmpty();
        }

        bool valid() const { return m_valid; }
        const QList<Occurrence>& rows() const { return m_rows; }
        QList<Occurrence> snapshot(const QList<bool>& checks) const
        {
            QList<Occurrence> result;
            if (m_valid && checks.size() == m_rows.size())
                for (qsizetype row = 0; row < checks.size(); ++row)
                    if (checks.at(row)) result.append(m_rows.at(row));
            return result;
        }

    private:
        QList<Occurrence> m_rows;
        bool m_valid = false;
    };

}
