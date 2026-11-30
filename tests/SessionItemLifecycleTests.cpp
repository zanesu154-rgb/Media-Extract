#include "../src/domain/SessionItemLifecycle.h"

#include <array>
#include <iostream>

using namespace SessionItems;

namespace
{
    int checks = 0;
    int failures = 0;

    void check(bool condition, const char* name)
    {
        ++checks;
        if (!condition)
        {
            ++failures;
            std::cout << "FAIL: " << name << '\n';
        }
    }

    constexpr std::array states{
        State::Pending, State::Preparing, State::Running, State::PostProcessing,
        State::StoppingForDecision, State::AwaitingDecision,
        State::Succeeded, State::Failed, State::Cancelled
    };

    // Fixed independent transition oracle, columns in the order above.
    constexpr bool expected[9][9] = {
        {false, false, false, false, false, false, false, false, false},
        {false, false, true,  false, true,  false, false, true,  false},
        {false, false, false, true,  true,  false, true,  true,  false},
        {false, false, false, false, true,  false, true,  true,  false},
        {false, false, false, false, false, true,  false, false, false},
        {false, false, false, false, false, false, false, false, true },
        {false, false, false, false, false, false, false, false, false},
        {false, false, false, false, false, false, false, false, false},
        {false, false, false, false, false, false, false, false, false}
    };

    SessionItemLifecycle at(State state)
    {
        SessionItemLifecycle item(ItemId{11});
        if (state == State::Pending)
            return item;
        const auto token = item.beginAttempt().value();
        if (state == State::Preparing)
            return item;
        if (state == State::Failed)
        {
            check(item.transition(token, state), "fixture preparation failure");
            return item;
        }
        check(item.transition(token, State::Running), "fixture running");
        if (state == State::Running)
            return item;
        if (state == State::PostProcessing || state == State::Succeeded)
        {
            check(item.transition(token, state), "fixture processing/success");
            return item;
        }
        check(item.transition(token, State::StoppingForDecision), "fixture stopping");
        if (state == State::StoppingForDecision)
            return item;
        check(item.transition(token, State::AwaitingDecision), "fixture stopped");
        if (state == State::Cancelled)
            check(item.transition(token, state), "fixture cancellation");
        return item;
    }
}

int main()
{
    for (std::size_t from = 0; from < states.size(); ++from)
    {
        const auto original = at(states[from]);
        check(original.state() == states[from], "fixture reached requested state");
        const bool terminal = from >= 6;
        check(original.isTerminal() == terminal, "terminal classification");
        check(original.occupiesExecutionSlot() == (from >= 1 && from <= 5),
              "execution slot includes stopping and decision");

        auto starting = original;
        const auto token = starting.beginAttempt();
        const bool mayBegin = from == 0 || from == 5;
        check(token.has_value() == mayBegin, "only pending/decision may begin");
        check(starting.itemId() == original.itemId(), "begin preserves item ID");
        check(starting.attemptId().value == original.attemptId().value + (mayBegin ? 1 : 0),
              "only accepted begin increments attempt");
        check(starting.state() == (mayBegin ? State::Preparing : original.state()),
              "rejected begin preserves state");

        for (std::size_t to = 0; to < states.size(); ++to)
        {
            auto item = original;
            const EventToken current{item.itemId(), item.attemptId()};
            check(item.transition(current, states[to]) == expected[from][to],
                  "fixed 9x9 transition matrix");
            check(item.state() == (expected[from][to] ? states[to] : states[from]),
                  "accepted transition or unchanged rejected state");
            check(item.itemId() == original.itemId() && item.attemptId() == original.attemptId(),
                  "event never changes identity");

            for (const auto wrong : std::array{
                     EventToken{ItemId{12}, current.attempt},
                     EventToken{ItemId{0}, current.attempt},
                     EventToken{current.item, AttemptId{0}},
                     EventToken{current.item, AttemptId{999}}})
            {
                auto rejected = original;
                check(!rejected.transition(wrong, states[to]), "wrong/zero identity rejected");
                check(rejected.state() == original.state() &&
                      rejected.attemptId() == original.attemptId() &&
                      rejected.itemId() == original.itemId(), "wrong event leaves all data unchanged");
            }
        }
    }

    SessionItemLifecycle invalid(ItemId{0});
    check(!invalid.beginAttempt(), "zero item cannot start");
    check(!invalid.transition({ItemId{0}, AttemptId{1}}, State::Failed) &&
          invalid.state() == State::Pending && invalid.attemptId().value == 0,
          "invalid item remains untouched");

    auto resumed = at(State::AwaitingDecision);
    const EventToken old{resumed.itemId(), resumed.attemptId()};
    const auto fresh = resumed.beginAttempt().value();
    check(fresh.item == old.item && fresh.attempt.value == old.attempt.value + 1,
          "resume retains item and starts new attempt");
    for (const auto next : states)
    {
        check(!resumed.transition(old, next), "late event from stopped attempt rejected");
        check(resumed.state() == State::Preparing && resumed.attemptId() == fresh.attempt,
              "late event cannot overwrite resumed attempt");
    }
    check(resumed.transition(fresh, State::Running), "resumed attempt runs");
    check(resumed.transition(fresh, State::PostProcessing), "resumed attempt processes");
    check(resumed.transition(fresh, State::Succeeded), "resumed attempt succeeds");
    check(!resumed.transition(fresh, State::Failed) && !resumed.beginAttempt(),
          "success cannot be overwritten or restarted");

    SessionItemLifecycle other(ItemId{12});
    const auto otherToken = other.beginAttempt().value();
    check(otherToken.attempt == old.attempt && otherToken.item != old.item,
          "attempt numbers are scoped by item");
    check(!other.transition(old, State::Failed) && other.state() == State::Preparing,
          "another item with same attempt number cannot affect state");

    auto runningFailure = at(State::Running);
    check(runningFailure.transition({runningFailure.itemId(), runningFailure.attemptId()}, State::Failed),
          "runtime failure accepted");
    auto processingFailure = at(State::PostProcessing);
    check(processingFailure.transition({processingFailure.itemId(), processingFailure.attemptId()}, State::Failed),
          "postprocessing failure accepted");

    std::cout << "SessionItemLifecycle: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
