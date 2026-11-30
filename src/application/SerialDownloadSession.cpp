#include "SerialDownloadSession.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace DownloadSessions
{
    using namespace SessionItems;

    std::optional<ItemId> SerialDownloadSession::enqueue(DownloadRequests::DownloadRequest request)
    {
        if (m_lastItemId == std::numeric_limits<quint64>::max())
            return std::nullopt;

        const ItemId id{m_lastItemId + 1};
        m_items.push_back({std::move(request), SessionItemLifecycle(id)});
        m_lastItemId = id.value;
        return id;
    }

    std::size_t SerialDownloadSession::size() const { return m_items.size(); }

    std::optional<ItemSnapshot> SerialDownloadSession::item(ItemId id) const
    {
        const auto found = std::find_if(m_items.begin(), m_items.end(),
            [id](const ItemSnapshot& value) { return value.lifecycle.itemId() == id; });
        if (found == m_items.end())
            return std::nullopt;
        return *found;
    }

    std::optional<EventToken> SerialDownloadSession::activeToken() const
    {
        if (!m_active)
            return std::nullopt;
        const auto& lifecycle = m_items.at(*m_active).lifecycle;
        return EventToken{lifecycle.itemId(), lifecycle.attemptId()};
    }

    std::optional<ClaimedAttempt> SerialDownloadSession::claimNext()
    {
        if (m_active)
            return std::nullopt;
        for (std::size_t index = 0; index < m_items.size(); ++index)
        {
            auto& entry = m_items[index];
            if (entry.lifecycle.state() != State::Pending)
                continue;
            // Prepare return payload before mutating state (allocation can fail).
            ClaimedAttempt result{{entry.lifecycle.itemId(), AttemptId{}}, entry.request};
            const auto token = entry.lifecycle.beginAttempt();
            if (!token)
                return std::nullopt;
            result.token = *token;
            m_active = index;
            return result;
        }
        return std::nullopt;
    }

    std::optional<ClaimedAttempt> SerialDownloadSession::resume(const EventToken& stopped)
    {
        if (!m_active || activeToken() != std::optional<EventToken>{stopped})
            return std::nullopt;
        auto& entry = m_items.at(*m_active);
        if (entry.lifecycle.state() != State::AwaitingDecision)
            return std::nullopt;
        ClaimedAttempt result{stopped, entry.request};
        const auto token = entry.lifecycle.beginAttempt();
        if (!token)
            return std::nullopt;
        result.token = *token;
        return result;
    }

    bool SerialDownloadSession::transition(const EventToken& token, State next)
    {
        if (!m_active || activeToken() != std::optional<EventToken>{token})
            return false;
        auto& lifecycle = m_items.at(*m_active).lifecycle;
        if (!lifecycle.transition(token, next))
            return false;
        if (lifecycle.isTerminal())
            m_active.reset();
        return true;
    }
}
