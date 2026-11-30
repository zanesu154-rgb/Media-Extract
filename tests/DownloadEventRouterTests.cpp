#include "../src/application/DownloadEventRouter.h"
#include <iostream>
#include <type_traits>

using namespace DownloadEvents;
using namespace DownloadRequests;
using namespace SessionItems;

static_assert(!std::is_copy_constructible_v<DownloadEventRouter>);
static_assert(!std::is_move_constructible_v<DownloadEventRouter>);

int main() try
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    };
    const auto request = DownloadRequest::create("https://example.invalid/test", CommonOptions{},
        AutomaticSelection{"best"}).value();
    DownloadEventRouter first, second;
    check(first.size() == 0 && !first.claimNext(), "empty router");
    const auto a = first.enqueue(request).value();
    const auto b = first.enqueue(request).value();
    const auto otherId = second.enqueue(request).value();
    const auto one = first.claimNext().value();
    const auto other = second.claimNext().value();
    check(one.token.attempt == other.token.attempt && a == otherId, "same local IDs across owners");
    check(!one.token.session.isNull() && one.token.session != other.token.session, "session identities differ");
    for (const auto event : {Event::Started, Event::PostProcessing, Event::StopRequested,
                            Event::StoppedForDecision, Event::Finished, Event::Failed, Event::Cancelled})
    {
        check(!first.accept(other.token, event), "foreign session rejected");
        check(first.item(a).value().lifecycle.state() == State::Preparing, "foreign event leaves state unchanged");
    }
    check(!first.resume(other.token), "foreign resume rejected");
    RouteToken null{QUuid{}, one.token.attempt};
    check(!first.accept(null, Event::Failed), "null session rejected");
    auto wrong = one.token;
    wrong.attempt.item.value = 999;
    check(!first.accept(wrong, Event::Failed), "wrong item rejected");
    wrong = one.token;
    wrong.attempt.attempt.value = 999;
    check(!first.accept(wrong, Event::Failed), "wrong attempt rejected");
    check(!first.accept(one.token, static_cast<Event>(999)), "invalid event rejected");
    check(!first.accept(one.token, Event::Finished), "preparing is not complete");
    check(first.accept(one.token, Event::Started), "start semantic event");
    check(!first.accept(one.token, Event::Started), "duplicate started rejected");
    check(first.accept(one.token, Event::PostProcessing), "postprocess event");
    check(!first.claimNext(), "postprocess owns slot");
    check(first.accept(one.token, Event::StopRequested), "stop request event");
    check(!first.claimNext() && !first.resume(one.token), "stopping owns slot and cannot resume");
    check(!first.accept(one.token, Event::Finished) && !first.accept(one.token, Event::Failed),
          "ordinary exit during requested stop not terminal");
    check(first.accept(one.token, Event::StoppedForDecision), "stop completion event");
    check(!first.claimNext(), "decision owns slot");
    const auto resumed = first.resume(one.token).value();
    check(resumed.token.session == one.token.session && resumed.token.attempt.item == a &&
          resumed.token.attempt.attempt.value == 2, "resume preserves session/item changes attempt");
    check(resumed.request.url() == request.url(), "resume request retained");
    for (const auto event : {Event::Started, Event::Finished, Event::Failed, Event::Cancelled, Event::StoppedForDecision})
        check(!first.accept(one.token, event), "late stopped attempt rejected");
    check(!first.resume(one.token), "late decision rejected");
    check(first.accept(resumed.token, Event::Started) && first.accept(resumed.token, Event::Finished),
          "resumed success");
    check(first.item(b).value().lifecycle.state() == State::Pending, "no automatic next");
    check(!first.accept(resumed.token, Event::Failed), "terminal once only");
    const auto next = first.claimNext().value();
    check(next.token.attempt.item == b, "next explicitly claimed");
    check(!first.accept(resumed.token, Event::Finished), "old item cannot finish next");
    check(first.accept(next.token, Event::Failed), "preparation failure accepted");
    check(!first.claimNext(), "terminal queue exhausted");

    const auto thirdId = first.enqueue(request).value();
    const auto third = first.claimNext().value();
    const auto fourthId = first.enqueue(request).value();
    check(first.accept(third.token, Event::StopRequested) && first.accept(third.token, Event::StoppedForDecision),
          "stop while preparing");
    check(first.accept(third.token, Event::Cancelled), "confirmed cancellation");
    check(first.item(thirdId).value().lifecycle.state() == State::Cancelled &&
          first.item(fourthId).value().lifecycle.state() == State::Pending, "cancel item-local, not batch policy");
    check(!first.accept(third.token, Event::Cancelled), "cancel once only");
    check(second.accept(other.token, Event::Failed), "other session still independent");
    std::cout << "DownloadEventRouter: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected exception: " << error.what() << '\n';
    return 1;
}
