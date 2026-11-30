#pragma once

#include "DownloadSignalBridge.h"
#include "DownloadRequestMapper.h"

namespace YtDlpAdapter
{
    // Standalone one-item owner; NOT the production controller.
    // Construct/use/destroy on the same Qt thread. No external router/engine
    // access, failure retries, credentials, scheduling or UI integration.
    // Reject browser authentication until credential lifetime is designed.
    class SingleDownloadExecution final
    {
    public:
        explicit SingleDownloadExecution(DownloadRequests::DownloadRequest request);
        ~SingleDownloadExecution();
        SingleDownloadExecution(const SingleDownloadExecution&) = delete;
        SingleDownloadExecution& operator=(const SingleDownloadExecution&) = delete;
        SingleDownloadExecution(SingleDownloadExecution&&) = delete;
        SingleDownloadExecution& operator=(SingleDownloadExecution&&) = delete;

        // True means the one engine invocation was issued, NOT download success.
        // Synchronous validation failure is observable via snapshot().
        bool start();
        // Return true only when the requested control was issued. Stop completion
        // must be observed before a token-matched decision; no timeout recovery.
        bool stopForDecision();
        bool confirmCancellation(const DownloadEvents::RouteToken& stopped);
        bool resume(const DownloadEvents::RouteToken& stopped);
        // Abandon this owner: disconnect bridge, then destroy dedicated engine.
        // Idempotent, no synthetic terminal event or proof of process-tree exit.
        void close();
        bool isClosed() const;
        DownloadEvents::RouteToken token() const;
        DownloadSessions::ItemSnapshot snapshot() const;

    private:
        // Offline tests inject only Qt notifications, never real process control.
        friend struct SingleDownloadExecutionTestAccess;
        void requireOwnerThread() const;
        void releaseExecution();
        QThread* const m_ownerThread;
        const DownloadOptions m_options;
        const std::shared_ptr<DownloadEvents::DownloadEventRouter> m_router;
        DownloadEvents::RoutedAttempt m_attempt;
        std::unique_ptr<YtDlpDownloadEngine> m_engine;
        std::unique_ptr<DownloadEvents::DownloadSignalBridge> m_bridge;
        bool m_startIssued = false;
    };
}
