#include "DownloadEventRouter.h"
#include <utility>

namespace DownloadEvents
{
    using SessionItems::State;

    DownloadEventRouter::DownloadEventRouter() : m_sessionId(QUuid::createUuid()) {}

    std::optional<SessionItems::ItemId> DownloadEventRouter::enqueue(DownloadRequests::DownloadRequest request)
    {
        return m_session.enqueue(std::move(request));
    }

    std::optional<DownloadSessions::ItemSnapshot> DownloadEventRouter::item(SessionItems::ItemId id) const
    {
        return m_session.item(id);
    }

    std::size_t DownloadEventRouter::size() const { return m_session.size(); }

    std::optional<RoutedAttempt> DownloadEventRouter::claimNext()
    {
        const auto claimed = m_session.claimNext();
        if (!claimed)
            return std::nullopt;
        return RoutedAttempt{{m_sessionId, claimed->token}, claimed->request};
    }

    std::optional<RoutedAttempt> DownloadEventRouter::resume(const RouteToken& stopped)
    {
        if (stopped.session != m_sessionId)
            return std::nullopt;
        const auto claimed = m_session.resume(stopped.attempt);
        if (!claimed)
            return std::nullopt;
        return RoutedAttempt{{m_sessionId, claimed->token}, claimed->request};
    }

    bool DownloadEventRouter::accept(const RouteToken& token, Event event)
    {
        if (token.session != m_sessionId)
            return false;
        State next;
        switch (event)
        {
        case Event::Started: next = State::Running; break;
        case Event::PostProcessing: next = State::PostProcessing; break;
        case Event::StopRequested: next = State::StoppingForDecision; break;
        case Event::StoppedForDecision: next = State::AwaitingDecision; break;
        case Event::Finished: next = State::Succeeded; break;
        case Event::Failed: next = State::Failed; break;
        case Event::Cancelled: next = State::Cancelled; break;
        default: return false;
        }
        return m_session.transition(token.attempt, next);
    }
}
