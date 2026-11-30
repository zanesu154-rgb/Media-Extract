#include "../src/application/SerialDownloadSession.h"
#include <iostream>
#include <type_traits>

using namespace DownloadSessions;
using namespace DownloadRequests;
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
    DownloadRequest request(const QString& url)
    {
        return DownloadRequest::create(url, CommonOptions{}, AutomaticSelection{"best"}).value();
    }
}

static_assert(!std::is_copy_constructible_v<SerialDownloadSession>);
static_assert(!std::is_move_constructible_v<SerialDownloadSession>);
static_assert(!std::is_copy_assignable_v<SerialDownloadSession>);
static_assert(!std::is_move_assignable_v<SerialDownloadSession>);

int main() try
{
    SerialDownloadSession session;
    check(session.size() == 0 && !session.activeToken(), "empty session");
    check(!session.claimNext() && !session.resume({ItemId{1}, AttemptId{1}}), "empty controls rejected");
    check(!session.item(ItemId{}) && !session.item(ItemId{99}), "unknown items absent");
    check(!session.transition({ItemId{1}, AttemptId{1}}, State::Failed), "event without active item rejected");

    const auto first = session.enqueue(request("https://example.invalid/first"));
    const QString secondUrl = "https://example.invalid/second";
    CommonOptions custom;
    custom.outputDirectory = QString::fromUtf8("D:/测试/session");
    custom.container = "mkv";
    custom.mode = Mode::VideoOnly;
    custom.writeSubtitles = true;
    custom.subtitleLanguages = "zh.*,en.*";
    custom.cookieBrowser = "firefox";
    custom.embedMetadata = true;
    custom.allowPlaylist = true;
    custom.playlistLimit = 2;
    const auto exact = DownloadRequest::create(secondUrl, custom,
        ExactSelection{secondUrl, "137", "140", VideoAudioSelector::StreamEvidence::VideoOnly}).value();
    const auto second = session.enqueue(exact);
    check(first && second && first->value == 1 && second->value == 2, "unique ordered nonzero IDs");
    if (!first || !second)
        return 1;
    check(session.size() == 2 && !session.activeToken(), "enqueue does not start execution");
    check(session.item(*first).value().lifecycle.state() == State::Pending &&
          session.item(*second).value().lifecycle.attemptId().value == 0, "both initially pending");
    check(!session.transition({*second, AttemptId{1}}, State::Failed), "pending event rejected");
    auto claimed = session.claimNext();
    check(claimed && claimed->token == EventToken{*first, AttemptId{1}}, "FIFO first claim");
    if (!claimed)
        return 1;
    const auto old = claimed->token;
    check(claimed->request.url() == "https://example.invalid/first", "claimed request belongs to item");
    check(session.activeToken() == std::optional<EventToken>{old} &&
          session.item(*first).value().lifecycle.state() == State::Preparing, "claim owns slot in preparation");
    claimed->request = request("https://example.invalid/mutated");
    auto snapshot = session.item(*first).value();
    snapshot.request = request("https://example.invalid/replaced");
    check(snapshot.lifecycle.transition(old, State::Failed), "snapshot lifecycle can change locally");
    check(session.item(*first).value().request.url() == "https://example.invalid/first" &&
          session.item(*first).value().lifecycle.state() == State::Preparing, "returned values cannot mutate owner");
    check(!session.claimNext() && !session.resume(old), "preparing prevents claim/resume");
    check(!session.transition({*second, old.attempt}, State::Failed) &&
          !session.transition({*first, AttemptId{99}}, State::Failed) &&
          !session.transition({ItemId{}, old.attempt}, State::Failed), "wrong tokens rejected");
    check(!session.transition(old, State::Pending) &&
          session.item(*first).value().lifecycle.state() == State::Preparing, "illegal edge preserves state");
    check(session.transition(old, State::Running), "first running");
    check(session.transition(old, State::StoppingForDecision), "first stopping");
    check(!session.claimNext() && !session.resume(old), "stopping retains slot");
    check(!session.transition(old, State::Succeeded) && !session.transition(old, State::Failed),
          "requested stop cannot become ordinary terminal");
    check(session.transition(old, State::AwaitingDecision), "first awaits decision");
    check(!session.claimNext(), "decision retains slot");
    check(!session.resume({*second, old.attempt}), "wrong decision token rejected");
    auto resumed = session.resume(old);
    check(resumed && resumed->token == EventToken{*first, AttemptId{2}} &&
          resumed->request.url() == "https://example.invalid/first", "resume keeps request and item, new attempt");
    if (!resumed)
        return 1;
    auto current = resumed->token;
    check(!session.resume(old) && !session.transition(old, State::Cancelled) &&
          !session.transition(old, State::Failed), "old attempt and decision rejected");
    check(!session.claimNext() && session.activeToken() == std::optional<EventToken>{current},
          "resumed attempt still owns slot");

    // Repeated stop/resume, with old token checks each time.
    for (int cycle = 0; cycle < 3; ++cycle)
    {
        check(session.transition(current, State::Running), "cycle running");
        check(session.transition(current, State::StoppingForDecision), "cycle stopping");
        check(!session.claimNext(), "cycle stopping blocks next");
        check(session.transition(current, State::AwaitingDecision), "cycle decision");
        check(!session.claimNext(), "cycle decision blocks next");
        const auto previous = current;
        const auto next = session.resume(previous);
        check(next && next->token.item == *first && next->token.attempt.value == previous.attempt.value + 1,
              "cycle increments attempt");
        if (!next)
            return 1;
        current = next->token;
        check(!session.transition(previous, State::Succeeded) && !session.resume(previous), "cycle stale events rejected");
    }
    // Vector growth while active must not invalidate ownership by index.
    for (int i = 0; i < 40; ++i)
        check(session.enqueue(request(QString("https://example.invalid/later-%1").arg(i))).has_value(),
              "enqueue while active");
    check(session.activeToken() == std::optional<EventToken>{current}, "growth preserves active token");
    check(session.transition(current, State::Running) && session.transition(current, State::PostProcessing),
          "resumed processing");
    check(!session.claimNext(), "postprocessing retains slot");
    check(session.transition(current, State::Succeeded), "first terminal success");
    check(!session.activeToken() && session.item(*second).value().lifecycle.state() == State::Pending,
          "success releases slot without auto-start");
    check(!session.transition(current, State::Failed) && !session.resume(current), "terminal cannot be overwritten/restarted");

    const auto secondClaim = session.claimNext();
    check(secondClaim && secondClaim->token == EventToken{*second, AttemptId{1}}, "second starts in FIFO order");
    if (!secondClaim)
        return 1;
    check(secondClaim->request.options() == custom &&
          session.item(*second).value().request.options() == custom, "non-default options retained by owner and claim");
    check(std::get<ExactSelection>(secondClaim->request.selection()).formatId == "137" &&
          secondClaim->request.url() == secondUrl, "exact selector not replaced by first rule");
    check(!session.transition(current, State::Failed) &&
          session.activeToken() == std::optional<EventToken>{secondClaim->token}, "previous item cannot affect next");
    check(session.transition(secondClaim->token, State::Failed), "preparation failure releases slot");
    check(!session.activeToken() && !session.transition(secondClaim->token, State::Failed), "failure once only");
    const auto third = session.claimNext().value();
    check(third.token.item.value == 3, "third follows failed second");
    check(session.transition(third.token, State::StoppingForDecision) &&
          session.transition(third.token, State::AwaitingDecision), "stop during preparing");
    check(!session.claimNext(), "third decision blocks remaining items");
    check(session.transition(third.token, State::Cancelled) && !session.activeToken(), "cancel releases slot");
    check(session.item(ItemId{4}).value().lifecycle.state() == State::Pending, "cancel is item-local not batch cancel");
    check(!session.transition(third.token, State::Cancelled), "cancel once only");

    // Drain remaining requests through explicit claims and runtime failures.
    int drained = 0;
    while (const auto next = session.claimNext())
    {
        check(next->token.item.value == static_cast<quint64>(4 + drained), "remaining FIFO order");
        check(session.transition(next->token, State::Running) &&
              session.transition(next->token, State::Failed), "runtime failure releases slot");
        ++drained;
    }
    check(drained == 39 && !session.activeToken() && !session.claimNext(), "all terminal queue exhausted");
    const auto lastId = session.enqueue(request("https://example.invalid/new-after-drain")).value();
    check(lastId.value == 43, "IDs not reused after terminal items");
    const auto last = session.claimNext().value();
    check(last.token.item == lastId && session.size() == 43, "new item after drained session can be claimed");
    check(session.item(*first).value().lifecycle.state() == State::Succeeded &&
          session.item(*second).value().lifecycle.state() == State::Failed &&
          session.item(third.token.item).value().lifecycle.state() == State::Cancelled, "terminal snapshots retained");

    std::cout << "SerialDownloadSession: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected missing fixture/result or exception: " << error.what() << '\n';
    return 1;
}
