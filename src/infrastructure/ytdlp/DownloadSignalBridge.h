#pragma once

#include "../../application/DownloadEventRouter.h"
#include "../../../core/YtDlpDownloadEngine.h"
#include <memory>

namespace DownloadEvents
{
    // One immutable attempt, one dedicated engine sender, one thread.
    // Connect BEFORE starting the engine. Never reuse this sender for another
    // attempt: its signals have no identity, so capturing a token cannot identify
    // late internal callbacks from an engine that has been reused.
    // This adapter does not start/stop/resume engines, prepare credentials, forward
    // payloads/logs/progress, schedule items or implement whole-batch cancellation.
    class DownloadSignalBridge final : public QObject
    {
    public:
        DownloadSignalBridge(YtDlpDownloadEngine& engine,
                             std::shared_ptr<DownloadEventRouter> router,
                             RouteToken token);
        ~DownloadSignalBridge() override;

    private:
        void route(Event event);
        const std::shared_ptr<DownloadEventRouter> m_router;
        const RouteToken m_token;
        QList<QMetaObject::Connection> m_connections;
    };
}
