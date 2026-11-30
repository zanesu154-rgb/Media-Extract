#pragma once

#include "BatchDownloadQueue.h"

class RecentBatchResult final
{
public:
    struct Row
    {
        BatchDownloadQueue::Outcome outcome;
        std::optional<qsizetype> reports;
        bool truncated = false;
        qsizetype present = 0;
        qsizetype notFound = 0;
        qsizetype notChecked = 0;
    };

    bool capture(const BatchDownloadQueue& queue)
    {
        if (!queue.batchMode() || !queue.exhausted()) return false;
        QList<Row> rows;
        rows.reserve(queue.total());
        for (int i = 0; i < queue.total(); ++i)
        {
            const auto item = queue.item(i);
            if (!item || item->outcome == BatchDownloadQueue::Outcome::Unsettled) return false;
            Row row{item->outcome, std::nullopt};
            if (const auto& report = item->pathReports)
            {
                row.reports = report->paths.size();
                row.truncated = report->truncated;
                for (qsizetype j = 0; j < *row.reports && j < report->localStatus.size(); ++j)
                {
                    const auto status = report->localStatus.at(j);
                    if (status == LocalOutputObservation::Status::Present) ++row.present;
                    else if (status == LocalOutputObservation::Status::NotFound) ++row.notFound;
                }
                row.notChecked = *row.reports - row.present - row.notFound;
            }
            rows.append(row);
        }
        m_rows = std::move(rows);
        ++m_sequence;
        return true;
    }

    const QList<Row>& rows() const { return m_rows; }
    quint64 sequence() const { return m_sequence; }

private:
    QList<Row> m_rows;
    quint64 m_sequence = 0;
};
