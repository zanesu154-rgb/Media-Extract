#include "DownloadSignalBridge.h"
#include <QThread>
#include <stdexcept>
#include <utility>

namespace DownloadEvents
{
    DownloadSignalBridge::DownloadSignalBridge(YtDlpDownloadEngine& engine,
        std::shared_ptr<DownloadEventRouter> router, RouteToken token)
        : m_router(std::move(router)), m_token(std::move(token))
    {
        // The router is deliberately not thread safe. Both objects and all
        // external router calls must stay on this thread throughout their lives.
        if (!m_router || engine.thread() != thread() || thread() != QThread::currentThread())
            throw std::invalid_argument("DownloadSignalBridge requires a router and same-thread engine");

        m_connections.append(connect(&engine, &YtDlpDownloadEngine::downloadStarted,
            this, [this] { route(Event::Started); }));
        m_connections.append(connect(&engine, &YtDlpDownloadEngine::stateChanged,
            this, [this](DownloadState state)
            {
                // No terminal stateChanged mapping: the corresponding lifecycle
                // signal follows cleanup. AwaitingDecision also has its own signal.
                if (state == DownloadState::PostProcessing)
                    route(Event::PostProcessing);
                else if (state == DownloadState::StoppingForDecision)
                    route(Event::StopRequested);
            }));
        m_connections.append(connect(&engine, &YtDlpDownloadEngine::downloadStoppedForDecision,
            this, [this] { route(Event::StoppedForDecision); }));
        m_connections.append(connect(&engine, &YtDlpDownloadEngine::downloadFinished,
            this, [this](const QString&) { route(Event::Finished); }));
        m_connections.append(connect(&engine, &YtDlpDownloadEngine::downloadFailed,
            this, [this](const QString&) { route(Event::Failed); }));
        m_connections.append(connect(&engine, &YtDlpDownloadEngine::downloadCancelled,
            this, [this] { route(Event::Cancelled); }));
    }

    DownloadSignalBridge::~DownloadSignalBridge()
    {
        for (const auto& connection : m_connections)
            QObject::disconnect(connection);
    }

    void DownloadSignalBridge::route(Event event)
    {
        // Rejected duplicates/late/unsupported events are not converted to failure.
        // In particular, direct cancelDownload() has no matching domain contract.
        (void)m_router->accept(m_token, event);
    }
}
