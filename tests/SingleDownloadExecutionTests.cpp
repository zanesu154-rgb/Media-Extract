#include "../src/infrastructure/ytdlp/SingleDownloadExecution.h"
#include <QCoreApplication>
#include <iostream>
#include <type_traits>

using namespace DownloadRequests;
using namespace YtDlpAdapter;
using SessionItems::State;

namespace YtDlpAdapter
{
    struct SingleDownloadExecutionTestAccess
    {
        static YtDlpDownloadEngine& engine(SingleDownloadExecution& owner) { return *owner.m_engine; }
    };
}
static_assert(!std::is_copy_constructible_v<SingleDownloadExecution>);
static_assert(!std::is_move_constructible_v<SingleDownloadExecution>);

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    };
    CommonOptions common;
    // Safety gate: empty output directory is rejected BEFORE mkpath, FFmpeg,
    // cookies or QProcess startup, regardless of tool availability. Never change
    // this test to a usable directory/URL for an offline regression run.
    common.outputDirectory.clear();
    const auto request = DownloadRequest::create("https://example.invalid/offline", common,
        AutomaticSelection{"best"}).value();
    SingleDownloadExecution first(request), second(request);
    check(first.snapshot().lifecycle.state() == State::Preparing, "construction claims but does not start");
    check(first.snapshot().request.url() == request.url(), "request retained");
    check(first.token().attempt == second.token().attempt && first.token().session != second.token().session,
          "private sessions isolate identical local IDs");
    check(!first.token().session.isNull(), "session non-null");
    check(first.start(), "first engine invocation issued");
    check(first.snapshot().lifecycle.state() == State::Failed, "real synchronous validation failure reaches router");
    check(!first.snapshot().lifecycle.occupiesExecutionSlot(), "failure releases occupancy");
    check(!first.start(), "duplicate engine invocation refused");
    check(first.snapshot().lifecycle.state() == State::Failed, "duplicate start leaves terminal unchanged");
    check(second.snapshot().lifecycle.state() == State::Preparing, "other session unaffected");
    check(second.start() && second.snapshot().lifecycle.state() == State::Failed, "second independent invocation");
    common.container = "mkv";
    check(first.snapshot().request.options().container == "mp4", "snapshot not external options");
    {
        SingleDownloadExecution unstarted(request);
        check(unstarted.snapshot().lifecycle.state() == State::Preparing, "unstarted destruction permitted");
    }
    {
        SingleDownloadExecution closed(request);
        const auto before = closed.token();
        check(!closed.isClosed(), "constructed execution is open");
        closed.close();
        check(closed.isClosed(), "explicit close releases execution");
        check(!closed.start(), "close before start prevents invocation");
        closed.close();
        check(closed.isClosed(), "close is idempotent");
        check(closed.token() == before && closed.snapshot().request.url() == request.url(),
              "closed snapshot and identity retained");
        check(closed.snapshot().lifecycle.state() == State::Preparing,
              "close does not synthesize terminal state");
        check(closed.snapshot().lifecycle.occupiesExecutionSlot(),
              "abandonment is not evidence of domain slot release");
    }
    first.close();
    check(first.isClosed() && first.snapshot().lifecycle.state() == State::Failed,
          "close after failure retains terminal state");
    first.close();
    check(!first.start(), "closed failed execution cannot restart");
    check(!second.isClosed() && second.snapshot().lifecycle.state() == State::Failed,
          "closing one owner does not close another");
    {
        SingleDownloadExecution resumed(request);
        const auto old = resumed.token();
        check(!resumed.stopForDecision(), "unstarted engine cannot stop");
        check(!resumed.resume(old) && !resumed.confirmCancellation(old), "decision before stopped rejected");
        auto& sender = SingleDownloadExecutionTestAccess::engine(resumed);
        sender.downloadStarted();
        sender.stateChanged(DownloadState::StoppingForDecision);
        check(!resumed.resume(old), "decision during stopping rejected");
        sender.downloadStoppedForDecision();
        check(resumed.snapshot().lifecycle.state() == State::AwaitingDecision, "injected stopped notification observed");
        auto wrong = old;
        wrong.attempt.attempt.value += 1;
        check(!resumed.resume(wrong) && !resumed.confirmCancellation(wrong), "wrong decision token rejected");
        check(!resumed.confirmCancellation(old), "signal injection does not fake engine internal decision state");
        check(resumed.resume(old), "resume creates new sender and invokes once");
        const auto next = resumed.token();
        check(next.session == old.session && next.attempt.item == old.attempt.item &&
              next.attempt.attempt.value == old.attempt.attempt.value + 1, "resume preserves item and increments attempt");
        check(resumed.snapshot().lifecycle.state() == State::Failed, "new attempt real empty-directory failure routed");
        check(!resumed.start() && !resumed.resume(old) && !resumed.confirmCancellation(old), "old decision and repeated start rejected");
        check(resumed.snapshot().request.url() == request.url(), "resume retains request snapshot");
        resumed.close();
        check(!resumed.stopForDecision() && !resumed.resume(next) && !resumed.confirmCancellation(next),
              "closed owner rejects all control");
    }
    check(!second.stopForDecision() && !second.resume(second.token()) &&
          !second.confirmCancellation(second.token()), "terminal owner rejects all control");
    common.cookieBrowser = "firefox";
    bool rejected = false;
    try
    {
        SingleDownloadExecution authenticated(DownloadRequest::create("https://example.invalid/offline", common,
            AutomaticSelection{"best"}).value());
    }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "authentication explicitly rejected not silently removed");
    common.cookieBrowser.clear();
    common.mode = static_cast<Mode>(999);
    rejected = false;
    try
    {
        SingleDownloadExecution invalid(DownloadRequest::create("https://example.invalid/offline", common,
            AutomaticSelection{"best"}).value());
    }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "mapping failure before execution construction");
    std::cout << "SingleDownloadExecution: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected exception: " << error.what() << '\n';
    return 1;
}
