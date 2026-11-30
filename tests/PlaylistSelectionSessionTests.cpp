#include "../src/infrastructure/ytdlp/PlaylistSelectionSession.h"
#include "../src/application/BatchDownloadQueue.h"
#include <iostream>
#include <stdexcept>

using Session = YtDlpAdapter::PlaylistSelectionSession;
using State = Session::State;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error("line " + std::to_string(__LINE__) + ": " #expr); } while (false)

int main()
try
{
    const auto attempt = QUuid::createUuid();
    const auto other = QUuid::createUuid();
    const Session::Item first{"list", 1, "same"}, second{"list", 2, "same"};
    const auto acceptFirst = [&](Session& s) {
        const auto prompt = s.candidates(attempt, first, {"301.1", "311", "251"});
        CHECK(prompt);
        CHECK(s.answer(*prompt, {"301.1", "251"}) == QStringLiteral("all[format_id~='^301\\.1$']+all[format_id~='^251$']\n"));
        CHECK(!s.answer(*prompt, {"311"}));
        CHECK(s.confirm(attempt, first, "301.1+251"));
        CHECK(s.state() == State::AwaitingCandidates && s.confirmedCount() == 1);
        return *prompt;
    };
    {
        Session s(attempt);
        const auto old = acceptFirst(s);
        CHECK(!s.candidates(other, second, {"302"}));
        const auto prompt = s.candidates(attempt, second, {"302", "312"});
        CHECK(prompt && *prompt != old);
        CHECK(!s.answer(old, {"301.1"}));
        CHECK(s.answer(*prompt, {"302"}));
        CHECK(!s.confirm(other, second, "302"));
        s.finish(other, true, 0);
        CHECK(s.state() == State::AwaitingConfirmation);
        CHECK(s.confirm(attempt, second, "302"));
        s.finish(attempt, true, 0);
        CHECK(s.state() == State::Succeeded && s.confirmedCount() == 2);
        s.transportFailed(attempt);
        CHECK(s.state() == State::Succeeded);
    }
    for (const auto& ids : {QStringList{}, QStringList{"302", "302"}, QStringList{"best"}, QStringList{"x+y"}})
    {
        Session s(attempt);
        acceptFirst(s);
        CHECK(!s.candidates(attempt, second, ids));
        CHECK(s.state() == State::Failed && s.confirmedCount() == 1);
    }
    for (const auto& position : {first, Session::Item{"list", 3, "same"}, Session::Item{"other", 2, "same"}})
    {
        Session s(attempt);
        acceptFirst(s);
        CHECK(!s.candidates(attempt, position, {"302"}));
        CHECK(s.state() == State::Failed);
    }
    for (const auto& ids : {QStringList{}, QStringList{"311"}, QStringList{"302", "302"}})
    {
        Session s(attempt);
        acceptFirst(s);
        const auto prompt = s.candidates(attempt, second, {"302"});
        CHECK(prompt && !s.answer(*prompt, ids));
        CHECK(s.state() == State::Failed);
    }
    for (const auto& wrong : {first, Session::Item{"list", 2, "other"}, second})
    {
        Session s(attempt);
        acceptFirst(s);
        const auto prompt = s.candidates(attempt, second, {"302"});
        CHECK(prompt && s.answer(*prompt, {"302"}));
        CHECK(!s.confirm(attempt, wrong, wrong == second ? "311" : "302"));
        CHECK(s.state() == State::Failed && s.confirmedCount() == 1);
    }
    for (const bool answered : {false, true})
    {
        Session s(attempt);
        const auto prompt = s.candidates(attempt, first, {"301"});
        CHECK(prompt);
        if (answered) CHECK(s.answer(*prompt, {"301"}));
        s.finish(attempt, true, 0);
        CHECK(s.state() == State::Failed);
    }
    {
        Session s(attempt);
        s.finish(attempt, true, 0);
        CHECK(s.state() == State::Failed);
        Session crash(attempt);
        acceptFirst(crash);
        crash.finish(attempt, false, 0);
        CHECK(crash.state() == State::Failed);
    }
    {
        Session s(attempt);
        const auto prompt = s.candidates(attempt, first, {"301"});
        CHECK(prompt && s.answer(*prompt, {"301"}));
        s.transportFailed(attempt);
        CHECK(!s.confirm(attempt, first, "301") && s.state() == State::Failed);
    }
    {
        Session s(attempt);
        BatchDownloadQueue queue;
        CHECK(queue.begin({"https://example.invalid/list", "https://example.invalid/next"}));
        acceptFirst(s);
        // Tool aborts before it emits any candidate for item 2.
        s.finish(attempt, true, 1);
        CHECK(s.state() == State::Failed && s.confirmedCount() == 1);
        CHECK(!s.candidates(attempt, second, {"302"}));
        CHECK(queue.settleFailure());
        CHECK(queue.currentUrl() == "https://example.invalid/next" && queue.failed() == 1 && queue.succeeded() == 0);
        Session next(other);
        CHECK(!next.candidates(attempt, first, {"301"}));
        const auto prompt = next.candidates(other, first, {"302"});
        CHECK(prompt && next.answer(*prompt, {"302"}) && next.confirm(other, first, "302"));
        next.finish(other, true, 0);
        CHECK(next.state() == State::Succeeded && queue.settleSuccess());
        CHECK(queue.exhausted() && queue.failed() == 1 && queue.succeeded() == 1);
    }
    std::cout << "Playlist selection session passed\n";
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
