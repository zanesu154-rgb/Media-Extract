#pragma once

#include "../domain/DownloadRequest.h"
#include "../domain/SessionItemLifecycle.h"
#include <optional>
#include <vector>

namespace DownloadSessions
{
    struct ItemSnapshot
    {
        DownloadRequests::DownloadRequest request;
        SessionItems::SessionItemLifecycle lifecycle;
    };

    struct ClaimedAttempt
    {
        SessionItems::EventToken token;
        DownloadRequests::DownloadRequest request;
    };

    // Single-threaded, in-memory owner, not a process controller.
    // IDs/tokens are valid ONLY within this owner instance. Never route events
    // between sessions. No reset/reuse, persistence, removal, cancellation of
    // pending items, global locking, credentials, output cleanup or automatic I/O.
    class SerialDownloadSession final
    {
    public:
        SerialDownloadSession() = default;
        SerialDownloadSession(const SerialDownloadSession&) = delete;
        SerialDownloadSession& operator=(const SerialDownloadSession&) = delete;
        SerialDownloadSession(SerialDownloadSession&&) = delete;
        SerialDownloadSession& operator=(SerialDownloadSession&&) = delete;

        // Accept an already-created request by value; no extra execution checks.
        // Counter exhaustion returns nullopt. Existing items are never replaced.
        std::optional<SessionItems::ItemId> enqueue(DownloadRequests::DownloadRequest request);
        std::size_t size() const;
        std::optional<ItemSnapshot> item(SessionItems::ItemId id) const;
        std::optional<SessionItems::EventToken> activeToken() const;

        // Explicit FIFO claim. A terminal event releases the slot but does not
        // start the next item. Stopping/AwaitingDecision keep the slot occupied.
        std::optional<ClaimedAttempt> claimNext();
        // Only resume the active AwaitingDecision item with its current token.
        std::optional<ClaimedAttempt> resume(const SessionItems::EventToken& stopped);
        // Accept only current active identity and the lifecycle's legal edges.
        bool transition(const SessionItems::EventToken& token, SessionItems::State next);

    private:
        std::vector<ItemSnapshot> m_items;
        std::optional<std::size_t> m_active;
        quint64 m_lastItemId = 0;
    };
}
