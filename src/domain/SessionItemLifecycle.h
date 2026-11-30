#pragma once

#include <QtGlobal>
#include <optional>

namespace SessionItems
{
    // Nonzero IDs are supplied by the future session owner, unique within that
    // session. They are not persistent IDs or the UI's P/D log counters.
    struct ItemId
    {
        quint64 value = 0;
        bool operator==(const ItemId&) const = default;
    };

    struct AttemptId
    {
        quint64 value = 0;
        bool operator==(const AttemptId&) const = default;
    };

    struct EventToken
    {
        ItemId item;
        AttemptId attempt;
        bool operator==(const EventToken&) const = default;
    };

    enum class State
    {
        Pending,
        Preparing,
        Running,
        PostProcessing,
        StoppingForDecision,
        AwaitingDecision,
        Succeeded,
        Failed,
        Cancelled
    };

    // Value-only lifecycle contract. No process, credentials, options, results,
    // scheduling, persistence or UI integration. The owner must route events
    // with the token captured for that attempt (not a newly queried token).
    class SessionItemLifecycle final
    {
    public:
        explicit SessionItemLifecycle(ItemId item);

        ItemId itemId() const;
        AttemptId attemptId() const;
        State state() const;
        bool isTerminal() const;
        bool occupiesExecutionSlot() const;

        // Only Pending or AwaitingDecision may start an attempt. Resume keeps
        // the item identity but increments the attempt; no terminal item retry.
        // Invalid item ID / exhausted counter / disallowed state: no mutation.
        std::optional<EventToken> beginAttempt();

        // Accept only current nonzero item+attempt and an allowed transition.
        // False means no mutation, including duplicate or late terminal events.
        // Confirmation of cancellation uses the stopped attempt's token.
        bool transition(const EventToken& token, State next);

    private:
        ItemId m_item;
        AttemptId m_attempt;
        State m_state = State::Pending;
    };
}
