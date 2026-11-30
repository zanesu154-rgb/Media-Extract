#pragma once

#include "../domain/DownloadRequest.h"
#include "../domain/LocalOutputStatus.h"
#include "PendingDownloadItem.h"
#include <QStringList>
#include <climits>
#include <optional>
#include <utility>

// In-memory queue state only; scheduling and download admission belong to callers.
class BatchDownloadQueue final
{
public:
    // Unsettled includes the current running/stopped item; not a lifecycle state.
    enum class Outcome { Unsettled, Succeeded, Failed };
    struct PathReports
    {
        QStringList paths;
        bool truncated = false;
        // Indexed by paths. Omitted when local observation was not requested.
        QList<LocalOutputObservation::Status> localStatus;
    };
    struct ItemSnapshot
    {
        QString url;
        Outcome outcome;
        // nullopt: not collected. Paths are tool observations, not file ownership.
        std::optional<PathReports> pathReports;
    };

    std::optional<ItemSnapshot> item(int index) const
    {
        if (!m_running || index < 0 || index >= m_total)
            return std::nullopt;
        const auto& settlement = m_settlements.at(index);
        return ItemSnapshot{m_urls.at(index).trimmed(), settlement.outcome, settlement.pathReports};
    }

    // Entry kind is explicit: a one-link batch is still a batch.
    bool batchMode() const { return m_running && m_batchMode; }
    bool begin(const QStringList& urls) { return beginItems(urls, true); }
    bool beginSingle(const QString& url) { return beginItems({url}, false); }
    bool beginPending(const QList<PendingDownloadItem>& items)
    {
        if (m_running || items.isEmpty() || items.size() > INT_MAX) return false;
        QStringList urls;
        auto prepared = items;
        for (const auto& item : prepared)
        {
            if (!validPendingItem(item)) return false;
            urls.append(item.url);
        }
        if (!beginItems(urls, true)) return false;
        m_prepared.swap(prepared);
        return true;
    }
    std::optional<DownloadRequests::DownloadRequest> currentPreparedRequest() const
    {
        return hasCurrent() && m_index < m_prepared.size()
            ? m_prepared.at(m_index).exactRequest : std::nullopt;
    }

private:
    bool beginItems(const QStringList& urls, bool batchMode)
    {
        if (m_running || urls.isEmpty() || urls.size() > INT_MAX)
            return false;

        // Allocate both value snapshots before replacing the current storage.
        auto capturedUrls = urls;
        QList<Settlement> settlements(urls.size());
        m_prepared.clear();
        m_urls = std::move(capturedUrls);
        m_settlements = std::move(settlements);
        m_index = 0;
        m_total = static_cast<int>(urls.size());
        m_succeeded = 0;
        m_failed = 0;
        m_batchMode = batchMode;
        m_running = true;
        return true;
    }

public:
    bool running() const { return m_running; }
    int index() const { return m_index; }
    int total() const { return m_total; }
    int succeeded() const { return m_succeeded; }
    int failed() const { return m_failed; }

    QString currentUrl() const
    {
        return hasCurrent() ? m_urls.at(m_index).trimmed() : QString{};
    }

    // One immutable request for the current input position only. No credentials/IO.
    // Rebinding is forbidden, even to an equal request; resume uses the existing engine.
    bool bindCurrentRequest(const DownloadRequests::DownloadRequest& request)
    {
        if (!hasCurrent() || m_currentRequest || request.url() != currentUrl())
            return false;
        m_currentRequest = request;
        return true;
    }
    std::optional<DownloadRequests::DownloadRequest> currentRequest() const
    {
        return hasCurrent() ? m_currentRequest : std::nullopt;
    }

    bool exhausted() const { return m_running && m_index >= m_total; }

    bool settleSuccess(std::optional<PathReports> pathReports = std::nullopt)
    {
        if (!hasCurrent())
            return false;
        m_settlements[m_index] = {Outcome::Succeeded, std::move(pathReports)};
        ++m_succeeded;
        ++m_index;
        m_currentRequest.reset();
        return true;
    }

    bool settleFailure(std::optional<PathReports> pathReports = std::nullopt)
    {
        if (!hasCurrent())
            return false;
        m_settlements[m_index] = {Outcome::Failed, std::move(pathReports)};
        ++m_failed;
        ++m_index;
        m_currentRequest.reset();
        return true;
    }

    void end()
    {
        m_currentRequest.reset();
        m_prepared.clear();
        m_urls.clear();
        m_settlements.clear();
        m_index = -1;
        m_total = 0;
        m_running = false;
    }

private:
    bool hasCurrent() const
    {
        return m_running && m_index >= 0 && m_index < m_total;
    }

    struct Settlement
    {
        Outcome outcome = Outcome::Unsettled;
        std::optional<PathReports> pathReports;
    };

    std::optional<DownloadRequests::DownloadRequest> m_currentRequest;
    QStringList m_urls;
    QList<PendingDownloadItem> m_prepared;
    QList<Settlement> m_settlements;
    int m_index = -1;
    int m_total = 0;
    int m_succeeded = 0;
    int m_failed = 0;
    bool m_running = false;
    bool m_batchMode = false;
};
