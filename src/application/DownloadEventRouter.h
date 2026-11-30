#pragma once

#include "SerialDownloadSession.h"
#include <QUuid>

namespace DownloadEvents
{
    // Capture at claim/resume time. Never rebuild from the current active item
    // when a late callback arrives. Identity is routing, not authentication.
    struct RouteToken
    {
        QUuid session;
        SessionItems::EventToken attempt;
        bool operator==(const RouteToken&) const = default;
    };

    struct RoutedAttempt
    {
        RouteToken token;
        DownloadRequests::DownloadRequest request;
    };

    // Semantic events, NOT a mechanical mapping of all engine stateChanged
    // signals. The future bridge must use lifecycle signals for terminal events.
    enum class Event
    {
        Started,
        PostProcessing,
        StopRequested,
        StoppedForDecision,
        Finished,
        Failed,
        Cancelled
    };

    // Single-threaded owner, no QObject/connect/QProcess or credentials.
    // Does not prove that a real process has stopped. Cancellation is item-local.
    // Do not route raw stateChanged(Completed) and downloadFinished twice.
    class DownloadEventRouter final
    {
    public:
        DownloadEventRouter();
        DownloadEventRouter(const DownloadEventRouter&) = delete;
        DownloadEventRouter& operator=(const DownloadEventRouter&) = delete;
        DownloadEventRouter(DownloadEventRouter&&) = delete;
        DownloadEventRouter& operator=(DownloadEventRouter&&) = delete;

        std::optional<SessionItems::ItemId> enqueue(DownloadRequests::DownloadRequest request);
        std::optional<DownloadSessions::ItemSnapshot> item(SessionItems::ItemId id) const;
        std::size_t size() const;
        std::optional<RoutedAttempt> claimNext();
        std::optional<RoutedAttempt> resume(const RouteToken& stopped);
        bool accept(const RouteToken& token, Event event);

    private:
        const QUuid m_sessionId;
        DownloadSessions::SerialDownloadSession m_session;
    };
}
