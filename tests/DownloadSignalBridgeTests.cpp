#include "../src/infrastructure/ytdlp/DownloadSignalBridge.h"
#include <QCoreApplication>
#include <iostream>

using namespace DownloadEvents;
using namespace DownloadRequests;
using SessionItems::State;

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    };
    const auto request = DownloadRequest::create("https://example.invalid/test", CommonOptions{},
        AutomaticSelection{"best"}).value();
    auto router = std::make_shared<DownloadEventRouter>();
    const auto id = router->enqueue(request).value();
    const auto nextId = router->enqueue(request).value();
    const auto attempt = router->claimNext().value();
    const auto state = [&] { return router->item(id).value().lifecycle.state(); };
    YtDlpDownloadEngine engine;
    DownloadSignalBridge bridge(engine, router, attempt.token);
    // Call real Qt signal methods only. Never call startDownload or control methods.
    engine.stateChanged(DownloadState::Downloading);
    engine.stateChanged(DownloadState::Completed);
    engine.stateChanged(DownloadState::Failed);
    engine.stateChanged(DownloadState::Cancelled);
    engine.stateChanged(DownloadState::AwaitingDecision);
    check(state() == State::Preparing, "state-only terminal/start/decision ignored");
    engine.downloadStarted();
    check(state() == State::Running, "started lifecycle routed");
    engine.downloadStarted();
    engine.downloadCancelled();
    check(state() == State::Running, "duplicate start and unsupported direct cancel do not fail");
    engine.stateChanged(DownloadState::PostProcessing);
    check(state() == State::PostProcessing, "postprocessing state routed");
    engine.stateChanged(DownloadState::Downloading);
    engine.stateChanged(DownloadState::PostProcessing);
    check(state() == State::PostProcessing, "repeated postprocessing not failure or regression");
    engine.stateChanged(DownloadState::StoppingForDecision);
    check(state() == State::StoppingForDecision && !router->claimNext(), "stop retains occupancy");
    engine.downloadFailed("ignored while stopping");
    engine.downloadFinished("ignored while stopping");
    engine.stateChanged(DownloadState::AwaitingDecision);
    check(state() == State::StoppingForDecision, "awaiting state cannot prove stopped");
    engine.downloadStoppedForDecision();
    check(state() == State::AwaitingDecision && !router->claimNext(), "stopped signal retains occupancy");
    engine.downloadStoppedForDecision();
    check(state() == State::AwaitingDecision, "duplicate stopped harmless");
    const auto resumed = router->resume(attempt.token).value();
    YtDlpDownloadEngine resumedEngine;
    DownloadSignalBridge resumedBridge(resumedEngine, router, resumed.token);
    engine.downloadStarted();
    engine.downloadFailed("late");
    engine.downloadFinished("late");
    engine.downloadCancelled();
    engine.stateChanged(DownloadState::StoppingForDecision);
    check(state() == State::Preparing, "old sender still bound to old attempt");
    resumedEngine.downloadStarted();
    resumedEngine.stateChanged(DownloadState::Completed);
    check(state() == State::Running, "completed state not terminal");
    resumedEngine.downloadFinished("payload not forwarded");
    check(state() == State::Succeeded, "finish lifecycle terminal");
    resumedEngine.downloadFailed("duplicate");
    resumedEngine.downloadCancelled();
    check(state() == State::Succeeded, "terminal exactly once");
    check(router->item(nextId).value().lifecycle.state() == State::Pending, "no auto scheduling");

    const auto next = router->claimNext().value();
    YtDlpDownloadEngine failedEngine;
    DownloadSignalBridge failedBridge(failedEngine, router, next.token);
    failedEngine.stateChanged(DownloadState::Failed);
    check(router->item(nextId).value().lifecycle.state() == State::Preparing, "failed state ignored");
    failedEngine.downloadFailed("preparation failed");
    check(router->item(nextId).value().lifecycle.state() == State::Failed, "pre-start failure routed");

    const auto cancelId = router->enqueue(request).value();
    const auto cancel = router->claimNext().value();
    YtDlpDownloadEngine cancelEngine;
    DownloadSignalBridge cancelBridge(cancelEngine, router, cancel.token);
    cancelEngine.stateChanged(DownloadState::StoppingForDecision);
    cancelEngine.downloadStoppedForDecision();
    cancelEngine.stateChanged(DownloadState::Cancelled);
    check(router->item(cancelId).value().lifecycle.state() == State::AwaitingDecision, "cancel state waits for lifecycle");
    cancelEngine.downloadCancelled();
    check(router->item(cancelId).value().lifecycle.state() == State::Cancelled, "confirmed cancellation routed");

    auto foreign = std::make_shared<DownloadEventRouter>();
    const auto foreignId = foreign->enqueue(request).value();
    const auto foreignAttempt = foreign->claimNext().value();
    YtDlpDownloadEngine foreignEngine;
    DownloadSignalBridge foreignBridge(foreignEngine, foreign, attempt.token);
    foreignEngine.downloadFailed("foreign");
    check(foreign->item(foreignId).value().lifecycle.state() == State::Preparing, "foreign token rejected");
    for (int kind = 0; kind < 3; ++kind)
    {
        auto bad = foreignAttempt.token;
        if (kind == 0) bad = RouteToken{};
        if (kind == 1) bad.attempt.item.value = 999;
        if (kind == 2) bad.attempt.attempt.value = 999;
        DownloadSignalBridge invalidToken(foreignEngine, foreign, bad);
        foreignEngine.downloadStarted();
        foreignEngine.downloadFailed("invalid identity");
        check(foreign->item(foreignId).value().lifecycle.state() == State::Preparing &&
              !foreign->claimNext(), "invalid bridge token leaves state and occupancy unchanged");
    }
    // Destroy a valid bridge before sender; signal no longer affects its router.
    auto detached = std::make_unique<DownloadSignalBridge>(foreignEngine, foreign,
        foreignAttempt.token);
    detached.reset();
    foreignEngine.downloadStarted();
    check(foreign->item(foreignId).value().lifecycle.state() == State::Preparing, "destroyed bridge disconnected");
    bool rejected = false;
    try { DownloadSignalBridge invalid(engine, nullptr, attempt.token); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "null router rejected");

    auto lifetimeRouter = std::make_shared<DownloadEventRouter>();
    const auto lifetimeId = lifetimeRouter->enqueue(request).value();
    const auto lifetimeAttempt = lifetimeRouter->claimNext().value();
    auto sender = std::make_unique<YtDlpDownloadEngine>();
    auto receiver = std::make_unique<DownloadSignalBridge>(*sender, lifetimeRouter, lifetimeAttempt.token);
    sender.reset();
    receiver.reset();
    check(lifetimeRouter->item(lifetimeId).value().lifecycle.state() == State::Preparing,
          "sender destruction does not synthesize terminal");
    std::weak_ptr<DownloadEventRouter> weak = lifetimeRouter;
    receiver = std::make_unique<DownloadSignalBridge>(engine, lifetimeRouter, lifetimeAttempt.token);
    lifetimeRouter.reset();
    check(!weak.expired(), "bridge owns router lifetime");
    receiver.reset();
    check(weak.expired(), "bridge releases router");

    std::cout << "DownloadSignalBridge: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected exception: " << error.what() << '\n';
    return 1;
}
