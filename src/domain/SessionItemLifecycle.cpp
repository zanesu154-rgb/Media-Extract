#include "SessionItemLifecycle.h"

#include <limits>

namespace SessionItems
{
    SessionItemLifecycle::SessionItemLifecycle(ItemId item) : m_item(item) {}

    ItemId SessionItemLifecycle::itemId() const { return m_item; }
    AttemptId SessionItemLifecycle::attemptId() const { return m_attempt; }
    State SessionItemLifecycle::state() const { return m_state; }

    bool SessionItemLifecycle::isTerminal() const
    {
        return m_state == State::Succeeded || m_state == State::Failed ||
            m_state == State::Cancelled;
    }

    bool SessionItemLifecycle::occupiesExecutionSlot() const
    {
        return m_state != State::Pending && !isTerminal();
    }

    std::optional<EventToken> SessionItemLifecycle::beginAttempt()
    {
        if (m_item.value == 0 ||
            (m_state != State::Pending && m_state != State::AwaitingDecision) ||
            m_attempt.value == std::numeric_limits<quint64>::max())
        {
            return std::nullopt;
        }

        ++m_attempt.value;
        m_state = State::Preparing;
        return EventToken{m_item, m_attempt};
    }

    bool SessionItemLifecycle::transition(const EventToken& token, State next)
    {
        if (m_item.value == 0 || m_attempt.value == 0 ||
            token.item != m_item || token.attempt != m_attempt)
        {
            return false;
        }

        bool allowed = false;
        switch (m_state)
        {
        case State::Preparing:
            allowed = next == State::Running || next == State::Failed ||
                next == State::StoppingForDecision;
            break;
        case State::Running:
            allowed = next == State::PostProcessing || next == State::Succeeded ||
                next == State::Failed || next == State::StoppingForDecision;
            break;
        case State::PostProcessing:
            allowed = next == State::Succeeded || next == State::Failed ||
                next == State::StoppingForDecision;
            break;
        case State::StoppingForDecision:
            // Process exit after a requested stop is NOT a terminal result.
            allowed = next == State::AwaitingDecision;
            break;
        case State::AwaitingDecision:
            allowed = next == State::Cancelled;
            break;
        case State::Pending:
        case State::Succeeded:
        case State::Failed:
        case State::Cancelled:
            break;
        }

        if (!allowed)
            return false;

        m_state = next;
        return true;
    }
}
