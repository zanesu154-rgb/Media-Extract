#include "SingleDownloadExecution.h"
#include <QThread>
#include <stdexcept>
#include <utility>

namespace
{
    DownloadOptions mapUnauthenticated(const DownloadRequests::DownloadRequest& request)
    {
        auto options = YtDlpAdapter::toDownloadOptions(request);
        if (!options.cookieBrowser.isEmpty())
            throw std::invalid_argument("SingleDownloadExecution does not support authentication yet");
        return options;
    }

    DownloadEvents::RoutedAttempt claim(
        DownloadEvents::DownloadEventRouter& router, DownloadRequests::DownloadRequest request)
    {
        if (!router.enqueue(std::move(request)))
            throw std::runtime_error("Unable to enqueue single execution");
        return router.claimNext().value();
    }
}

namespace YtDlpAdapter
{
    SingleDownloadExecution::SingleDownloadExecution(DownloadRequests::DownloadRequest request)
        : m_ownerThread(QThread::currentThread()),
          m_options(mapUnauthenticated(request)),
          m_router(std::make_shared<DownloadEvents::DownloadEventRouter>()),
          m_attempt(claim(*m_router, std::move(request))),
          m_engine(std::make_unique<YtDlpDownloadEngine>()),
          m_bridge(std::make_unique<DownloadEvents::DownloadSignalBridge>(*m_engine, m_router, m_attempt.token))
    {
    }

    SingleDownloadExecution::~SingleDownloadExecution()
    {
        // Disconnect BEFORE engine destructor can kill/wait and emit teardown
        // callbacks. Destruction is abandonment, not a domain success/cancel.
        // Engine is then destroyed before the private router. No credentials here.
        releaseExecution();
    }

    void SingleDownloadExecution::requireOwnerThread() const
    {
        if (m_ownerThread != QThread::currentThread())
            throw std::logic_error("SingleDownloadExecution requires its owning thread");
    }

    void SingleDownloadExecution::releaseExecution()
    {
        m_bridge.reset();
        m_engine.reset();
    }

    void SingleDownloadExecution::close()
    {
        requireOwnerThread();
        releaseExecution();
    }

    bool SingleDownloadExecution::isClosed() const
    {
        requireOwnerThread();
        return !m_engine;
    }

    bool SingleDownloadExecution::start()
    {
        requireOwnerThread();
        if (!m_engine || m_startIssued)
            return false;
        m_startIssued = true; // Set before entering synchronous engine callbacks.
        m_engine->startDownload(m_options);
        return true;
    }

    bool SingleDownloadExecution::stopForDecision()
    {
        requireOwnerThread();
        if (!m_engine || !m_startIssued || !m_engine->isRunning())
            return false;
        const auto state = snapshot().lifecycle.state();
        if (state != SessionItems::State::Preparing && state != SessionItems::State::Running &&
            state != SessionItems::State::PostProcessing)
            return false;
        m_engine->stopForDecision();
        return true;
    }

    bool SingleDownloadExecution::confirmCancellation(const DownloadEvents::RouteToken& stopped)
    {
        requireOwnerThread();
        if (!m_engine || stopped != m_attempt.token || m_engine->isRunning() ||
            m_engine->state() != DownloadState::AwaitingDecision ||
            snapshot().lifecycle.state() != SessionItems::State::AwaitingDecision)
            return false;
        m_engine->confirmStoppedDownloadCancellation();
        return snapshot().lifecycle.state() == SessionItems::State::Cancelled;
    }

    bool SingleDownloadExecution::resume(const DownloadEvents::RouteToken& stopped)
    {
        requireOwnerThread();
        if (!m_engine || stopped != m_attempt.token || m_engine->isRunning() ||
            snapshot().lifecycle.state() != SessionItems::State::AwaitingDecision)
            return false;

        // Allocate first; failure here leaves the stopped attempt intact.
        auto nextEngine = std::make_unique<YtDlpDownloadEngine>();
        auto next = m_router->resume(stopped);
        if (!next)
            return false;
        m_attempt = std::move(*next);
        try
        {
            auto nextBridge = std::make_unique<DownloadEvents::DownloadSignalBridge>(
                *nextEngine, m_router, m_attempt.token);
            releaseExecution(); // Old bridge is gone before old engine teardown.
            m_engine = std::move(nextEngine);
            m_bridge = std::move(nextBridge);
        }
        catch (...)
        {
            // Never leave the newly claimed Preparing attempt silently occupied.
            releaseExecution();
            (void)m_router->accept(m_attempt.token, DownloadEvents::Event::Failed);
            throw;
        }
        m_startIssued = false;
        return start(); // New sender, same immutable configuration, new attempt.
    }

    DownloadEvents::RouteToken SingleDownloadExecution::token() const
    {
        return m_attempt.token;
    }

    DownloadSessions::ItemSnapshot SingleDownloadExecution::snapshot() const
    {
        requireOwnerThread();
        return m_router->item(m_attempt.token.attempt.item).value();
    }
}
